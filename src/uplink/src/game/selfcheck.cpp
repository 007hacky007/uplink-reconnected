
/*

  Self-check

	What a test build does on its own computer when its driver asks for it.
	Builds for players leave it out

  */

#ifndef MOD_PORT

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/message.h"
#include "world/player.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/company/sale.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/vdpinscreen.h"
#include "world/computer/computerscreen/vsecscreen.h"
#include "world/generator/contracts.h"
#include "world/generator/medical.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/newsgenerator.h"
#include "world/generator/puzzle.h"
#include "world/generator/worldgenerator.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/vdpinscreen_interface.h"
#include "interface/remoteinterface/vsecscreen_interface.h"
#include "interface/taskmanager/taskmanager.h"

#include "mmgr.h"


void BugCheck ( char const *bug );
void MoreCheck ( char const *what, char const *step );
void BuyCheck ( char const *title, int version );
void JobCheck ( char const *what, char const *step );
void WorldCheck ( char const *what, char const *step );
void TargetCheck ( char const *what, char const *step );
void SatelliteCheck ( char const *what, char const *step );
void AddressCheck ( char const *what, char const *step );
void ComfortCheck ( char const *what, char const *step );

static bool IsPublic ( char const *ip )
{

	int a, b, c, d;
	char rest;
	if ( sscanf ( ip, "%d.%d.%d.%d%c", &a, &b, &c, &d, &rest ) != 4 ) return false;
	return WorldGenerator::IsPublicIP ( a, b, c, d );

}

static void CheckAddresses ()
{

	int wrong = 0, places = 0;

	DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		if ( !all->valid (i) ) continue;
		char const *ip = all->get (i)->ip;
		if ( strchr ( ip, '-' ) ) continue;								// A telephone
		++places;
		if ( IsPublic ( ip ) || strcmp ( ip, IP_LOCALHOST ) == 0 ) continue;
		if ( ++wrong < 9 ) printf ( "Driver: check address %s\n", ip );
	}
	delete all;

	for ( int i = 0; i < 200000; ++i ) {
		char ip [SIZE_VLOCATION_IP];
		WorldGenerator::GenerateIP ( ip, sizeof ( ip ) );
		if ( !IsPublic ( ip ) ) ++wrong;
	}

	printf ( "Driver: check addresses %d places, %d wrong\n", places, wrong );

}

static void CheckLocks ()
{

	int locks = 0, later = 0, hard = 0, unsolved = 0;

	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		if ( !all->valid (i) ) continue;
		Computer *comp = all->get (i);
		for ( int s = 0; s < comp->screens.size (); ++s ) {
			if ( !comp->screens.valid (s) || comp->screens.get (s)->GetOBJECTID () != OID_VSECSCREEN ) continue;
			VsecScreen *screen = (VsecScreen *) comp->screens.get (s);
			++locks;
			if ( screen->type != 1 ) ++later;
			if ( VSEC::getNumClicks ( screen->difficulty, 1 ) > 5 ) ++hard;
		}
	}
	delete all;

	// Whoever clicks what the game itself knows as the solution has enough clicks

	for ( int i = 0; i < 2000; ++i ) {
		int difficulty = i % MAXDIFFICULTY_VSEC;
		int puzzle = VSEC::generate ( difficulty, 1 );
		if ( !VSEC::solvePattern ( puzzle, 1, difficulty ) ) ++unsolved;
	}

	printf ( "Driver: check locks %d, later versions %d, too many clicks %d, unsolved %d\n", locks, later, hard, unsolved );

}

static void Give ( char const *name, int version )
{

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	bool known = false;

	for ( int i = 0; i < NUM_STARTINGSOFTWAREUPGRADES; ++i ) {
		ComputerUpgrade const *upgrade = &SOFTWARE_UPGRADES [i];
		if ( strcmp ( upgrade->name, name ) != 0 || upgrade->data != version ) continue;
		Data *data = new Data ();
		data->SetTitle ( name );
		data->SetDetails ( DATATYPE_PROGRAM, upgrade->size, 0, 0, 0, (float) version, upgrade->TYPE );
		known = gateway->databank.insert ( data );
	}

	printf ( "Driver: check gave %s %d %s\n", name, version, known ? "yes" : "no" );

}

// Puts the player before a VSEC lock of this version, or a VDPIN lock of this difficulty

static void ShowLock ( int kind, int value )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	Computer *found = NULL;
	int index = 0;

	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size () && !found; ++i )
		if ( all->valid (i) )
			for ( int s = 0; s < all->get (i)->screens.size (); ++s )
				if ( all->get (i)->screens.valid (s) && all->get (i)->screens.get (s)->GetOBJECTID () == kind ) {
					found = all->get (i);
					index = s;
				}
	delete all;

	if ( !found ) {
		printf ( "Driver: check found no lock\n" );
		return;
	}

	Connection *connection = player->GetConnection ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();

	// Through many others, or the trace is there before the lock is open

	DArray <VLocation *> *way = game->GetWorld ()->locations.ConvertToDArray ();
	int bounces = 0;
	for ( size_t i = 0; i < way->size () && bounces < 25; ++i ) {
		if ( !way->valid (i) ) continue;
		VLocation *vl = way->get (i);
		if ( strchr ( vl->ip, '-' ) || strcmp ( vl->ip, IP_LOCALHOST ) == 0 || strcmp ( vl->ip, found->ip ) == 0 ) continue;
		if ( !vl->GetComputer () || vl->GetComputer ()->TYPE & ( COMPUTER_TYPE_SATELLITE | COMPUTER_TYPE_SATELLITEPLACE ) ) continue;	// Out of reach
		connection->AddVLocation ( vl->ip );
		++bounces;
	}
	delete way;

	connection->AddVLocation ( found->ip );
	connection->Connect ();
	remote->RunNewLocation ();

	if ( kind == OID_VSECSCREEN )
		( (VsecScreen *) found->screens.get ( index ) )->SetDifficulty ( value == 1 ? 60 : 450, value );
	else {
		( (VdpinScreen *) found->screens.get ( index ) )->SetDifficulty ( value );
		found->Generate ();
		VDPIN::generateRecord ( found );
	}
	found->SetGenerateSecurity ( true );
	player->GetGateway ( GATEWAYSTATUS_SOFTWARE )->GiveSYSUpgrade ( SYSUPGRADE_VDPINVIEW );
	remote->RunScreen ( index );

	// The VDPIN Cracker needs 150 pictures for each system

	if ( kind == OID_VDPINSCREEN ) {
		found->security.RemoveAllSystems ();
		found->security.AddSystem ( SECURITY_TYPE_MONITOR, 1 );
	}

	printf ( "Driver: check shows %s %d of %s\n", kind == OID_VSECSCREEN ? "lock v" : "lights", value, found->name );

}

// How many seconds the next step of the trace is away

static void TellTrace ()
{

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	int away = 0;
	Date date;
	date.SetDate ( &(game->GetWorld ()->date) );
	while ( away < 600 && !date.After ( &(connection->nexttrace) ) ) {
		date.AdvanceSecond ( 1 );
		++away;
	}
	printf ( "Driver: check trace %s, next step in %d\n", connection->TraceInProgress () ? "runs" : "sleeps", away );

}

// The list has to end where the number says, with every version after the one before

static void CheckShop ()
{

	int wrong = 0;
	for ( int i = 0; i < NUM_STARTINGSOFTWAREUPGRADES; ++i ) {
		ComputerUpgrade const &item = SOFTWARE_UPGRADES [i];
		if ( !item.name || !item.description || item.cost <= 0 || item.data < 1 ) ++wrong;
		else if ( i && strcmp ( item.name, SOFTWARE_UPGRADES [i - 1].name ) == 0 ) wrong += item.data <= SOFTWARE_UPGRADES [i - 1].data;
		else
			for ( int j = 0; j < i - 1; ++j ) wrong += item.name && strcmp ( item.name, SOFTWARE_UPGRADES [j].name ) == 0;		// Would be sold in two places
	}
	printf ( "Driver: check shop %d items, %d wrong, last %s\n", NUM_STARTINGSOFTWAREUPGRADES, wrong, SOFTWARE_UPGRADES [NUM_STARTINGSOFTWAREUPGRADES - 1].name );

}

// The versions of a program that the shop of Uplink sells in this world

static void TellSale ( char const *name )
{

	LList <Sale *> &sales = ((CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" ))->sw_sales;
	std::string versions;
	for ( size_t i = 0; i < sales.size (); ++i )
		if ( sales.valid (i) && strcmp ( sales.get (i)->title, name ) == 0 )
			for ( size_t v = 0; v < sales.get (i)->versions.size (); ++v )
				if ( sales.get (i)->versions.valid (v) && sales.get (i)->versions.get (v)->data > 0 ) versions += " " + std::to_string ( (int) sales.get (i)->versions.get (v)->data );
	printf ( "Driver: check sale %s%s\n", name, versions.c_str () );

}

static void TellLock ()
{

	RemoteInterfaceScreen *screen = game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	bool lock = screen->ScreenID () == SCREEN_VSECSCREEN, lights = screen->ScreenID () == SCREEN_VDPINSCREEN;
	bool open = lock ? VsecScreenInterface::AllowedLock : VdpinScreenInterface::GridLocked;
	printf ( "Driver: check lock is %s\n", !lock && !lights ? "not there" : open ? "open" : "closed" );

}

// A record of a name server that a mission wants changed: opens the server and names the record

static void ShowNames ( char const *server )
{

	Computer *comp = NULL;

	if ( strcmp ( server, "telephone" ) == 0 )		comp = game->GetWorld ()->GetComputer ( "International Telephone Database" );
	else if ( strcmp ( server, "company" ) != 0 )	comp = game->GetWorld ()->GetComputer ( server );
	else {
		DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size () && !comp; ++i )
			if ( all->valid (i) && ( all->get (i)->TYPE & COMPUTER_TYPE_NAMESERVER ) ) comp = all->get (i);
		delete all;
	}

	if ( !comp ) {
		printf ( "Driver: check found no name server\n" );
		return;
	}

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();
	connection->AddVLocation ( comp->ip );
	connection->Connect ();
	remote->RunNewLocation ();
	remote->SetSecurity ( "admin", 1 );
	comp->security.RemoveAllSystems ();

	int records = 0;
	for ( int i = comp->recordbank.FindNextRecord ( OID_DNSRECORD ); i != -1; i = comp->recordbank.FindNextRecord ( OID_DNSRECORD, i ) )
		++records;

	remote->RunScreen ( strcmp ( server, "company" ) == 0 ? 5 : 7 );
	printf ( "Driver: check names of %s has %d records\n", comp->name, records );

}

static Mission *NewJob ( char const *kind )
{

	for ( int i = 0; i < 200; ++i ) {
		Company *employer = WorldGenerator::GetRandomCompany ();
		Mission *mission = NULL;
		if ( strcmp ( kind, "medical" ) == 0 )
			mission = MissionGenerator::Generate_ChangeData_MedicalRecord ( employer );
		else {
			Computer *target = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, employer->name, 59, -1 );
			if ( target ) mission = MissionGenerator::Generate_PlantFile ( employer, target, 4 );
		}
		if ( mission ) return mission;
	}

	return NULL;

}

static Message *NewReport ( Mission *mission )
{

	Message *message = new Message ();
	message->SetTo ( mission->contact );
	message->SetFrom ( "PLAYER" );
	message->SetSubject ( mission->description );
	message->SetBody ( mission->description );
	return message;

}

static bool Report ( Mission *mission )
{

	Message *message = NewReport ( mission );
	bool const done = MissionGenerator::IsMissionComplete ( mission, game->GetWorld ()->GetPlayer (), message );
	message->Deleteme ( true );
	return done;

}

// Accept one, report it too early, do it, report it again

static void DoJob ( char const *kind )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );

	int const before = uplink->missions.size ();
	int made = 0, oneline = 0;
	for ( int i = 0; i < 300; ++i ) {
		Mission *job = NewJob ( kind );
		if ( !job ) continue;
		++made;
		if ( !strchr ( job->completionD, '\n' ) ) ++oneline;
	}
	printf ( "Driver: check wanted texts of one line %d of 300\n", oneline );
	printf ( "Driver: check jobs %s %d of 300, %d in the list\n", kind, made, uplink->missions.size () - before );

	Mission *mission = NewJob ( kind );
	if ( !mission ) return;

	int index = 0;
	while ( uplink->missions.get ( index ) != mission ) ++index;
	uplink->missions.remove ( index );
	size_t const mails = player->messages.size ();
	player->GiveMission ( mission );
	Message *mail = player->messages.size () > mails ? player->messages.get ( player->messages.size () - 1 ) : NULL;

	printf ( "Driver: check job %s | %s\n", kind, mission->description );
	bool const early = Report ( mission );

	Computer *target = game->GetWorld ()->GetVLocation ( mission->completionA )->GetComputer ();
	if ( mission->TYPE == MISSION_PLANTFILE ) {
		Data *data = mail ? mail->get () : NULL;
		printf ( "Driver: check file came %s\n", data && strcmp ( data->title, mission->completionB ) == 0 ? "yes" : "no" );

		// Without the mail the first report has to bring it again

		int const count = player->messages.size ();
		player->messages.empty ();
		Report ( mission );
		Data *again = NULL;
		for ( size_t i = 0; i < player->messages.size (); ++i )
			if ( player->messages.get (i)->get () ) again = player->messages.get (i)->get ();
		printf ( "Driver: check file came again %s of %d mails\n", again ? "yes" : "no", count );

		if ( data ) target->databank.insert ( new Data ( data ) );
	}
	else
		target->recordbank.GetRecordFromName ( mission->completionB )->setFieldValue ( mission->completionC, mission->completionD );

	bool const done = Report ( mission );
	printf ( "Driver: check job %s early %s, done %s\n", kind, early ? "yes" : "no", done ? "yes" : "no" );

}

// What the player still has of a contract: the offer, then one mission at a time

static Mission *ContractPart ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	int part, parts, bonus;
	char rival [64];

	for ( size_t i = 0; i < player->missions.size (); ++i )
		if ( ContractGenerator::IsPart ( player->missions.get (i), part, parts, bonus, rival, sizeof ( rival ) ) )
			return player->missions.get (i);

	return NULL;

}

static Message *LastMail ( char const *subject = "" )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	for ( int i = player->messages.size () - 1; i >= 0; --i )
		if ( strstr ( player->messages.get (i)->GetSubject (), subject ) ) return player->messages.get (i);
	return NULL;

}

// What the button "Reply" writes

static void Reply ( Message *mail )
{

	if ( !mail ) {
		printf ( "Driver: check reply to nothing\n" );
		return;
	}

	Message *answer = new Message ();
	answer->SetTo ( mail->from );
	answer->SetFrom ( "PLAYER" );
	answer->SetSubject ( mail->GetSubject () );
	answer->SetBody ( ( std::string ( "RE your email\n\'" ) + mail->GetSubject () + "\'\n\n" ).c_str () );
	answer->Send ();

}

static void OfferContract ( int rating )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	player->rating.SetUplinkRating ( rating );

	// Low ratings only get rivals of a middle size

	int large = 0;
	player->rating.SetUplinkRating ( 4 );
	for ( int i = 0; i < 100; ++i ) {
		if ( !ContractGenerator::MakeOffer ( WorldGenerator::GetRandomCompany () ) ) continue;
		size_t const last = player->messages.size () - 1;
		Message *mail = player->messages.get ( last );
		if ( game->GetWorld ()->GetCompany ( mail->GetSubject () + strlen ( "Contract offer: " ) )->size >= 54 ) ++large;
		player->messages.remove ( last );
	}
	printf ( "Driver: check large rivals %d\n", large );
	player->rating.SetUplinkRating ( rating );

	bool made = false;
	for ( int i = 0; i < 50 && !made; ++i ) made = ContractGenerator::MakeOffer ( WorldGenerator::GetRandomCompany () );
	bool const second = ContractGenerator::MakeOffer ( WorldGenerator::GetRandomCompany () );

	printf ( "Driver: check offer %s, a second %s\n", made ? "yes" : "no", second ? "yes" : "no" );
	if ( !made ) return;

	Reply ( LastMail () );

}

static void DeleteFile ( Computer *comp, char const *title )
{

	for ( size_t i = 0; i < comp->databank.GetDataSize (); ++i ) {
		Data *data = comp->databank.GetDataFile (i);
		if ( data && strcmp ( data->title, title ) == 0 ) comp->databank.RemoveDataFile (i);
	}

}

// Does what the mission asks for, and writes the report

static void Fulfil ( Mission *mission )
{

	Computer *target = game->GetWorld ()->GetVLocation ( mission->completionA )->GetComputer ();
	Message *report = NewReport ( mission );

	if ( mission->TYPE == MISSION_STEALFILE ) {
		Data *data = new Data ( target->databank.get ( mission->completionB ) );
		data->SetEncryption ( 0 );
		report->AttachData ( data );
	}
	else if ( mission->TYPE == MISSION_PLANTFILE ) {
		Data *data = new Data ();
		data->SetTitle ( mission->completionB );
		data->SetDetails ( DATATYPE_DATA, 1 );
		target->databank.insert ( data );
	}
	else if ( mission->TYPE == MISSION_DESTROYFILE ) {
		DeleteFile ( target, mission->completionB );
		if ( target->gatewayip [0] != 0 )							// The backup
			DeleteFile ( game->GetWorld ()->GetVLocation ( target->gatewayip )->GetComputer (), mission->completionB );
	}
	else if ( mission->TYPE == MISSION_CHANGEDATA )
		target->recordbank.GetRecordFromName ( mission->completionB )->setFieldValue ( mission->completionC, mission->completionD );
	else
		NewsGenerator::ComputerDestroyed ( target, true, true );

	report->Send ();

}

static void DoContract ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	Mission *mission = ContractPart ();

	if ( !mission ) {
		printf ( "Driver: check contract over, %s, balance %d\n", LastMail ()->GetSubject (), player->GetBalance () );
		return;
	}

	printf ( "Driver: check contract type %d %s, balance %d\n", mission->TYPE, mission->completionE, player->GetBalance () );
	Fulfil ( mission );

}

// "tell" shows where the side story is, "wait" lets the time pass until its next scene,
// "do" its mission, "drop" gives the mission back, anything else answers the mail with that word

static void DoStory ( char const *word )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	SideStory *story = &(game->GetWorld ()->plotgenerator.sidestory);
	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	Mission *mission = story->GetMission ();

	if ( strcmp ( word, "tell" ) == 0 )
		printf ( "Driver: check story scene %d side %d | %s | %s | %s | shares %d\n", story->GetScene (), story->GetSide (), 
				 mission ? mission->description : "no mission", LastMail ()->GetSubject (),
				 uplink->GetNews ( 0 ) ? uplink->GetNews ( 0 )->headline : "no news",
				 game->GetWorld ()->GetCompany ( STORYCOMPANY_DRUGS )->GetSharePrice () );

	else if ( strcmp ( word, "wait" ) == 0 )			story->Hurry ();
	else if ( strcmp ( word, "fine" ) == 0 ) {

		// Something else that its company wants from the player

		Mission *other = new Mission ();
		other->SetTYPE ( MISSION_PAYFINE );
		other->SetEmployer ( STORYCOMPANY_DRUGS );
		other->SetContact ( "internal@vitacore.net" );
		other->SetDescription ( "Pay a fine" );
		player->GiveMission ( other );
		story->MissionCompleted ( other );

	}
	else if ( strcmp ( word, "start" ) == 0 )			player->rating.SetUplinkRating ( 8 );
	else if ( strcmp ( word, "do" ) == 0 && mission )	Fulfil ( mission );
	else if ( strcmp ( word, "drop" ) == 0 && mission ) {
		for ( size_t i = 0; i < player->missions.size (); ++i )
			if ( player->missions.get (i) == mission ) {
				player->RemoveMission (i);
				break;
			}
	}
	else												Reply ( LastMail ( word ) );

}

static void ShowPatients ()
{

	Computer *comp = game->GetWorld ()->GetComputer ( COMPUTERNAME_MEDICALDATABASE );
	if ( !comp ) return;

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();
	connection->AddVLocation ( comp->ip );
	connection->Connect ();
	remote->RunNewLocation ();
	remote->SetSecurity ( RECORDBANK_ADMIN, 1 );
	comp->security.RemoveAllSystems ();

	int records = 0, ill = 0;
	for ( int i = comp->recordbank.FindNextRecord ( OID_MEDICALRECORD ); i != -1; i = comp->recordbank.FindNextRecord ( OID_MEDICALRECORD, i ) ) {
		++records;
		if ( strcmp ( ((MedicalRecord *) comp->recordbank.GetRecord (i))->getMedical (), "None" ) != 0 ) ++ill;
	}

	remote->RunScreen ( 5 );
	printf ( "Driver: check patients %d, ill %d\n", records, ill );

}

void SelfCheck ( char const *what )
{

	char name [64] = "";
	char word [64] = "";
	char step [64] = "";
	int number = 1;
	sscanf ( what, "%63s %63s %d", name, word, &number );
	sscanf ( what, "%*s %*s %63s", step );

	if ( strcmp ( name, "addresses" ) == 0 )		CheckAddresses ();
	else if ( strcmp ( name, "bug" ) == 0 )			BugCheck ( word );
	else if ( strcmp ( name, "more" ) == 0 )		MoreCheck ( word, step );
	else if ( strcmp ( name, "new" ) == 0 )			JobCheck ( word, step );
	else if ( strcmp ( name, "world" ) == 0 )		WorldCheck ( word, step );
	else if ( strcmp ( name, "target" ) == 0 )		TargetCheck ( word, step );
	else if ( strcmp ( name, "satellite" ) == 0 )	SatelliteCheck ( word, step );
	else if ( strcmp ( name, "address" ) == 0 )		AddressCheck ( word, step );
	else if ( strcmp ( name, "comfort" ) == 0 )		ComfortCheck ( word, step );
	else if ( strcmp ( name, "buy" ) == 0 )			BuyCheck ( word, number );
	else if ( strcmp ( name, "locks" ) == 0 )		CheckLocks ();
	else if ( strcmp ( name, "give" ) == 0 )		Give ( word, number );
	else if ( strcmp ( name, "run" ) == 0 )			game->GetInterface ()->GetTaskManager ()->RunSoftware ( word, (float) number );
	else if ( strcmp ( name, "lock" ) == 0 )		ShowLock ( OID_VSECSCREEN, atoi ( word ) );
	else if ( strcmp ( name, "lights" ) == 0 )		ShowLock ( OID_VDPINSCREEN, atoi ( word ) );
	else if ( strcmp ( name, "sale" ) == 0 )		TellSale ( word );
	else if ( strcmp ( name, "job" ) == 0 )			DoJob ( word );
	else if ( strcmp ( name, "offer" ) == 0 )		OfferContract ( atoi ( word ) );
	else if ( strcmp ( name, "contract" ) == 0 )	DoContract ();
	else if ( strcmp ( name, "story" ) == 0 )		DoStory ( word );
	else if ( strcmp ( name, "patients" ) == 0 )	ShowPatients ();
	else if ( strcmp ( name, "names" ) == 0 )		ShowNames ( word );
	else if ( strcmp ( name, "trace" ) == 0 )		TellTrace ();
	else if ( strcmp ( name, "shop" ) == 0 )		CheckShop ();
	else if ( strcmp ( name, "state" ) == 0 )		TellLock ();
	else											printf ( "Driver: check %s is unknown\n", what );

	fflush ( stdout );

}

#endif
