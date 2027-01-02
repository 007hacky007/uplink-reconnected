/*

  Address check

	What a test build tells about the addresses of the player, about files
	that fit their job and about false pages.  Builds for players leave it
	out

  */

#ifndef MOD_PORT

#include <unistd.h>
#include <sstream>

#include <GL/gl.h>

#include "stdafx.h"

#include "eclipse.h"

#define protected public
#include "world/generator/falsepages.h"
#include "world/generator/jobs.h"
#include "world/generator/offers.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/affairs.h"
#include "world/generator/breakin.h"
#include "world/generator/framing.h"
#include "world/generator/rival.h"
#include "world/generator/trail.h"
#include "world/generator/orbits.h"
#include "world/generator/outside.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/alerts.h"
#include "world/generator/backdoors.h"
#include "world/generator/retina.h"
#include "world/generator/sniffers.h"
#include "interface/taskmanager/tracetracker.h"
#include "world/generator/recordgenerator.h"
#include "world/computer/bankaccount.h"
#include "world/computer/computerhardware.h"
#include "world/company/sale.h"
#include "world/scheduler/installhardwareevent.h"
#include "world/computer/bankcomputer.h"
#include "world/computer/recordbank.h"
#include "interface/localinterface/connection_interface.h"
#include "interface/remoteinterface/linksscreen_interface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/worldmap/worldmap_interface.h"
#include "interface/taskmanager/filecatalogue.h"
#include "interface/taskmanager/logdeleter.h"
#include "interface/taskmanager/traceroute.h"
#include "world/scheduler/eventscheduler.h"
#include "interface/localinterface/admin_interface.h"
#undef protected
#include "interface/localinterface/localinterface.h"

#include "game/checktools.h"

#include "game/data/satellitedata.h"
#define protected public
#include "world/generator/satellites.h"
#include "world/generator/satellitejobs.h"
#include "world/generator/traps.h"
#undef protected
#include "world/generator/filetexts.h"
#include "world/generator/newsdatabase.h"
#include "world/generator/pictures.h"
#include "world/generator/satellitetexts.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/generator/consequencegenerator.h"
#include "world/scheduler/seizegatewayevent.h"


// Takes it from the list and gives it to the player

static Mission *Take ( Mission *mission )
{

	if ( !mission ) return NULL;
	int const index = Uplink ()->missions.find ( mission );
	if ( index != -1 ) Uplink ()->RemoveMission ( index );
	Me ()->GiveMission ( mission );
	return mission;

}

static std::string Body ( Message *message )
{

	return message && message->GetBody () ? OneLine ( message->GetBody () ) : "";

}

// ============================================================================
// Files that fit their job


// What the player would read: page of the job, its subject, name of the file, text

static void Tell ( char const *kind, Mission const *mission, std::string const &subject, Data const *file, std::string const &mail = "" )
{

	printf ( "Driver: check address file %s~%s~%s~%s~%s~%s~%s\n", kind, mission->description, mission->employer, subject.c_str (), file ? file->title : "no file", mail.c_str (),
			 file ? OneLine ( FileTexts::Read ( file ) ).c_str () : "" );

}

static Data *Copied ( Computer *comp, char const *title )
{

	Data *file = comp->databank.get ( title );
	if ( !file ) return NULL;
	file->SetEncryption ( 0 );
	file->SetCompression ( 0 );
	FileTexts::Mark ( file, comp );
	return file;

}

static void PlantJobs ( int count )											// So many of each story
{

	std::vector <Computer *> const servers = Servers ();
	std::map <std::string, int> made;
	for ( int i = 0; i < 400; ++i ) {
		Computer *target = servers [NumberGenerator::RandomNumber ( (int) servers.size () )];
		Mission *mission = MissionGenerator::Generate_PlantFile ( Companies () [i % 20], target, 4 );
		if ( !mission ) continue;
		Take ( mission );
		if ( made [mission->description]++ < count ) {
			Tell ( "plant", mission, target->companyname, LastMail ()->get (), Body ( LastMail () ) );
		}
		Drop ();
	}

}

static Mission *SatelliteJob ( int kind )
{

	Mission *mission = NULL;
	for ( int i = 0; !mission && i < 50; ++i ) mission = SatelliteJobs::Generate ( Companies () [i % 20], kind );
	return Take ( mission );

}

static void FileSteps ( char const *step )
{

	std::vector <Computer *> const servers = Servers ();
	std::string const what = step;
	Me ()->rating.SetUplinkRating ( 9 );

	if ( what == "plant" ) PlantJobs ( 8 );
	else if ( what == "steal" || what == "destroy" || what == "offer" ) {
		for ( int i = 0; i < 12; ++i ) {
			Company *employer = Companies () [i];
			Computer *target = servers [i + 30];
			if ( strcmp ( employer->name, target->companyname ) == 0 ) continue;
			Mission *mission = Take ( what == "steal" ? MissionGenerator::Generate_StealSingleFile ( employer, target, 4 ) :
									  what == "destroy" ? MissionGenerator::Generate_DestroySingleFile ( employer, target, 4 ) :
									  game->GetWorld ()->plotgenerator.offers.Make ( employer, MISSION_DESTROYFILE ) );
			if ( !mission || !At ( mission->completionA ) ) continue;
			target = At ( mission->completionA );
			if ( strcmp ( mission->completionB, "ALL" ) != 0 ) Tell ( step, mission, target->companyname, Copied ( target, mission->completionB ) );
			Drop ();
		}
	}
	else if ( what == "stealall" || what == "destroyall" ) {
		for ( int i = 0; i < 16; ++i ) {
			Company *employer = Companies () [i];
			Computer *target = servers [i + 60];
			if ( strcmp ( employer->name, target->companyname ) == 0 ) continue;
			Mission *mission = Take ( what == "stealall" ? MissionGenerator::Generate_StealAllFiles ( employer, target, 5 )
														 : MissionGenerator::Generate_DestroyAllFiles ( employer, target, 5 ) );
			if ( !mission || !At ( mission->completionA ) ) continue;
			target = At ( mission->completionA );
			int told = 0;
			for ( size_t j = 0; j < target->databank.GetDataSize () && told < 2; ++j ) {
				Data const *file = target->databank.GetDataFile (j);
				if ( !file || !strstr ( file->title, ".dat" ) ) continue;
				Tell ( step, mission, target->companyname, Copied ( target, std::string ( file->title ).c_str () ) );
				++told;
			}
			Drop ();
		}
	}
	else if ( what == "news" ) {
		for ( int i = 0; i < 60; ++i ) {
			Mission *mission = Take ( Jobs::News ( Companies () [i % 20], 6 ) );
			if ( !mission ) continue;
			if ( strcmp ( mission->description, "Plant a story in the news" ) == 0 ) {
				Jobs::SendStory ( mission );
				Tell ( step, mission, mission->completionB, LastMail ()->get (), Body ( LastMail () ) );
			}
			Drop ();
		}
	}
	else if ( what == "harvest" ) {
		for ( int i = 0; i < 5; ++i ) {
			Data *file = new Data ();
			char contents [96];
			UplinkSnprintf ( contents, sizeof ( contents ), "%s;-1;20200324000000", servers [i]->ip );
			file->SetTitle ( "capture_000001" );
			file->SetDetails ( DATATYPE_DATA, 3, 0, 0, 0, 1.0f, SOFTWARETYPE_NONE, contents );
			Mission *mission = TestMission ( Companies () [0], MISSION_HARVEST );
			Tell ( step, mission, servers [i]->companyname, file );
			mission->Deleteme ( true );
			file->Deleteme ( true );
		}
	}
	else if ( what == "trap" ) {
		Traps &traps = game->GetWorld ()->plotgenerator.traps;
		Mission *mission = Take ( traps.Make ( Companies () [3]->name ) );
		if ( !mission ) { printf ( "Driver: check address no trap\n" ); return; }
		Tell ( step, mission, At ( mission->completionA )->companyname, Copied ( At ( mission->completionA ), mission->completionB ) );
	}
	else if ( what == "satellite" ) {
		for ( int i = 0; i < 30; ++i ) {									// A place at a time, each word of a name
			Mission *mission = SatelliteJob ( i % 2 ? SatelliteJobs::FETCH : SatelliteJobs::FALSIFY );
			if ( !mission ) continue;
			Computer *place = At ( mission->completionA );
			if ( i % 2 ) Tell ( "fetch", mission, place->name, Copied ( place, mission->completionB ) );
			else {
				Tell ( "real", mission, place->name, Copied ( place, mission->completionB ) );
				SatelliteJobs::SendFalseFile ( mission );
				Tell ( "false", mission, place->name, LastMail ()->get (), Body ( LastMail () ) );
			}
			Drop ();
		}
		for ( int kind = 0; kind < 4; ++kind )
			for ( int i = 0; i < 24; ++i ) {
				Data *file = new Data ();
				file->SetTitle ( SatelliteTexts::FileName ( kind ).c_str () );
				file->SetDetails ( DATATYPE_DATA, 2 );
				printf ( "Driver: check address place %d~%s~%s\n", kind, file->title, OneLine ( FileTexts::Read ( file ) ).c_str () );
				file->Deleteme ( true );
			}
		for ( int i = 0; i < 3; ++i ) {
			Mission *mission = SatelliteJob ( SatelliteJobs::LISTEN );
			if ( !mission ) continue;
			Satellites const &satellites = TheSatellites ();
			Data *file = new Data ();
			file->SetTitle ( "recording" );
			file->SetDetails ( DATATYPE_DATA, 2 );
			file->SetContents ( SatelliteTexts::Recording ( satellites.SlotOf ( mission->completionA ) ).c_str () );
			Tell ( "listen", mission, At ( mission->completionA )->name, file );
			file->Deleteme ( true );
			Drop ();
		}
	}
	else printf ( "Driver: check address file %s is unknown\n", step );

}

// ============================================================================
// Loose ends


static std::string Counter ()												// What the page of the button says
{

	LocalInterface *screens = game->GetInterface ()->GetLocalInterface ();
	screens->RunScreen ( SCREEN_ADMIN );
	AdminInterface::CountersClick ( NULL );
	screens->RunScreen ( SCREEN_NONE );
	screens->RunScreen ( SCREEN_ADMIN );
	EclButton *button = EclGetButton ( "admin_counter" );
	return button ? OneLine ( button->caption ) : "no page";

}

static void CatalogueTicks ()												// Two equal files, ten times, and each time other rubbish in the memory
{

	static char const *const BUTTON = "address_check";
	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	Computer *comp = OpenServer ();
	Empty ( comp );
	for ( int i = 0; i < 2; ++i ) {
		Data *file = new Data ();
		file->SetTitle ( i ? "aa-data-72" : "aa-data-71" );
		file->SetDetails ( DATATYPE_DATA, 2 );
		comp->databank.insert ( file );
	}
	Route ( comp, 3 );
	gateway->databank.setSize ( gateway->databank.GetSize () + 40 );
	gateway->databank.insert ( Program ( "File_Copier", 1 ) );
	gateway->freeram += 20;
	EclRegisterButton ( 10, 10, 10, 10, "", "", BUTTON );
	for ( int i = 0; i < 10; ++i ) {
		DeleteFile ( gateway, "aa-data-71" );
		DeleteFile ( gateway, "aa-data-72" );
		char *rubbish = new char [sizeof ( FileCatalogue )];
		memset ( rubbish, i * 25, sizeof ( FileCatalogue ) );
		delete [] rubbish;
		FileCatalogue *task = new FileCatalogue ();
		SvbRegisterTask ( "File_Catalogue", task );
		task->SetVersion ( 1 );
		task->AddItem ( "aa-data-71" );
		task->AddItem ( "aa-data-72" );
		task->source = &comp->databank;
		task->remote = true;
		task->SetTarget ( &gateway->databank, BUTTON, (int) gateway->databank.FindValidPlacement ( 1 ) );
		int first = 0, second = 0;
		for ( int ticks = 1; ticks < 2000 && !second; ++ticks ) {
			task->Tick ( 1 );
			if ( !first && gateway->databank.ContainsData ( "aa-data-71" ) ) first = ticks;
			if ( gateway->databank.ContainsData ( "aa-data-72" ) ) second = ticks - first;
		}
		printf ( "Driver: check address catalogue %d %d\n", first, second );
		SvbRemoveTask ( task );
	}
	Leave ();
	EclRemoveButton ( BUTTON );

}

static void Statements ()													// Age of the oldest entry in days, of accounts that had none
{

	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	int told = 0;
	for ( size_t i = 0; i < all->size () && told < 12; ++i ) {
		if ( !all->valid (i) || all->get (i)->GetOBJECTID () != OID_BANKCOMPUTER ) continue;
		BankComputer *bank = (BankComputer *) all->get (i);
		for ( int j = 0; j < 8 && told < 12; ++j ) {
			BankAccount *account = bank->GetRandomAccount ();
			if ( !account || !account->log.generate || account->balance < 1000 ) continue;
			account->log.empty ();
			generateRandomBankLogs ( bank, account );
			int oldest = 0, count = 0;
			for ( size_t k = 0; k < account->log.logs.size (); ++k ) {
				if ( !account->log.logs.valid (k) ) continue;
				++count;
				oldest = std::max ( oldest, game->GetWorld ()->date.DaysSince ( account->log.logs.get (k)->date ) );
			}
			printf ( "Driver: check address statement %d entries, %d days\n", count, oldest );
			++told;
		}
	}
	delete all;

}

static void EndSteps ( std::string const &step )
{

	if ( step == "counter" ) {
		Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
		printf ( "Driver: check address counter none;%s\n", Counter ().c_str () );
		gateway->databank.setSize ( gateway->databank.GetSize () + 20 );
		gateway->databank.insert ( Program ( "PC_Firewall", 1 ) );
		gateway->databank.insert ( Program ( "PC_TraceBack", 1 ) );
		gateway->databank.insert ( Program ( "PC_Vault", 1 ) );
		gateway->GiveHUDUpgrade ( HUDUPGRADE_PCSECURE );
		gateway->HUDActivate ( HUDUPGRADE_PCSECURE );
		game->GetWorld ()->plotgenerator.breakin.firewall = true;
		game->GetWorld ()->plotgenerator.breakin.traceback = false;
		printf ( "Driver: check address counter some;%s\n", Counter ().c_str () );
		DeleteFile ( gateway, "PC_Vault" );
		game->GetWorld ()->plotgenerator.breakin.traceback = true;
		game->GetWorld ()->plotgenerator.framing.Watch ();
		Data *decoy = NewFile ( Servers () [0] );
		decoy->SetContents ( "DECOY" );
		gateway->databank.insert ( decoy );
		printf ( "Driver: check address counter more;%s\n", Counter ().c_str () );
	}
	else if ( step == "reactor" ) {
		Computer *comp = game->GetWorld ()->GetComputer ( "Source Reactor Public Server" );
		MessageScreen *screen = (MessageScreen *) comp->GetComputerScreen ( 0 );
		printf ( "Driver: check address reactor %s\n", OneLine ( screen->textmessage ).c_str () );
	}
	else if ( step == "catalogue" ) CatalogueTicks ();
	else if ( step == "statement" ) Statements ();
	else if ( step == "released" ) {
		Mission *mission = TestMission ( Companies () [0], MISSION_FREEAGENT );
		mission->SetCompletion ( "Nobody Atall", NULL, NULL, NULL, NULL );
		Message *report = new Message ();
		report->SetFrom ( "PLAYER" );
		report->SetTo ( mission->contact );
		report->SetSubject ( "Test" );
		MissionGenerator::IsMissionComplete_FreeAgent ( mission, Me (), report );
		printf ( "Driver: check address released %s\n", Body ( LastMail () ).c_str () );
	}
	else if ( step == "tip" ) {
		Rival &rival = TheRival ();
		rival.tips = 0;
		Company *company = Companies () [2];
		company->SetOpinion ( -60 );
		game->GetWorld ()->plotgenerator.affairs.phase = Affairs::WARNED;
		game->GetWorld ()->plotgenerator.affairs.by = company->name;
		rival.Tip ();
		printf ( "Driver: check address tip %s;%s\n", company->name, Body ( LastMail () ).c_str () );
	}

}

// ============================================================================
// What traces and logs do.  Written before the player had an address, and it has to say the same afterwards


static void Seed ()															// So that every variance is the same each time
{

	srand ( 11 );

}

static std::vector <Computer *> Places ( int count, Computer const *except )	// Ordinary servers that everybody can follow a log over
{

	std::vector <Computer *> const servers = Servers ();
	std::vector <Computer *> places;
	for ( size_t i = 0; i < servers.size () && (int) places.size () < count; ++i )
		if ( servers [i] != except && servers [i]->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE && strcmp ( servers [i]->companyname, "Government" ) != 0 && servers [i]->gatewayip [0] == 0 &&
			 servers [i]->istargetable && !servers [i]->security.IsRunning_Sentry () ) places.push_back ( servers [i] );
	return places;

}

static void Over ( std::vector <Computer *> const &places, Computer *target )
{

	Connection *connection = Me ()->GetConnection ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();
	for ( size_t i = 0; i < places.size (); ++i ) {
		places [i]->logbank.setGenerate ( false );
		places [i]->logbank.empty ();
		connection->AddVLocation ( places [i]->ip );
	}
	target->logbank.setGenerate ( false );
	target->logbank.empty ();
	At ( Me ()->localhost )->logbank.empty ();
	connection->AddVLocation ( target->ip );
	connection->Connect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

}

static long Seconds ( Date const &date )
{

	return Orbits::Seconds ( &date );

}

static int Seizure ()														// In minutes, -1 = nobody comes
{

	LList <UplinkEvent *> &events = game->GetWorld ()->scheduler.events;
	for ( size_t i = 0; i < events.size (); ++i ) {
		if ( !events.valid (i) || events.get (i)->GetOBJECTID () != OID_SEIZEGATEWAYEVENT ) continue;
		Date const &when = events.get (i)->truedate ? *events.get (i)->truedate : events.get (i)->rundate;
		return (int) ( ( Seconds ( when ) - Seconds ( game->GetWorld ()->date ) + 30 ) / 60 );
	}
	return -1;

}

static void NoPolice ()
{

	LList <UplinkEvent *> &events = game->GetWorld ()->scheduler.events;
	for ( size_t i = events.size (); i-- > 0; ) if ( events.valid (i) && events.get (i)->GetOBJECTID () == OID_SEIZEGATEWAYEVENT ) events.remove (i);
	for ( size_t i = Me ()->missions.size (); i-- > 0; ) if ( Me ()->missions.get (i)->TYPE == MISSION_PAYFINE ) Me ()->RemoveMission ( (int) i );
	Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->proximity = 0;

}

static int Fines ()
{

	int count = 0;
	for ( size_t i = 0; i < Me ()->missions.size (); ++i ) if ( Me ()->missions.get (i)->TYPE == MISSION_PAYFINE ) ++count;
	return count;

}

static int TraceOut ()														// Lets it run to its end.  Seconds
{

	Seed ();
	Me ()->GetConnection ()->BeginTrace ();
	int seconds = 0;
	while ( Me ()->IsConnected () && seconds < 5000 ) {
		game->GetWorld ()->date.AdvanceSecond ( 1 );
		Me ()->Update ();
		++seconds;
	}
	return seconds;

}

static int const ACTIONS [] = { COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_FINE, COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_LEGAL,
								COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_TACTICAL };
static char const *const ACTIONNAMES [] = { "fine", "legal", "tactical" };

static void LiveTraces ()
{

	static int const HOPS [] = { 0, 1, 5, 12 };
	Computer *comp = OpenServer ();
	comp->SetTraceSpeed ( 10 );
	for ( int action = 0; action < 3; ++action )
		for ( int i = 0; i < 4; ++i )
			for ( int account = 0; account < ( HOPS [i] ? 2 : 1 ); ++account ) {
				comp->SetTraceAction ( ACTIONS [action] );
				std::vector <Computer *> const places = Places ( HOPS [i], comp );
				LogInRecord *login = HOPS [i] ? (LogInRecord *) places [0]->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) : NULL;
				if ( login ) Me ()->GiveOrRemoveCode ( places [0]->ip, RECORDBANK_ADMIN, account ? login->getPassword () : NULL );
				Over ( places, comp );
				int const shown = Me ()->TimeRemaining (), seconds = TraceOut ();
				printf ( "Driver: check address live %s %d hops, %s: shown %d, took %d, %s, %d fines, police in %d\n", ACTIONNAMES [action], HOPS [i], account ? "account" : "no account",
						 shown, seconds, Me ()->IsConnected () ? "connected" : "cut", Fines (), Seizure () );
				if ( login && account ) Me ()->GiveOrRemoveCode ( places [0]->ip, RECORDBANK_ADMIN, NULL );
				NoPolice ();
			}

}

static std::string Found ( Computer *comp, int rating )						// Who is at the end of the logs
{

	LList <Computer *> *traced = comp->logbank.TraceLog ( comp->ip, NULL, rating, NULL, NULL );
	std::string const who = traced->size () == 0 ? "nobody" : traced->size () > 1 ? "several" : strcmp ( traced->get (0)->companyname, "PLAYER" ) == 0 ? "the player" : traced->get (0)->name;
	delete traced;
	return who;

}

static void Suspicious ()													// Leaves in the middle of a trace
{

	Me ()->GetConnection ()->BeginTrace ();
	Leave ();

}

static void PassiveTraces ()
{

	static int const HOPS [] = { 1, 2, 5 }, RATINGS [] = { 5, 8, 10 };
	static char const *const DELETED [] = { "nothing", "target", "first", "middle", "last", "own" };
	Computer *comp = OpenServer ();
	for ( int i = 0; i < 3; ++i )
		for ( int d = 0; d < 6; ++d ) {
			std::string text;
			for ( int r = 0; r < 3; ++r ) {
				std::vector <Computer *> const places = Places ( HOPS [i], comp );
				Over ( places, comp );
				Date const now = game->GetWorld ()->date;
				Suspicious ();
				if ( d == 1 ) CleanLogs ( comp, 4 );
				else if ( d == 5 ) CleanLogs ( At ( Me ()->localhost ), 4 );
				else if ( d ) CleanLogs ( places [d == 2 ? 0 : d == 3 ? HOPS [i] / 2 : HOPS [i] - 1], 4 );
				if ( r == 0 ) text += comp->logbank.LeadsToPlayer ( comp->ip, &now ) ? "looks like the player" : "looks like nobody";
				text += "; " + Found ( comp, RATINGS [r] );
			}
			printf ( "Driver: check address passive %d hops, %s deleted: %s\n", HOPS [i], DELETED [d], text.c_str () );
		}

}

static int Counted ( char const *subject )
{

	int count = 0;
	for ( size_t i = 0; i < Me ()->messages.size (); ++i ) if ( strcmp ( Me ()->messages.get (i)->GetSubject (), subject ) == 0 ) ++count;
	return count;

}

static Gateway *Auxiliary ()												// One that runs the software
{

	if ( Me ()->gateways.size () < 2 ) generateAuxiliaryGateway ( 1, Me () );
	Me ()->ChangeGatewayStatusMask ( GATEWAYSTATUS_SOFTWARE, 1 );
	return Me ()->gateways.get (1);

}

static std::string PoliceCome ()											// Until the time is over, at most two days
{

	int const old = Counted ( "Gateway seizure" ), router = Counted ( "Router seizure" );
	int minutes = 0;
	while ( Seizure () != -1 && minutes < 2880 ) {
		game->GetWorld ()->date.AdvanceMinute ( 1 );
		game->GetWorld ()->scheduler.Update ();
		++minutes;
	}
	bool const over = game->GameSpeed () == GAMESPEED_GAMEOVER;
	game->SetGameSpeed ( GAMESPEED_NORMAL );
	char text [96];
	UplinkSnprintf ( text, sizeof ( text ), "%s after %d minutes, old gateway %d, router %d", over ? "game over" : "goes on", minutes, Counted ( "Gateway seizure" ) - old, Counted ( "Router seizure" ) - router );
	return text;

}

static void Caught ( int action )
{

	Computer *comp = OpenServer ();
	comp->SetTraceAction ( ACTIONS [action] );
	Over ( Places ( 2, comp ), comp );
	TraceOut ();

}

static void Police ()
{

	Gateway *home = Me ()->gateways.get (0);
	char const *const CASES [] = { "nothing", "router", "auxiliary", "self destruct", "auxiliary destroyed", "unpaid fine", "self destruct after unpaid fine" };
	for ( int i = 0; i < 7; ++i ) {
		NoPolice ();
		if ( i == 1 ) home->GiveHardware ( "Wireless Router" );
		if ( i == 2 || i == 4 ) Auxiliary ();
		if ( i >= 5 ) {
			Caught ( 0 );
			for ( size_t j = 0; j < Me ()->missions.size (); ++j ) if ( Me ()->missions.get (j)->TYPE == MISSION_PAYFINE ) ConsequenceGenerator::DidntPayFine ( Me (), Me ()->missions.get (j) );
		}
		else Caught ( i == 0 ? 2 : 1 );
		if ( i == 3 || i == 4 || i == 6 ) Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->Nuke ( false );
		printf ( "Driver: check address police %s: %s\n", CASES [i], PoliceCome ().c_str () );
		home->RemoveHardware ( "Wireless Router" );
		Me ()->ChangeGatewayStatusMask ( GATEWAYSTATUS_SOFTWARE, 0 );
	}

}

static void OldLogAfterNuke ()												// Somebody follows a log from before
{

	Computer *comp = OpenServer ();
	Over ( Places ( 2, comp ), comp );
	Suspicious ();
	Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->Nuke ( false );
	printf ( "Driver: check address nuked, then the log leads to: %s\n", Found ( comp, 10 ).c_str () );

}

static void Blame ()														// Framing, a thief, other agents
{

	PlotGenerator &plot = game->GetWorld ()->plotgenerator;
	Me ()->rating.SetUplinkRating ( 9 );
	std::vector <Company *> const companies = Companies ();
	for ( size_t i = 0; i < 20; ++i ) companies [i]->SetOpinion ( 20 );
	::Agent *agent = WorldGenerator::GetRandomAgent ();
	while ( !At ( agent->localhost ) ) agent = WorldGenerator::GetRandomAgent ();

	plot.framing.Clear ();
	bool const made = plot.framing.MakeLog ( "", agent );
	size_t index = 0;
	AccessLog *log = plot.framing.TheLog ( &index );
	bool const before = plot.framing.Solved ();
	Computer *server = At ( plot.framing.server.c_str () );
	bool const points = log && At ( log->fromip ) == At ( Me ()->localhost );
	server->logbank.RemoveLog ( (int) index );
	printf ( "Driver: check address framing log %s, %s, points at %s, %s, then %s\n", made ? "made" : "not made", log ? "found" : "not found", points ? "the player" : "somebody else",
			 before ? "settled" : "open", plot.framing.Solved () ? "settled" : "open" );
	plot.framing.Clear ();

	bool const entry = plot.framing.MakeEntry ( "", agent );
	bool const open = !plot.framing.Solved ();
	LList <Computer *> *traced = Framing::Database ()->logbank.TraceLog ( Framing::Database ()->ip, NULL, 10, NULL, NULL );
	plot.framing.TakeBack ();
	printf ( "Driver: check address framing entry %s, %s, trail of the other agent %s\n", entry ? "made" : "not made", open ? "open" : "settled",
			 plot.trail.Home () == agent->localhost ? "leads home" : "leads nowhere" );
	delete traced;

	Computer *comp = OpenServer ();
	comp->logbank.setGenerate ( false );
	comp->logbank.empty ();
	agent->Connect ( comp->ip );
	agent->Disconnect ();
	std::string const who = Found ( comp, 10 );
	Computer const *home = At ( agent->localhost );
	printf ( "Driver: check address agent found %s\n", who == home->name ? "at home" : who == "nobody" ? "not" : who.c_str () );

}

static void Finished ( UplinkTask *task )
{

	for ( int i = 0; i < 4000; ++i ) task->Tick ( 1 );
	SvbRemoveTask ( task );

}

static void LogTools ()
{

	Computer *comp = OpenServer ();
	Places ( 1, comp );
	EclRegisterButton ( 10, 10, 10, 10, "", "", "address_check" );
	for ( int version = 1; version <= 4; ++version ) {
		std::vector <Computer *> const places = Places ( 2, comp );
		Over ( places, comp );
		Suspicious ();
		Over ( std::vector <Computer *> (), places [0] );						// Without a hop: its first log is the player's own
		LogBank &bank = places [0]->logbank;
		AccessLog *other = new AccessLog ();
		other->SetProperties ( &(game->GetWorld ()->date), IP_INTERNIC, " ", LOG_NOTSUSPICIOUS, LOG_TYPE_TEXT );
		other->SetData1 ( "Accessed File" );
		bank.AddLog ( other );
		LogDeleter *task = new LogDeleter ();
		SvbRegisterTask ( "Log_Deleter", task );
		task->SetVersion ( (float) version );
		task->SetTarget ( &bank, "address_check", 0 );
		Finished ( task );
		AccessLog const *log = bank.logs.valid ( 0 ) ? bank.logs.get ( 0 ) : NULL;
		printf ( "Driver: check address deleter v%d: %d logs, first %s %s\n", version, (int) bank.logs.used (), !log ? "none" : log->TYPE == LOG_TYPE_DELETED ? "deleted" : "there",
				 !log ? "" : strcmp ( log->fromip, IP_INTERNIC ) == 0 ? "from InterNIC" : At ( log->fromip ) == At ( Me ()->localhost ) ? "from the player" : log->fromip );
		Leave ();
	}
	EclRemoveButton ( "address_check" );

}

static void Consoles ()
{

	Gateway *home = Me ()->gateways.get (0);
	int const before = home->gwid;
	home->logbank.setFormatted ( false );
	home->Nuke ( true );
	int const kept = home->gwid;
	home->logbank.setFormatted ( true );
	home->databank.Format ();
	home->Nuke ( true );
	printf ( "Driver: check address console: with logs %s, without logs %s\n", kept == before ? "the same" : "another", home->gwid == kept ? "the same" : "another" );

}

static void Ways ()
{

	Computer *comp = OpenServer ();
	std::vector <std::string> const way = Traceroute::WayTo ( comp->ip );
	std::vector <Traceroute::Line> const lines = Traceroute::Lines ( comp->ip );
	std::vector <Computer *> const places = Places ( 3, comp );
	Connection *connection = Me ()->GetConnection ();
	connection->Reset ();
	for ( size_t i = 0; i < places.size (); ++i ) connection->AddVLocation ( places [i]->ip );
	connection->AddVLocation ( comp->ip );
	int const expected = Routes::LinkDelay ( Me ()->localhost, places [0]->ip ) + Routes::LinkDelay ( places [0]->ip, places [1]->ip ) + Routes::LinkDelay ( places [1]->ip, places [2]->ip ) +
						 Routes::LinkDelay ( places [2]->ip, comp->ip );
	int const old = comp->routelimit;
	int delay, limit;
	comp->routelimit = expected;
	bool const enough = Routes::Accepts ( connection, delay, limit );
	comp->routelimit = expected - 1;
	bool const less = Routes::Accepts ( connection, delay, limit );
	comp->routelimit = old;
	printf ( "Driver: check address ways: traceroute %d places, %d lines, starts at %s; route of %d, delay %s, limiter %s and %s\n", (int) way.size (), (int) lines.size (),
			 At ( way [0].c_str () ) == At ( Me ()->localhost ) ? "home" : "another place", connection->GetSize (), delay == expected ? "as the sum" : "different",
			 enough ? "accepts" : "refuses", less ? "accepts one less" : "refuses one less" );
	connection->Reset ();

}

static void BeforeSteps ( std::string const &step )
{

	if ( step == "live" )			LiveTraces ();
	else if ( step == "passive" )	PassiveTraces ();
	else if ( step == "police" )	Police ();
	else if ( step == "nuked" )		OldLogAfterNuke ();
	else if ( step == "blame" )		Blame ();
	else if ( step == "tools" )		LogTools ();
	else if ( step == "console" )	Consoles ();
	else if ( step == "ways" )		Ways ();

}

// ============================================================================
// The address of the player


static Gateway *Home ()
{

	return Me ()->gateways.get (0);

}

static std::string Whose ( std::string const &ip )							// What an address in a log is called in a test
{

	if ( ip == IP_LOCALHOST ) return "127";
	if ( ip == Home ()->outsideip ) return "main";
	for ( int i = 0; i < (int) Me ()->gateways.size (); ++i ) {
		if ( ip == Me ()->gateways.get (i)->routerip ) return i ? "router behind" : "router";
		if ( i && ip == Me ()->gateways.get (i)->ip ) return "auxiliary";
	}
	return ip;

}

static std::string Top ()
{

	game->GetInterface ()->GetLocalInterface ()->GetHUD ()->Update ();
	return std::string ( EclGetButton ( "hud_location" )->caption ) + "|" + EclGetButton ( "hud_seenas" )->caption;

}

static AccessLog *FirstLog ( Computer *comp, int TYPE )
{

	for ( size_t i = 0; i < comp->logbank.logs.size (); ++i ) if ( comp->logbank.logs.valid (i) && comp->logbank.logs.get (i)->TYPE == TYPE ) return comp->logbank.logs.get (i);
	return NULL;

}

static void OwnLogs ()
{

	static int const HOPS [] = { 0, 1, 3 };
	Computer *comp = OpenServer ();
	Leave ();
	printf ( "Driver: check address top away %s\n", Top () == std::string ( "not connected|Seen as " ) + Home ()->outsideip ? "ok" : Top ().c_str () );
	for ( int i = 0; i < 3; ++i ) {
		std::vector <Computer *> const places = Places ( HOPS [i], comp );
		Over ( places, comp );
		std::string const last = HOPS [i] ? places.back ()->ip : Home ()->outsideip;
		std::string const top = std::string ( "Server " ) + comp->ip + "|Seen as " + last;
		AccessLog const *opened = FirstLog ( comp, LOG_TYPE_CONNECTIONOPENED ), *first = HOPS [i] ? FirstLog ( places [0], LOG_TYPE_BOUNCE ) : opened, *own = FirstLog ( Home (), LOG_TYPE_BOUNCEBEGIN );
		Leave ();
		AccessLog const *closed = FirstLog ( comp, LOG_TYPE_CONNECTIONCLOSED );
		printf ( "Driver: check address logs %d hops: target %s, closed %s, first hop %s, own log %s, top %s\n", HOPS [i], last == opened->fromip ? "ok" : opened->fromip, last == closed->fromip ? "ok" : closed->fromip,
				 Whose ( first->fromip ).c_str (), own ? Whose ( own->fromip ).c_str () : "none", HOPS [i] == 0 && comp == NULL ? "" : top.c_str () );
		Over ( places, comp );
		printf ( "Driver: check address top %d hops %s\n", HOPS [i], Top () == top ? "ok" : Top ().c_str () );
		Leave ();
	}

}

static std::string Left ( std::string const &old, Computer *comp )			// What is left of an address, and who a log with it leads to
{

	return std::string ( old == Home ()->outsideip ? "same" : "new" ) + ( game->GetWorld ()->GetVLocation ( old.c_str () ) ? ", known" : ", nowhere" ) + ", log leads to " + Found ( comp, 10 );

}

static std::string Hacked ( Computer *comp )								// The own address in a suspicious log
{

	Over ( std::vector <Computer *> (), comp );
	Suspicious ();
	return Home ()->outsideip;

}

static void FreshAddress ()
{

	static char const *const WAYS [] = { "denial", "console with logs", "console without logs", "upgrade", "self destruct", "revelation" };
	Computer *comp = OpenServer ();
	for ( int i = 0; i < 6; ++i ) {
		std::string const old = Hacked ( comp );
		int const number = Home ()->gwid;
		if ( i == 0 ) Home ()->GenerateNewID ();							// All that a Denial of Service does
		if ( i == 1 ) { Home ()->logbank.setFormatted ( false ); Home ()->Nuke ( true ); }
		if ( i == 2 ) { Home ()->logbank.setFormatted ( true ); Home ()->databank.Format (); Home ()->Nuke ( true ); }
		if ( i == 3 ) { Home ()->ExchangeGateway ( game->GetWorld ()->GetGatewayDef ( (size_t) 1 ) ); Home ()->ExchangeGatewayComplete (); }
		if ( i == 4 ) Home ()->Nuke ( false );
		if ( i == 5 ) { Home ()->Nuke ( false ); Home ()->Nuke ( false ); }
		printf ( "Driver: check address fresh %s: %s, number %s\n", WAYS [i], Left ( old, comp ).c_str (), number == Home ()->gwid ? "same" : "new" );
	}

}

static int Links ()
{

	return (int) Me ()->links.size ();

}

static void TypedAddress ()
{

	std::string const own = Home ()->outsideip;
	Leave ();
	int const links = Links ();
	size_t places = 0;
	DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) if ( all->valid (i) && ( own == all->get (i)->ip || strcmp ( all->get (i)->ip, IP_LOCALHOST ) == 0 ) ) ++places;
	delete all;
	for ( int i = 0; i < 2; ++i ) {
		UplinkStrncpy ( ConnectionInterface::ip, own.c_str (), sizeof ( ConnectionInterface::ip ) );
		game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_CONNECTION );
		if ( i ) ConnectionInterface::BounceClick ( NULL );
		else ConnectionInterface::DirectClick ( NULL );
		ComputerScreen const *page = game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ();
		printf ( "Driver: check address typed %s: %s, page %s\n", i ? "over the route" : "dialled", Me ()->IsConnected () ? "connected" : "at home", page ? page->subtitle : "none" );
	}
	Me ()->GiveLink ( own.c_str () );
	Connection *connection = Me ()->GetConnection ();
	connection->Reset ();
	connection->AddOrRemoveVLocation ( own.c_str () );
	connection->AddVLocation ( own.c_str () );
	printf ( "Driver: check address typed elsewhere: %d new links, %d on the route, %d places, computer %s, traceroute %d lines over %d places\n", Links () - links, connection->GetSize (), (int) places,
			 At ( own.c_str () ) == Home () ? "found" : "not found", (int) Traceroute::Lines ( own ).size (), (int) Traceroute::WayTo ( own ).size () );
	printf ( "Driver: check address typed delay %s\n", Routes::LinkDelay ( own.c_str (), OpenServer ()->ip ) == Routes::LinkDelay ( IP_LOCALHOST, OpenServer ()->ip ) ? "as from home" : "different" );

}

static void NobodyElse ()
{

	int taken = 0, same = 0;
	for ( int i = 0; i < 2000; ++i ) {
		char next [SIZE_VLOCATION_IP];
		srand ( i );
		Home ()->NewAddress ();
		std::string const own = Home ()->outsideip;
		srand ( i );
		WorldGenerator::GenerateIP ( next, sizeof ( next ) );
		if ( own == next ) ++same;
		if ( game->GetWorld ()->locations.find ( own.c_str () ) ) ++taken;
	}
	printf ( "Driver: check address nobody else: %d the same, %d taken\n", same, taken );

}

static void Nowhere ()														// In all that is written down
{

	int found = 0, seen = 0;
	DArray <Computer *> *computers = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < computers->size (); ++i ) {
		if ( !computers->valid (i) ) continue;
		DArray <AccessLog *> &logs = computers->get (i)->logbank.logs;
		for ( size_t j = 0; j < logs.size (); ++j )
			for ( AccessLog const *log = logs.valid (j) ? logs.get (j) : NULL; log; log = log->originallog ) {
				++seen;
				char const *const texts [] = { log->fromip, log->data1, log->data2, log->data3 };
				for ( int k = 0; k < 4; ++k ) if ( texts [k] && strstr ( texts [k], IP_LOCALHOST ) ) ++found;
			}
	}
	delete computers;
	for ( size_t i = 0; i < Me ()->messages.size (); ++i ) {
		++seen;
		if ( Me ()->messages.get (i)->GetBody () && strstr ( Me ()->messages.get (i)->GetBody (), IP_LOCALHOST ) ) ++found;
	}
	printf ( "Driver: check address nowhere: %d of %s\n", found, seen > 20 ? "many" : "few" );

}

// Everything that a player opens, drawn by the game.  The driver reads what is drawn

static void ShowAll ( std::string const &number )
{

	int const which = atoi ( number.c_str () + 4 );
	LocalInterface *interface_ = game->GetInterface ()->GetLocalInterface ();
	static int const SCREENS [] = { SCREEN_MEMORY, SCREEN_STATUS, SCREEN_CONNECTION, SCREEN_ANALYSER, SCREEN_ADMIN, SCREEN_KEYMAPPER, SCREEN_FINANCE };
	if ( which < (int) ( sizeof ( SCREENS ) / sizeof ( SCREENS [0] ) ) ) interface_->RunScreen ( SCREENS [which] );
	else if ( which == 7 ) {
		interface_->GetHUD ()->wmi.CreateWorldMapInterface ( WORLDMAP_LARGE );
	}
	else {
		static char const *const TOOLS [] = { "IP_Lookup", "Trace_Tracker", "Traceroute", "Ping", "Denial", "Log_Modifier", "IP_Probe" };
		if ( which >= 15 ) {
			if ( Home ()->GetComputerScreen ( which - 15 ) ) game->GetInterface ()->GetRemoteInterface ()->RunScreen ( which - 15, Home () );
			return;
		}
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( TOOLS [which - 8], 1.0f, true );
	}

}

// ----------------------------------------------------------------------------
// What stands in between


static Gateway *Behind ()
{

	if ( Me ()->gateways.size () < 2 ) generateAuxiliaryGateway ( 1, Me () );
	return Me ()->gateways.get (1);

}

static void Stand ( bool auxiliary, bool router )
{

	if ( auxiliary ) Behind ();
	Me ()->ChangeGatewayStatusMask ( GATEWAYSTATUS_SOFTWARE, auxiliary ? 1 : 0 );
	for ( int i = 0; i < (int) Me ()->gateways.size (); ++i ) Me ()->gateways.get (i)->RemoveHardware ( "Wireless Router" );
	if ( router ) Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->GiveHardware ( "Wireless Router" );

}

static void WorldSees ()
{

	static char const *const CASES [] = { "nothing", "auxiliary", "router", "both", "router behind" };
	Computer *comp = OpenServer ();
	for ( int i = 0; i < 5; ++i ) {
		Stand ( i == 1 || i >= 3, i == 2 || i == 3 );
		if ( i == 4 ) Home ()->GiveHardware ( "Wireless Router" );
		Over ( std::vector <Computer *> (), comp );
		std::string hops;
		for ( size_t j = 0; j < Outside::Hops ().size (); ++j ) hops += Whose ( Outside::Hops () [j] ) + ";";
		printf ( "Driver: check address sees %s: %s, log %s, hops %s own log %s\n", CASES [i], Whose ( Outside::ServerSees () ).c_str (), Whose ( FirstLog ( comp, LOG_TYPE_CONNECTIONOPENED )->fromip ).c_str (), hops.c_str (),
				 Whose ( FirstLog ( Home (), LOG_TYPE_BOUNCEBEGIN )->fromip ).c_str () );
		Leave ();
	}
	Home ()->RemoveHardware ( "Wireless Router" );
	Stand ( false, false );

}

static void StepsOfTrace ()
{

	Computer *comp = OpenServer ();
	comp->SetTraceSpeed ( 10 );
	comp->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_LEGAL );
	std::vector <Computer *> const places = Places ( 3, comp );
	int before = 0;
	for ( int i = 0; i < 3; ++i ) {
		Stand ( i == 2, i >= 1 );
		Over ( places, comp );
		Connection *connection = Me ()->GetConnection ();
		int const time = Me ()->TimeRemaining (), hop = Me ()->TimeToTrace ( comp->ip, places [1]->ip );
		if ( i == 0 ) before = time;
		TraceTracker *tracker = (TraceTracker *) SvbGetTask ( "Trace_Tracker" );
		if ( !tracker ) {
			game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Trace_Tracker", 2.0f, true );
			tracker = (TraceTracker *) SvbGetTask ( "Trace_Tracker" );
		}
		char name [64];
		UplinkSnprintf ( name, sizeof ( name ), "tracetracker_display %d", SvbLookupPID ( tracker ) );
		Seed ();
		connection->BeginTrace ();
		std::string last;
		int steps = 0;
		while ( Me ()->IsConnected () && steps < 5000 ) {
			tracker->lastupdate = 0;
			tracker->Tick ( 1 );
			last = EclGetButton ( name )->caption;
			game->GetWorld ()->date.AdvanceSecond ( 1 );
			Me ()->Update ();
			++steps;
		}
		printf ( "Driver: check address steps %d fixed: %d places, longer by %d of a hop, tracker before the end %s\n", i, 5 + i, hop ? ( time - before ) / hop : -1, last.c_str () );
		NoPolice ();
	}
	Stand ( false, false );

}

static void NotCounted ()
{

	Computer *comp = OpenServer ();
	std::vector <Computer *> const places = Places ( 3, comp );
	Connection *connection = Me ()->GetConnection ();
	std::string results [2];
	for ( int i = 0; i < 2; ++i ) {
		Stand ( i != 0, i != 0 );
		connection->Reset ();
		for ( size_t j = 0; j < places.size (); ++j ) connection->AddVLocation ( places [j]->ip );
		connection->AddVLocation ( comp->ip );
		char text [128];
		UplinkSnprintf ( text, sizeof ( text ), "%d %d %d %d", connection->GetSize (), Routes::Delay ( connection ), (int) Traceroute::WayTo ( comp->ip ).size (), (int) connection->vlocations.size () );
		results [i] = text;
	}
	printf ( "Driver: check address counts %s\n", results [0] == results [1] ? "the same" : ( results [0] + " then " + results [1] ).c_str () );
	connection->Reset ();
	Stand ( false, false );

}

static void Switching ()
{

	Computer *comp = OpenServer ();
	Stand ( true, false );
	Over ( std::vector <Computer *> (), comp );
	Me ()->GetConnection ()->BeginTrace ();
	Me ()->ChangeGatewayStatusMask ( GATEWAYSTATUS_SOFTWARE, 0 );
	bool const cut = !Me ()->IsConnected ();
	std::string const sees = Whose ( Outside::Address () ), log = Whose ( FirstLog ( comp, LOG_TYPE_CONNECTIONCLOSED )->fromip ), who = Found ( comp, 10 );
	printf ( "Driver: check address switched: line %s, closed by %s, sees %s, log leads to %s\n", cut ? "cut" : "open", log.c_str (), sees.c_str (), who.c_str () );
	Stand ( true, false );
	Over ( std::vector <Computer *> (), comp );
	Suspicious ();
	std::string const old = Behind ()->ip;
	Behind ()->Nuke ( false );
	printf ( "Driver: check address destroyed: sees %s, log leads to %s, old one %s, %s\n", Whose ( Outside::Address () ).c_str (), Found ( comp, 10 ).c_str (), At ( old.c_str () ) ? "known" : "nowhere",
			 game->GameSpeed () == GAMESPEED_GAMEOVER ? "game over" : "goes on" );

}

static void RouterTaken ()
{

	Computer *comp = OpenServer ();
	Stand ( false, true );
	std::string const old = Home ()->routerip;
	Over ( std::vector <Computer *> (), comp );
	Me ()->GetConnection ()->BeginTrace ();
	Leave ();
	std::string const before = Found ( comp, 10 );
	Over ( std::vector <Computer *> (), comp );
	comp->SetTraceAction ( ACTIONS [1] );
	ConsequenceGenerator::CaughtHacking ( Me (), comp );
	Over ( Places ( 1, comp ), comp );										// Connected when they come
	Me ()->GetConnection ()->BeginTrace ();
	Me ()->GetConnection ()->nexttrace.AdvanceYear ( 1 );
	std::string const police = PoliceCome ();
	printf ( "Driver: check address router taken: %s, log led to %s, sees %s, old one %s, %s\n", police.c_str (), before.c_str (), Whose ( Outside::Address () ).c_str (), At ( old.c_str () ) ? "known" : "nowhere", Me ()->IsConnected () ? "connected" : "cut" );

}

static void TracedMail ()
{

	for ( int i = 0; i < 4; ++i ) {
		Computer *comp = OpenServer ();
		comp->SetTraceAction ( ACTIONS [i % 3] );
		NoPolice ();
		int const old = Counted ( "They have traced you" );
		Over ( Places ( 1, comp ), comp );
		game->SetGameSpeed ( GAMESPEED_MEGAFAST );
		if ( i == 3 ) {
			comp->SetTraceAction ( ACTIONS [1] );
			Leave ();
			ConsequenceGenerator::CaughtHacking ( Me (), comp, false );
		}
		else TraceOut ();
		int const count = Counted ( "They have traced you" ) - old;
		std::string body;
		for ( size_t j = 0; count && j < Me ()->messages.size (); ++j ) if ( strcmp ( Me ()->messages.get (j)->GetSubject (), "They have traced you" ) == 0 ) body = Me ()->messages.get (j)->GetBody ();
		printf ( "Driver: check address mail %s: %d, %s, %s, clock %s\n", i == 3 ? "old logs" : ACTIONNAMES [i], count, body.find ( "3 hours" ) != std::string::npos ? "3 hours" : body.find ( "5 minutes" ) != std::string::npos ? "5 minutes" : "no time",
				 !count ? "-" : body.find ( comp->name ) != std::string::npos && body.find ( "Self Destruct" ) != std::string::npos ? "says where" : "incomplete", game->GameSpeed () == GAMESPEED_NORMAL ? "normal" : "fast" );
		game->SetGameSpeed ( GAMESPEED_NORMAL );
	}
	NoPolice ();

}

static void WhileConnected ()
{

	Computer *comp = OpenServer ();
	std::string const old = Home ()->outsideip;
	Over ( Places ( 1, comp ), comp );
	Me ()->GetConnection ()->BeginTrace ();
	Home ()->Nuke ( false );
	printf ( "Driver: check address connected self destruct: %s, log leads to %s\n", Me ()->IsConnected () ? "connected" : "cut", Found ( comp, 10 ).c_str () );
	Stand ( true, true );
	std::string const auxiliary = Behind ()->ip, router = Behind ()->routerip;
	Over ( std::vector <Computer *> (), comp );
	Me ()->GetConnection ()->BeginTrace ();
	Me ()->GetConnection ()->traceprogress = 1;								// At the router
	Behind ()->Nuke ( false );
	printf ( "Driver: check address connected auxiliary with router: %s, %s, log leads to %s\n", Me ()->IsConnected () ? "connected" : "cut", At ( auxiliary.c_str () ) || At ( router.c_str () ) ? "known" : "nowhere", Found ( comp, 10 ).c_str () );

}

static void Saved ( bool before )
{

	Connection *connection = Me ()->GetConnection ();
	if ( before ) {
		Computer *comp = OpenServer ();
		Stand ( true, true );
		Over ( Places ( 1, comp ), comp );
		connection->BeginTrace ();
		connection->traceprogress = 3;										// Inside the fixed ones
		connection->nexttrace.AdvanceYear ( 1 );
	}
	printf ( "Driver: check address %s %d of %d, %s, %s, %s, %d seconds\n", before ? "save" : "saved", connection->traceprogress, connection->TraceSize (), Home ()->outsideip, Behind ()->routerip, Outside::Address (), Me ()->TimeRemaining () > 0 ? 1 : 0 );
	if ( before ) SaveNow ();

}

static void OwnSteps ( std::string const &step )
{

	if ( step == "is" )				printf ( "Driver: check address is %s\n", Home ()->outsideip );
	else if ( step == "logs" )		OwnLogs ();
	else if ( step == "fresh" )		FreshAddress ();
	else if ( step == "typed" )		TypedAddress ();
	else if ( step == "nobody" )	NobodyElse ();
	else if ( step == "nowhere" )	Nowhere ();
	else if ( step.find ( "show" ) == 0 ) ShowAll ( step );
	else if ( step == "sees" )		WorldSees ();
	else if ( step == "steps" )		StepsOfTrace ();
	else if ( step == "counts" )	NotCounted ();
	else if ( step == "switching" )	Switching ();
	else if ( step == "taken" )		RouterTaken ();
	else if ( step == "mail" )		TracedMail ();
	else if ( step == "connected" )	WhileConnected ();
	else if ( step == "save" || step == "saved" ) Saved ( step == "save" );
	else if ( step == "stand" )		{ Stand ( true, true ); Over ( Places ( 2, OpenServer () ), OpenServer () ); }

}

// ============================================================================
// False pages


static FalsePages &Pages ()
{

	return game->GetWorld ()->plotgenerator.falsepages;

}

static std::vector <Computer *> NameServers ( int level )					// Of ordinary companies
{

	std::vector <Computer *> found;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && FalsePages::Level ( all->get (i) ) == level && Relations::Ordinary ( Named ( all->get (i)->companyname ) ) ) found.push_back ( all->get (i) );
	delete all;
	return found;

}

static void Proxy ( Computer *comp, bool on )
{

	for ( int i = 0; i < comp->security.NumSystems (); ++i )
		if ( comp->security.GetSystem (i) && comp->security.GetSystem (i)->TYPE == SECURITY_TYPE_PROXY ) comp->security.GetSystem (i)->enabled = on;

}

static std::string Plant ( Computer *comp, int version )					// Connected over one hop
{

	Go ( comp->ip );
	Proxy ( comp, false );
	char const *problem = Pages ().Plant ( comp, version );
	return problem ? problem : "done";

}

static void Visitors ( int count )											// So many come now
{

	for ( int i = 0; i < count && Pages ().Count (); ++i ) {
		Pages ().pages [0].next.SetDate ( &(game->GetWorld ()->date) );
		Pages ().pages [0].next.AdvanceMinute ( -1 );
		Pages ().Update ();
	}

}

static void NoPages ()
{

	if ( Me ()->IsConnected () ) Leave ();
	Pages ().pages.clear ();
	while ( Me ()->missions.size () ) Me ()->RemoveMission ( 0 );

}

static void PagesWhere ()
{

	std::vector <Computer *> const servers = NameServers ( 1 );
	std::string text = Plant ( OpenServer (), 1 );
	Go ( servers [0]->ip );
	Proxy ( servers [0], true );
	char const *problem = Pages ().Plant ( servers [0], 1 );
	text += std::string ( "|" ) + ( problem ? problem : "done" );
	for ( int i = 0; i < 4; ++i ) {
		text += "|" + Plant ( servers [i], 1 );
		if ( i == 0 ) text += "|" + Plant ( servers [i], 1 );
	}
	Computer const *uplink = game->GetWorld ()->GetComputer ( NameGenerator::GenerateNameServerName ( "Uplink" ) );
	printf ( "Driver: check address page where %s, Uplink %d, levels %d %d\n", text.c_str (), uplink ? FalsePages::Level ( uplink ) : 0, NameServers ( 2 ).empty () ? 0 : 1, NameServers ( 3 ).empty () ? 0 : 1 );
	AccessLog const *log = NULL;
	for ( size_t i = 0; i < servers [0]->logbank.logs.size (); ++i )
		if ( servers [0]->logbank.logs.valid (i) && servers [0]->logbank.logs.get (i)->data1 && strstr ( servers [0]->logbank.logs.get (i)->data1, "Changed address of" ) ) log = servers [0]->logbank.logs.get (i);
	printf ( "Driver: check address page log %s, from %s, %s\n", log ? "there" : "missing", log && strcmp ( log->fromip, IP_INTERNIC ) == 0 ? "the last hop" : "elsewhere", log && log->SUSPICIOUS ? "suspicious" : "quiet" );
	NoPages ();

}

static void PagesVisitors ()
{

	Date begin;
	double minutes = 0;
	int visits = 0, soonest = 1000, latest = 0;
	for ( int i = 0; i < 200; ++i ) {
		begin.SetDate ( &(game->GetWorld ()->date) );
		Date next;
		next.SetDate ( &begin );
		FalsePages::NextVisitor ( next );
		int const gone = (int) ( Seconds ( next ) - Seconds ( begin ) );
		minutes += gone / 60.0;
		soonest = std::min ( soonest, gone / 60 );
		latest = std::max ( latest, ( gone + 59 ) / 60 );
		++visits;
	}
	printf ( "Driver: check address page visitors every %.1f minutes, %d to %d\n", minutes / visits, soonest, latest );

}

static void PagesFound ()
{

	static int const RUNS = 400;
	for ( int level = 1; level <= 3; ++level ) {
		std::vector <Computer *> const servers = NameServers ( level );
		if ( servers.empty () ) continue;
		for ( int version = 1; version <= 3; ++version ) {
			int fifth = 0, eighth = 0;
			for ( int i = 0; i < RUNS; ++i ) {
				FalsePages::Page page;
				page.company = servers [0]->companyname;
				page.server = servers [0]->ip;
				page.version = version;
				page.logins = 0;
				page.suspicion = 0;
				page.since.SetDate ( &(game->GetWorld ()->date) );
				Pages ().pages.push_back ( page );
				int visits = 0;
				while ( Pages ().Count () && visits < 60 ) {
					Visitors ( 1 );
					++visits;
				}
				Pages ().pages.clear ();
				fifth += visits <= 5;
				eighth += visits <= 8;
			}
			printf ( "Driver: check address page level %d version %d: %d by the 5th, %d by the 8th\n", level, version, fifth * 100 / RUNS, eighth * 100 / RUNS );
		}
	}

}

static CriminalRecord *MyRecord ()
{

	return (CriminalRecord *) RecordGenerator::GetCriminal ( "PLAYER" );

}

static Mission *PageJob ( bool big )
{

	while ( Me ()->missions.size () ) Me ()->RemoveMission ( 0 );
	Mission *mission = NULL;
	for ( int i = 0; i < 50 && !mission; ++i ) {
		Company *employer = Relations::Client ();
		Computer *target = Jobs::PhishingTarget ( employer, big );
		if ( target ) mission = Jobs::Phishing ( employer, target, MINDIFFICULTY_MISSION_PHISHING + ( big ? 2 : 0 ) );
	}
	return Take ( mission );

}

static void PagesCaught ()
{

	static char const *const LOGS [] = { "log", "no log", "a changed log" };
	for ( int i = 0; i < 3; ++i ) {
		NoPages ();
		NoPolice ();
		Mission *mission = PageJob ( false );
		Computer *comp = At ( mission->completionA );
		Company *company = Named ( comp->companyname );
		company->SetOpinion ( 0 );
		Plant ( comp, 1 );
		Leave ();
		LogBank &bank = comp->logbank;
		if ( i == 1 ) CleanLogs ( comp, 4 );
		if ( i == 2 )
			for ( size_t j = 0; j < bank.logs.size (); ++j ) if ( bank.logs.valid (j) && bank.logs.get (j)->data1 && strstr ( bank.logs.get (j)->data1, "Changed address of" ) ) {
				AccessLog *other = new AccessLog ();
				other->SetProperties ( bank.logs.get (j) );
				other->SetFromIP ( IP_INTERNIC );
				UplinkStrncpy ( other->fromname, " ", sizeof ( other->fromname ) );
				bank.AddLog ( other, (int) j );
			}
		int const failed = Counted ( "Mission FAILED" );
		std::string const record = MyRecord ()->getConviction () ? MyRecord ()->getConviction () : "";
		Visitors ( 60 );
		printf ( "Driver: check address page found with %s: %d pages, job %s, %d mail, %d fines, opinion %s, record %s\n", LOGS [i], (int) Pages ().Count (),
				 Me ()->missions.size () == (size_t) Fines () ? "gone" : "there", Counted ( "Mission FAILED" ) - failed, Fines (), company->opinion < 0 ? "falls" : "same",
				 record == ( MyRecord ()->getConviction () ? MyRecord ()->getConviction () : "" ) ? "same" : "longer" );
	}
	NoPolice ();
	NoPages ();

}

static Data *TheList ()
{

	DataBank &memory = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) if ( memory.GetDataFile (i) && strncmp ( memory.GetDataFile (i)->title, "logins_", 7 ) == 0 ) return memory.GetDataFile (i);
	return NULL;

}

static bool Send ( Mission *mission, Data *file )
{

	Message *message = new Message ();
	message->SetTo ( mission->contact );
	message->SetFrom ( "PLAYER" );
	message->SetSubject ( mission->description );
	message->SetBody ( mission->description );
	if ( file ) message->AttachData ( new Data ( file ) );
	bool const done = MissionGenerator::IsMissionComplete ( mission, Me (), message );
	message->Deleteme ( true );
	return done;

}

static void Calm ()															// Nobody finds it in the next steps
{

	for ( size_t i = 0; i < Pages ().Count (); ++i ) Pages ().pages [i].suspicion = -1000;

}

static void PagesFetch ()
{

	NoPages ();
	static int const MORE [] = { -1, 0, 3, 6, 30 };
	for ( int i = 0; i < 5; ++i ) {
		int const more = MORE [i];
		Mission *mission = PageJob ( false );
		mission->SetPayment ( 10000 );
		Plant ( At ( mission->completionA ), 1 );
		std::string login, company = mission->completionC;
		char const *connected = Pages ().Fetch ( company, login );
		Leave ();
		char const *early = Pages ().Fetch ( company, login );
		Calm ();
		Visitors ( atoi ( mission->completionB ) + more );
		char const *problem = Pages ().Fetch ( company, login );
		Data *list = TheList ();
		std::string const read = list ? FileTexts::Read ( list ) : "";
		int lines = 0;
		for ( size_t at = read.find ( " / " ); at != std::string::npos; at = read.find ( " / ", at + 3 ) ) ++lines;
		size_t const rest = read.find ( "... and " );
		if ( rest != std::string::npos ) lines += atoi ( read.c_str () + rest + 8 );
		int const before = Me ()->GetBalance ();
		bool const done = Send ( mission, list );
		printf ( "Driver: check address page fetch %d more: %s, %s, %s, %d pages, %d logins more to read, names %s, %s, paid %d\n", more, connected ? connected : "done", early ? early : "done", problem ? problem : "done",
				 (int) Pages ().Count (), lines - atoi ( mission->completionB ), Speaks ( read.c_str (), company ) ? "the company" : "nobody", done ? "completed" : "not completed", Me ()->GetBalance () - before );
		if ( list ) DeleteFile ( Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE ), std::string ( list->title ).c_str () );
		NoPages ();
	}

}

static void PagesFull ()
{

	Computer *comp = NameServers ( 1 ) [1];
	Plant ( comp, 1 );
	Leave ();
	Calm ();
	Visitors ( 3 );
	DataBank &memory = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	int added = 0;
	for ( ; added < 500; ++added ) if ( !memory.insert ( NewFile ( comp ) ) ) break;
	std::string login;
	char const *problem = Pages ().Fetch ( comp->companyname, login );
	printf ( "Driver: check address page full: %s, %d pages, %d logins\n", problem ? problem : "done", (int) Pages ().Count (), Pages ().Count () ? Pages ().Get (0)->logins : 0 );
	memory.Format ( true );
	NoPages ();

}

static void PagesClock ()
{

	Mission *mission = PageJob ( false );
	int const ordered = atoi ( mission->completionB );
	Plant ( At ( mission->completionA ), 1 );
	Leave ();
	Calm ();
	game->SetGameSpeed ( GAMESPEED_MEGAFAST );
	Visitors ( ordered - 1 );
	bool const before = game->GameSpeed () == GAMESPEED_MEGAFAST;
	Visitors ( 1 );
	bool const then = game->GameSpeed () == GAMESPEED_NORMAL;
	game->SetGameSpeed ( GAMESPEED_MEGAFAST );
	Visitors ( 1 );
	printf ( "Driver: check address page clock %s, then %s, then %s\n", before ? "fast" : "normal", then ? "normal" : "fast", game->GameSpeed () == GAMESPEED_MEGAFAST ? "fast" : "normal" );
	game->SetGameSpeed ( GAMESPEED_NORMAL );
	NoPages ();

}

static void PagesMine ()
{

	int got = 0, few = 0, wrong = 0;
	std::vector <Computer *> servers;
	for ( int level = 1; level <= 3; ++level ) {
		std::vector <Computer *> const all = NameServers ( level );
		int possible = 0;
		for ( size_t i = 0; i < all.size (); ++i ) {
			std::string ip, name, code;
			if ( !Sniffers::FindLogin ( all [i], ip, name, code ) ) continue;
			++possible;
			servers.push_back ( all [i] );
		}
		printf ( "Driver: check address page staff level %d: %d of %d companies\n", level, possible, (int) all.size () );
	}
	for ( int i = 0; i < 400; ++i ) {
		Computer *comp = servers [i % servers.size ()];
		Plant ( comp, 1 );
		Leave ();
		Calm ();
		bool const many = i % 2 == 0;
		Visitors ( many ? 4 : 3 );
		std::string login;
		Pages ().Fetch ( comp->companyname, login );
		if ( TheList () ) DeleteFile ( Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE ), std::string ( TheList ()->title ).c_str () );
		if ( login.empty () ) continue;
		++( many ? got : few );
		std::string const ip = login.substr ( 0, login.find ( ' ' ) );
		Computer *other = At ( ip.c_str () );
		if ( !other || strcmp ( other->companyname, comp->companyname ) != 0 || !Me ()->HasLink ( ip.c_str () ) || Me ()->HasAccount ( ip.c_str () ) == -1 || Me ()->HasAccount ( ip.c_str () ) == 1 ) ++wrong;
		BTree <char *> *known = Me ()->codes.find ( ip.c_str () );
		std::string const rest = login.substr ( login.find ( ' ' ) + 2 );
		if ( known ) Me ()->GiveOrRemoveCode ( ip.c_str (), rest.substr ( 0, rest.find ( " / " ) ).c_str (), NULL );
		Me ()->RemoveLink ( ip.c_str () );
	}
	printf ( "Driver: check address page mine %d, with few %d, wrong %d\n", got, few, wrong );
	NoPages ();

}

static void PagesCrowd ()														// More visitors than there are first names
{

	Computer *comp = NameServers ( 3 ) [0];
	int visitors = 0;
	for ( int i = 0; i < 400 && visitors < 6000; ++i ) {
		Plant ( comp, 1 );
		Leave ();
		Calm ();
		Visitors ( 30 );
		if ( !Pages ().Count () ) continue;
		int const logins = Pages ().pages [0].logins;
		std::string login;
		if ( !Pages ().Fetch ( comp->companyname, login ) ) visitors += logins;
		if ( TheList () ) DeleteFile ( Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE ), std::string ( TheList ()->title ).c_str () );
	}
	printf ( "Driver: check address page crowd of %d\n", visitors );
	NoPages ();

}

static void PagesGone ()
{

	Mission *mission = PageJob ( false );
	Computer *comp = At ( mission->completionA );
	Plant ( comp, 1 );
	Leave ();
	comp->SetIsRunning ( false );
	Pages ().Update ();
	game->GetWorld ()->plotgenerator.jobs.Update ();
	printf ( "Driver: check address page gone: %d pages, %d jobs\n", (int) Pages ().Count (), (int) Me ()->missions.size () );
	comp->SetIsRunning ( true );
	comp = NameServers ( 1 ) [2];
	Plant ( comp, 1 );
	Leave ();
	Home ()->NewAddress ();								// None of this has anything to do with the page
	Stand ( true, false );
	Calm ();
	Visitors ( 2 );
	printf ( "Driver: check address page moved: %d pages, %d logins\n", (int) Pages ().Count (), Pages ().Get (0)->logins );
	Pages ().pages [0].suspicion = 10;
	Pages ().Noticed ( comp->ip );
	printf ( "Driver: check address page noticed %d\n", (int) Pages ().Get (0)->suspicion );
	Stand ( false, false );
	NoPages ();

}

static void PagesDrawn ()
{

	int made = 0, partners = 0, wrong = 0, raced = 0;
	int const old = (int) Uplink ()->missions.size ();
	for ( int i = 0; i < 300; ++i ) {
		Company *employer = Relations::Client ();
		bool const big = i % 2 == 0;
		Computer *target = Jobs::PhishingTarget ( employer, big );
		if ( !target ) continue;
		++made;
		if ( Has ( Relations::Partners ( employer ), target->companyname ) || strcmp ( employer->name, target->companyname ) == 0 ) ++partners;
		int const size = Named ( target->companyname )->size;
		if ( big ? size < 60 : size < 45 || size >= 60 ) ++wrong;
	}
	while ( Uplink ()->missions.size () ) Uplink ()->RemoveMission ( 0 )->Deleteme ( true );
	Company *employer = Relations::Client ();
	Mission *mission = Jobs::Phishing ( employer, NameServers ( 1 ) [0], 5 );
	Date past;
	past.SetDate ( &(game->GetWorld ()->date) );
	past.AdvanceDay ( -5 );
	mission->SetCreateDate ( &past );
	mission->SetMinRating ( 1 );
	for ( int i = 0; i < 20; ++i ) if ( TheRival ().TakeJob () ) ++raced;
	printf ( "Driver: check address page drawn %s, partners %d, wrong size %d, raced %d%s\n", made > 200 ? "many" : "few", partners, wrong, raced, old < 0 ? "" : "" );
	for ( int tier = 4; tier <= 6; tier += 2 ) {
		int made = 0, found = 0;
		std::vector <Mission *> batch;
		for ( int i = 1; i <= 400; ++i ) {
			Mission *next = MissionGenerator::GenerateTierMission ( tier );
			if ( next ) { ++made; found += next->TYPE == MISSION_PHISHING; }
			if ( i % 40 == 0 ) while ( Uplink ()->missions.size () ) {
				Mission *gone = Uplink ()->missions.get (0);
				MissionGenerator::RemoveFromTierList ( gone );
				Uplink ()->RemoveMission ( 0 )->Deleteme ( true );
			}
		}
		printf ( "Driver: check address page share tier %d: %d\n", tier, found * 100 / std::max ( 1, made ) );
	}

}

static void PagesJob ( std::string const &step )
{

	static int before = 0;
	static Mission *mission = NULL;
	if ( step == "accept4" || step == "accept6" ) {
		mission = PageJob ( step == "accept6" );
		( (LogInRecord *) At ( mission->completionA )->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) )->setPassword ( "rosebud" );
		before = Me ()->GetBalance ();
		printf ( "Driver: check address page agreed %d, in days %d\n", mission->payment, HoursLeft ( mission ) / 24 );
	}
	else if ( step == "route" ) {
		Route ( At ( mission->completionA ), 14 );
		Proxy ( At ( mission->completionA ), false );
		game->GetInterface ()->GetRemoteInterface ()->SetSecurity ( RECORDBANK_ADMIN, 1 );
		game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 3 );
	}
	else if ( step == "leave" ) Leave ();
	else if ( step == "more" ) { Calm (); Visitors ( 1 ); if ( Pages ().Count () ) Pages ().pages [0].suspicion = 45; }
	else if ( step == "report" ) {
		bool const done = Send ( mission, TheList () );
		printf ( "Driver: check address page report %s, paid %s\n", done ? "yes" : "no", Me ()->GetBalance () - before >= mission->payment ? "yes" : "no" );
	}
	else if ( step == "words" ) {
		std::string text = PageJob ( true )->GetFullDetails ();
		std::replace ( text.begin (), text.end (), '\n', ' ' );
		printf ( "Driver: check address page words %s\n", text.c_str () );
	}

}

static std::string Saved ( FalsePages::Page const *page )
{

	if ( !page ) return "none";
	char numbers [64];
	UplinkSnprintf ( numbers, sizeof ( numbers ), " %d %d %d ", page->version, page->logins, (int) page->suspicion );
	return page->company + " " + page->server + " " + page->address + numbers + page->next.GetSaveString () + " " + page->since.GetSaveString ();

}

static void PageSteps ( std::string const &step )
{

	if ( step == "where" )			PagesWhere ();
	else if ( step == "visitors" )	PagesVisitors ();
	else if ( step == "found" )		PagesFound ();
	else if ( step == "caught" )	PagesCaught ();
	else if ( step == "fetch" )		PagesFetch ();
	else if ( step == "full" )		PagesFull ();
	else if ( step == "clock" )		PagesClock ();
	else if ( step == "mine" )		PagesMine ();
	else if ( step == "crowd" )		PagesCrowd ();
	else if ( step == "gone" )		PagesGone ();
	else if ( step == "drawn" )		PagesDrawn ();
	else if ( step == "save" || step == "loaded" ) {
		if ( step == "save" ) {
			Plant ( NameServers ( 1 ) [0], 2 );
			Leave ();
			Visitors ( 2 );
			Pages ().pages [0].next.AdvanceDay ( 3 );
			SaveNow ();
		}
		printf ( "Driver: check address page %s %s\n", step.c_str (), Saved ( Pages ().Get (0) ).c_str () );
	}
	else PagesJob ( step );

}

// ============================================================================
// Money taken from a bank


static int const LOOT = 30000;
static char robbedfrom [32], victimno [32], robbedto [32], mineno [32];		// Found again after a month

static BankAccount *Mine ()
{

	return BankAccount::GetAccount ( robbedto, mineno );

}

static void Rob ( bool clean )												// From a stranger at one bank to my new account at another
{

	BankComputer *from = NULL, *to = NULL;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		Computer *comp = all->valid (i) ? all->get (i) : NULL;
		if ( !comp || comp->GetOBJECTID () != OID_BANKCOMPUTER || strcmp ( comp->companyname, "Uplink" ) == 0 ) continue;
		if ( !from && ( (BankComputer *) comp )->accounts.Size () ) from = (BankComputer *) comp;
		else if ( !to ) to = (BankComputer *) comp;
	}
	delete all;

	DArray <BankAccount *> *accounts = from->accounts.ConvertToDArray ();
	BankAccount *victim = NULL;
	for ( size_t i = 0; i < accounts->size () && !victim; ++i ) if ( accounts->valid (i) ) victim = accounts->get (i);
	delete accounts;
	victim->SetBalance ( 100000, 0 );

	UplinkSnprintf ( robbedto, sizeof ( robbedto ), "%s", to->ip );
	UplinkSnprintf ( mineno, sizeof ( mineno ), "%d", Me ()->CreateNewAccount ( to, Me ()->name, "test", 0, 0 ) );
	UplinkSnprintf ( robbedfrom, sizeof ( robbedfrom ), "%s", from->ip );
	UplinkSnprintf ( victimno, sizeof ( victimno ), "%d", victim->accountnumber );
	BankAccount::TransferMoney ( robbedfrom, victimno, robbedto, mineno, LOOT, Me () );
	victim->log.empty ();
	if ( clean ) Mine ()->log.empty ();

}

static void BankSteps ( std::string const &step )
{

	if ( step == "clean" || step == "careless" ) {
		Rob ( step == "clean" );
		game->GetWorld ()->date.AdvanceMinute ( 3 );
		for ( int i = 0; i < 50; ++i ) game->GetWorld ()->scheduler.Update ();
	}
	printf ( "Driver: check address bank %s: mine %d, %s\n", step.c_str (), Mine ()->balance, game->GameSpeed () < 0 ? "game over" : "goes on" );
	BankAccount const *victim = BankAccount::GetAccount ( robbedfrom, victimno );
	printf ( "Driver: check address bank victim %d\n", victim ? victim->balance : -1 );

}

// A month of an agent who uses everything at once: two gateways, a router, a page, a sniffer and a pass

static void Everything ( std::string const &step )
{

	static int most = 0, begun = 0;
	static std::string address;
	World *world = game->GetWorld ();
	if ( step == "begin" ) {
		Stand ( true, true );
		Plant ( NameServers ( 1 ) [0], 3 );
		Leave ();
		CleanLogs ( NameServers ( 1 ) [0], 4 );							// As everybody does who does not want a fine
		std::vector <Computer *> const servers = NameServers ( 1 );
		for ( size_t i = 0; i < servers.size () && world->plotgenerator.sniffers.Count () == 0; ++i ) {
			Computer *comp = Jobs::HarvestTarget ( Relations::Client () );
			if ( !comp ) continue;
			Go ( comp->ip );
			world->plotgenerator.sniffers.Install ( comp, -1, 3.0f );
			Leave ();
			CleanLogs ( comp, 4 );
		}
		for ( int slot = 0; slot < (int) TheSatellites ().satellites.size () && TheSatellites ().rents.empty (); ++slot )
			for ( int hours = 2; hours < 48 && TheSatellites ().rents.empty (); ++hours ) TheSatellites ().AddRent ( 0, slot, Seconds ( world->date ) + 3600 * hours, true );
		address = Outside::Address ();
		printf ( "Driver: check address all begin: %d gateways, %d pages, %d sniffers, %d rents\n", (int) Me ()->gateways.size (), (int) Pages ().Count (), (int) world->plotgenerator.sniffers.Count (), (int) TheSatellites ().rents.size () );
	}
	else if ( step == "day" ) {
		bool const active = world->plotgenerator.affairs.Active ();
		begun += active;
		most = std::max ( most, active + ( world->plotgenerator.breakin.Running () && !active ) );
	}
	else printf ( "Driver: check address all end: %s, address %s, %d gateways, router %s, at most %d affair\n", game->GameSpeed () < 0 ? "game over" : "goes on", address == Outside::Address () ? "the same" : "another",
				  (int) Me ()->gateways.size (), Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->IsHWInstalled ( "Wireless Router" ) ? "there" : "gone", most );

}

// ============================================================================
// Somebody has noticed a hack.  What does it cost what the player has left there?


enum { N_SNIFFER, N_PAGE, N_BACKDOOR, N_MONITOR, N_NEWS, N_ALERT, N_SATELLITE, N_KINDS };
static char const *const NOTICEDBY [] = { "sniffer", "page", "backdoor", "monitor", "news", "alert", "satellite" };

static PlotGenerator &Plots ()
{

	return game->GetWorld ()->plotgenerator;

}

static int TheSatellite ()
{

	for ( int i = 0; i < (int) Plots ().satellites.satellites.size (); ++i ) if ( Plots ().satellites.Comp ( i ) ) return i;
	return -1;

}

static Computer *NoticedAt ( int kind )
{

	std::vector <Computer *> const places = Places ( 30, NULL );
	std::vector <Computer *> ordinary;
	for ( size_t i = 0; i < places.size (); ++i ) if ( Relations::Ordinary ( Named ( places [i]->companyname ) ) ) ordinary.push_back ( places [i] );
	return kind == N_PAGE ? NameServers ( 1 ) [0] : kind == N_MONITOR ? At ( IP_GLOBALCRIMINALDATABASE ) : kind == N_NEWS ? game->GetWorld ()->GetComputer ( COMPUTERNAME_NEWSDATABASE ) :
		   kind == N_SATELLITE ? Plots ().satellites.Comp ( TheSatellite () ) : ordinary [kind == N_BACKDOOR];

}

static void LeaveThing ( int kind, Computer *comp )							// What stays there
{

	if ( kind == N_SNIFFER )	Plots ().sniffers.Install ( comp, -1, 1.0f );
	if ( kind == N_PAGE )		{ Proxy ( comp, false ); Pages ().Plant ( comp, 1 ); }
	if ( kind == N_BACKDOOR )	Plots ().backdoors.Install ( comp, 3.0f );
	if ( kind == N_MONITOR )	Plots ().framing.Watch ();

}

static std::string StateOf ( int kind )
{

	std::ostringstream text;
	if ( kind == N_SNIFFER )	text << ( Plots ().sniffers.posts.empty () ? -1 : (int) Plots ().sniffers.posts [0].suspicion );
	if ( kind == N_PAGE )		text << ( Pages ().pages.empty () ? -1 : (int) Pages ().pages [0].suspicion );
	if ( kind == N_BACKDOOR )	text << ( Plots ().backdoors.entries.empty () ? std::string ( "gone" ) : Plots ().backdoors.entries [0].found.GetSaveString () );
	if ( kind == N_MONITOR )	text << Plots ().framing.Watching ();
	if ( kind == N_NEWS )		text << Plots ().retina.OnDuty ()->name;
	if ( kind == N_ALERT )		text << Plots ().alerts.hacks.size ();
	if ( kind == N_SATELLITE )	text << Plots ().satellites.satellites [TheSatellite ()].poweruntil;
	return text.str ();

}

static void NothingLeft ( Computer *comp )
{

	Plots ().sniffers.posts.clear ();
	Pages ().pages.clear ();
	while ( !Plots ().backdoors.entries.empty () ) Plots ().backdoors.entries.pop_back ();
	Plots ().framing.watching = false;
	Plots ().alerts.hacks.clear ();
	comp->logbank.setGenerate ( false );
	comp->logbank.empty ();

}

static void Visit ( Computer *comp, bool trace, int leaves = -1, bool clean = false )
{

	Over ( std::vector <Computer *> (), comp );
	if ( trace ) Me ()->GetConnection ()->traceinprogress = true;
	if ( leaves != -1 ) LeaveThing ( leaves, comp );
	if ( clean ) CleanLogs ( comp, 4 );
	Leave ();

}

static std::string AfterAnHour ( int kind, Computer *comp )					// The administrator looks at the logs
{

	int before = 0, after = 0;
	std::string const was = StateOf ( kind );
	for ( size_t i = 0; i < comp->logbank.logs.size (); ++i ) if ( comp->logbank.logs.valid (i) ) before += comp->logbank.logs.get (i)->SUSPICIOUS == LOG_SUSPICIOUS;
	comp->CheckForSecurityBreaches ();
	for ( size_t i = 0; i < comp->logbank.logs.size (); ++i ) if ( comp->logbank.logs.valid (i) ) after += comp->logbank.logs.get (i)->SUSPICIOUS == LOG_SUSPICIOUSANDNOTICED;
	return std::string ( StateOf ( kind ) == was ? "nothing" : "harm" ) + ( before == 1 && after == 1 ? "" : " without a log" );

}

static void Noticed ( std::string const &step )
{

	Me ()->rating.SetUplinkRating ( 12 );
	if ( step == "save" || step == "saved" ) {								// The number of the visit is kept
		for ( int kind = N_SNIFFER; kind <= N_MONITOR; ++kind ) {
			Computer *comp = NoticedAt ( kind );
			if ( step == "save" ) { if ( kind == 0 ) NothingLeft ( comp ); comp->logbank.setGenerate ( false ); comp->logbank.empty (); Visit ( comp, true, kind ); }
			else printf ( "Driver: check address noticed %s: %s\n", NOTICEDBY [kind], AfterAnHour ( kind, comp ).c_str () );
		}
		if ( step == "save" ) SaveNow ();
		return;
	}
	for ( int kind = 0; kind < N_KINDS; ++kind ) {
		std::string text;
		Computer *comp = NoticedAt ( kind );
		for ( int i = 0; i < 4; ++i ) {
			if ( i < 2 && kind > N_MONITOR ) continue;						// Nothing is installed there
			NothingLeft ( comp );
			if ( kind == N_SATELLITE ) {
				Satellites::Satellite &satellite = Plots ().satellites.satellites [TheSatellite ()];
				satellite.power = Satellites::POWER_LINK;
				satellite.poweruntil = Orbits::Seconds ( &(game->GetWorld ()->date) ) + 9999;
				AccessLog *log = new AccessLog ();
				log->SetProperties ( &(game->GetWorld ()->date), "1.2.3.4", "PLAYER", LOG_SUSPICIOUS, i == 2 ? LOG_TYPE_CONNECTIONOPENED : LOG_TYPE_CONNECTIONCLOSED );
				log->SetData2 ( "7" );
				comp->logbank.AddLog ( log );
			}
			else if ( i == 0 )	Visit ( comp, true, kind );
			else {
				if ( i == 1 ) {												// The visit before, and its log stays there
					Visit ( comp, true );
					Me ()->GetConnection ()->Reset ();
					Me ()->GetConnection ()->AddVLocation ( comp->ip );
					Me ()->GetConnection ()->Connect ();
					LeaveThing ( kind, comp );
					Leave ();
				}
				else {
					Visit ( comp, false, kind );
					Visit ( comp, true, -1, i == 3 );
				}
			}
			text += ( text.empty () ? "" : ", " ) + AfterAnHour ( kind, comp );
		}
		NothingLeft ( comp );
		printf ( "Driver: check address noticed %s: %s\n", NOTICEDBY [kind], text.c_str () );
	}

}

// ============================================================================
// What the second review has found


static size_t DeadLinks ()
{

	size_t dead = 0;
	for ( size_t i = 0; i < Me ()->links.size (); ++i ) if ( !game->GetWorld ()->GetVLocation ( Me ()->links.get (i) ) ) ++dead;
	return dead;

}

static void Typed ( UplinkTask *task, char const *display, char const *text )	// Into a program, as by hand
{

	char name [64];
	UplinkSnprintf ( name, sizeof ( name ), "%s %d", display, SvbLookupPID ( task ) );
	EclGetButton ( name )->SetCaption ( text );
	EclGetButton ( name )->clearcaption = false;

}

static void ReviewSteps ( std::string const &step )
{

	if ( step == "lookup" ) {												// The address of a router, and then the police take the router
		Stand ( true, true );
		std::string const router = Behind ()->routerip;
		char const *const ips [] = { router.c_str (), Behind ()->OutsideIP (), Home ()->outsideip };
		for ( int i = 0; i < 3; ++i ) {
			game->GetInterface ()->GetTaskManager ()->RunSoftware ( "IP_Lookup", 1.0f, true );
			UplinkTask *task = Task ( "IP_Lookup" );
			Typed ( task, "iplookup_display", ips [i] );
			task->status = 1;
			task->Tick ( 1 );
			SvbRemoveTask ( task );
		}
		Stand ( true, false );
		printf ( "Driver: check address lookup %d dead links\n", (int) DeadLinks () );
	}
	else if ( step == "dead" ) {											// As a save has it that was made before the repair
		InsertItem ( &(Me ()->links), 0, cc_newstr ( "9.9.9.9" ), Me (), "links" );
		SaveNow ();
		Me ()->RemoveLink ( "9.9.9.9" );									// Before the map is drawn
	}
	else if ( step == "healed" ) printf ( "Driver: check address healed %d dead links of %s\n", (int) DeadLinks (), Me ()->links.size () > 3 ? "many" : "few" );
	else if ( step == "probe" ) {
		for ( int i = 0; i < 2; ++i ) {
			if ( i ) Stand ( false, true );
			std::string const own = Outside::Address ();
			game->GetInterface ()->GetTaskManager ()->RunSoftware ( "IP_Probe", 3.0f, true );
			UplinkTask *task = Task ( "IP_Probe" );
			Typed ( task, "probe_display", own.c_str () );
			task->status = 1;
			task->Tick ( 1 );
			SvbRemoveTask ( task );
			std::string const body = LastMail ()->GetBody ();
			printf ( "Driver: check address probe %s: %s\n", i ? "router" : "gateway", body.find ( IP_LOCALHOST ) != std::string::npos ? "inner" : body.find ( "IP: " + own + "\n" ) != std::string::npos ? "as typed" : OneLine ( body + " instead of " + own ).c_str () );
		}
	}
	else if ( step == "thief" ) {											// Comes over other computers, and the last one says where they went
		for ( int i = 0; i < 2; ++i ) {
			Stand ( i == 1, i == 1 );
			if ( i ) Me ()->ChangeGatewayStatusMask ( GATEWAYSTATUS_FILES, 1 );
			Gateway *into = Me ()->GetGateway ( GATEWAYSTATUS_FILES );
			Plots ().trail.Lay ( Trail::DrawAgent (), into, Relations::Client ()->name );
			std::string const last = Plots ().trail.First (), wanted = into->routerip [0] ? into->routerip : into->OutsideIP ();
			std::string to = "nothing";
			LogBank &bank = At ( last.c_str () )->logbank;
			for ( size_t j = 0; j < bank.logs.size (); ++j ) {
				AccessLog const *log = bank.logs.valid (j) ? bank.logs.get (j) : NULL;
				if ( log && log->originallog ) log = log->originallog;
				if ( log && log->TYPE == LOG_TYPE_BOUNCE && log->data1 && At ( log->data1 ) == into ) { to = log->data1; break; }
			}
			printf ( "Driver: check address thief %s: %s\n", i ? "router" : "gateway", to == wanted ? "as the world sees it" : to.c_str () );
		}
	}
	else if ( step == "hover" ) EclHighlightButton ( ( std::string ( "worldmap " ) + IP_LOCALHOST ).c_str () );
	else if ( step == "force" ) {
		Home ()->iTSR |= 0x200;												// Every page of it can be read
		game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_PCFORCE );
	}
	else if ( step == "closed" ) {											// The name server is gone, without a job
		Computer *comp = NameServers ( 1 ) [0];
		Plant ( comp, 1 );
		Leave ();
		comp->SetIsRunning ( false );
		Pages ().Update ();
		printf ( "Driver: check address closed: %d pages, %s\n", (int) Pages ().Count (), std::string ( LastMail ()->GetBody () ).find ( comp->companyname ) != std::string::npos ? "a mail" : "no mail" );
	}

}

// The saved route, used by a click on the list of links

static void RouteSteps ( std::string const &step )
{

	Connection *connection = Me ()->GetConnection ();
	if ( step == "save" ) {															// Over three servers
		if ( Me ()->IsConnected () ) connection->Disconnect ();
		connection->Reset ();
		static char const *const HOPS [] = { IP_INTERNIC, IP_UPLINKPUBLICACCESSSERVER, IP_UPLINKINTERNALSERVICES };
		for ( int i = 0; i < 3; ++i ) connection->AddVLocation ( HOPS [i] );
		Me ()->SaveConnection ();
		connection->Reset ();
	}
	else if ( step == "state" ) {
		std::string route;
		for ( int i = 1; i < connection->GetSize (); ++i ) route += std::string ( i > 1 ? " " : "" ) + connection->vlocations.get (i);
		printf ( "Driver: check address route %s: %s\n", Me ()->IsConnected () ? "connected" : "home", route.c_str () );
	}
	else if ( step == "own" ) Me ()->GiveLink ( Behind ()->ip );
	else if ( step == "press" ) {											// The own other gateway in the list
		LList <char *> &list = ( (LinksScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen () )->filteredlist;
		for ( size_t i = 0; i < list.size (); ++i ) {
			if ( strcmp ( list.get (i), Behind ()->ip ) != 0 ) continue;
			char name [64];
			UplinkSnprintf ( name, sizeof ( name ), "linksscreen_link %d", (int) i );
			EclGetButton ( name )->MouseUp ();
			return;
		}
	}
	else if ( step == "leave" ) Leave ();

}

// An agent for somebody who wants to try the address and the false pages

static void TesterAgent ()
{

	Gateway *home = Home ();
	home->ExchangeGateway ( game->GetWorld ()->gatewaydefs.get (6) );
	home->ExchangeGatewayComplete ();
	home->databank.setSize ( 64 );
	home->SetMemorySize ( 64 );
	home->GiveHardware ( "Gateway Self Destruct" );
	home->GiveHardware ( "Gateway Motion Sensor" );
	Behind ();
	Me ()->rating.SetUplinkRating ( 9 );
	static char const *const PROGRAMS [] = { "DNS_Poisoner", "File_Viewer", "Traceroute" };
	static int const VERSIONS [] = { 2, 1, 1 };
	for ( int i = 0; i < 3; ++i ) {
		ComputerUpgrade const *sold = NULL;
		for ( int j = 0; j < NUM_STARTINGSOFTWAREUPGRADES && !sold; ++j )
			if ( strcmp ( SOFTWARE_UPGRADES [j].name, PROGRAMS [i] ) == 0 && SOFTWARE_UPGRADES [j].data == VERSIONS [i] ) sold = &SOFTWARE_UPGRADES [j];
		UplinkAssert ( sold );
		Data *data = new Data ();
		data->SetTitle ( sold->name );
		data->SetDetails ( DATATYPE_PROGRAM, sold->size, 0, 0, 0, (float) sold->data, sold->TYPE );
		home->databank.insert ( data );
	}
	Me ()->ChangeBalance ( 100000, "Savings" );
	int offered = 0;
	for ( int i = 0; i < 2; ++i ) {
		Company *employer = Relations::Client ();
		Computer *target = Jobs::PhishingTarget ( employer, i == 1 );
		if ( !target || !Jobs::Phishing ( employer, target, MINDIFFICULTY_MISSION_PHISHING + 2 * i ) ) continue;
		++offered;
		Me ()->GiveLink ( target->ip );
		LogInRecord *login = (LogInRecord *) target->recordbank.GetRecordFromName ( RECORDBANK_ADMIN );
		Me ()->GiveOrRemoveCode ( target->ip, login->getName (), login->getPassword () );
	}
	printf ( "Driver: check tester address: %d jobs, %d gateways, address %s\n", offered, (int) Me ()->gateways.size (), Outside::Address () );

}

static void PartsSteps ( std::string const &step )
{

	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	if ( step == "give" ) {
		gateway->GiveRAM ( "RAM ( 96 GB )" );
		gateway->SetModemType ( "Modem ( 6 Gbit/s )", 6 );
		gateway->SetMemorySize ( 128 );
		Sale sale;
		sale.SetTitle ( "CPU ( Turbo 200 GHz )" );
		Date run;
		run.SetDate ( &(game->GetWorld ()->date) );
		run.AdvanceDay ( 2 );
		InstallHardwareEvent *event = new InstallHardwareEvent ();
		event->SetRunDate ( &run );
		event->SetHWSale ( &sale );
		game->GetWorld ()->scheduler.ScheduleEvent ( event );
		return;
	}
	if ( step == "model" ) {									// A saved game asks with the name that it had until 1.4
		static char const *const OLD = "Gateway ALPHA  /MEMORY ";
		GatewayDef *model = game->GetWorld ()->GetGatewayDef ( OLD );
		if ( model ) model->SetName ( "Gateway ALPHA  /STORAGE" );
		GatewayDef const *found = game->GetWorld ()->GetGatewayDef ( OLD );
		printf ( "Driver: check address model %s, %d x 8 GB\n", found ? found->name : "none", found ? (int) found->maxmemory : 0 );
		return;
	}
	printf ( "Driver: check address parts " );
	for ( size_t i = 0; i < gateway->hardware.size (); ++i ) if ( gateway->hardware.get (i) ) printf ( "%s, ", gateway->hardware.get (i)->getName () );
	printf ( "%s: %d GHz, %d GB, %d Gbit/s, %d GB\n", gateway->modemtype, (int) gateway->GetCPUSpeed (), (int) gateway->GetRAMSize (), gateway->modemspeed, gateway->memorysize );

}

// ============================================================================


void AddressCheck ( char const *what, char const *step )
{

	std::string const name = what;
	if ( name == "file" )			FileSteps ( step );
	else if ( name == "end" )		EndSteps ( step );
	else if ( name == "before" )	BeforeSteps ( step );
	else if ( name == "own" )		OwnSteps ( step );
	else if ( name == "page" )		PageSteps ( step );
	else if ( name == "bank" )		BankSteps ( step );
	else if ( name == "parts" )		PartsSteps ( step );
	else if ( name == "all" )		Everything ( step );
	else if ( name == "tester" )	TesterAgent ();
	else if ( name == "route" )		RouteSteps ( step );
	else if ( name == "noticed" )	Noticed ( step );
	else if ( name == "review" )	ReviewSteps ( step );
	else							printf ( "Driver: check address %s is unknown\n", what );
	fflush ( stdout );

}

#endif
