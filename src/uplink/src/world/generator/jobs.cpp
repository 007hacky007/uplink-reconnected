
#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <set>
#include <sstream>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "lib/synchronizer/dataformat.h"

#include "world/world.h"
#include "world/message.h"
#include "world/player.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/company/sale.h"
#include "world/computer/computer.h"
#include "world/computer/computerhardware.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/gatewaydef.h"
#include "world/computer/lancomputer.h"
#include "world/computer/lanmonitor.h"
#include "world/computer/recordbank.h"
#include "world/vlocation.h"
#include "world/generator/freight.h"
#include "world/generator/jobs.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/newsdatabase.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/relations.h"
#include "world/generator/retina.h"
#include "world/generator/satellitejobs.h"
#include "world/generator/sniffers.h"
#include "world/generator/falsepages.h"
#include "world/generator/worldgenerator.h"
#include "world/scheduler/installhardwareevent.h"

#include "interface/localinterface/lan_interface.h"

#include "mmgr.h"

int Jobs::forcedkind = -1;
int Jobs::forcedoffer = -1;

// Kinds of shipping jobs

#define SHIPPING_REDIRECT		0
#define SHIPPING_PAPERS			1
#define SHIPPING_HOLD			2
#define NUM_SHIPPINGS			3

static char const *const STATUS_HOLD = "Customs inspection";

// Kinds of news jobs

static char const *const NEWS_WITHDRAW = "withdraw";
static char const *const NEWS_NAME = "name";
static char const *const NEWS_PLANT = "plant";

static int const DAYS_NEWSJOB = 7;


// ============================================================================
// Common parts

static CompanyUplink *Uplink ()
{

	CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( cu );
	return cu;

}

static bool Matches ( Mission const *mission, int TYPE, char const *completionA, char const *completionB )
{

	return mission && mission->TYPE == TYPE &&
		   ( !completionA || strcmp ( mission->completionA, completionA ) == 0 ) &&
		   ( !completionB || strcmp ( mission->completionB, completionB ) == 0 );

}

static bool Offered ( int TYPE, char const *completionA, char const *completionB )
{

	LList <Mission *> &offered = Uplink ()->missions;
	for ( size_t i = 0; i < offered.size (); ++i )
		if ( offered.valid (i) && Matches ( offered.get (i), TYPE, completionA, completionB ) ) return true;

	return false;

}

bool Jobs::IsOffered ( int TYPE, char const *completionB )
{

	return Offered ( TYPE, NULL, completionB );

}

bool Jobs::InUse ( int TYPE, char const *completionA, char const *completionB )
{

	if ( Offered ( TYPE, completionA, completionB ) ) return true;

	LList <Mission *> &accepted = game->GetWorld ()->GetPlayer ()->missions;
	for ( size_t i = 0; i < accepted.size (); ++i )
		if ( accepted.valid (i) && Matches ( accepted.get (i), TYPE, completionA, completionB ) ) return true;

	return false;

}

void Jobs::Later ( int days, std::string const &headline, std::string const &details )
{

	Story story;
	story.date.SetDate ( &(game->GetWorld ()->date) );
	story.date.AdvanceDay ( days );
	story.headline = headline;
	story.details = details;
	{
		CrissCross::System::MutexHolder lock ( &m );
		stories.push_back ( story );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

void Jobs::Update ()
{

	// Nobody can listen to a network that is not there any more

	Player *player = game->GetWorld ()->GetPlayer ();
	for ( size_t i = 0; i < player->missions.size (); ++i ) {
		Mission *mission = player->missions.get (i);
		if ( !mission || mission->TYPE != MISSION_HARVEST ) continue;
		VLocation *vl = game->GetWorld ()->GetVLocation ( mission->completionA );
		if ( ( vl && vl->GetComputer () && vl->GetComputer ()->isrunning ) || HasEnough ( mission ) ) continue;
		MissionGenerator::MissionFailed ( mission, player, "The computer with this traffic is gone.", false );
		player->RemoveMission ( (int) i-- );
	}
	for ( size_t i = 0; i < player->missions.size (); ++i ) {
		Mission *mission = player->missions.get (i);
		if ( !mission || mission->TYPE != MISSION_PHISHING ) continue;
		VLocation *vl = game->GetWorld ()->GetVLocation ( mission->completionA );
		if ( ( vl && vl->GetComputer () && vl->GetComputer ()->isrunning ) || HasList ( mission ) ) continue;
		MissionGenerator::MissionFailed ( mission, player, "The name server of this company is gone.", false );
		player->RemoveMission ( (int) i-- );
	}

	for ( size_t i = 0; i < stories.size (); ) {

		if ( !game->GetWorld ()->date.After ( &stories [i].date ) ) { ++i; continue; }

		::News *news = new ::News ();
		news->SetHeadline ( stories [i].headline.c_str () );
		news->SetDetails ( stories [i].details.c_str () );
		Uplink ()->CreateNews ( news );
		{
			CrissCross::System::MutexHolder lock ( &m );
			stories.erase ( stories.begin () + i );
		}
		game->GetWorld ()->plotgenerator.Dirty ();

	}

}

// One text for all: date~headline~details|

void Jobs::Load ( DataFormat *data )
{

	stories.clear ();
	char const *text = data->getData ( "jobstories" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t end = rest.find ( '|' );
		std::string part = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );

		size_t headline = part.find ( '~' );
		size_t details = headline == std::string::npos ? headline : part.find ( '~', headline + 1 );
		if ( details == std::string::npos ) continue;

		Story story;
		story.date.SetDate ( part.substr ( 0, headline ).c_str () );
		story.headline = part.substr ( headline + 1, details - headline - 1 );
		story.details = part.substr ( details + 1 );
		stories.push_back ( story );

	}

}

void Jobs::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );

	std::string text;
	for ( size_t i = 0; i < stories.size (); ++i )
		text += std::string ( stories [i].date.GetSaveString () ) + "~" + stories [i].headline + "~" + stories [i].details + "|";

	data->insert ( "jobstories", text.c_str (), DataFormat::TYPE_STRING );

}

bool Jobs::IsComplete ( Mission *mission, Person *person, Message *message )
{

	UplinkAssert ( mission );

	switch ( mission->TYPE ) {

		case MISSION_SHIPPING :		return IsComplete_Shipping ( mission, person, message );
		case MISSION_HARVEST :		return IsComplete_Harvest ( mission, person, message );
		case MISSION_PHISHING :		return IsComplete_Phishing ( mission, person, message );
		case MISSION_NEWS :			return IsComplete_News ( mission, person, message );

		default :					UplinkAbort ( "Unknown kind of job" );

	}

	return false;

}


// ============================================================================
// Shipping
//
// completionA: address, B: number of the consignment, C and D: field and its new
// value, E: the number of units that is left for a piece of hardware, and its name.
// Who redirects a consignment changes the city as well, it stands behind the field

Mission *Jobs::Shipping ( Company *employer, int mindifficulty )
{

	UplinkAssert ( employer );

	Computer *target = game->GetWorld ()->GetComputer ( COMPUTERNAME_FREIGHTDATABASE );
	if ( !target ) return NULL;

	// One that waits, and that nobody else wants

	std::vector <FreightRecord *> waiting;
	RecordBank &bank = target->recordbank;
	for ( int i = bank.FindNextRecord ( OID_FREIGHTRECORD ); i != -1; i = bank.FindNextRecord ( OID_FREIGHTRECORD, i ) ) {
		FreightRecord *record = (FreightRecord *) bank.GetRecord ( i );
		if ( !Freight::Departed ( record->getName () ) && !InUse ( MISSION_SHIPPING, NULL, record->getName () ) &&
			 strcmp ( record->getFieldValue ( "Status" ), STATUS_HOLD ) != 0 ) waiting.push_back ( record );
	}
	if ( waiting.empty () ) return NULL;
	FreightRecord *record = waiting [NumberGenerator::RandomNumber ( (int) waiting.size () )];

	std::string field, value;
	char const *description = NULL, *reason = NULL;
	std::ostringstream task;

	switch ( forcedkind >= 0 ? forcedkind : NumberGenerator::RandomNumber ( NUM_SHIPPINGS ) ) {

		case SHIPPING_REDIRECT : {

			Company *receiver = WorldGenerator::GetRandomCompany ();
			char const *city = Freight::RandomCity ();
			if ( strcmp ( receiver->name, record->getFieldValue ( "Receiver" ) ) == 0 ||
				 strcmp ( city, record->getFieldValue ( "Destination" ) ) == 0 ) return NULL;
			field = std::string ( "Receiver;" ) + city;
			value = receiver->name;
			description = "Redirect a consignment";
			reason = "The goods are worth many times as much.";
			task << "This consignment is on its way to the wrong address. Give it another receiver and another destination." << std::endl
				 << std::endl
				 << "NEW ENTRIES :" << std::endl
				 << "   RECEIVER   : " << receiver->name << std::endl
				 << "   DESTINATION: " << city << std::endl;
			break;

		}

		case SHIPPING_PAPERS : {

			char const *goods = Freight::RandomGoods ();
			if ( strcmp ( goods, record->getFieldValue ( "Contents" ) ) == 0 ) return NULL;
			field = "Contents";
			value = goods;
			description = "Change the papers of a consignment";
			reason = "Do not ask what is in the boxes.";
			task << "What is in these boxes is nobody's business. Let the papers say something else." << std::endl
				 << std::endl
				 << "NEW ENTRIES :" << std::endl
				 << "   CONTENTS: " << goods << std::endl;
			break;

		}

		default :

			field = "Status";
			value = STATUS_HOLD;
			description = "Hold a rival's consignment at the border";
			reason = "Every day of delay costs them a customer.";
			task << "A rival of ours waits for these goods. Let them wait a little longer." << std::endl
				 << std::endl
				 << "NEW ENTRIES :" << std::endl
				 << "   STATUS: " << STATUS_HOLD << std::endl;
			break;

	}

	if ( value.size () >= SIZE_MISSION_COMPLETION || field.size () >= SIZE_MISSION_COMPLETION ) return NULL;

	MissionTerms const terms = MissionGenerator::MakeTerms ( employer, mindifficulty, PAYMENT_MISSION_SHIPPING );

	std::ostringstream fulldetails;
	fulldetails << "Thank you for working for " << employer->name << "." << std::endl
				<< std::endl
				<< "Break into the " << target->name << ":" << std::endl
				<< "TARGET COMPUTER DATA :" << std::endl
				<< "   LOCATION   : " << target->name << std::endl
				<< "   IP         : " << target->ip << std::endl
				<< "   CONSIGNMENT: " << record->getName () << std::endl
				<< std::endl
				<< task.str ()
				<< std::endl
				<< "Do it before the departure. Nobody can change the papers after that." << std::endl
				<< std::endl
				<< "Send a notice of completion to" << std::endl
				<< terms.contact << std::endl;

	Mission *mission = new Mission ();
	mission->SetTYPE			( MISSION_SHIPPING );
	mission->SetCompletion		( target->ip, record->getName (), field.c_str (), value.c_str (), NULL );
	mission->SetDescription		( description );
	mission->SetFullDetails		( fulldetails.str ().c_str () );
	mission->SetWhySoMuchMoney	( reason );
	mission->SetHowSecure		( "The records are behind a password and a Token Lock. You will need a Token Cloner." );
	mission->SetWhoIsTheTarget	( "A consignment. It waits for its departure." );
	mission->GiveLink			( target->ip );
	MissionGenerator::Publish ( mission, employer, terms );

	return mission;

}

static Sale *HardwareSale ( char const *title )
{

	LList <Sale *> &sales = Uplink ()->hw_sales;
	for ( size_t i = 0; i < sales.size (); ++i )
		if ( sales.get (i) && strcmp ( sales.get (i)->title, title ) == 0 ) return sales.get (i);

	return NULL;

}

// The same questions as in the shop, and it must be an improvement

static bool FitsGateway ( Sale const *sale )
{

	SaleVersion *version = sale ? sale->GetVersion ( 1 ) : NULL;
	if ( !version ) return false;

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_PURCHASES );
	GatewayDef *gd = gateway->curgatewaydef;
	UplinkAssert ( gd );

	int slowest = -1, smallest = -1;
	for ( size_t i = 0; i < gateway->hardware.size (); ++i ) {
		Hardware *item = gateway->hardware.get (i);
		int const value = item->GetMeanValue ();
		if ( item->TYPE == GATEWAYUPGRADETYPE_CPU && ( slowest < 0 || value < slowest ) ) slowest = value;
		if ( item->TYPE == GATEWAYUPGRADETYPE_RAM && ( smallest < 0 || value < smallest ) ) smallest = value;
	}

	switch ( sale->swhwTYPE ) {
		case GATEWAYUPGRADETYPE_CPU :		return version->data > slowest;
		case GATEWAYUPGRADETYPE_RAM :		return version->data > smallest;
		case GATEWAYUPGRADETYPE_MEMORY :	return (int) gateway->memorysize + version->data <= gd->maxmemory * 8;
		case GATEWAYUPGRADETYPE_MODEM :		return version->data > (int) gateway->modemspeed && version->data <= gd->bandwidth;
	}
	return false;

}

Sale *Jobs::FindHardware ( int payment )
{

	std::vector <Sale *> fitting;
	LList <Sale *> &sales = Uplink ()->hw_sales;

	for ( size_t i = 0; i < sales.size (); ++i ) {
		SaleVersion *version = sales.get (i) ? sales.get (i)->GetVersion ( 1 ) : NULL;
		if ( version && version->cost >= payment && version->cost <= payment * 1.5f && FitsGateway ( sales.get (i) ) ) fitting.push_back ( sales.get (i) );
	}

	return fitting.empty () ? NULL : fitting [NumberGenerator::RandomNumber ( (int) fitting.size () )];

}

void Jobs::SendHardware ( Sale *sale )
{

	Date duedate;
	duedate.SetDate ( &(game->GetWorld ()->date) );
	duedate.AdvanceMinute ( TIME_TOINSTALLHARDWARE );

	Date warningdate;
	warningdate.SetDate ( &duedate );
	warningdate.AdvanceMinute ( -TIME_TOINSTALLHARDWARE_WARNING );

	InstallHardwareEvent *event = new InstallHardwareEvent ();
	event->SetRunDate ( &duedate );
	event->SetHWSale ( sale );
	game->GetWorld ()->scheduler.ScheduleWarning ( event, &warningdate );
	game->GetWorld ()->scheduler.ScheduleEvent ( event );

}

void Jobs::Accepted ( Mission *mission )
{

	UplinkAssert ( mission );
	SatelliteJobs::Accepted ( mission );

	if ( mission->TYPE == MISSION_HARVEST ) {

		// The traffic needs its days

		Date duedate;
		duedate.SetDate ( &(game->GetWorld ()->date) );
		duedate.AdvanceDay ( DAYS_HARVEST );
		mission->SetDueDate ( &duedate );
		return;

	}

	if ( mission->TYPE == MISSION_PHISHING ) {

		// The customers come when they like

		Date duedate;
		duedate.SetDate ( &(game->GetWorld ()->date) );
		duedate.AdvanceDay ( DAYS_PHISHING );
		mission->SetDueDate ( &duedate );
		return;

	}

	if ( mission->TYPE == MISSION_NEWS ) {

		// Another way in is needed first, and the story still has to be there

		Date duedate;
		duedate.SetDate ( &(game->GetWorld ()->date) );
		duedate.AdvanceDay ( DAYS_NEWSJOB );
		mission->SetDueDate ( &duedate );
		if ( strcmp ( mission->completionC, NEWS_PLANT ) == 0 ) SendStory ( mission );
		return;

	}

	if ( mission->TYPE != MISSION_SHIPPING ) return;

	FreightRecord *record = Freight::Find ( mission->completionB );
	if ( !record ) return;

	// It departs in 3 to 6 days, however the client pays

	Date departure;
	departure.SetDate ( &(game->GetWorld ()->date) );
	departure.AdvanceHour ( 72 + NumberGenerator::RandomNumber ( 73 ) );
	record->setDeparture ( &departure );
	mission->SetDueDate ( &departure );

	std::ostringstream details;
	details << mission->GetFullDetails () << std::endl
			<< "DEPARTURE: " << departure.GetShortString () << std::endl;

	// A box for the player

	bool const offered = forcedoffer >= 0 ? forcedoffer != 0 : NumberGenerator::RandomNumber ( PROB_HARDWAREOFFER ) == 0;
	Sale *sale = offered && mission->paymentmethod == MISSIONPAYMENT_AFTERCOMPLETION ? FindHardware ( mission->payment ) : NULL;

	if ( sale ) {

		char completion [SIZE_MISSION_COMPLETION];
		UplinkSnprintf ( completion, sizeof ( completion ), "%d;%s", record->getUnits () - 1, sale->title );
		UplinkStrncpy ( mission->completionE, completion, sizeof ( mission->completionE ) );
		mission->Dirty ();

		details << std::endl
				<< "ANOTHER WAY TO PAY YOU :" << std::endl
				<< "One of the boxes holds this: " << sale->title << std::endl
				<< "Change the units from " << record->getUnits () << " to " << record->getUnits () - 1
				<< " as well, and the driver loses it near your gateway. You get no credits then." << std::endl
				<< "Leave the units alone, and we pay as agreed." << std::endl;

	}

	details << std::endl << "END";
	mission->SetFullDetails ( details.str ().c_str () );

}

static bool SameText ( char const *a, char const *b )
{

	char *one = LowerCaseString ( a );
	char *two = LowerCaseString ( b );
	std::string first = one, second = two;
	delete [] one;
	delete [] two;

	first.erase ( first.find_last_not_of ( " \r\n" ) + 1 );
	second.erase ( second.find_last_not_of ( " \r\n" ) + 1 );
	return first == second;

}

bool Jobs::IsComplete_Shipping ( Mission *mission, Person *person, Message *message )
{

	FreightRecord *record = Freight::Find ( mission->completionB );
	if ( !record ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "There is no such consignment any more." );
		return false;
	}

	std::string const wanted = mission->completionC;
	size_t const city = wanted.find ( ';' );

	if ( !SameText ( record->getFieldValue ( wanted.substr ( 0, city ).c_str () ), mission->completionD ) ||
		 ( city != std::string::npos && !SameText ( record->getFieldValue ( "Destination" ), wanted.substr ( city + 1 ).c_str () ) ) ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "The papers of the consignment do not say what we agreed on." );
		return false;
	}

	// Has the player taken the box?

	char const *separator = strchr ( mission->completionE, ';' );
	if ( separator && record->getUnits () == atoi ( mission->completionE ) ) {
		Sale *sale = HardwareSale ( separator + 1 );
		if ( FitsGateway ( sale ) ) {				// Otherwise the client pays the credits
			SendHardware ( sale );
			mission->SetPayment ( 0 );
			Message *mail = new Message ();
			mail->SetTo ( "PLAYER" );
			mail->SetFrom ( mission->contact );
			mail->SetSubject ( "A box is missing" );
			mail->SetBody ( ( std::string ( "One box less, as agreed: " ) + sale->title +
							  "\n\nSomebody will bring it to your gateway within a day and install it.\n" ).c_str () );
			mail->Send ();
		}
	}

	MissionGenerator::MissionCompleted ( mission, person, message );

	// One in three is in the news

	if ( NumberGenerator::RandomNumber ( 3 ) == 0 ) {

		std::string const goods = record->getFieldValue ( "Contents" );
		std::string const sender = record->getFieldValue ( "Sender" );
		std::string const receiver = record->getFieldValue ( "Receiver" );

		if ( wanted == "Status" )
			Later ( 1, "Customs hold goods of " + sender,
					"A consignment for " + receiver + " has been stopped at the border. Customs say that they had an order to inspect it, "
					"but nobody can find out who gave it.\n\nThe goods are expected to be released next week." );
		else if ( wanted == "Contents" )
			Later ( 1, "Boxes full of surprises",
					"According to its papers a consignment of " + sender + " contained this: " + goods +
					"\n\nThe workers who opened one of the boxes saw something else, and were sent home for the day." );
		else
			Later ( 1, "Lost consignment of " + sender,
					"The customers of " + sender + " are waiting in vain. A complete consignment has been delivered to somebody else, "
					"and the papers were in perfect order.\n\n" + receiver + " did not want to comment." );

	}

	return true;

}


// ============================================================================
// Harvest
//
// completionA: address, B: GB, C: number of the system in a local network
// or -1, D: name of that system

Computer *Jobs::HarvestTarget ( Company *employer )
{

	Sniffers const &sniffers = game->GetWorld ()->plotgenerator.sniffers;

	for ( int i = 0; i < 20; ++i ) {

		// A company of size 45 to 59 has a detector of level 1

		Computer *target = Relations::Target ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, employer, 60, 45 );
		if ( !target ) return NULL;
		if ( !Sniffers::Possible ( target, -1 ) || sniffers.Find ( target->ip, -1 ) || InUse ( MISSION_HARVEST, target->ip, NULL ) ||
			 PlotGenerator::IsPlotCompany ( target->companyname ) ) continue;
		return target;

	}

	return NULL;

}

int Jobs::HarvestSystem ( LanComputer *comp, int level )
{

	if ( comp->generate ) comp->GenerateLan ();

	// Everything that tools of this version can get to from the router.  A lock opens by force
	// or by the system that controls it, an address is taken from a system that is known

	std::set <int> reached;
	for ( size_t i = 0; i < comp->systems.size (); ++i )
		if ( comp->systems.valid (i) && comp->systems.get (i)->TYPE == LANSYSTEM_ROUTER ) reached.insert ( (int) i );

	for ( bool more = true; more; ) {

		more = false;

		for ( size_t i = 0; i < comp->links.size (); ++i ) {

			LanComputerLink *link = comp->links.valid (i) ? comp->links.get (i) : NULL;
			if ( !link || link->security > level ) continue;
			bool const from = reached.count ( link->from ) != 0, to = reached.count ( link->to ) != 0;
			if ( from == to ) continue;

			int const next = from ? link->to : link->from;
			if ( !comp->systems.valid ( next ) ) continue;
			LanComputerSystem *system = comp->systems.get ( next );
			if ( system->TYPE == LANSYSTEM_MAINSERVER ) continue;

			if ( system->TYPE == LANSYSTEM_LOCK && system->data1 == 1 && system->security > level ) {
				bool controlled = false;
				for ( std::set <int>::iterator j = reached.begin (); j != reached.end (); ++j ) {
					LanComputerSystem *other = comp->systems.get ( *j );
					if ( other->TYPE == LANSYSTEM_AUTHENTICATION && ( other->data1 == next || other->data2 == next || other->data3 == next ) ) controlled = true;
					if ( other->TYPE == LANSYSTEM_ISOLATIONBRIDGE && other->data2 == next ) controlled = true;
				}
				if ( !controlled ) continue;
			}

			if ( system->validSubnets.size () > 0 ) {
				bool address = false;
				for ( size_t j = 0; j < system->validSubnets.size (); ++j ) {
					int const other = system->validSubnets.valid (j) ? system->validSubnets.get (j) : -1;
					if ( reached.count ( other ) && comp->systems.get ( other )->security <= level ) address = true;
				}
				if ( !address ) continue;
			}

			reached.insert ( next );
			more = true;

		}

	}

	std::vector <int> found;
	for ( std::set <int>::iterator i = reached.begin (); i != reached.end (); ++i ) {
		LanComputerSystem *system = comp->systems.get ( *i );
		if ( system->security == level && ( system->TYPE == LANSYSTEM_TERMINAL || system->TYPE == LANSYSTEM_AUTHENTICATION || system->TYPE == LANSYSTEM_HUB ) )
			found.push_back ( *i );
	}
	return found.empty () ? -1 : found [NumberGenerator::RandomNumber ( (int) found.size () )];

}

Computer *Jobs::HarvestNetwork ( Company *employer, int level, int &system )
{

	Sniffers const &sniffers = game->GetWorld ()->plotgenerator.sniffers;

	for ( int i = 0; i < 40; ++i ) {

		// Up to size 64, or 65 to 71

		Computer *target = level < 3 ? Relations::Target ( COMPUTER_TYPE_LAN, employer, 65, -1 ) :
									   Relations::Target ( COMPUTER_TYPE_LAN, employer, 72, 65 );
		if ( !target ) return NULL;
		if ( target->GetOBJECTID () != OID_LANCOMPUTER || InUse ( MISSION_HARVEST, target->ip, NULL ) ||
			 PlotGenerator::IsPlotCompany ( target->companyname ) ) continue;

		bool listening = false;
		for ( size_t j = 0; j < sniffers.Count (); ++j ) listening = listening || sniffers.Get (j)->ip == target->ip;
		if ( listening ) continue;

		system = HarvestSystem ( (LanComputer *) target, level );
		if ( system != -1 && Sniffers::Possible ( target, system ) ) return target;

	}

	return NULL;

}

Mission *Jobs::Harvest ( Company *employer, Computer *target, int system, int mindifficulty )
{

	UplinkAssert ( employer );
	UplinkAssert ( target );
	if ( !Sniffers::Possible ( target, system ) ) return NULL;

	int const amount = NumberGenerator::RandomNumber ( 3 ) == 0 ? 3 : 4;
	int const extra = (int) ( SNIFFER_EXTRAPAY * 100 + 0.5f );
	std::string const name = system < 0 ? "" : LanInterface::SystemName ( (LanComputer *) target, system );
	MissionTerms const terms = MissionGenerator::MakeTerms ( employer, mindifficulty, system < 0 ? PAYMENT_MISSION_HARVEST : PAYMENT_MISSION_HARVEST_LAN );

	std::ostringstream fulldetails;
	fulldetails << "Thank you for working for " << employer->name << "." << std::endl
				<< std::endl
				<< "Leave a Packet Sniffer on this system, and come back for the traffic:" << std::endl
				<< "TARGET COMPUTER DATA :" << std::endl
				<< "   LOCATION: " << target->name << std::endl
				<< "   IP      : " << target->ip << std::endl
				<< ( name.empty () ? "" : "   SYSTEM  : " + name + "\n" )
				<< "   TRAFFIC : " << amount << " GB" << std::endl
				<< std::endl
				<< "It captures 1 GB every day. For every GB more than we have ordered you get another " << extra << " percent, up to "
				<< SNIFFER_MAXEXTRA << " GB. But every day makes their Intrusion Detector more suspicious, and when it finds the "
				   "sniffer, the traffic is lost. Every hack that they notice there adds to it, so delete your logs before you leave." << std::endl
				<< std::endl
				<< "You can collect it in parts, and take the sniffer away in between. The parts become one file." << std::endl
				<< std::endl
				<< ( name.empty () ? "" : "An ARP Poisoner gets you between this system and the rest of the network, for the first visit and for the second.\n\n" )
				<< "Send the captured traffic in one file to" << std::endl
				<< terms.contact << std::endl
				<< std::endl
				<< "END";

	char ordered [16], place [16], secure [256];
	UplinkSnprintf ( ordered, sizeof ( ordered ), "%d", amount );
	UplinkSnprintf ( place, sizeof ( place ), "%d", system );
	UplinkSnprintf ( secure, sizeof ( secure ), "They have an Intrusion Detector of level %d. You will need a Packet Sniffer, better one that suits it.",
					 Sniffers::Detector ( target ) );

	if ( system >= 0 )
		UplinkSnprintf ( secure, sizeof ( secure ), "The system has security level %d, and there is an Intrusion Detector of level %d. You will need an ARP Poisoner and "
						 "a Packet Sniffer that suit them.%s", ( (LanComputer *) target )->systems.get ( system )->security, Sniffers::Detector ( target ),
						 LanMonitor::HasArpGuard ( (LanComputer *) target ) ? " They have an ARP Guard as well." : "" );

	std::string const who = std::string ( "The " ) + target->name + ". They are a rival of ours.";

	Mission *mission = new Mission ();
	mission->SetTYPE			( MISSION_HARVEST );
	mission->SetCompletion		( target->ip, ordered, place, name.empty () ? NULL : name.c_str (), NULL );
	mission->SetDescription		( system < 0 ? "Collect internal traffic of a rival" : "Collect traffic inside a local network" );
	mission->SetFullDetails		( fulldetails.str ().c_str () );
	mission->SetWhySoMuchMoney	( "It takes some days, and you have to come back." );
	mission->SetHowSecure		( secure );
	mission->SetWhoIsTheTarget	( who.c_str () );
	mission->GiveLink			( target->ip );
	MissionGenerator::Publish ( mission, employer, terms );

	return mission;

}

bool Jobs::Fits ( Mission const *mission, Data const *file )
{

	return file->contents && Sniffers::Source ( file->contents ) == std::string ( mission->completionA ) + ";" + mission->completionC &&
		   Sniffers::Captured ( file->contents ) >= Sniffers::Stamp ( &(mission->createdate) );

}

bool Jobs::IsComplete_Harvest ( Mission *mission, Person *person, Message *message )
{

	Data *file = message->get ();
	if ( !file ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "You don't appear to have attached the file." );
		return false;
	}
	if ( !Fits ( mission, file ) ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "This is not the traffic that we have ordered." );
		return false;
	}
	if ( file->encrypted > 0 || file->corrupt > 0 ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "We are unable to read this file." );
		return false;
	}

	int const more = (int) file->size - atoi ( mission->completionB );
	if ( more < 0 ) {
		char reason [128];
		UplinkSnprintf ( reason, sizeof ( reason ), "We have ordered %s GB in one file, and %d GB %s missing.", mission->completionB, -more, more == -1 ? "is" : "are" );
		MissionGenerator::MissionNotCompleted ( mission, person, message, reason );
		return false;
	}

	mission->SetPayment ( (int) ( mission->payment * ( 1 + SNIFFER_EXTRAPAY * std::min ( more, SNIFFER_MAXEXTRA ) ) + 0.5f ) );
	MissionGenerator::MissionCompleted ( mission, person, message );
	return true;

}

bool Jobs::HasEnough ( Mission const *mission )
{

	DataBank const &memory = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Data *file = memory.GetDataFile (i);
		if ( file && Fits ( mission, file ) && (int) file->size >= atoi ( mission->completionB ) ) return true;
	}
	return false;

}

void Jobs::SnifferFound ( std::string const &ip, int system )
{

	Player *player = game->GetWorld ()->GetPlayer ();

	for ( size_t i = 0; i < player->missions.size (); ++i ) {

		Mission *mission = player->missions.get (i);
		if ( !Matches ( mission, MISSION_HARVEST, ip.c_str (), NULL ) || atoi ( mission->completionC ) != system ) continue;

		// Who has enough of it at home already can still send it

		if ( HasEnough ( mission ) ) continue;

		MissionGenerator::MissionFailed ( mission, player, "They have found your Packet Sniffer and everything it had captured." );
		player->RemoveMission ( (int) i-- );

	}

}


// ============================================================================
// Phishing
//
// completionA: address of the name server, B: number of logins, C: company

Computer *Jobs::PhishingTarget ( Company *employer, bool big )
{

	FalsePages const &pages = game->GetWorld ()->plotgenerator.falsepages;
	std::vector <std::string> const partners = Relations::Partners ( employer );

	for ( int i = 0; i < 40; ++i ) {

		Computer *target = big ? Relations::Target ( COMPUTER_TYPE_NAMESERVER, employer, -1, FALSEPAGE_SIZE2 ) : Relations::Target ( COMPUTER_TYPE_NAMESERVER, employer, FALSEPAGE_SIZE2, 45 );
		if ( !target ) return NULL;
		if ( FalsePages::Level ( target ) == 0 || pages.Find ( target->companyname ) || InUse ( MISSION_PHISHING, target->ip, NULL ) ||
			 PlotGenerator::IsPlotCompany ( target->companyname ) || std::find ( partners.begin (), partners.end (), target->companyname ) != partners.end () ) continue;
		return target;

	}

	return NULL;

}

Mission *Jobs::Phishing ( Company *employer, Computer *nameserver, int mindifficulty )
{

	UplinkAssert ( employer );
	UplinkAssert ( nameserver );
	int const level = FalsePages::Level ( nameserver );
	if ( level == 0 ) return NULL;

	int const amount = 4 + NumberGenerator::RandomNumber ( 2 );
	int const extra = (int) ( FALSEPAGE_EXTRAPAY * 100 + 0.5f );
	MissionTerms const terms = MissionGenerator::MakeTerms ( employer, mindifficulty, mindifficulty > MINDIFFICULTY_MISSION_PHISHING ? PAYMENT_MISSION_PHISHING_BIG : PAYMENT_MISSION_PHISHING );

	std::ostringstream fulldetails;
	fulldetails << "Thank you for working for " << employer->name << "." << std::endl
				<< std::endl
				<< "The customers of " << nameserver->companyname << " should type their names and codes on a page of ours. Change the address of their "
				   "public server here, a DNS Poisoner does it and puts up the page as well:" << std::endl
				<< "TARGET COMPUTER DATA :" << std::endl
				<< "   LOCATION: " << nameserver->name << std::endl
				<< "   IP      : " << nameserver->ip << std::endl
				<< "   LOGINS  : " << amount << std::endl
				<< std::endl
				<< "Somebody falls for it every " << FALSEPAGE_SOONEST << " to " << FALSEPAGE_LATEST << " minutes. Take the list from home, whenever you think it is time. "
				   "That closes the page. For every login more than we have ordered you get another " << extra << " percent, up to " << FALSEPAGE_MAXEXTRA
				<< " logins. But every customer makes their administrator more suspicious, and when they find the page, the list is lost." << std::endl
				<< std::endl
				<< "Whoever changes the record leaves a log. You had better not leave it there." << std::endl
				<< std::endl
				<< "Send the list in one file to" << std::endl
				<< terms.contact << std::endl
				<< std::endl
				<< "END";

	char ordered [16], secure [256];
	UplinkSnprintf ( ordered, sizeof ( ordered ), "%d", amount );
	UplinkSnprintf ( secure, sizeof ( secure ), "Their name server has a Monitor, a Proxy and an elliptic curve cypher. The Intrusion Detector has level %d, you will need a DNS Poisoner that suits it.", level );
	std::string const who = std::string ( "The " ) + nameserver->name + ". Their customers will be ours soon.";

	Mission *mission = new Mission ();
	mission->SetTYPE			( MISSION_PHISHING );
	mission->SetCompletion		( nameserver->ip, ordered, nameserver->companyname, NULL, NULL );
	mission->SetDescription		( "Collect passwords of a rival's customers" );
	mission->SetFullDetails		( fulldetails.str ().c_str () );
	mission->SetWhySoMuchMoney	( "It takes some hours, and nobody knows when their administrator wakes up." );
	mission->SetHowSecure		( secure );
	mission->SetWhoIsTheTarget	( who.c_str () );
	mission->GiveLink			( nameserver->ip );
	MissionGenerator::Publish ( mission, employer, terms );

	return mission;

}

bool Jobs::IsList ( Mission const *mission, Data const *file )
{

	return FalsePages::Source ( file ) == mission->completionA && FalsePages::Collected ( file ) >= Sniffers::Stamp ( &(mission->createdate) );

}

bool Jobs::HasList ( Mission const *mission )
{

	DataBank const &memory = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	for ( size_t i = 0; i < memory.GetDataSize (); ++i )
		if ( memory.GetDataFile (i) && IsList ( mission, memory.GetDataFile (i) ) && FalsePages::NumLogins ( memory.GetDataFile (i) ) >= atoi ( mission->completionB ) ) return true;
	return false;

}

bool Jobs::IsComplete_Phishing ( Mission *mission, Person *person, Message *message )
{

	Data *file = message->get ();
	if ( !file ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "You don't appear to have attached the file." );
		return false;
	}
	if ( !IsList ( mission, file ) ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "These are not the logins that we have ordered." );
		return false;
	}
	if ( file->encrypted > 0 || file->corrupt > 0 ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "We are unable to read this file." );
		return false;
	}

	int const more = FalsePages::NumLogins ( file ) - atoi ( mission->completionB );
	if ( more < 0 ) {
		char reason [128];
		UplinkSnprintf ( reason, sizeof ( reason ), "We have ordered %s logins in one file, and %d %s missing.", mission->completionB, -more, more == -1 ? "is" : "are" );
		MissionGenerator::MissionNotCompleted ( mission, person, message, reason );
		return false;
	}

	mission->SetPayment ( (int) ( mission->payment * ( 1 + FALSEPAGE_EXTRAPAY * std::min ( more, FALSEPAGE_MAXEXTRA ) ) + 0.5f ) );
	MissionGenerator::MissionCompleted ( mission, person, message );
	return true;

}

int Jobs::LoginsOrdered ( std::string const &server )
{

	LList <Mission *> const &missions = game->GetWorld ()->GetPlayer ()->missions;
	for ( size_t i = 0; i < missions.size (); ++i )
		if ( missions.valid (i) && Matches ( missions.get (i), MISSION_PHISHING, server.c_str (), NULL ) && !HasList ( missions.get (i) ) ) return atoi ( missions.get (i)->completionB );
	return 0;

}

void Jobs::PageFound ( std::string const &server )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	for ( size_t i = 0; i < player->missions.size (); ++i ) {
		Mission *mission = player->missions.get (i);
		if ( !Matches ( mission, MISSION_PHISHING, server.c_str (), NULL ) || HasList ( mission ) ) continue;
		MissionGenerator::MissionFailed ( mission, player, "They have found your page, and the list is gone." );
		player->RemoveMission ( (int) i-- );
	}

}


// ============================================================================
// News
//
// completionA: address of the database, B: the first letters of the headline, C: what to
// do with the story, D: the new name, or the title of the file with the story,
// E: time of the story and the name in it, or number of a prepared story and its company

static int const NEWS_MAXAGE = 13;					// Days.  With a week on the list and a week for the job it is still in the news

struct PressText { char const *headline; char const *details; };		// # stands for the name

static PressText const PLANTED [] = {
	{ "# calls back its best product",
	  "# is asking everybody who has bought its best known product to send it back at once. A spokesman would not say what is wrong with it, "
	  "only that nobody should open the box again.\n\n"
	  "Customers have formed long queues in front of the offices of the company. Some of them say that they had complained for months, "
	  "and that nobody had ever answered.\n\n"
	  "Experts expect that it will take years until the company is trusted again." },
	{ "Half of the staff of # has to go",
	  "Every second desk at # will be empty by the end of the month. The employees learned it this morning from a note next to the coffee machine.\n\n"
	  "The management explains the step with the high costs of computer security. According to one of the technicians the company has never "
	  "had any.\n\n"
	  "No date has been named for the farewell party." },
	{ "Investigators visit the managers of #",
	  "Federal Agents have carried several boxes out of the head office of # today. They would not comment on what they were looking for.\n\n"
	  "It is understood that the books of the last three years do not agree with each other, and that one of them is written in pencil.\n\n"
	  "The managers are said to be on holiday, in a country that does not extradite anybody." },
	{ "# kept an accident secret",
	  "A serious accident at one of the sites of # has been hidden from the public for more than a year, according to papers that have been "
	  "sent to this newspaper.\n\n"
	  "Several computers were destroyed when somebody switched off the cooling to save electricity. Data of thousands of customers are lost, "
	  "and none of them was ever told.\n\n"
	  "The government has announced that it will take a closer look." }
};
static int const NUM_PLANTED = sizeof ( PLANTED ) / sizeof ( PLANTED [0] );

// What follows some days later

static PressText const AFTER_WITHDRAW [] = {
	{ "The story that never was",
	  "Readers are asking for a story about # that they remember well, and that is nowhere to be found. The International News Database says "
	  "that it has never existed.\n\nThe editor on duty that day has been given a few days off." },
	{ "# thanks the press",
	  "In an unusual step # has thanked the newspapers for their fair and careful work during the last days. Asked what exactly was meant by "
	  "that, a friend answered that there was nothing to report, and that this was the point." },
	{ "Archive has a gap",
	  "The archive of the International News Database is one story short. A story about # had been read by thousands before it disappeared.\n\n"
	  "Technicians blame a full disk. The disk has been taken away by people who did not leave their names." }
};

static PressText const AFTER_NAME [] = {
	{ "# denies everything",
	  "# has read the news at breakfast and found the own name there. \"I have never been there, I know nobody of these people, and I do not even "
	  "understand the story,\" says a statement that was sent to all newspapers today.\n\n"
	  "Asked how the name could get into the archive, the editors pointed to their computer." },
	{ "Lawyers of # demand a correction",
	  "The lawyers of # have sent forty pages to the International News Database. They demand a correction on the front page, in letters of the "
	  "same size.\n\nThe editors say that they stand by every story in their archive, because it is in their archive." },
	{ "Mistaken identity, says #",
	  "It must have been somebody else, says #. Friends confirm it, neighbours are not so sure.\n\n"
	  "Meanwhile the one who really was in the story seems to have left the country with a very good mood and a new suitcase." }
};

static PressText const AFTER_PLANT [] = {
	{ "Nobody knows who wrote about #",
	  "The recent story about # was written by nobody. None of the editors of the International News Database can remember it, and the name of "
	  "the author is that of a cat.\n\nThe company says that not one word was true. Its customers say that it sounded very much like it." },
	{ "# calls the reports an attack",
	  "# has called the recent reports a planned attack by a rival. It did not say which one, because there are so many.\n\n"
	  "A reward has been offered to anybody who can explain how the story got into the news." },
	{ "Journalist looks for the source",
	  "A well known journalist has tried for days to find out who had supplied the story about #. All traces lead to a public access server, "
	  "and from there to seven more.\n\n\"Whoever it was knew what they were doing,\" the journalist wrote before giving up." }
};
static int const NUM_AFTER = 3;

static std::string Fill ( char const *text, std::string const &name )
{

	return NewsDatabase::Replaced ( text, "#", name );

}

static void Split ( char const *text, std::string &first, std::string &second )
{

	std::string const all = text;
	size_t const end = all.find ( ';' );
	first = all.substr ( 0, end );
	second = end == std::string::npos ? "" : all.substr ( end + 1 );

}

static std::string Beginning ( std::string const &headline )
{

	return headline.substr ( 0, SIZE_MISSION_COMPLETION - 1 );

}

static bool Wanted ( News const *story )
{

	// Another mission needs this story, or wants it already

	LList <Mission *> &accepted = game->GetWorld ()->GetPlayer ()->missions;
	for ( size_t i = 0; i < accepted.size (); ++i )
		if ( accepted.valid (i) && ( strcmp ( accepted.get (i)->completionA, story->data1 ) == 0 || strcmp ( accepted.get (i)->completionB, story->data1 ) == 0 ) )
			return true;

	std::string const time = NewsDatabase::Stamp ( story ) + ";";
	LList <Mission *> *lists [] = { &accepted, &Uplink ()->missions };
	for ( int l = 0; l < 2; ++l )
		for ( size_t i = 0; i < lists [l]->size (); ++i ) {
			Mission *mission = lists [l]->valid (i) ? lists [l]->get (i) : NULL;
			if ( mission && mission->TYPE == MISSION_NEWS && strncmp ( mission->completionE, time.c_str (), time.size () ) == 0 &&
				 Beginning ( story->headline ) == mission->completionB ) return true;
		}
	return false;

}

std::string Jobs::OtherName ( ::News const *story, std::string const &name )
{

	// A man for a man, or the text would betray it

	World *world = game->GetWorld ();
	Person *person = world->GetPerson ( name.c_str () );
	for ( int i = 0; i < 50; ++i ) {
		std::string other;
		if ( person ) {
			Person *candidate = WorldGenerator::GetRandomPerson ();
			if ( candidate && candidate->GetOBJECTID () == OID_PERSON && candidate->istargetable && candidate->female == person->female ) other = candidate->name;
		}
		else other = WorldGenerator::GetRandomCompany ()->name;
		if ( other.empty () || other == name || other.size () >= SIZE_MISSION_COMPLETION || other == "Uplink" || other == "Government" ||
			 PlotGenerator::IsPlotCompany ( other.c_str () ) || strstr ( story->GetDetails (), other.c_str () ) ) continue;
		if ( NewsDatabase::Replaced ( story->headline, name, other ).size () < SIZE_NEWS_HEADLINE ) return other;
	}
	return "";

}

Mission *Jobs::News ( Company *employer, int mindifficulty )
{

	UplinkAssert ( employer );

	Computer *target = game->GetWorld ()->GetComputer ( COMPUTERNAME_NEWSDATABASE );
	Computer *archive = Retina::Archive ();
	if ( !target || !archive ) return NULL;

	char const *kinds [] = { NEWS_WITHDRAW, NEWS_NAME, NEWS_PLANT };
	std::string kind = kinds [forcedkind >= 0 ? forcedkind : NumberGenerator::RandomNumber ( 3 )];
	std::string headline, wanted, reference, name;

	// A story that names somebody, and that will not leave the news too soon

	if ( kind != NEWS_PLANT ) {

		Date oldest;
		oldest.SetDate ( &(game->GetWorld ()->date) );
		oldest.AdvanceDay ( -NEWS_MAXAGE );

		std::vector < ::News * > fitting;
		LList < ::News * > &news = Uplink ()->news;
		for ( size_t i = 0; i < news.size (); ++i ) {
			::News *story = news.valid (i) ? news.get (i) : NULL;
			if ( !story || story->date.Before ( &oldest ) || !NewsDatabase::CanBeEdited ( story ) || !*story->headline || Wanted ( story ) ) continue;
			name = NewsDatabase::NameIn ( story );
			if ( !name.empty () && name.size () < SIZE_MISSION_COMPLETION - 16 && name != employer->name ) fitting.push_back ( story );
		}

		::News *story = fitting.empty () ? NULL : fitting [NumberGenerator::RandomNumber ( (int) fitting.size () )];
		if ( story ) {
			name = NewsDatabase::NameIn ( story );
			headline = story->headline;
			reference = NewsDatabase::Stamp ( story ) + ";" + name;
			if ( kind == NEWS_NAME ) wanted = OtherName ( story, name );
		}
		if ( !story || ( kind == NEWS_NAME && wanted.empty () ) ) kind = NEWS_PLANT;

	}

	if ( kind == NEWS_PLANT ) {

		int const number = NumberGenerator::RandomNumber ( NUM_PLANTED );
		name = WorldGenerator::GetRandomCompany ()->name;
		headline = Fill ( PLANTED [number].headline, name );
		char text [SIZE_MISSION_COMPLETION];
		if ( name == employer->name || name == "Uplink" || name == "Government" || name.size () >= sizeof ( text ) - 4 || headline.size () >= SIZE_NEWS_HEADLINE ||
			 PlotGenerator::IsPlotCompany ( name.c_str () ) || InUse ( MISSION_NEWS, NULL, Beginning ( headline ).c_str () ) ) return NULL;
		for ( size_t i = 0; i < Uplink ()->news.size (); ++i )
			if ( Uplink ()->news.valid (i) && headline == Uplink ()->news.get (i)->headline ) return NULL;

		UplinkSnprintf ( text, sizeof ( text ), "%d;%s", number, name.c_str () );
		reference = text;
		UplinkSnprintf ( text, sizeof ( text ), "story_%04d.txt", NumberGenerator::RandomNumber ( 10000 ) );
		wanted = text;

	}

	char const *description = NULL, *reason = NULL;
	std::ostringstream task;

	if ( kind == NEWS_WITHDRAW ) {
		description = "Make a story disappear from the news";
		reason = "Some people read the archive. We would like them to find nothing.";
		task << "This story must not be in the news any longer. Withdraw it." << std::endl
			 << std::endl
			 << "STORY :" << std::endl
			 << "   " << headline << std::endl
			 << "   It is about " << name << std::endl;
	}
	else if ( kind == NEWS_NAME ) {
		description = "Change a name in a story";
		reason = "It will be somebody else's problem.";
		task << "The archive names the wrong one, from our point of view. Let the story name somebody else." << std::endl
			 << std::endl
			 << "STORY :" << std::endl
			 << "   " << headline << std::endl
			 << "   OLD NAME: " << name << std::endl
			 << "   NEW NAME: " << wanted << std::endl;
	}
	else {
		description = "Plant a story in the news";
		reason = "Nobody checks what stands in the archive. Everybody copies it.";
		task << "The world shall read this about one of our rivals. You receive the story with a mail of its own. Submit it as it is." << std::endl
			 << std::endl
			 << "STORY :" << std::endl
			 << "   " << headline << std::endl
			 << "   FILENAME: " << wanted << std::endl;
	}

	MissionTerms const terms = MissionGenerator::MakeTerms ( employer, mindifficulty, PAYMENT_MISSION_NEWS );

	std::ostringstream fulldetails;
	fulldetails << "Thank you for working for " << employer->name << "." << std::endl
				<< std::endl
				<< "Break into the " << target->name << ":" << std::endl
				<< "TARGET COMPUTER DATA :" << std::endl
				<< "   LOCATION: " << target->name << std::endl
				<< "   IP      : " << target->ip << std::endl
				<< std::endl
				<< task.str ()
				<< std::endl
				<< "Only the editor on duty gets in, and a Retina Scanner looks at the eye. The scanner tells you the name. "
				   "You find a sample of that eye in the " << archive->name << ", and a Retina Printer does the rest. "
				   "The duty changes every week, and at once when they notice a hacker." << std::endl
				<< std::endl
				<< "You have " << DAYS_NEWSJOB << " days." << std::endl
				<< std::endl
				<< "Send a notice of completion to" << std::endl
				<< terms.contact << std::endl
				<< std::endl
				<< "END";

	Mission *mission = new Mission ();
	mission->SetTYPE			( MISSION_NEWS );
	mission->SetCompletion		( target->ip, Beginning ( headline ).c_str (), kind.c_str (), wanted.empty () ? NULL : wanted.c_str (), reference.c_str () );
	mission->SetDescription		( description );
	mission->SetFullDetails		( fulldetails.str ().c_str () );
	mission->SetWhySoMuchMoney	( reason );
	mission->SetHowSecure		( "The editors' page is behind a password and a Retina Scanner. You will need a Retina Printer. Expect a proxy, a firewall and a monitor." );
	mission->SetWhoIsTheTarget	( "The archive that every newspaper copies from." );
	mission->GiveLink			( target->ip );
	MissionGenerator::Publish ( mission, employer, terms );

	return mission;

}

void Jobs::SendStory ( Mission const *mission )
{

	std::string number, company;
	Split ( mission->completionE, number, company );
	int const index = atoi ( number.c_str () );
	if ( index < 0 || index >= NUM_PLANTED ) return;

	Message *message = new Message ();
	message->SetFrom ( mission->contact );
	message->SetTo ( "PLAYER" );
	message->SetSubject ( "The story for the news" );
	message->SetBody ( ( std::string ( "This is the story for the job you accepted:\n" ) + mission->description + "\n\n"
						 "Copy it into the storage of your gateway. The editors' page finds it there.\n" ).c_str () );
	message->AttachData ( NewsDatabase::MakeFile ( mission->completionD, Fill ( PLANTED [index].headline, company ).c_str (),
												   Fill ( PLANTED [index].details, company ).c_str () ) );
	message->Send ();

}

bool Jobs::IsComplete_News ( Mission *mission, Person *person, Message *message )
{

	std::string const kind = mission->completionC;
	std::string first, name;
	Split ( mission->completionE, first, name );

	PressText const *after = AFTER_WITHDRAW;
	std::string about = name;

	if ( kind == NEWS_WITHDRAW ) {

		if ( NewsDatabase::Find ( mission->completionB, first.c_str () ) ) {
			MissionGenerator::MissionNotCompleted ( mission, person, message, "The story is still in the news." );
			return false;
		}

	}
	else if ( kind == NEWS_NAME ) {

		about = mission->completionD;
		after = AFTER_NAME;
		bool changed = false;
		LList < ::News * > &news = Uplink ()->news;
		for ( size_t i = 0; i < news.size () && !changed; ++i ) {
			::News *story = news.valid (i) ? news.get (i) : NULL;
			if ( !story || !story->GetDetails () || NewsDatabase::Stamp ( story ) != first ) continue;
			std::string const text = std::string ( story->headline ) + "\n" + story->GetDetails ();
			changed = text.find ( about ) != std::string::npos && text.find ( name ) == std::string::npos;
		}
		if ( !changed ) {
			MissionGenerator::MissionNotCompleted ( mission, person, message, "The story does not name the one we agreed on." );
			return false;
		}

	}
	else {

		after = AFTER_PLANT;
		bool found = false;
		LList < ::News * > &news = Uplink ()->news;
		for ( size_t i = 0; i < news.size () && !found; ++i )
			found = news.valid (i) && news.get (i)->NEWSTYPE == NEWS_TYPE_PLANTED && Beginning ( news.get (i)->headline ) == mission->completionB;

		if ( !found ) {

			// Who has lost the file gets it again

			Player *player = game->GetWorld ()->GetPlayer ();
			bool lost = !player->GetGateway ( GATEWAYSTATUS_FILES )->databank.ContainsData ( mission->completionD );
			for ( size_t i = 0; i < player->messages.size () && lost; ++i ) {
				Data *data = player->messages.get (i)->get ();
				if ( data && strcmp ( data->title, mission->completionD ) == 0 ) lost = false;
			}
			if ( lost ) SendStory ( mission );
			MissionGenerator::MissionNotCompleted ( mission, person, message, lost ? "We cannot find the story in the news. You receive it once more."
																				   : "We cannot find the story in the news." );
			return false;

		}

	}

	MissionGenerator::MissionCompleted ( mission, person, message );

	PressText const &text = after [NumberGenerator::RandomNumber ( NUM_AFTER )];
	Later ( 3 + NumberGenerator::RandomNumber ( 4 ), Fill ( text.headline, about ), Fill ( text.details, about ) );
	return true;

}

