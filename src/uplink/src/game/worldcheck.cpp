
/*

  World check

	Lets time pass in a test build, and tells what companies, the rival
	agent and the saved game make of it.  Builds for players leave it out

  */

#ifndef MOD_PORT

#include "game/checktools.h"
#include <SDL/SDL.h>
#include <SDL/SDL_mixer.h>

#include "soundgarden.h"

#include "unrar.h"

#include "app/resource.h"
#include "app/songs.h"
#include "world/generator/satellitejobs.h"
#include "world/generator/alerts.h"
#include "world/generator/doubles.h"
#include "world/generator/trail.h"


static int jobsdone = 0, networks = 0;

static void DoJobOfTheList ( bool clean )
{

	std::vector <int> open;
	for ( size_t i = 0; i < Uplink ()->missions.size (); ++i )
		if ( CanDo ( Uplink ()->missions.get (i) ) ) open.push_back ( (int) i );
	if ( open.empty () ) return;

	Mission *mission = Uplink ()->RemoveMission ( open [NumberGenerator::RandomNumber ( (int) open.size () )] );
	Me ()->GiveMission ( mission );
	std::string const file = mission->TYPE == MISSION_STEALFILE ? mission->completionB : "";
	std::string const ip = mission->completionA;
	Route ( At ( ip.c_str () ), 10 );
	std::string const first = Me ()->GetConnection ()->GetSize () > 2 ? Me ()->GetConnection ()->vlocations.get ( 1 ) : "";
	Work ( mission );
	if ( At ( ip.c_str () ) && clean ) CleanLogs ( At ( ip.c_str () ), jobsdone / 2 % 4 + 1 );
	Leave ();
	if ( clean && At ( first.c_str () ) ) CleanLogs ( At ( first.c_str () ), jobsdone / 2 % 4 + 1 );
	if ( !file.empty () ) DeleteFile ( Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE ), file.c_str () );
	++jobsdone;

}

static void VisitNetwork ()
{

	std::vector <Computer *> lans;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && all->get (i)->GetOBJECTID () == OID_LANCOMPUTER && all->get (i)->isrunning ) lans.push_back ( all->get (i) );
	delete all;
	if ( lans.empty () ) return;

	LanComputer *lan = (LanComputer *) lans [NumberGenerator::RandomNumber ( (int) lans.size () )];
	Route ( lan, 10 );
	for ( size_t i = 0; i < lan->systems.size (); ++i )
		if ( lan->systems.valid (i) ) lan->systems.get (i)->IncreaseVisibility ( LANSYSTEMVISIBLE_TYPE );
	for ( size_t i = 0; i < lan->links.size (); ++i )
		if ( lan->links.valid (i) ) lan->links.get (i)->IncreaseVisibility ( LANLINKVISIBLE_AWARE );
	Leave ();
	++networks;

}

static int const SAVEDAYS = 5;								// A save takes a second of real time

bool SatelliteDay ( int number );								// In satellitecheck.cpp

// So many days of an agent who works all the time

static void Busy ( int days )
{

	// Everything that is hostile happens to somebody like this

	PlotGenerator &world = game->GetWorld ()->plotgenerator;
	if ( Me ()->rating.uplinkrating < 8 ) Me ()->rating.SetUplinkRating ( 8 );
	static char const *const NEEDED [] = { "Password_Breaker", "Proxy_Bypass", "VDPIN_Cracker", "Log_Deleter" };
	for ( size_t i = 0; i < sizeof ( NEEDED ) / sizeof ( NEEDED [0] ); ++i ) if ( !Prototypes::Owned ( NEEDED [i] ) ) Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank.insert ( Program ( NEEDED [i], 1 ) );
	Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->GiveSYSUpgrade ( SYSUPGRADE_VDPINVIEW );
	int affairs = 0, doubles = 0, alerts = 0, trails = 0, sky = 0;
	std::string home;

	for ( int day = 0; day < days; ++day ) {
		if ( Me ()->GetBalance () < 50000 ) Me ()->ChangeBalance ( 50000, "Savings" );
		if ( day % 40 == 20 ) Companies () [day % 7]->SetOpinion ( -90 );		// Somebody to strike back
		bool const active = world.affairs.Active ();
		size_t const servers = world.doubles.Count (), warned = world.alerts.Count ();
		if ( day % 30 == 10 ) Surprises::Force ( SURPRISE_DOUBLE );
		if ( day % 2 == 0 ) DoJobOfTheList ( day % 4 == 0 );
		if ( day % 10 == 5 ) VisitNetwork ();
		if ( day % 8 == 3 && SatelliteDay ( day / 8 ) ) ++sky;
		doubles += world.doubles.Count () > servers ? 1 : 0;
		if ( day % 60 < 12 && day % 4 == 0 ) {									// Careless at one company
			Computer *careless = game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( Companies () [day / 60 % 5]->name ) );
			AccessLog *log = new AccessLog ();
			log->SetProperties ( &(game->GetWorld ()->date), IP_INTERNIC, "PLAYER", LOG_SUSPICIOUSANDNOTICED, LOG_TYPE_CONNECTIONOPENED );
			world.alerts.Noticed ( careless, log );
			log->Deleteme ( true );
		}
		if ( day == days - 20 && !trails ) world.trail.Lay ( Trail::DrawAgent (), game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( Companies () [0]->name ) ), Companies () [1]->name );		// Chance has left none
		Day ();
		affairs += world.affairs.Active () && !active ? 1 : 0;
		alerts += world.alerts.Count () > warned ? 1 : 0;
		trails += !world.trail.Home ().empty () && world.trail.Home () != home ? 1 : 0;
		home = world.trail.Home ();
		if ( day % SAVEDAYS == 0 || day == days - 1 ) SaveNow ();
	}
	int placed = 0;
	PlotGenerator const &plot = game->GetWorld ()->plotgenerator;
	for ( int i = 0; i < Prototypes::Count (); ++i ) if ( !plot.prototypes.Where ( Prototypes::Get (i).title ).empty () ) ++placed;
	printf ( "Driver: check busy %d days, %d jobs, %d networks, %d mails, %d prototypes, %d strikes, rival %d\n", days, jobsdone, networks, (int) Me ()->messages.size (),
			 placed, (int) plot.relations.Strikes ().size (), plot.rival.State () );
	printf ( "Driver: check sky %d jobs\n", sky );
	printf ( "Driver: check hostile %d affairs, %d trails, %d fake servers, %d alerts\n", affairs, trails, doubles, alerts );

}

// ============================================================================
// PC Force

static void PcForce ( char const *step )
{

	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

	if ( strcmp ( step, "connect" ) == 0 || strcmp ( step, "lifter" ) == 0 ) {
		int const TYPE = *step == 'c' ? COMPUTER_TYPE_PERSONALCOMPUTER : COMPUTER_TYPE_LIFTER;
		Computer *comp = NULL;
		DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size () && !comp; ++i )
			if ( all->valid (i) && all->get (i)->TYPE == TYPE && all->get (i)->isrunning ) comp = all->get (i);
		delete all;
		if ( !comp ) { printf ( "Driver: check pcforce found no computer\n" ); return; }
		gateway->GiveHUDUpgrade ( HUDUPGRADE_PCFORCE );
		comp->traceaction = 0;
		Route ( comp, 5 );
	}
	else if ( strcmp ( step, "crack" ) == 0 )					// As the four programs do it
		At ( Me ()->remotehost )->SetiTSR ( At ( Me ()->remotehost )->iTSR | 0xF00 );
	else if ( strcmp ( step, "forget" ) == 0 ) {
		DeleteFile ( gateway, "PC_MainMenuInject" );
		DeleteFile ( gateway, "PC_AdminMenuInject" );
		DeleteFile ( gateway, "PC_ConsoleEnable" );
	}
	else if ( strcmp ( step, "state" ) == 0 ) {
		long const open = At ( Me ()->remotehost )->iTSR;
		printf ( "Driver: check pcforce open%s%s%s%s\n", open & 0x10 ? " login" : "", open & 0x20 ? " main" : "",
				 open & 0x40 ? " admin" : "", open & 0x80 ? " console" : "" );
	}
	else printf ( "Driver: check world pcforce %s is unknown\n", step );

}

// ============================================================================
// Music

extern char currentsong [256];
SgPlaylist *SgPlaylist_GetPlaylist ( char const *pname );

static void Music ()
{

	printf ( "Driver: check music %d songs, volume %d, plays %s\n", SgPlaylist_GetPlaylist ( "main" )->NumSongs (),
			 app->GetOptions ()->GetOptionValue ( "sound_volume" ), currentsong );

}

static std::string ListNow ()
{

	std::string text;
	for ( int i = 0; i < SgPlaylist_NumSongs ( "main" ); ++i ) text += ( i ? " " : "" ) + std::string ( SgPlaylist_GetSong ( "main", i ) );
	return text.empty () ? "nothing" : text;

}

static double SongSeconds ( std::string const &file )						// The last page of the file has the number of samples, the first one their rate
{

	MemMappedFile const *data = app->resource.GetUncompressedFile ( file.c_str () );
	unsigned char const *bytes = (unsigned char const *) data->m_data;
	long last = (long) data->m_size - 14;
	while ( last > 0 && memcmp ( bytes + last, "OggS", 4 ) != 0 ) --last;
	double samples = 0, rate = 0;
	for ( int i = 7; i >= 0; --i ) samples = samples * 256 + bytes [last + 6 + i];
	for ( int i = 3; i >= 0; --i ) rate = rate * 256 + bytes [28 + 12 + i];
	return samples / rate;

}

static void SongSteps ( char const *step )
{

	if ( strcmp ( step, "credits" ) == 0 ) {
		std::vector <std::string> const files = Songs::Files ();
		for ( size_t i = 0; i < files.size (); ++i ) printf ( "Driver: check songs file %s;%s;%s\n", files [i].c_str (), Songs::Title ( files [i] ).c_str (), Songs::Credit ( files [i] ).c_str () );
	}
	else if ( strcmp ( step, "play" ) == 0 ) {								// Every one from near its end, until the next may come
		std::vector <std::string> files = Songs::Files ();
		std::vector <std::string> const users = Songs::UserFiles ();
		for ( size_t i = 0; i < users.size (); ++i ) files.push_back ( "music/" + users [i] );
		for ( size_t i = 0; i < files.size (); ++i ) {
			SgPlayMod ( files [i].c_str () );
			usleep ( 300000 );
			bool const plays = !SgModFinished (), recording = Mix_GetMusicType ( NULL ) == MUS_OGG;
			bool ended = false;
			if ( recording ) {
				Mix_SetMusicPosition ( std::max ( 0.0, SongSeconds ( files [i] ) - 2 ) );
				for ( int wait = 0; wait < 100 && !ended; ++wait ) {
					usleep ( 100000 );
					ended = SgModFinished ();
				}
			}
			printf ( "Driver: check songs play %s: %s, %s\n", files [i].c_str (), !plays ? "silent" : recording ? "recording" : "module", !recording ? "goes on" : ended ? "ends" : "does not end" );
		}
		SgStopMod ();
	}
	else printf ( "Driver: check songs list: %s\n", ListNow ().c_str () );

}

// ============================================================================
// Biometrics and PC Control

static Computer *FirstOf ( int TYPE, Computer const *but = NULL )
{

	Computer *found = NULL;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size () && !found; ++i )
		if ( all->valid (i) && all->get (i)->TYPE == TYPE && all->get (i)->isrunning && all->get (i) != but ) found = all->get (i);
	delete all;
	return found;

}

static void Biometrics ( char const *step )
{

	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

	if ( strcmp ( step, "fill" ) == 0 ) {

		// Two samples, one of them printed, a print without its sample, and a recorded voice

		Retina &retina = game->GetWorld ()->plotgenerator.retina;
		std::vector <Person *> people;
		DArray <Person *> *all = game->GetWorld ()->people.ConvertToDArray ();
		for ( size_t i = 0; i < all->size () && people.size () < 3; ++i )
			if ( all->valid (i) && all->get (i)->GetOBJECTID () == OID_PERSON && all->get (i)->istargetable ) people.push_back ( all->get (i) );
		delete all;
		gateway->databank.insert ( Retina::MakeSample ( people [0] ) );
		gateway->databank.insert ( Retina::MakeSample ( people [1] ) );
		retina.KeepPrint ( people [1] );
		retina.KeepPrint ( people [2] );
		Computer *phone = FirstOf ( COMPUTER_TYPE_VOICEPHONESYSTEM );
		Data *voice = new Data ();
		voice->SetTitle ( ( std::string ( phone->ip ) + " " + phone->companyname ).c_str () );
		voice->SetDetails ( DATATYPE_DATA, 1 );
		gateway->databank.insert ( voice );
		printf ( "Driver: check biometrics %s;%s;%s;%s\n", people [0]->name, people [1]->name, people [2]->name, phone->companyname );

	}
	else if ( strcmp ( step, "tools" ) == 0 ) {
		LList <TaskWrapper *> *tasks = SvbGetTaskList ();
		printf ( "Driver: check biometrics runs" );
		for ( size_t i = 0; i < tasks->size (); ++i ) if ( tasks->valid (i) ) printf ( " %s", tasks->get (i)->name );
		printf ( "\n" );
	}

}

static void Scheduler ( char const *step )
{

	LList <TaskWrapper *> *tasks = SvbGetTaskList ();
	if ( strcmp ( step, "shares" ) == 0 ) {
		std::string text;
		for ( size_t i = 0; i < tasks->size (); ++i ) {
			TaskWrapper *task = tasks->get (i);
			if ( strcmp ( task->name, "Task_Scheduler" ) == 0 && task->priority == 0.0 ) continue;
			char one [96];
			UplinkSnprintf ( one, sizeof ( one ), "%s%s %d", text.empty () ? "" : ", ", task->name, (int) ( task->priority * 100 + 0.5 ) );
			text += one;
		}
		printf ( "Driver: check scheduler shares %s\n", text.c_str () );
	}
	else if ( strcmp ( step, "count" ) == 0 ) {
		int count = 0;
		for ( size_t i = 0; i < tasks->size (); ++i ) count += strcmp ( tasks->get (i)->name, "Task_Scheduler" ) == 0;
		printf ( "Driver: check scheduler count %d, version %d\n", count, count ? (int) ( (UplinkTask *) SvbGetTask ( "Task_Scheduler" ) )->version : 0 );
	}
	else if ( strncmp ( step, "close:", 6 ) == 0 )	SvbRemoveTask ( SvbLookupPID ( SvbGetTask ( step + 6 ) ) );
	else if ( strncmp ( step, "work:", 5 ) == 0 )	( (UplinkTask *) SvbGetTask ( step + 5 ) )->status = 1;

}

static void PcControl ( char const *step )
{

	Backdoors &backdoors = game->GetWorld ()->plotgenerator.backdoors;
	Sniffers &sniffers = game->GetWorld ()->plotgenerator.sniffers;
	Computer *server = FirstOf ( COMPUTER_TYPE_INTERNALSERVICESMACHINE );
	static std::string const firstip = FirstOf ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, server )->ip;	// It can be gone later
	Computer *first = At ( firstip.c_str () );

	if ( strcmp ( step, "fill" ) == 0 ) {
		Me ()->SaveConnection ();
		Route ( first, 2 );
		backdoors.Install ( first, 3.0f );
		Route ( server, 2 );
		sniffers.Install ( server, -1, 3.0f );
		Leave ();
		printf ( "Driver: check pccontrol %s;%s\n", first->name, server->name );
	}
	else if ( strcmp ( step, "route" ) == 0 ) {					// What the player saves on the map
		Route ( first, 4 );
		Me ()->GetConnection ()->Disconnect ();
		Connection *connection = Me ()->GetConnection ();
		connection->Reset ();
		std::vector <VLocation *> others;
		DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
		for ( size_t i = 0; i < all->size () && others.size () < 3; ++i )
			if ( all->valid (i) && all->get (i)->listed && !strchr ( all->get (i)->ip, '-' ) && all->get (i)->GetComputer () && all->get (i)->GetComputer ()->isrunning &&
				 all->get (i)->GetComputer () != first && all->get (i)->GetComputer () != server ) others.push_back ( all->get (i) );
		delete all;
		for ( size_t i = 0; i < others.size (); ++i ) connection->AddVLocation ( others [i]->ip );
		Me ()->SaveConnection ();
		connection->Reset ();
	}
	else if ( strcmp ( step, "gone" ) == 0 ) first->SetIsRunning ( false );
	else if ( strcmp ( step, "where" ) == 0 )
		printf ( "Driver: check pccontrol %s, %d computers, %s\n", Me ()->IsConnected () ? "connected" : "not connected",
				 (int) Me ()->GetConnection ()->GetSize (), At ( Me ()->remotehost ) ? At ( Me ()->remotehost )->name : "nobody" );

}

// ============================================================================
static void Files ( char const *step )
{

	Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	std::vector <Computer *> const servers = Servers ();
	Company *company = game->GetWorld ()->GetCompany ( servers [0]->companyname );

	if ( strcmp ( step, "texts" ) == 0 ) {						// 48 in a row are all of them
		for ( int i = 0; i < 48; ++i ) {
			company->SetHinted ();
			Data *file = NewFile ( servers [0] );
			FileTexts::Mark ( file, servers [0] );
			printf ( "Driver: check files text %s\n", OneLine ( FileTexts::Read ( file ) ).c_str () );
			file->Deleteme ( true );
		}
		printf ( "Driver: check files names %s;%s;%s\n", company->name, company->boss, company->administrator );
	}
	else if ( strcmp ( step, "job" ) == 0 ) {					// 20 jobs to copy a file
		for ( int i = 0; i < 20; ++i ) {
			Computer *target = servers [i];
			Company *employer = game->GetWorld ()->GetCompany ( servers [i + 20]->companyname );
			Mission *mission = employer == game->GetWorld ()->GetCompany ( target->companyname ) ? NULL : MissionGenerator::Generate_StealSingleFile ( employer, target, 1 );
			if ( !mission ) continue;
			for ( size_t j = 0; j < Uplink ()->missions.size (); ++j )
				if ( Uplink ()->missions.get (j) == mission ) { Uplink ()->RemoveMission ( (int) j ); break; }
			Me ()->GiveMission ( mission );
			Data *file = target->databank.get ( mission->completionB );
			file->SetEncryption ( 0 );
			file->SetCompression ( 0 );
			FileTexts::Mark ( file, target );
			printf ( "Driver: check files job %s;%s;%s\n", employer->name, strstr ( mission->description, "research" ) ? "research" : "data", OneLine ( FileTexts::Read ( file ) ).c_str () );
		}
	}
	else if ( strcmp ( step, "chance" ) == 0 ) {				// Of 800 files, each time as if the last hint was long ago
		int hints = 0, possible = 0;
		for ( int i = 0; i < 800; ++i ) {
			Computer *comp = servers [i % servers.size ()];
			std::string ip, name, code, note;
			if ( Sniffers::FindLogin ( comp, ip, name, code ) ) ++possible;
			game->GetWorld ()->GetCompany ( comp->companyname )->hinted = false;
			Data *file = NewFile ( comp );
			FileTexts::Mark ( file, comp );
			if ( FileTexts::Hint ( file, note ) != FileTexts::NOTHING ) ++hints;
			file->Deleteme ( true );
		}
		printf ( "Driver: check files chance %d of 800, %d possible, %d servers\n", hints, possible, (int) servers.size () );
	}
	else if ( strcmp ( step, "limit" ) == 0 ) {					// 100 files of one company with other computers, now and a month later
		Computer *comp = NULL;
		std::string ip, name, code, note;
		for ( size_t i = 0; i < servers.size () && !comp; ++i ) if ( Sniffers::FindLogin ( servers [i], ip, name, code ) ) comp = servers [i];
		game->GetWorld ()->GetCompany ( comp->companyname )->hinted = false;
		for ( int round = 0; round < 3; ++round ) {
			int hints = 0;
			for ( int i = 0; i < 100; ++i ) {
				Data *file = NewFile ( comp );
				FileTexts::Mark ( file, comp );
				if ( FileTexts::Hint ( file, note ) != FileTexts::NOTHING ) ++hints;
				file->Deleteme ( true );
			}
			printf ( "Driver: check files limit day %d: %d\n", round * 16, hints );
			game->GetWorld ()->date.AdvanceDay ( 16 );
		}
	}
	else if ( strcmp ( step, "logins" ) == 0 ) {				// 50 hints: whose accounts are they?
		int wrong = 0, count = 0;
		for ( size_t i = 0; i < servers.size () && count < 50; ++i ) {
			std::string ip, name, code;
			if ( !Sniffers::FindLogin ( servers [i], ip, name, code ) ) continue;
			++count;
			Computer *other = At ( ip.c_str () );
			LogInRecord *login = (LogInRecord *) other->recordbank.GetRecordFromName ( name.c_str () );
			if ( !login || code != login->getPassword () || login->getSecurity () == 1 || name == RECORDBANK_ADMIN || other == servers [i] ||
				 other->TYPE == COMPUTER_TYPE_PUBLICBANKSERVER || strcmp ( other->companyname, servers [i]->companyname ) != 0 ) ++wrong;
		}
		printf ( "Driver: check files logins %d, %d wrong\n", count, wrong );
	}
	else if ( strcmp ( step, "give" ) == 0 ) {					// A plain file, one with a hint, an encrypted one, one of a sniffer, a sample
		Computer *comp = NULL;
		std::string ip, name, code, note;
		for ( size_t i = 0; i < servers.size () && !comp; ++i ) if ( Sniffers::FindLogin ( servers [i], ip, name, code ) ) comp = servers [i];
		company = game->GetWorld ()->GetCompany ( comp->companyname );
		company->SetHinted ();
		Data *plain = NewFile ( comp );
		plain->SetTitle ( "Plain-data-1" );
		FileTexts::Mark ( plain, comp );
		Data *useful = NULL;
		while ( !useful ) {
			company->hinted = false;
			useful = NewFile ( comp );
			useful->SetTitle ( "Useful-data-1" );
			FileTexts::Mark ( useful, comp );
			if ( FileTexts::Hint ( useful, note ) != FileTexts::LOGIN ) { useful->Deleteme ( true ); useful = NULL; }
		}
		Data *locked = new Data ( useful );
		locked->SetTitle ( "Locked-data-1" );
		locked->SetEncryption ( 1 );
		Data *captured = new Data ();
		captured->SetTitle ( "capture_000001" );
		captured->SetDetails ( DATATYPE_DATA, 1, 0, 0, 0, 1.0f, SOFTWARETYPE_NONE, "1.2.3.4;-1;20260101000000" );
		FileTexts::Mark ( captured, comp );
		Data *all [] = { plain, useful, locked, captured };
		for ( int i = 0; i < 4; ++i ) gateway->databank.insert ( all [i] );
		printf ( "Driver: check files gave %s;%s;%s;%s\n", company->name, company->boss, company->administrator, OneLine ( note ).c_str () );
		printf ( "Driver: check files captured %s\n", captured->contents );
	}
	else if ( strncmp ( step, "at", 2 ) == 0 )					// The block of the memory window that shows this file
		for ( int i = 0; i < gateway->databank.GetSize (); ++i ) {
			Data *data = gateway->databank.get (i);
			if ( data && strncmp ( data->title, step + 3, strlen ( step + 3 ) ) == 0 ) { FileViewerOpen ( i ); break; }
		}
	else if ( strcmp ( step, "decrypt" ) == 0 ) gateway->databank.get ( "Locked-data-1" )->SetEncryption ( 0 );
	else if ( strcmp ( step, "copy" ) == 0 ) {					// By the File Copier's way: the file on the server gets the same text
		size_t place = 0;
		Data *file = NewFile ( servers [0] );
		file->SetTitle ( "Copied-data-1" );
		while ( place < servers.size () && ( servers [place]->TYPE != COMPUTER_TYPE_INTERNALSERVICESMACHINE || Routes::Limit ( servers [place] ) || !servers [place]->databank.insert ( file ) ) ) ++place;	// Any route, some room
		UplinkAssert ( place < servers.size () );
		Computer *comp = servers [place];
		Route ( comp, 3 );
		EclRegisterButton ( 10, 10, 10, 10, "", "", "fileserverscreen_check" );
		int const pid = SvbRegisterTask ( "File_Copier", new FileCopier () );
		int index = 0;
		while ( comp->databank.get ( index ) != file ) ++index;
		FileCopier *copier = (FileCopier *) SvbGetTask ( pid );
		copier->SetVersion ( 3.0f );
		copier->SetTarget ( &(comp->databank), "fileserverscreen_check", index );
		for ( int i = 0; i < 40 && SvbGetTask ( pid ); ++i ) copier->Tick ( 1000 );
		UplinkAssert ( SvbGetTask ( pid ) );
		copier->SetTarget ( &(gateway->databank), "hud_memory", -1 );
		Data *copy = gateway->databank.get ( "Copied-data-1" );
		printf ( "Driver: check files copied %s, same %s\n", copy && copy->contents ? "marked" : "empty", copy && copy->contents && file->contents && strcmp ( copy->contents, file->contents ) == 0 ? "yes" : "no" );
		EclRemoveButton ( "fileserverscreen_check" );
		Leave ();
	}
	else if ( strcmp ( step, "shown" ) == 0 ) {					// The lines of the window
		std::string lines;
		int const pid = SvbLookupPID ( SvbGetTask ( "File_Viewer" ) );
		for ( int i = 0; i < FileTexts::LINES; ++i ) {
			char name [64];
			UplinkSnprintf ( name, sizeof ( name ), "fileviewer_line %d %d", pid, i );
			EclButton *line = EclGetButton ( name );
			if ( line && *line->caption ) lines += ( lines.empty () ? "" : "|" ) + std::string ( line->caption );
		}
		printf ( "Driver: check files shown %s\n", lines.c_str () );
	}
	else if ( strcmp ( step, "beside" ) == 0 ) {				// Does the viewer leave the whole list free?
		char name [64];
		UplinkSnprintf ( name, sizeof ( name ), "fileviewer_title %d 0", SvbLookupPID ( SvbGetTask ( "File_Viewer" ) ) );
		EclButton *viewer = EclGetButton ( name ), *close = EclGetButton ( "memory_title" );
		printf ( "Driver: check files beside %s\n", viewer && close && viewer->x + viewer->width + 13 <= close->x ? "yes" : "no" );
	}
	else if ( strcmp ( step, "notes" ) == 0 ) {
		LList <Note *> &notes = Me ()->notes;
		printf ( "Driver: check files notes %d, last %s\n", (int) notes.size (), notes.size () ? OneLine ( notes.get ( notes.size () - 1 )->GetBody () ).c_str () : "none" );
	}

}

// ============================================================================
// A visit of the player that somebody notices.  Returns what is in all logs of the route

static std::string AllLogs ( std::vector <std::string> const &route )
{

	std::string text;
	for ( size_t i = 0; i < route.size (); ++i ) {
		LogBank *bank = &(At ( route [i].c_str () )->logbank);
		for ( size_t j = 0; j < bank->logs.size (); ++j ) {
			if ( !bank->logs.valid (j) ) continue;
			AccessLog *log = bank->logs.get (j);
			char numbers [128];									// Never GetSaveString: the thread that saves writes into the same text
			UplinkSnprintf ( numbers, sizeof ( numbers ), "%d-%d-%d %d:%d:%d %d %d %d;", log->date.GetYear (), log->date.GetMonth (), log->date.GetDay (), log->date.GetHour (),
							 log->date.GetMinute (), log->date.GetSecond (), log->TYPE, log->SUSPICIOUS, log->originallog ? log->originallog->TYPE : 99 );
			text += route [i] + " " + log->fromip + " " + log->fromname + " " + numbers;
		}
	}
	return text;

}

static std::vector <std::string> Visit ( Computer *target )
{

	Route ( target, 3 );
	std::vector <std::string> route;
	Connection *connection = Me ()->GetConnection ();
	for ( size_t i = 0; i < connection->vlocations.size (); ++i ) route.push_back ( connection->vlocations.get (i) );
	LogBank *bank = &(target->logbank);
	for ( size_t i = 0; i < bank->logs.size (); ++i )
		if ( bank->logs.valid (i) && strcmp ( bank->logs.get (i)->fromname, "PLAYER" ) == 0 ) bank->logs.get (i)->SetSuspicious ( LOG_SUSPICIOUS );
	Leave ();
	return route;

}

static void Notice ( Computer *target )
{

	target->CheckForSecurityBreaches ();
	target->CheckForSecurityBreaches ();

}

static void RelationsCheck ( char const *step )
{

	World *world = game->GetWorld ();
	std::vector <Company *> const companies = Companies ();
	Company *company = companies [0];
	Computer *target = world->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( company->name ) );
	target->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_LEGAL );	// Only these read their logs

	if ( strcmp ( step, "rings" ) == 0 ) {
		int wrong = 0, others = 0, count = 0;
		DArray <Company *> *all = world->companies.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i ) {
			if ( !all->valid (i) ) continue;
			Company *one = all->get (i);
			++count;
			std::vector <std::string> const partners = Relations::Partners ( one ), rivals = Relations::Rivals ( one );
			if ( !Relations::Ordinary ( one ) ) {
				if ( !partners.empty () || !rivals.empty () ) ++others;
				continue;
			}
			bool good = partners.size () == 2 && rivals.size () == 2 && partners [0] != partners [1] && rivals [0] != rivals [1];
			for ( size_t j = 0; j < partners.size (); ++j )
				good = good && partners [j] != one->name && !Has ( rivals, partners [j].c_str () ) && Has ( Relations::Partners ( Named ( partners [j] ) ), one->name );
			for ( size_t j = 0; j < rivals.size (); ++j ) good = good && rivals [j] != one->name && Has ( Relations::Rivals ( Named ( rivals [j] ) ), one->name );
			if ( !good ) ++wrong;
		}
		int special = 0;
		char const *const names [] = { "Government", "Uplink", "ARC", "Arunmor", "Uplink Laboratories", "Protovision", "OCP" };
		for ( int i = 0; i < 7; ++i ) if ( Named ( names [i] ) && Relations::Ordinary ( Named ( names [i] ) ) ) ++special;
		for ( size_t i = 0; i < all->size (); ++i )
			if ( all->valid (i) && ( all->get (i)->TYPE == COMPANYTYPE_FINANCIAL || all->get (i)->TYPE == COMPANYTYPE_ISP ) && Relations::Ordinary ( all->get (i) ) ) ++special;
		delete all;
		printf ( "Driver: check relations rings %d ordinary of %d, %d wrong, %d others, %d special\n", (int) companies.size (), count, wrong, others, special );
	}
	else if ( strcmp ( step, "digest" ) == 0 ) {
		unsigned int sum = 0;
		for ( size_t i = 0; i < companies.size (); ++i ) {
			std::string const text = companies [i]->name + companies [i]->partners + companies [i]->rivals;
			for ( size_t j = 0; j < text.size (); ++j ) sum = sum * 31 + (unsigned char) text [j];
			sum += companies [i]->opinion * 7;
		}
		printf ( "Driver: check relations digest %u of %d\n", sum, (int) companies.size () );
	}
	else if ( strcmp ( step, "events" ) == 0 ) {
		Forget (); Finish ( TestMission ( company, MISSION_DESTROYFILE ) );
		printf ( "Driver: check relations done %s\n", Opinions ( company ).c_str () );
		Mission *part = TestMission ( company, MISSION_DESTROYFILE );
		part->SetCompletion ( IP_INTERNIC, "nothing", NULL, NULL, "CONTRACT 1 3 900 Nobody" );
		Forget (); Relations::Done ( part );
		printf ( "Driver: check relations part %s\n", Opinions ( company ).c_str () );
		Mission *last = TestMission ( company, MISSION_DESTROYFILE );
		last->SetCompletion ( IP_INTERNIC, "nothing", NULL, NULL, "CONTRACT 3 3 900 Nobody" );
		Forget (); Finish ( last );
		printf ( "Driver: check relations contract %s\n", Opinions ( company ).c_str () );
		Forget (); MissionGenerator::MissionFailed ( TestMission ( company, MISSION_DESTROYFILE ), Me (), "Test" );
		printf ( "Driver: check relations failed %s\n", Opinions ( company ).c_str () );
		Forget (); Relations::Discovered ( target );
		printf ( "Driver: check relations caught %s\n", Opinions ( company ).c_str () );
		Forget ();
		MissionGenerator::MissionFailed ( TestMission ( company, MISSION_SPECIAL ), Me (), "Test" );
		Relations::Failed ( TestMission ( company, MISSION_PAYFINE ) );
		Relations::Done ( TestMission ( company, MISSION_PAYFINE ) );
		Relations::Done ( TestMission ( Named ( "ARC" ), MISSION_DESTROYFILE ) );
		Relations::Done ( TestMission ( Named ( "Government" ), MISSION_DESTROYFILE ) );
		printf ( "Driver: check relations nothing %s, %d %d\n", Opinions ( company ).c_str (), Named ( "ARC" )->opinion, Named ( "Government" )->opinion );
		for ( int i = 0; i < 30; ++i ) Relations::Change ( company, 10 );
		int const most = company->opinion;
		for ( int i = 0; i < 30; ++i ) Relations::Change ( company, -10 );
		printf ( "Driver: check relations limits %d %d\n", most, company->opinion );
	}
	else if ( strcmp ( step, "trace" ) == 0 ) {						// To the end, while connected
		Forget ();
		target->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_WARNINGMAIL );
		Route ( target, 3 );
		Me ()->GetConnection ()->BeginTrace ();
		Me ()->GetConnection ()->traceprogress = (int) Me ()->GetConnection ()->GetSize () - 1;
		Me ()->Update ();
		printf ( "Driver: check relations trace %s\n", Opinions ( company ).c_str () );
		Leave ();
		target->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_LEGAL );
		Notice ( target );											// The logs of the same visit
		printf ( "Driver: check relations once %s\n", Opinions ( company ).c_str () );
		world->date.AdvanceDay ( 2 );
		Visit ( target );
		Notice ( target );
		printf ( "Driver: check relations again %s\n", Opinions ( company ).c_str () );
	}
	else if ( strcmp ( step, "trail" ) == 0 ) {						// Five visits: untouched, and with the log of the first bounce deleted by each version
		for ( int version = 0; version <= 4; ++version ) {
			Forget ();
			world->date.AdvanceDay ( 2 );
			target->logbank.empty ();
			std::vector <std::string> const route = Visit ( target );
			if ( version ) CleanLogs ( At ( route [1].c_str () ), version );
			std::string const before = AllLogs ( route );
			for ( size_t i = 0; i < target->logbank.logs.size (); ++i )
				if ( target->logbank.logs.valid (i) ) target->logbank.LeadsToPlayer ( target->ip, &(target->logbank.logs.get (i)->date) );
			bool const same = before == AllLogs ( route );
			Notice ( target );
			printf ( "Driver: check relations trail version %d: %s, logs %s\n", version, Opinions ( company ).c_str (), same ? "same" : "changed" );
		}
		for ( int version = 1; version <= 4; ++version ) {			// On the target itself
			Forget ();
			world->date.AdvanceDay ( 2 );
			target->logbank.empty ();
			Visit ( target );
			CleanLogs ( target, version );
			Notice ( target );
			printf ( "Driver: check relations target version %d: %s\n", version, Opinions ( company ).c_str () );
		}
	}
	else if ( strcmp ( step, "small" ) == 0 ) {						// A company that never takes legal action
		Forget ();
		target->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_WARNINGMAIL );
		target->logbank.empty ();
		Visit ( target );
		Notice ( target );
		printf ( "Driver: check relations small %s\n", Opinions ( company ).c_str () );
	}
	else if ( strcmp ( step, "lost" ) == 0 ) {						// A job whose computer has disappeared
		Forget ();
		Me ()->rating.SetUplinkRating ( 6 );
		Mission *mission = TestMission ( company, MISSION_HARVEST );
		mission->SetCompletion ( "1.1.1.1", "3", "0", NULL, NULL );
		Me ()->GiveMission ( mission );
		size_t const mine = Me ()->missions.size ();
		world->plotgenerator.jobs.Update ();
		printf ( "Driver: check relations lost %d jobs, %s\n", (int) ( mine - Me ()->missions.size () ), Opinions ( company ).c_str () );
	}
	else if ( strcmp ( step, "fade" ) == 0 ) {
		Forget ();
		Company *other = Named ( Relations::Partners ( company ) [0] );
		company->SetOpinion ( 10 );
		other->SetOpinion ( -10 );
		world->plotgenerator.relations.Update ();
		for ( int i = 0; i < 2; ++i ) {
			world->date.AdvanceDay ( 25 );							// In one jump
			world->plotgenerator.relations.Update ();
			printf ( "Driver: check relations fade %d %d\n", company->opinion, other->opinion );
		}
	}
	else if ( strcmp ( step, "gone" ) == 0 ) {
		std::string const partner = Relations::Partners ( company ) [0], rival = Relations::Rivals ( company ) [0];
		world->companies.erase ( partner.c_str () );
		world->companies.erase ( rival.c_str () );
		Forget ();
		Finish ( TestMission ( company, MISSION_DESTROYFILE ) );
		Relations::Discovered ( target );
		printf ( "Driver: check relations gone %d partners, %d rivals, %s\n", (int) Relations::Partners ( company ).size (), (int) Relations::Rivals ( company ).size (), Opinions ( company ).c_str () );
	}
	else if ( strcmp ( step, "job" ) == 0 ) {						// For giving it up in its window
		Forget ();
		Me ()->GiveMission ( TestMission ( company, MISSION_DESTROYFILE ) );
	}
	else if ( strcmp ( step, "show" ) == 0 ) printf ( "Driver: check relations show %s\n", Opinions ( company ).c_str () );

}

// ============================================================================
static bool PageSays ( Mission const *mission )						// The payment of the list and of the page are the same
{

	char text [64];
	UplinkSnprintf ( text, sizeof ( text ), "Payment for this job is %d credits", mission->payment );
	return strstr ( mission->GetDetails (), text ) != NULL;

}

static void ShowList ()
{

	Computer *comp = game->GetWorld ()->GetComputer ( "Uplink Internal Services System" );
	Go ( comp->ip );
	for ( size_t i = 0; i < comp->screens.size (); ++i )
		if ( comp->screens.valid (i) && comp->screens.get (i)->GetOBJECTID () == OID_BBSSCREEN )
			game->GetInterface ()->GetRemoteInterface ()->RunScreen ( (int) i, comp );

}

static void Clients ( char const *step )
{

	World *world = game->GetWorld ();
	std::vector <Company *> const companies = Companies ();
	Company *company = companies [0];
	int const number = strchr ( step, ':' ) ? atoi ( strchr ( step, ':' ) + 1 ) : 0;
	int const internal = COMPUTER_TYPE_INTERNALSERVICESMACHINE;

	if ( strcmp ( step, "neutral" ) == 0 ) {
		int bonus = 0, lines = 0, pages = 0;
		Forget ();
		for ( int i = 0; i < 400; ++i ) {
			Mission *mission = JobOf ( NULL, i % 10 + 1 );
			if ( Relations::Bonus ( Named ( mission->employer ) ) != 0 ) ++bonus;
			if ( Relations::ClientLine ( mission ) ) ++lines;
			if ( !PageSays ( mission ) ) ++pages;
			mission->Deleteme ( true );
		}
		printf ( "Driver: check clients neutral 400 jobs, %d with a bonus, %d with a line, %d with another payment\n", bonus, lines, pages );
	}
	else if ( strncmp ( step, "circle:", 7 ) == 0 ) {
		Forget ();
		for ( int i = 0; i < number; ++i ) companies [i]->SetOpinion ( 10 );
		int friends = 0;
		for ( int i = 0; i < 2000; ++i ) if ( Relations::Client ()->opinion > 0 ) ++friends;
		printf ( "Driver: check clients circle %d: %d of 2000\n", number, friends );
	}
	else if ( strcmp ( step, "targets" ) == 0 ) {
		std::vector <std::string> const rivals = Relations::Rivals ( company );
		Computer *first = world->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( rivals [0].c_str () ) );
		Computer *second = world->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( rivals [1].c_str () ) );
		for ( int round = 0; round < 3; ++round ) {					// Both can be taken, one, none
			if ( round == 1 ) first->SetIsRunning ( false );
			if ( round == 2 ) second->SetIsRunning ( false );
			int of = 0, own = 0, stopped = 0, off = 0;
			for ( int i = 0; i < 2000; ++i ) {
				Computer *comp = Relations::Target ( internal, company );
				if ( Has ( rivals, comp->companyname ) ) ++of;
				if ( strcmp ( comp->companyname, company->name ) == 0 ) ++own;
				if ( !comp->isrunning || !comp->istargetable ) ++stopped;
				if ( comp->TYPE != internal ) ++off;
			}
			printf ( "Driver: check clients targets %d of 2000, %d own, %d stopped, %d other kinds\n", of, own, stopped, off );
		}
		first->SetIsRunning ( true );
		second->SetIsRunning ( true );
		int wrong = 0;
		for ( int i = 0; i < 500; ++i ) {
			Computer *comp = Relations::Target ( internal, companies [i % companies.size ()], 19, -1 );
			if ( Named ( comp->companyname )->size >= 19 ) ++wrong;
			comp = Relations::Target ( internal, companies [i % companies.size ()], 59, 45 );
			if ( Named ( comp->companyname )->size >= 59 || Named ( comp->companyname )->size < 45 ) ++wrong;
		}
		printf ( "Driver: check clients sizes %d wrong of 1000\n", wrong );
	}
	else if ( strcmp ( step, "busy" ) == 0 ) {						// Computers with a job against them are not taken for another one
		int twice = 0, jobs = 0;
		Forget ();
		while ( Uplink ()->missions.size () > 0 ) Uplink ()->RemoveMission ( 0 );
		for ( int i = 0; i < 400 && jobs < 10; ++i ) {
			Mission *mission = MissionGenerator::GenerateTierMission ( 6, company );
			if ( !mission || mission->TYPE != MISSION_REMOVECOMPUTER ) continue;
			++jobs;
			for ( size_t j = 0; j < Uplink ()->missions.size (); ++j ) {
				Mission const *other = Uplink ()->missions.get (j);
				if ( other != mission && other->TYPE == MISSION_STEALFILE && strcmp ( other->completionA, mission->completionA ) == 0 ) ++twice;
			}
		}
		printf ( "Driver: check clients busy %d jobs, %d twice\n", jobs, twice );
	}
	else if ( strncmp ( step, "bonus:", 6 ) == 0 ) {				// The same job for a neutral player and for one with this opinion
		Forget ();
		srand ( 5 );
		Mission *neutral = JobOf ( company, 1 );
		company->SetOpinion ( number );
		srand ( 5 );
		Mission *other = JobOf ( company, 1 );
		char const *const line = Relations::ClientLine ( other );
		printf ( "Driver: check clients bonus %d: %d %d, %d %d, page %s, %s\n", number, neutral->payment, neutral->maxpayment, other->payment, other->maxpayment,
				 PageSays ( other ) ? "same" : "differs", line ? line : "nothing" );
	}
	else if ( strncmp ( step, "list:", 5 ) == 0 || strncmp ( step, "chat:", 5 ) == 0 ) {	// The only job of the list, of a client with this opinion
		Forget ();
		Mission *mission = NULL;
		do {
			while ( Uplink ()->missions.size () > 0 ) Uplink ()->RemoveMission ( 0 );
			mission = MissionGenerator::GenerateTierMission ( 1, company );
		} while ( !mission );
		company->SetOpinion ( number );
		Me ()->rating.SetUplinkRating ( 12 );
		mission->SetMinRating ( 1 );
		mission->SetAcceptRating ( 1 );
		printf ( "Driver: check clients client %s\n", company->name );
		ShowList ();
	}
	else if ( strcmp ( step, "state" ) == 0 ) {
		Mission *mission = Uplink ()->GetMission ( 0 );
		printf ( "Driver: check clients state %d in the list, %d mine", (int) Uplink ()->missions.size () - SatelliteJobs::Offered (), (int) Me ()->missions.size () );
		if ( mission ) printf ( ", terms %s %d", mission->payment == mission->maxpayment ? "changed" : "same", mission->paymentmethod );
		printf ( "\n" );
	}
	else if ( strcmp ( step, "disliked" ) == 0 ) {					// One company in five is hostile
		Forget ();
		for ( size_t i = 0; i < companies.size (); i += 5 ) companies [i]->SetOpinion ( -60 );
		int open = 0;
		for ( int i = 0; i < 1000; ++i ) if ( !Relations::Refuses ( Relations::Client () ) ) ++open;
		printf ( "Driver: check clients open %d of 1000\n", open );
	}
	else if ( strncmp ( step, "many:", 5 ) == 0 ) {					// So many with an opinion, the first with the best
		Forget ();
		for ( int i = 0; i < number; ++i ) companies [i]->SetOpinion ( i == 0 ? 60 : i == 1 ? -60 : i % 2 ? 25 : -25 );
		std::string const rival = Relations::Rivals ( company ) [0];
		if ( number == 4 ) Relations::Learn ( company->name, rival );
		printf ( "Driver: check clients first %s;%s;%s;%s\n", company->name, Relations::Partners ( company ) [0].c_str (), rival.c_str (), Relations::Rivals ( company ) [1].c_str () );
	}
	else if ( strcmp ( step, "learn" ) == 0 ) {						// By an accepted job against a rival, by reading, and after nothing
		std::vector <std::string> const rivals = Relations::Rivals ( company );
		bool const before = Relations::Knows ( company->name, rivals [0] );
		Mission *mission = TestMission ( company, MISSION_DESTROYFILE );
		mission->SetCompletion ( world->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( rivals [0].c_str () ) )->ip, "nothing", NULL, NULL, NULL );
		Me ()->GiveMission ( mission );
		Relations::Learn ( company->name, Relations::Partners ( company ) [0] );
		printf ( "Driver: check clients learn %d %d %d %d\n", before, Relations::Knows ( rivals [0], company->name ), Relations::Knows ( company->name, rivals [1] ),
				 Relations::Knows ( company->name, Relations::Partners ( company ) [0] ) );
	}
	else if ( strcmp ( step, "read" ) == 0 ) {						// A file that names a rival, seen on the server and then opened
		Computer *comp = world->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( company->name ) );
		std::string note;
		Data *file = NULL;
		while ( !file ) {
			company->hinted = false;
			file = NewFile ( comp );
			FileTexts::Mark ( file, comp );
			if ( FileTexts::Hint ( file, note ) != FileTexts::RIVAL ) { file->Deleteme ( true ); file = NULL; }
		}
		std::vector <std::string> const rivals = Relations::Rivals ( company );
		int before = 0, after = 0;
		for ( size_t i = 0; i < rivals.size (); ++i ) if ( Relations::Knows ( company->name, rivals [i] ) ) ++before;
		file->SetEncryption ( 1 );
		FileTexts::Opened ( file );
		for ( size_t i = 0; i < rivals.size (); ++i ) if ( Relations::Knows ( company->name, rivals [i] ) ) --after;
		file->SetEncryption ( 0 );
		FileTexts::Opened ( file );
		for ( size_t i = 0; i < rivals.size (); ++i ) if ( Relations::Knows ( company->name, rivals [i] ) ) ++after;
		bool const named = note.find ( rivals [0] ) != std::string::npos || note.find ( rivals [1] ) != std::string::npos;
		printf ( "Driver: check clients read %d %d, names a rival %s\n", before, after, named ? "yes" : "no" );
		file->Deleteme ( true );
	}
	else if ( strcmp ( step, "known" ) == 0 ) printf ( "Driver: check clients known %d\n", Relations::Knows ( company->name, Relations::Rivals ( company ) [0] ) );
	else if ( strcmp ( step, "long" ) == 0 ) {						// The longest name there can be
		std::string const name ( 60, 'W' );
		Company *other = new Company ();
		other->SetName ( name.c_str () );
		other->SetTYPE ( COMPANYTYPE_COMMERCIAL );
		world->CreateCompany ( other );
		other->SetNeighbours ( companies [1]->name + std::string ( ";" ) + companies [2]->name, companies [3]->name + std::string ( ";" ) + companies [4]->name );
		Forget ();
		other->SetOpinion ( 70 );
	}
	else if ( strcmp ( step, "page" ) == 0 ) {						// Of the company, on its public server
		std::vector <std::string> const partners = Relations::Partners ( company ), rivals = Relations::Rivals ( company );
		Computer *comp = world->GetComputer ( NameGenerator::GeneratePublicAccessServerName ( company->name ) );
		Go ( comp->ip );
		for ( size_t i = 0; i < comp->screens.size (); ++i )
			if ( comp->screens.valid (i) && comp->screens.get (i)->GetOBJECTID () == OID_GENERICSCREEN && ( (GenericScreen *) comp->screens.get (i) )->SCREEN_TYPE == SCREEN_COMPANYINFO )
				game->GetInterface ()->GetRemoteInterface ()->RunScreen ( (int) i, comp );
		printf ( "Driver: check clients page %s;%s;%s;%s\n", partners [0].c_str (), partners [1].c_str (), rivals [0].c_str (), rivals [1].c_str () );
	}

}

// ============================================================================
// Striking back

static void Hours ( int hours )
{

	game->GetWorld ()->date.AdvanceHour ( hours );
	game->GetWorld ()->plotgenerator.relations.Update ();
	game->GetWorld ()->plotgenerator.affairs.Update ();

}

static bool Announce ( Company *company, int kind )				// At once, instead of waiting for their turn
{

	Affairs &affairs = game->GetWorld ()->plotgenerator.affairs;
	affairs.CallOff ();
	affairs.Clear ();
	return affairs.Begin ( kind, company->name );

}

static int Refusing ()												// Companies that hire nobody whose name is on a list
{

	Relations const &relations = game->GetWorld ()->plotgenerator.relations;
	std::vector <Company *> const companies = Companies ();
	int count = 0;
	for ( size_t i = 0; i < companies.size (); ++i ) if ( relations.Blacklisted ( companies [i] ) && Relations::Refuses ( companies [i] ) ) ++count;
	return count;

}

static void Strikes ( char const *step )
{

	World *world = game->GetWorld ();
	if ( world->plotgenerator.rival.State () == Rival::ACTIVE ) world->plotgenerator.rival.Change ( 100 );		// Takes no money against a friend
	Relations &relations = world->plotgenerator.relations;
	std::vector <Company *> const companies = Companies ();
	Company *company = companies [0];
	Computer *server = world->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( company->name ) );
	std::string const file = Relations::ListName ();

	if ( strcmp ( step, "letter" ) == 0 ) {							// After a break-in, a lost job and one at a partner's
		for ( int i = 0; i < 3; ++i ) {
			Forget ();
			Company *victim = i < 2 ? company : Named ( Relations::Partners ( company ) [0] );
			world->date.AdvanceDay ( 20 );
			victim->SetOpinion ( -45 );
			company->SetOpinion ( -45 );
			Me ()->rating.SetUplinkRating ( 4 );
			if ( i == 1 ) Relations::Failed ( TestMission ( company, MISSION_DESTROYFILE ) );
			else Relations::Discovered ( world->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( victim->name ) ) );
			if ( i == 2 ) victim->SetOpinion ( 0 );
			size_t const mails = Me ()->messages.size ();
			Announce ( company, Affairs::BLACKLIST );
			Hours ( 1 );
			Message const *last = Me ()->messages.get ( Me ()->messages.size () - 1 );
			printf ( "Driver: check strikes letter %d;%s;%s;%s;%s;%s\n", (int) ( Me ()->messages.size () - mails ), company->name, victim->name, last->from, last->GetSubject (), OneLine ( last->GetBody () ).c_str () );
			Hours ( 22 );
			int const before = Refusing ();
			Hours ( 2 );
			printf ( "Driver: check strikes list %d then %d, file %s\n", before, Refusing (), server->databank.ContainsData ( file.c_str () ) ? "yes" : "no" );
			DeleteFile ( server, file.c_str () );
			Hours ( 1 );
		}
	}
	else if ( strcmp ( step, "beginner" ) == 0 ) {
		Forget ();
		company->SetOpinion ( -80 );
		Me ()->rating.SetUplinkRating ( 3 );
		size_t const mails = Me ()->messages.size ();
		for ( int day = 0; day < 30; ++day ) Hours ( 24 );
		printf ( "Driver: check strikes beginner %d mails, %d strikes\n", (int) ( Me ()->messages.size () - mails ), (int) relations.Strikes ().size () );
	}
	else if ( strcmp ( step, "calm" ) == 0 ) {						// Somebody works for them in the last hours
		Forget ();
		Me ()->rating.SetUplinkRating ( 8 );
		company->SetOpinion ( -55 );
		Announce ( company, Affairs::BLACKLIST );
		Hours ( 1 );
		company->SetOpinion ( -45 );
		Hours ( 30 );
		printf ( "Driver: check strikes calm %d\n", (int) relations.Blacklists ().size () );
	}
	else if ( strcmp ( step, "list" ) == 0 ) {						// Who is on it, and what it means
		Forget ();
		Company *partner = Named ( Relations::Partners ( company ) [0] );
		partner->SetOpinion ( 60 );
		relations.Strike ( company, Relations::STRIKE_BLACKLIST );
		std::vector <std::string> const names = relations.Blacklists ().find ( company->name )->second.names;
		std::vector <std::string> const partners = Relations::Partners ( company );
		int wrong = 0;
		for ( size_t i = 0; i < names.size (); ++i ) {
			bool good = Has ( partners, names [i].c_str () );
			for ( size_t j = 0; j < partners.size (); ++j ) good = good || Has ( Relations::Partners ( Named ( partners [j] ) ), names [i].c_str () );
			if ( !good || names [i] == company->name || !Relations::Refuses ( Named ( names [i] ) ) ) ++wrong;
		}
		printf ( "Driver: check strikes on %d names, %d wrong, partner %s, saved %d, file %s\n", (int) names.size (), wrong,
				 Relations::Word ( Relations::Level ( partner ) ), partner->opinion, server->databank.ContainsData ( file.c_str () ) ? "yes" : "no" );
	}
	else if ( strcmp ( step, "delete" ) == 0 ) {
		DeleteFile ( server, file.c_str () );
		Hours ( 0 );
		Company *partner = Named ( Relations::Partners ( company ) [0] );
		printf ( "Driver: check strikes deleted %d refuse, partner %s\n", Refusing (), Relations::Word ( Relations::Level ( partner ) ) );
	}
	else if ( strcmp ( step, "wait" ) == 0 ) {						// 9 days, then two more
		for ( int i = 0; i < 2; ++i ) {
			Hours ( i ? 48 : 216 );
			printf ( "Driver: check strikes after %d days: %d refuse, file %s\n", i ? 11 : 9, Refusing (), server->databank.ContainsData ( file.c_str () ) ? "yes" : "no" );
		}
	}
	else if ( strcmp ( step, "gone" ) == 0 ) {						// The company is no more
		world->companies.erase ( company->name );
		Hours ( 1 );
		printf ( "Driver: check strikes gone %d refuse\n", Refusing () );
		world->companies.insert ( company->name, company );			// The game itself never removes one, and draws from their computers
	}
	else if ( strcmp ( step, "plan" ) == 0 ) {						// To be saved: a list, and somebody else who has written
		Forget ();
		Me ()->rating.SetUplinkRating ( 8 );
		relations.Strike ( companies [1], Relations::STRIKE_BLACKLIST );
		world->date.AdvanceDay ( 8 );
		company->SetOpinion ( -80 );
		Hours ( 0 );
		Announce ( company, Affairs::BLACKLIST );
		printf ( "Driver: check strikes planned %d refuse\n", Refusing () );
	}
	else if ( strcmp ( step, "show" ) == 0 ) printf ( "Driver: check strikes show %d refuse, %d lists\n", Refusing (), (int) relations.Blacklists ().size () );
	else if ( strcmp ( step, "day" ) == 0 ) Hours ( 25 );

}

// ============================================================================
// Reputation and private offers

static Company *WithCharacter ( int character )
{

	std::vector <Company *> const companies = Companies ();
	for ( size_t i = 0; i < companies.size (); ++i ) if ( Relations::Character ( companies [i] ) == character ) return companies [i];
	return NULL;

}

static void Reply ( char const *to, char const *subject )			// As the mail program does it
{

	Message *answer = new Message ();
	answer->SetTo ( to );
	answer->SetFrom ( "PLAYER" );
	answer->SetSubject ( "Re" );
	answer->SetBody ( ( std::string ( "OK.\n\n----------\n" ) + subject ).c_str () );
	game->GetWorld ()->plotgenerator.offers.PlayerWrites ( answer );
	answer->Deleteme ( true );

}

static void ReputationCheck ( char const *step )
{

	World *world = game->GetWorld ();
	Offers &offers = world->plotgenerator.offers;
	int const number = strchr ( step, ':' ) ? atoi ( strchr ( step, ':' ) + 1 ) : 0;

	if ( strcmp ( step, "shares" ) == 0 ) {
		std::vector <Company *> const companies = Companies ();
		int good = 0, bad = 0;
		for ( size_t i = 0; i < companies.size (); ++i ) {
			if ( Relations::Character ( companies [i] ) > 0 ) ++good;
			if ( Relations::Character ( companies [i] ) < 0 ) ++bad;
		}
		printf ( "Driver: check reputation shares %d %d of %d\n", good, bad, (int) companies.size () );
	}
	else if ( strncmp ( step, "points:", 7 ) == 0 ) {				// Ruthless, neither, honourable: percent more, or no
		Forget ();
		Points ( number );
		printf ( "Driver: check reputation points %d:", number );
		for ( int i = -1; i <= 1; ++i ) {
			Company *company = WithCharacter ( i );
			if ( Relations::Refuses ( company ) ) printf ( " no" );
			else printf ( " %d", Relations::Bonus ( company ) );
		}
		int open = 0;
		for ( int i = 0; i < 1000; ++i ) if ( !Relations::Refuses ( Relations::Client () ) ) ++open;
		printf ( ", open %d\n", open );
	}
	else if ( strcmp ( step, "together" ) == 0 ) {					// Of a company that trusts the player as well
		Forget ();
		Points ( 100 );
		WithCharacter ( 1 )->SetOpinion ( 60 );
		printf ( "Driver: check reputation together %d\n", Relations::Bonus ( WithCharacter ( 1 ) ) );
	}
	else if ( strncmp ( step, "page:", 5 ) == 0 ) {
		Computer *comp = world->GetComputer ( NameGenerator::GeneratePublicAccessServerName ( WithCharacter ( number )->name ) );
		Go ( comp->ip );
		for ( size_t i = 0; i < comp->screens.size (); ++i )
			if ( comp->screens.valid (i) && comp->screens.get (i)->GetOBJECTID () == OID_GENERICSCREEN && ( (GenericScreen *) comp->screens.get (i) )->SCREEN_TYPE == SCREEN_COMPANYINFO )
				game->GetInterface ()->GetRemoteInterface ()->RunScreen ( (int) i, comp );
	}
	else if ( strncmp ( step, "offers:", 7 ) == 0 ) {				// 30 of them, all accepted
		Forget ();
		Points ( number );
		Me ()->rating.SetUplinkRating ( 8 );
		while ( !offers.Waiting ().empty () ) { world->date.AdvanceDay ( 6 ); offers.Update (); }
		for ( int i = 0; i < 30; ++i ) {
			if ( !offers.Send () ) { printf ( "Driver: check offers none\n" ); break; }
			std::string const from = LastMail ()->from, subject = LastMail ()->GetSubject (), company = offers.Waiting ();
			int const kind = offers.Kind ();
			size_t const list = Uplink ()->missions.size (), mine = Me ()->missions.size ();
			Reply ( from.c_str (), subject.c_str () );
			bool const got = Me ()->missions.size () == mine + 1;
			Mission *mission = got ? Me ()->missions.get ( mine ) : NULL;
			int const base = got ? mission->maxpayment * 100 / mission->payment : 0;
			printf ( "Driver: check offers job %d %d %d;%s;%s;%s;%s\n", kind, got ? mission->TYPE : -1, Relations::Character ( Named ( company ) ), got && PageSays ( mission ) && base >= 105 && base <= 115 ? "paid" : "wrong",
					 Uplink ()->missions.size () == list ? "same" : "changed", got && mission->race == Mission::RACE_NEVER ? "never" : "race", LastMail ()->GetSubject () );
			if ( got ) Me ()->missions.remove ( mine );
		}
	}
	else if ( strcmp ( step, "quarter" ) == 0 ) {					// The payment of a job, and of the same one for a private client
		Mission *mission = TestMission ( WithCharacter ( 1 ), MISSION_DESTROYFILE );
		mission->SetPayment ( 4000, 4400 );
		Relations::Pay ( mission, BONUS_MAX );
		printf ( "Driver: check offers quarter %d %d\n", mission->payment, mission->maxpayment );
		mission->Deleteme ( true );
	}
	else if ( strncmp ( step, "quiet:", 6 ) == 0 ) {				// 40 days, with a rating of 3 or with these points
		Points ( number ? number : 200 );
		Me ()->rating.SetUplinkRating ( number ? 8 : 3 );
		size_t const mails = Me ()->messages.size ();
		for ( int i = 0; i < 40; ++i ) { world->date.AdvanceDay ( 1 ); offers.Update (); }
		printf ( "Driver: check offers quiet %d\n", (int) ( Me ()->messages.size () - mails ) );
	}
	else if ( strcmp ( step, "rhythm" ) == 0 ) {					// 100 days
		Points ( 200 );
		Me ()->rating.SetUplinkRating ( 8 );
		size_t const mails = Me ()->messages.size ();
		for ( int i = 0; i < 100; ++i ) { world->date.AdvanceDay ( 1 ); offers.Update (); }
		printf ( "Driver: check offers rhythm %d\n", (int) ( Me ()->messages.size () - mails ) );
	}
	else if ( strcmp ( step, "answers" ) == 0 ) {					// Twice, and six days late
		Points ( 200 );
		Me ()->rating.SetUplinkRating ( 8 );
		for ( int late = 0; late < 2; ++late ) {
			while ( !offers.Waiting ().empty () ) { world->date.AdvanceDay ( 6 ); offers.Update (); }
			while ( !offers.Send () ) ;
			Message *offer = LastMail ();
			std::string const from = offer->from;
			if ( late ) { world->date.AdvanceDay ( 6 ); }
			for ( int i = 0; i < 2 - late; ++i ) {
				size_t const mine = Me ()->missions.size ();
				Reply ( from.c_str (), offer->GetSubject () );
				printf ( "Driver: check offers answer %s: %d jobs, %s\n", late ? "late" : i ? "second" : "first", (int) ( Me ()->missions.size () - mine ), LastMail ()->GetSubject () );
			}
		}
	}
	else if ( strcmp ( step, "leave" ) == 0 ) {						// One to be answered after loading
		Points ( 200 );
		Me ()->rating.SetUplinkRating ( 8 );
		while ( !offers.Waiting ().empty () ) { world->date.AdvanceDay ( 6 ); offers.Update (); }
		while ( !offers.Send () ) ;
	}
	else if ( strcmp ( step, "take" ) == 0 ) {
		size_t const mine = Me ()->missions.size ();
		std::string from, subject;
		for ( size_t i = 0; i < Me ()->messages.size (); ++i )
			if ( strcmp ( Me ()->messages.get (i)->GetSubject (), "Private offer" ) == 0 ) { from = Me ()->messages.get (i)->from; subject = "Private offer"; }
		Reply ( from.c_str (), subject.c_str () );
		printf ( "Driver: check offers taken %d jobs, %s\n", (int) ( Me ()->missions.size () - mine ), LastMail ()->GetSubject () );
	}

}

// ============================================================================
static void RivalDays ( int days )									// Only what the rival does
{

	for ( int i = 0; i < days; ++i ) {
		game->GetWorld ()->date.AdvanceDay ( 1 );
		TheRival ().Update ();
	}

}

static std::string RivalState ()
{

	static char const *const states [] = { "none", "active", "injail", "gone" };
	static char const *const attitudes [] = { "enemy", "competitor", "ally" };
	char text [64];
	UplinkSnprintf ( text, sizeof ( text ), "%s %s %d", states [TheRival ().State ()], attitudes [TheRival ().Attitude ()], TheRival ().Points () );
	return text;

}

static void Arrest ( bool in )										// As the page of the criminal database does it
{

	ArrestEvent *event = new ArrestEvent ();
	event->SetName ( TheRival ().Get ()->name );
	event->SetReason ( in ? "breaking parole after 2 previous convictions" : "falsely accused" );
	event->Run ();
	event->Deleteme ( true );

}

static void RivalCheck ( char const *step )
{

	World *world = game->GetWorld ();
	Rival &rival = TheRival ();
	int const number = strchr ( step, ':' ) ? atoi ( strchr ( step, ':' ) + 1 ) : 0;
	CompanyUplink *uplink = Uplink ();

	if ( rival.State () == Rival::NONE && strcmp ( step, "appear" ) != 0 && strcmp ( step, "show" ) != 0 ) {
		Me ()->rating.SetUplinkRating ( 4 );
		rival.Update ();
	}

	if ( strcmp ( step, "appear" ) == 0 ) {
		Me ()->rating.SetUplinkRating ( 3 );
		size_t const mails = Me ()->messages.size ();
		RivalDays ( 5 );
		int const before = (int) ( Me ()->messages.size () - mails );
		Me ()->rating.SetUplinkRating ( 4 );
		RivalDays ( 2 );
		Agent const *agent = rival.Get ();
		printf ( "Driver: check rival appear %d mails, then %d;%s;%d;%s;%d;%s;%s\n", before, (int) ( Me ()->messages.size () - mails ), agent->handle, agent->rating.uplinkrating,
				 agent->istargetable ? "target" : "none", agent->photoindex, LastMail ()->from, LastMail ()->GetSubject () );
	}
	else if ( strcmp ( step, "rating" ) == 0 ) {
		Me ()->rating.SetUplinkRating ( 8 );
		int const before = rival.Get ()->rating.uplinkrating;
		RivalDays ( 6 );
		int const soon = rival.Get ()->rating.uplinkrating;
		RivalDays ( 24 );
		int const later = rival.Get ()->rating.uplinkrating;
		RivalDays ( 200 );
		printf ( "Driver: check rival rating %d %d %d %d\n", before, soon, later, rival.Get ()->rating.uplinkrating );
	}
	else if ( strcmp ( step, "ranking" ) == 0 ) {
		Computer *comp = world->GetComputer ( "Uplink Internal Services System" );
		Go ( comp->ip );
		for ( size_t i = 0; i < comp->screens.size (); ++i )
			if ( comp->screens.valid (i) && comp->screens.get (i)->GetOBJECTID () == OID_GENERICSCREEN && ( (GenericScreen *) comp->screens.get (i) )->SCREEN_TYPE == SCREEN_RANKINGSCREEN )
				game->GetInterface ()->GetRemoteInterface ()->RunScreen ( (int) i, comp );
		bool found = false;
		for ( int i = 0; i < 11 && !found; ++i ) {
			char name [64] = "ranking_rivalrank";
			if ( i < 10 ) { UplinkSnprintf ( name, sizeof ( name ), "ranking_name %d", i ); }
			EclButton *button = EclGetButton ( name );
			if ( button && Speaks ( button->caption, rival.Handle () ) ) found = true;
		}
		printf ( "Driver: check rival ranking %s\n", found ? "yes" : "no" );
	}
	else if ( strncmp ( step, "sixty:", 6 ) == 0 ) {				// 60 days of the whole world, with them (1) or while they are in jail (0)
		Me ()->rating.SetUplinkRating ( 8 );
		rival.Change ( -50 );										// An enemy never asks for help, and so stays out of jail
		RivalDays ( 30 );
		if ( !number ) rival.Get ()->SetStatus ( PERSON_STATUS_INJAIL );
		int took = 0, young = 0, together = 0;
		double sum = 0;
		std::string last;
		for ( int day = 0; day < 60; ++day ) {
			if ( !number ) rival.Arrested ( false );
			Day ();
			int now = 0;
			for ( size_t i = 0; i < uplink->missions.size (); ++i ) {
				Mission *mission = uplink->missions.get (i);
				if ( mission->takenby.empty () ) continue;
				++now;
				if ( last == mission->GetDetails () + std::string ( mission->description ) ) continue;
				last = mission->GetDetails () + std::string ( mission->description );
				++took;
				if ( world->date.DaysSince ( mission->createdate ) < RIVAL_JOB_AGE ) ++young;
			}
			if ( now > 1 ) ++together;
			sum += uplink->missions.size ();
		}
		printf ( "Driver: check rival sixty %d: %d taken, %d too young, %d together, %d jobs\n", number, took, young, together, (int) ( sum / 60 ) );
	}
	else if ( strcmp ( step, "take" ) == 0 ) {						// The only job of the list
		Forget ();
		Mission *mission = NULL;
		do {
			while ( uplink->missions.size () > 0 ) uplink->RemoveMission ( 0 );
			mission = MissionGenerator::GenerateTierMission ( 1 );
		} while ( !mission );
		Me ()->rating.SetUplinkRating ( 12 );
		mission->SetMinRating ( 1 );
		mission->SetAcceptRating ( 1 );
		ShowList ();
	}
	else if ( strcmp ( step, "taken" ) == 0 ) {						// Now it is a week old
		Date old;
		old.SetDate ( &(world->date) );
		old.AdvanceDay ( -8 );
		uplink->missions.get ( 0 )->SetCreateDate ( &old );
		printf ( "Driver: check rival took %s;%s\n", rival.TakeJob () ? "yes" : "no", rival.Handle ().c_str () );
	}
	else if ( strcmp ( step, "later" ) == 0 ) {						// Is it still there, and after a day?
		int const before = (int) uplink->missions.size () - SatelliteJobs::Offered ();
		world->date.AdvanceDay ( 1 );
		world->date.AdvanceHour ( 1 );
		rival.Update ();
		printf ( "Driver: check rival later %d then %d, %d mine\n", before, (int) uplink->missions.size () - SatelliteJobs::Offered (), (int) Me ()->missions.size () );
	}
	else if ( strcmp ( step, "notes" ) == 0 ) {						// On 20 servers
		std::vector <Computer *> const servers = Servers ();
		std::vector <std::string> clients;
		for ( size_t i = 0; i < uplink->missions.size (); ++i ) clients.push_back ( uplink->missions.get (i)->employer );
		std::string const title = "note_" + rival.Handle ();
		for ( int i = 0; i < 20; ++i ) {
			rival.PlaceNote ( servers [i] );
			Data *file = servers [i]->databank.get ( title.c_str () );
			std::string note;
			std::string const text = FileTexts::Read ( file );
			FileTexts::Hint ( file, note );
			int named = 0;
			for ( size_t j = 0; j < clients.size (); ++j )
				if ( clients [j] != servers [i]->companyname && text.find ( clients [j] ) != std::string::npos &&
					 text.find ( clients [j] + " has something nice" ) == std::string::npos ) ++named;			// Where a prototype is says nothing about jobs
			printf ( "Driver: check rival note %s;%s;%d;%s\n", rival.Handle ().c_str (), OneLine ( text ).c_str (), named, OneLine ( note ).c_str () );
		}
		int lie = 0;
		for ( int i = 0; i < 20; ++i ) if ( servers [i]->databank.ContainsData ( title.c_str () ) ) ++lie;
		printf ( "Driver: check rival lying %d\n", lie );
	}
	else if ( strcmp ( step, "chance" ) == 0 ) {					// 1000 accepted jobs, each on another computer
		std::vector <Computer *> const servers = Servers ();
		std::string const title = "note_" + rival.Handle ();
		int found = 0;
		for ( int i = 0; i < 1000; ++i ) {
			Computer *comp = servers [i % servers.size ()];
			DeleteFile ( comp, title.c_str () );
			Mission *mission = TestMission ( Companies () [0], MISSION_DESTROYFILE );
			mission->SetCompletion ( comp->ip, "nothing", NULL, NULL, NULL );
			rival.Accepted ( mission );
			if ( comp->databank.ContainsData ( title.c_str () ) ) ++found;
			mission->Deleteme ( true );
		}
		printf ( "Driver: check rival chance %d of 1000\n", found );
	}
	else if ( strcmp ( step, "safe" ) == 0 ) {						// 500 draws of each kind, and the story that kills agents
		std::string const name = rival.Get ()->name;
		int person = 0, agent = 0, record = 0, mission = 0;
		for ( int i = 0; i < 500; ++i ) {
			if ( name == WorldGenerator::GetRandomPerson ()->name ) ++person;
			if ( name == WorldGenerator::GetRandomAgent ()->name ) ++agent;
		}
		char const *const banks [] = { IP_GLOBALCRIMINALDATABASE, IP_SOCIALSECURITYDATABASE, IP_ACADEMICDATABASE };
		for ( int i = 0; i < 3; ++i ) {
			Computer *comp = At ( banks [i] );
			int there = 0;
			for ( size_t j = 0; j < comp->recordbank.records.size (); ++j )
				if ( comp->recordbank.records.valid (j) && comp->recordbank.records.get (j)->getName () && name == comp->recordbank.records.get (j)->getName () ) ++there;
			if ( there != 1 ) printf ( "Driver: check rival has %d records on %s\n", there, comp->name );
			char const *const query [] = { "Convictions = None", "Personal Status ! Deceased", "University = None" };
			for ( int j = 0; j < 3000; ++j ) {
				Record *found = comp->recordbank.GetRandomRecord ( query [i] );
				if ( found && name == found->getName () ) ++record;
			}
		}
		for ( int i = 0; i < 300; ++i ) {
			Mission *job = JobOf ( NULL, i % 10 + 1 );
			if ( Speaks ( job->GetFullDetails (), name ) || name == job->completionB || name == job->completionC || name == job->completionA ) {
				++mission;
				printf ( "Driver: check rival named %s;%d;%s;%s;%s;%s\n", name.c_str (), job->TYPE, OneLine ( job->GetFullDetails () ).c_str (), job->completionA ? job->completionA : "",
						 job->completionB ? job->completionB : "", job->completionC ? job->completionC : "" );
			}
			job->Deleteme ( true );
		}
		for ( int i = 0; i < 8; ++i ) ScriptLibrary::RunScript ( 72 );
		printf ( "Driver: check rival safe %d %d %d %d, %s\n", person, agent, record, mission, rival.Get ()->GetStatus () == PERSON_STATUS_NONE ? "alive" : "dead" );
	}
	else if ( strcmp ( step, "accounts" ) == 0 ) {					// 3000 draws from each bank that has theirs
		std::string const name = rival.Get ()->name;
		int banks = 0, drawn = 0;
		DArray <Computer *> *all = world->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i ) {
			if ( !all->valid (i) || all->get (i)->GetOBJECTID () != OID_BANKCOMPUTER ) continue;
			BankComputer *bank = (BankComputer *) all->get (i);
			if ( !bank->GetAccountWithName ( name.c_str () ) ) continue;
			++banks;
			for ( int j = 0; j < 3000; ++j ) if ( name == bank->GetRandomAccount ()->name ) ++drawn;
		}
		delete all;
		printf ( "Driver: check rival accounts %s, drawn %d\n", banks ? "some" : "none", drawn );
	}
	else if ( strcmp ( step, "arrest" ) == 0 ) {					// Twice by the player
		std::string const first = rival.Get ()->name;
		Arrest ( true );
		printf ( "Driver: check rival arrested %s, %s\n", RivalState ().c_str (), rival.Get ()->GetStatus () == PERSON_STATUS_INJAIL ? "behind bars" : "free" );
		Mission *job = TestMission ( Companies () [0], MISSION_FREEAGENT );
		job->SetCompletion ( first.c_str (), NULL, NULL, NULL, NULL );
		Me ()->GiveMission ( job );
		int const score = Me ()->rating.uplinkscore;
		RivalDays ( 29 );
		printf ( "Driver: check rival after 29 days %s\n", RivalState ().c_str () );
		RivalDays ( 2 );
		printf ( "Driver: check rival after 31 days %s, %s, %s\n", RivalState ().c_str (), rival.Get ()->GetStatus () == PERSON_STATUS_NONE ? "free" : "behind bars", LastMail ()->GetSubject () );
		int jobs = 0, failed = 0;									// Nobody can free them any more
		for ( size_t i = 0; i < Me ()->missions.size (); ++i ) if ( Me ()->missions.get (i)->TYPE == MISSION_FREEAGENT ) ++jobs;
		for ( size_t i = 0; i < uplink->missions.size (); ++i )
			if ( uplink->missions.get (i)->TYPE == MISSION_FREEAGENT && uplink->missions.get (i)->completionA && first == uplink->missions.get (i)->completionA ) ++jobs;
		for ( size_t i = 0; i < Me ()->messages.size (); ++i ) if ( strcmp ( Me ()->messages.get (i)->GetSubject (), "Mission FAILED" ) == 0 ) ++failed;
		printf ( "Driver: check rival job to free them %d left, %d failed, %d points\n", jobs, failed, Me ()->rating.uplinkscore - score );
		size_t const mails = Me ()->messages.size ();
		Arrest ( true );
		RivalDays ( 59 );
		printf ( "Driver: check rival second time %s, %d mails\n", RivalState ().c_str (), (int) ( Me ()->messages.size () - mails ) );
		RivalDays ( 3 );
		printf ( "Driver: check rival somebody new %s, %s\n", RivalState ().c_str (), first == rival.Get ()->name ? "the same" : "another name" );
	}
	else if ( strcmp ( step, "jail" ) == 0 ) {						// They ask, and somebody opens the door
		RivalDays ( 38 );
		int const before = rival.State ();
		RivalDays ( 4 );
		Mission *job = NULL;
		for ( size_t i = 0; i < uplink->missions.size (); ++i )
			if ( uplink->missions.get (i)->TYPE == MISSION_FREEAGENT && strcmp ( uplink->missions.get (i)->completionA, rival.Get ()->name ) == 0 ) job = uplink->missions.get (i);
		printf ( "Driver: check rival asks %s, %s, %s;%s\n", before == Rival::ACTIVE ? "active before" : "too early", RivalState ().c_str (), job ? "a job" : "no job", OneLine ( LastMail ()->GetBody () ).c_str () );
		( (CriminalRecord *) RecordGenerator::GetCriminal ( rival.Get ()->name ) )->setConviction ( "None" );
		Arrest ( false );
		rival.Update ();
		Message *report = new Message ();
		report->SetTo ( job->contact );
		report->SetFrom ( "PLAYER" );
		report->SetSubject ( "Done" );
		report->SetBody ( "Done" );
		bool const done = MissionGenerator::IsMissionComplete ( job, Me (), report );
		report->Deleteme ( true );
		printf ( "Driver: check rival freed %s, job %s\n", RivalState ().c_str (), done ? "done" : "open" );
	}
	else if ( strncmp ( step, "log:", 4 ) == 0 ) {					// Deleted by this version, or left alone (0)
		rival.AskForLog ();
		std::string const text = LastMail ()->GetBody ();
		size_t const at = text.find ( "\n\n", 0 );
		std::string rest = text.substr ( at + 2 );
		rest = rest.substr ( rest.find ( '\n' ) + 1 );
		std::string const ip = rest.substr ( 0, rest.find ( '\n' ) );
		Computer *comp = At ( ip.c_str () );
		int logs = 0;
		for ( size_t i = 0; comp && i < comp->logbank.logs.size (); ++i )
			if ( comp->logbank.logs.valid (i) && comp->logbank.logs.get (i)->TYPE != LOG_TYPE_DELETED && strcmp ( comp->logbank.logs.get (i)->fromname, rival.Get ()->name ) == 0 ) ++logs;
		int const before = rival.Points ();
		RivalDays ( 1 );
		if ( number ) {
			for ( size_t i = 0; i < comp->logbank.logs.size (); ++i ) {
				if ( !comp->logbank.logs.valid (i) || strcmp ( comp->logbank.logs.get (i)->fromname, rival.Get ()->name ) != 0 ) continue;
				AccessLog *blank = new AccessLog ();
				blank->SetProperties ( &(comp->logbank.logs.get (i)->date), number < 3 ? "Unknown" : IP_INTERNIC, number < 3 ? rival.Get ()->name : " ", LOG_NOTSUSPICIOUS, number < 3 ? LOG_TYPE_DELETED : LOG_TYPE_TEXT );
				comp->logbank.AddLog ( blank, i );
			}
			rival.Update ();
		}
		else RivalDays ( 11 );
		std::string subject = LastMail ()->GetSubject ();
		for ( size_t i = Me ()->messages.size (); i-- > 0 && i + 4 > Me ()->messages.size (); )			// A friend may have written about something else since
			if ( strcmp ( Me ()->messages.get (i)->GetSubject (), number ? "Clean" : "Never mind" ) == 0 ) { subject = Me ()->messages.get (i)->GetSubject (); break; }
		printf ( "Driver: check rival log %d: %d logs, %d more, %s\n", number, logs, rival.Points () - before, subject.c_str () );
	}
	else if ( strcmp ( step, "never" ) == 0 ) {						// An enemy asks for nothing
		rival.Change ( -100 );
		rival.Change ( -100 );
		RivalDays ( 120 );
		printf ( "Driver: check rival never %s\n", RivalState ().c_str () );
	}
	else if ( strcmp ( step, "write" ) == 0 ) {
		for ( int i = 0; i < 4; ++i ) {
			Message *mail = new Message ();
			mail->SetTo ( rival.Address ().c_str () );
			mail->SetFrom ( "PLAYER" );
			mail->SetSubject ( "Hello" );
			mail->SetBody ( "How are you?" );
			mail->Send ();
			world->GetPerson ( "Clair Patterson" )->Update ();
			printf ( "Driver: check rival answers %s\n", OneLine ( LastMail ()->GetBody () ).c_str () );
		}
	}
	else if ( strcmp ( step, "prepare" ) == 0 ) {					// For the saved game: in jail, with notes, a changed attitude and a job of theirs
		RivalDays ( 6 );
		rival.PlaceNote ( Servers () [0] );
		rival.Change ( 17 );
		rival.AskForLog ();
	}
	else if ( strcmp ( step, "show" ) == 0 ) {
		DataFormat data;
		rival.Save ( &data );
		printf ( "Driver: check rival show %s, %s\n", RivalState ().c_str (), OneLine ( data.getData ( "rival" ) ).c_str () );
	}

}

// ============================================================================
// Races with the rival

static char const BET [] = "I bet I am faster";

static void Answer ( char const *subject )
{

	Message *answer = new Message ();
	answer->SetTo ( TheRival ().Address ().c_str () );
	answer->SetFrom ( "PLAYER" );
	answer->SetSubject ( "Re" );
	answer->SetBody ( ( std::string ( "OK.\n\n----------\n" ) + subject ).c_str () );
	TheRival ().PlayerWrites ( answer );
	answer->Deleteme ( true );

}

static void RaceCheck ( char const *step )
{

	static char const *const races [] = { "none", "offered", "running", "never" };
	World *world = game->GetWorld ();
	Rival &rival = TheRival ();
	int const number = strchr ( step, ':' ) ? atoi ( strchr ( step, ':' ) + 1 ) : 0;
	std::vector <Company *> const companies = Companies ();

	if ( strcmp ( step, "show" ) != 0 && rival.State () == Rival::NONE ) {
		Me ()->rating.SetUplinkRating ( 8 );
		rival.Update ();
	}

	if ( strcmp ( step, "chance" ) == 0 ) {							// 2000 accepted jobs, one at a time
		int offered = 0;
		for ( int i = 0; i < 2000; ++i ) {
			if ( Accept ( i % 2 ? MISSION_STEALFILE : MISSION_DESTROYFILE )->race == Mission::RACE_OFFERED ) ++offered;
			Drop ();
		}
		printf ( "Driver: check race chance %d of 2000\n", offered );
	}
	else if ( strcmp ( step, "kinds" ) == 0 ) {
		printf ( "Driver: check race kinds" );
		for ( int i = 0; i < 10; ++i ) {
			Mission *mission = Accept ( i == 1 ? MISSION_DESTROYFILE : i == 2 ? MISSION_CHANGEDATA : MISSION_STEALFILE );
			mission->SetRace ( i == 6 ? Mission::RACE_NEVER : Mission::RACE_NONE );
			if ( i == 3 ) mission->paymentmethod = MISSIONPAYMENT_HALFATSTART;
			if ( i == 4 ) mission->paymentmethod = MISSIONPAYMENT_ALLATSTART;
			if ( i == 5 ) mission->SetCompletion ( IP_INTERNIC, "nothing", NULL, NULL, "CONTRACT 1 3 500 Nobody" );
			if ( i == 7 ) {
				Date soon;
				soon.SetDate ( &(world->date) );
				soon.AdvanceHour ( 71 );
				mission->SetDueDate ( &soon );
			}
			if ( i == 8 ) mission->SetEmployer ( "ARC" );
			if ( i == 9 ) mission->SetBonus ( 25 );
			printf ( " %s", Rival::CanRace ( mission ) ? "yes" : "no" );
			Drop ();
		}
		printf ( "\n" );
	}
	else if ( strcmp ( step, "ignore" ) == 0 ) {
		Mission *mission = Accept ();
		int const hours = HoursLeft ( mission ), balance = Me ()->GetBalance (), points = rival.Points ();
		rival.Offer ( mission );
		printf ( "Driver: check race offer %s;%s\n", LastMail ()->GetSubject (), OneLine ( LastMail ()->GetBody () ).c_str () );
		int const later = HoursLeft ( mission );
		Finish ( mission );
		printf ( "Driver: check race ignored %d hours less, %d credits, %d points\n", hours - later, Me ()->GetBalance () - balance, rival.Points () - points );
		Drop ();
	}
	else if ( strncmp ( step, "win:", 4 ) == 0 ) {					// With so many percent before it
		Mission *mission = Accept ();
		Relations::Pay ( mission, number );
		int const balance = Me ()->GetBalance (), points = rival.Points ();
		rival.Offer ( mission );
		Answer ( BET );
		int const hours = HoursLeft ( mission );
		std::string const letter = LastMail ()->GetSubject ();
		Answer ( BET );
		bool const same = hours == HoursLeft ( mission );
		Finish ( mission );
		int const paid = Me ()->GetBalance () - balance, more = rival.Points () - points;
		std::string end = LastMail ()->GetSubject ();				// By chance the client writes as well
		for ( size_t i = Me ()->messages.size (); i-- > 0 && i + 5 > Me ()->messages.size (); )
			if ( strcmp ( Me ()->messages.get (i)->GetSubject (), "You were faster" ) == 0 ) { end = "You were faster"; break; }
		Drop ();
		Answer ( BET );
		printf ( "Driver: check race win %d;%d hours;%s;%s;%d credits;%d points;%s;%s, %d more\n", number, hours, letter.c_str (), same ? "same" : "changed", paid, more, end.c_str (),
				 LastMail ()->GetSubject (), Me ()->GetBalance () - balance - paid );
	}
	else if ( strcmp ( step, "haggle" ) == 0 ) {					// The same extra after negotiating
		Mission *mission = Accept ();
		int const before = Rival::Extra ( mission );
		mission->SetPayment ( mission->maxpayment, mission->maxpayment );
		printf ( "Driver: check race haggle %d %d\n", before, Rival::Extra ( mission ) );
		Drop ();
	}
	else if ( strcmp ( step, "lose" ) == 0 ) {
		while ( Me ()->missions.size () > 0 ) Drop ();
		Forget ();
		companies [0]->SetOpinion ( 30 );
		Mission *mission = Accept ();
		rival.Offer ( mission );
		Answer ( BET );
		int const balance = Me ()->GetBalance (), score = Me ()->rating.uplinkscore, neuromancer = Me ()->rating.neuromancerscore, points = rival.Points ();
		world->date.AdvanceHour ( HoursLeft ( mission ) - 1 );
		Me ()->CheckMissionDueDates ();
		int const before = (int) Me ()->missions.size ();
		world->date.AdvanceHour ( 2 );
		Me ()->CheckMissionDueDates ();
		printf ( "Driver: check race lose %d then %d missions, %d credits, %d %d rating, %d opinion, %d points, %s\n", before, (int) Me ()->missions.size (), Me ()->GetBalance () - balance,
				 Me ()->rating.uplinkscore - score, Me ()->rating.neuromancerscore - neuromancer, companies [0]->opinion, rival.Points () - points, LastMail ()->GetSubject () );
	}
	else if ( strcmp ( step, "late" ) == 0 ) {						// 71 hours are left
		Mission *mission = Accept ();
		rival.Offer ( mission );
		world->date.AdvanceHour ( HoursLeft ( mission ) - 71 );
		int const hours = HoursLeft ( mission );
		Answer ( BET );
		printf ( "Driver: check race late %s, %d hours less, %s\n", races [mission->race], hours - HoursLeft ( mission ), LastMail ()->GetSubject () );
		Drop ();
	}
	else if ( strcmp ( step, "visited" ) == 0 ) {					// The player has been there before the answer
		for ( int i = 0; i < 2; ++i ) {
			Mission *mission = Accept ();
			mission->SetCompletion ( OpenServer ()->ip, "nothing", NULL, NULL, NULL );
			rival.Offer ( mission );
			int const hours = HoursLeft ( mission );
			Go ( i ? mission->completionA : IP_INTERNIC );
			Leave ();
			Answer ( BET );
			printf ( "Driver: check race visited %s;%s;%d hours less\n", LastMail ()->GetSubject (), races [mission->race], i ? hours - HoursLeft ( mission ) : 0 );
			Drop ();
		}
	}
	else if ( strcmp ( step, "jail" ) == 0 ) {
		Mission *mission = Accept ();
		int const hours = HoursLeft ( mission );
		rival.Offer ( mission );
		Answer ( BET );
		int const race = HoursLeft ( mission );
		Arrest ( true );
		printf ( "Driver: check race jail %s, %s, %d hours less\n", race < hours ? "shorter" : "the same", races [mission->race], hours - HoursLeft ( mission ) );
		Drop ();
		RivalDays ( 31 );
	}
	else if ( strcmp ( step, "bounty" ) == 0 ) {
		rival.Change ( -rival.Points () );
		world->date.AdvanceDay ( 15 );
		world->plotgenerator.relations.Strike ( companies [1], Relations::STRIKE_BOUNTY );
		int const lists = (int) world->plotgenerator.relations.Blacklists ().size ();
		std::string const other = races [Accept ( MISSION_CHANGEDATA )->race];
		Drop ();
		Mission *mission = Accept ();
		printf ( "Driver: check race bounty %d lists, %s, then %s, %s;%s;%s\n", lists, other.c_str (), races [mission->race], HoursLeft ( mission ) <= 72 ? "shorter" : "the same",
				 companies [1]->name, OneLine ( LastMail ()->GetBody () ).c_str () );
		Drop ();
		rival.Bounty ( companies [1] );
		int forced = 0;
		for ( int i = 0; i < 13; ++i ) {
			world->date.AdvanceDay ( 1 );
			if ( Accept ()->race == Mission::RACE_RUNNING ) ++forced;
			Drop ();
		}
		world->date.AdvanceDay ( 1 );
		printf ( "Driver: check race again %d then %s\n", forced, races [Accept ()->race] );
		Drop ();
		world->date.AdvanceDay ( 15 );
		rival.Change ( 100 );
		world->plotgenerator.relations.Strike ( companies [2], Relations::STRIKE_BOUNTY );
		printf ( "Driver: check race friend %d lists, %s\n", (int) world->plotgenerator.relations.Blacklists ().size (), LastMail ()->GetSubject () );
		rival.Change ( -rival.Points () );
	}
	else if ( strcmp ( step, "letters" ) == 0 ) {					// What a hostile company announces
		int bounties = 0, lists = 0;
		std::string text;
		Forget ();
		rival.Update ();											// They ask for help once, and that takes a month
		RivalDays ( 62 );
		for ( int i = 0; i < 40; ++i ) {
			world->date.AdvanceDay ( 15 );
			Accept ();
			Drop ();
			companies [0]->SetOpinion ( -80 );
			Announce ( companies [0], i % 2 ? Affairs::BOUNTY : Affairs::BLACKLIST );
			std::string const body = LastMail ()->GetBody ();
			if ( Speaks ( body.c_str (), "Agent " + rival.Handle () ) ) { ++bounties; text = body; }
			else if ( Speaks ( body.c_str (), "get a list" ) ) ++lists;
			Hours ( 25 );
		}
		Forget ();
		printf ( "Driver: check race letters %d %d;%s\n", bounties, lists, OneLine ( text ).c_str () );
	}
	else if ( strcmp ( step, "enemy" ) == 0 ) {						// 201 days, a job on each
		rival.Change ( -200 );
		rival.Update ();
		int forced = 0, talks = 0, nearest = 1000, last = -1000;
		std::string text;
		for ( int day = 0; day < 201; ++day ) {
			Forget ();
			RivalDays ( 1 );
			bool const race = rival.CanAct ( Affairs::RACE ) && talks > forced;
			if ( race || rival.CanAct ( Affairs::TALK ) ) rival.Act ( race ? Affairs::RACE : Affairs::TALK );
			for ( size_t i = 0; i < companies.size (); ++i ) if ( companies [i]->opinion == -10 ) { ++talks; text = std::string ( companies [i]->name ) + ";" + LastMail ()->GetBody (); }
			if ( Accept ()->race == Mission::RACE_RUNNING ) {
				++forced;
				nearest = std::min ( nearest, day - last );
				last = day;
			}
			Drop ();
		}
		printf ( "Driver: check race enemy %d races, %d talks, %d days;%s\n", forced, talks, nearest, OneLine ( text ).c_str () );
	}
	else if ( strcmp ( step, "ally" ) == 0 ) {						// 500 jobs, then 35 days
		rival.Change ( 100 );
		int races = 0;
		for ( int i = 0; i < 500; ++i ) {
			if ( Accept ()->race != Mission::RACE_NONE ) ++races;
			Drop ();
		}
		CompanyUplink *uplink = Uplink ();
		int before = 0, after = 0;
		for ( size_t i = 0; i < uplink->missions.size (); ++i ) before += uplink->missions.get (i)->bonus;
		companies [0]->SetOpinion ( -80 );
		for ( int day = 0; day < 35; ++day ) {
			size_t const mails = Me ()->messages.size ();
			RivalDays ( 1 );
			if ( Me ()->messages.size () > mails ) printf ( "Driver: check race tip %d;%s;%s\n", day, LastMail ()->GetSubject (), OneLine ( LastMail ()->GetBody () ).c_str () );
		}
		for ( size_t i = 0; i < uplink->missions.size (); ++i ) after += uplink->missions.get (i)->bonus;
		printf ( "Driver: check race ally %d races;%s;%d percent\n", races, companies [0]->name, after - before );
	}
	else if ( strcmp ( step, "orphan" ) == 0 ) {					// The target of a job in the list is no more
		Mission *mission = NULL;
		while ( !mission ) mission = MissionGenerator::GenerateTierMission ( 1 );
		world->computers.erase ( At ( mission->completionA )->name );
		int const difficulty = mission->difficulty;
		MissionGenerator::UpdateMissions ();
		printf ( "Driver: check race orphan %s\n", mission->difficulty == difficulty ? "as before" : "changed" );
	}
	else if ( strcmp ( step, "running" ) == 0 ) {					// To be saved, and for the panel
		while ( Me ()->missions.size () > 0 ) Drop ();
		Mission *mission = Accept ();
		rival.Offer ( mission );
		Answer ( BET );
		rival.Bounty ( companies [1] );
	}
	else if ( strcmp ( step, "show" ) == 0 ) {
		DataFormat data;
		rival.Save ( &data );
		std::string const text = data.getData ( "rival" );
		for ( size_t i = 0; i < Me ()->missions.size (); ++i )
			if ( Me ()->missions.get (i)->race != Mission::RACE_NONE )
				printf ( "Driver: check race show %s;%s;%d;%s\n", races [Me ()->missions.get (i)->race], Me ()->missions.get (i)->GetDueDate ()->GetLongString (), Me ()->missions.get (i)->bonus,
						 OneLine ( text ).c_str () );
	}

}

// ============================================================================
// Prototypes

static Prototypes &Things ()
{

	return game->GetWorld ()->plotgenerator.prototypes;

}

static std::vector <std::string> Placed ()
{

	std::vector <std::string> titles;
	for ( int i = 0; i < Prototypes::Count (); ++i ) if ( !Things ().Where ( Prototypes::Get (i).title ).empty () ) titles.push_back ( Prototypes::Get (i).title );
	return titles;

}

static void LookDays ( int days )
{

	for ( int i = 0; i < days; ++i ) {
		game->GetWorld ()->date.AdvanceDay ( 1 );
		Things ().Look ();
	}

}

static std::string Caption ( UplinkTask *task, char const *part )	// Of a tool with a window
{

	char name [64];
	UplinkSnprintf ( name, sizeof ( name ), "%s %d 0", part, SvbLookupPID ( task ) );
	EclButton *button = EclGetButton ( name );
	return button ? button->caption : "";

}

static int OpenedLog ( Computer *comp )								// Where it says that the player came
{

	for ( size_t i = comp->logbank.logs.size (); i-- > 0; )
		if ( comp->logbank.logs.valid (i) && comp->logbank.logs.get (i)->TYPE == LOG_TYPE_CONNECTIONOPENED ) return (int) i;
	return -1;

}

static int TraceJobs ()
{

	int count = 0;
	for ( size_t i = 0; i < Uplink ()->missions.size (); ++i )
		if ( Uplink ()->missions.get (i)->TYPE == MISSION_TRACEUSER && strcmp ( Uplink ()->missions.get (i)->completionC, "PLAYER" ) == 0 ) ++count;
	return count;

}

static int const LOCKS [] = { OID_PASSWORDSCREEN, OID_USERIDSCREEN, OID_CYPHERSCREEN, OID_GENERICSCREEN, OID_RETINASCREEN, OID_TOKENSCREEN, OID_VDPINSCREEN, OID_VSECSCREEN };
static char const *const LOCKNAMES [] = { "password", "userid", "cypher", "voice", "retina", "token", "vdpin", "vsec" };

static Computer *WithLock ( int kind, int &page )					// Somewhere in the world, with a monitor if possible
{

	Computer *found = NULL;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		Computer *comp = all->valid (i) ? all->get (i) : NULL;
		if ( !comp || !comp->isrunning || !comp->isexternallyopen || comp->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME || comp->security.IsRunning_AccessControl () || PlotGenerator::IsPlotCompany ( comp->companyname ) || ( found && !comp->security.IsRunning_Monitor () ) ) continue;
		for ( size_t j = 0; j < comp->screens.size (); ++j ) {
			ComputerScreen *screen = comp->screens.valid (j) ? comp->screens.get (j) : NULL;
			if ( !screen || screen->GetOBJECTID () != LOCKS [kind] || !SkeletonKey::IsLock ( screen ) ) continue;
			if ( kind == 1 && ( comp->TYPE != COMPUTER_TYPE_INTERNALSERVICESMACHINE || !comp->isexternallyopen || Routes::Limit ( comp ) || comp->security.IsRunning_Gateway () ) ) continue;
			found = comp;
			page = (int) j;
			break;
		}
		if ( found && found->security.IsRunning_Monitor () ) break;
	}
	delete all;
	return found;

}

static void PrototypeCheck ( char const *step )
{

	World *world = game->GetWorld ();
	int const number = strchr ( step, ':' ) ? atoi ( strchr ( step, ':' ) + 1 ) : 0;
	DataBank *memory = &(Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank);

	if ( strncmp ( step, "days:", 5 ) == 0 ) {						// 120 days with this rating
		Me ()->rating.SetUplinkRating ( number );
		TheRival ().Update ();
		int most = 0;
		std::map <std::string, std::string> last;
		for ( int day = 0; day < 120; ++day ) {
			LookDays ( 1 );
			std::vector <std::string> const titles = Placed ();
			most = std::max ( most, (int) titles.size () );
			for ( size_t i = 0; i < titles.size (); ++i ) {
				std::string const ip = Things ().Where ( titles [i].c_str () );
				if ( last [titles [i]] == ip ) continue;
				last [titles [i]] = ip;
				Computer *comp = At ( ip.c_str () );
				Data const *file = comp->databank.get ( titles [i].c_str () );
				bool const rival = strcmp ( TheRival ().Get ()->localhost, comp->ip ) == 0;
				printf ( "Driver: check prototype home %s;%d;%s;%d;%d;%s;%s\n", titles [i].c_str (), Prototypes::Get ( titles [i].c_str () )->minrating,
						 rival ? "rival" : comp->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE ? "internal" : comp->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME ? "mainframe" : "other",
						 rival ? 0 : world->GetCompany ( comp->companyname )->size, file ? file->encrypted : -1, comp->companyname, comp->security.IsRunning_AccessControl () ? "acl" : "open" );
				if ( comp->databank.OnlyOrdinary () ) comp->databank.Forget ();		// Nobody was there for a long time
			}
			for ( size_t i = 0; i < titles.size () && day % 10 == 9; ++i ) DeleteFile ( At ( Things ().Where ( titles [i].c_str () ).c_str () ), titles [i].c_str () );
		}
		printf ( "Driver: check prototype most %d\n", most );
	}
	else if ( strcmp ( step, "shops" ) == 0 ) {
		int sold = 0;
		for ( int i = 0; i < Prototypes::Count (); ++i ) {
			for ( int j = 0; j < NUM_STARTINGSOFTWAREUPGRADES; ++j ) if ( strcmp ( SOFTWARE_UPGRADES [j].name, Prototypes::Get (i).title ) == 0 ) ++sold;
			for ( int j = 0; j < Sources::NumPrograms (); ++j ) if ( strcmp ( Sources::GetProgram (j)->title, Prototypes::Get (i).title ) == 0 ) ++sold;
		}
		printf ( "Driver: check prototype shops %d of %d\n", sold, Prototypes::Count () );
	}
	else if ( strcmp ( step, "lose" ) == 0 ) {						// Found, kept, and lost with the gateway
		Me ()->rating.SetUplinkRating ( 4 );
		LookDays ( 1 );
		if ( Things ().Where ( "Night_Shift" ).empty () ) { printf ( "Driver: check prototype is nowhere\n" ); return; }
		Computer *home = At ( Things ().Where ( "Night_Shift" ).c_str () );
		memory->insert ( Program ( "Night_Shift", 2 ) );
		LookDays ( 1 );
		int const there = home->databank.ContainsData ( "Night_Shift" );
		LookDays ( 90 );
		int const kept = (int) Placed ().size ();
		for ( size_t i = 0; i < memory->GetDataSize (); ++i )
			if ( memory->GetDataFile (i) && strcmp ( memory->GetDataFile (i)->title, "Night_Shift" ) == 0 ) memory->RemoveDataFile (i);
		LookDays ( 60 );
		int const early = (int) Placed ().size ();
		LookDays ( 2 );
		printf ( "Driver: check prototype lose %d there, %d while kept, %d after 59 days, %d after 61\n", there, kept, early, (int) Placed ().size () );
	}
	else if ( strcmp ( step, "gone" ) == 0 ) {						// The computer is no more
		Me ()->rating.SetUplinkRating ( 4 );
		LookDays ( 70 );
		std::string const before = Things ().Where ( "Night_Shift" );
		world->computers.erase ( At ( before.c_str () )->name );
		LookDays ( 1 );
		std::string const after = Things ().Where ( "Night_Shift" );
		printf ( "Driver: check prototype gone %s\n", after.empty () ? "nowhere" : after == before ? "the same" : "another" );
	}
	else if ( strcmp ( step, "hints" ) == 0 ) {
		Me ()->rating.SetUplinkRating ( 8 );
		TheRival ().Update ();
		LookDays ( 70 );
		std::string title, where;
		int wrong = 0;
		for ( int i = 0; i < 100; ++i )
			if ( !Things ().Hint ( title, where ) || At ( Things ().Where ( title.c_str () ).c_str () )->companyname != where ) ++wrong;
		printf ( "Driver: check prototype hint %s;%s;%d wrong\n", title.c_str (), where.c_str (), wrong );

		Company *client = Companies () [0];									// Jobs for somebody who trusts, and for somebody who does not
		for ( int level = 0; level < 2; ++level ) {
			int told = 0;
			std::string text;
			for ( int i = 0; i < 200; ++i ) {
				client->SetOpinion ( level ? 80 : 0 );
				Mission *mission = TestMission ( client, MISSION_DESTROYFILE );
				size_t const mails = Me ()->messages.size ();
				Relations::Done ( mission );
				if ( Me ()->messages.size () > mails ) { ++told; text = LastMail ()->GetBody (); }
				mission->Deleteme ( true );
			}
			printf ( "Driver: check prototype told %d;%s\n", told, OneLine ( text ).c_str () );
		}

		std::string const note = "note_" + TheRival ().Handle ();				// Of the rival
		std::vector <Computer *> const servers = Servers ();
		int notes = 0;
		std::string text, copy;
		for ( int i = 0; i < 100; ++i ) {
			Computer *comp = servers [i % servers.size ()];
			DeleteFile ( comp, note.c_str () );
			TheRival ().PlaceNote ( comp );
			std::string line;
			if ( FileTexts::Hint ( comp->databank.get ( note.c_str () ), line ) == FileTexts::PROTOTYPE ) { ++notes; copy = line; text = FileTexts::Read ( comp->databank.get ( note.c_str () ) ); }
			DeleteFile ( comp, note.c_str () );
		}
		printf ( "Driver: check prototype note %d;%s;%s\n", notes, OneLine ( text ).c_str (), OneLine ( copy ).c_str () );

		int files = 0;
		for ( int i = 0; i < 800; ++i ) {
			Computer *comp = servers [i % servers.size ()];
			world->GetCompany ( comp->companyname )->hinted = false;
			Data *file = NewFile ( comp );
			FileTexts::Mark ( file, comp );
			std::string line;
			if ( FileTexts::Hint ( file, line ) == FileTexts::PROTOTYPE ) { ++files; copy = line; text = FileTexts::Read ( file ); }
			file->Deleteme ( true );
		}
		printf ( "Driver: check prototype file %d;%s;%s\n", files, OneLine ( text ).c_str (), OneLine ( copy ).c_str () );

		RivalDays ( 62 );													// They ask for help first
		TheRival ().Change ( 200 );
		RivalDays ( 34 );
		for ( size_t i = Me ()->messages.size (); i-- > 0; )
			if ( strcmp ( Me ()->messages.get (i)->GetSubject (), "You did not hear this from me" ) == 0 ) { printf ( "Driver: check prototype ally %s\n", OneLine ( Me ()->messages.get (i)->GetBody () ).c_str () ); break; }
	}
	else if ( strcmp ( step, "gonerival" ) == 0 ) {				// Their computer after the second arrest
		Me ()->rating.SetUplinkRating ( 8 );
		TheRival ().Update ();
		LookDays ( 1 );
		Computer *comp = At ( TheRival ().Get ()->localhost );
		int const before = comp->security.NumRunningSystems ();
		Arrest ( true );
		int const between = comp->security.NumRunningSystems ();
		RivalDays ( 31 );
		Arrest ( true );
		int held = 0;
		for ( int i = 0; i < Prototypes::Count (); ++i ) if ( comp->databank.ContainsData ( Prototypes::Get (i).title ) ) ++held;
		printf ( "Driver: check prototype guard %d %d %d, %d there, %s\n", before > 0, between > 0, comp->security.NumRunningSystems (), held, strstr ( LastMail ()->GetBody (), comp->ip ) ? "address in the mail" : "no address" );
	}
	else if ( strncmp ( step, "admin:", 6 ) == 0 ) {				// A visit during which somebody would come
		Go ( OpenServer ()->ip );
		Surprises &surprises = world->plotgenerator.surprises;
		surprises.loggedin = false;
		surprises.Watch ();
		surprises.Hurry ();
		surprises.Update ();
		printf ( "Driver: check prototype admin %d %s\n", number, surprises.loggedin ? "comes" : "stays away" );
	}
	else if ( strcmp ( step, "leave" ) == 0 ) Leave ();
	else if ( strcmp ( step, "decrypt" ) == 0 ) {
		for ( size_t i = 0; i < memory->GetSize (); ++i )
			if ( memory->get (i) && strcmp ( memory->get (i)->title, "Magpie" ) == 0 ) { Task ( "Decrypter" )->SetTarget ( memory, "hud_memory", (int) i ); break; }
	}
	else if ( strcmp ( step, "mine" ) == 0 ) {						// What the player has brought home
		Data const *file = memory->get ( "Magpie" );
		printf ( "Driver: check prototype mine %s, encrypted %d\n", file ? file->title : "nothing", file ? file->encrypted : 0 );
	}
	else if ( strncmp ( step, "magpie:", 7 ) == 0 ) {				// With room for so many of five files
		Computer *comp = OpenServer ();
		comp->security.RemoveAllSystems ();
		Empty ( comp );
		for ( int i = 0; i < 5; ++i ) {
			char title [16];
			UplinkSnprintf ( title, sizeof ( title ), "Loot%d-%d", number, i );
			comp->databank.insert ( Program ( title, 2 ) );
		}
		while ( memory->FindValidPlacement ( (size_t) 1 ) != (size_t) -1 ) memory->insert ( Program ( "Ballast", 1 ) );
		memory->setSize ( memory->GetSize () + 2 * number );
		Go ( comp->ip );
		UplinkTask *magpie = Task ( "Magpie" );
		magpie->SetTarget ( &comp->databank, "fileserverscreen_file 0", 0 );
		int ticks = 0;
		while ( ticks < 100000 && Caption ( magpie, "magpie_file" ).compare ( 0, 4, "Loot" ) == 0 ) { magpie->Tick ( 1 ); ++ticks; }
		int there = 0;
		for ( size_t i = 0; i < memory->GetDataSize (); ++i ) if ( memory->GetDataFile (i) && strncmp ( memory->GetDataFile (i)->title, "Loot", 4 ) == 0 ) ++there;
		printf ( "Driver: check prototype magpie %d: %s;%d there;%d ticks;%d ticks\n", number, Caption ( magpie, "magpie_file" ).c_str (), there, ticks,
				 5 * (int) ( TICKSREQUIRED_COPY * 2.0f / Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->GetBandwidth () / 2 ) );
		Leave ();
	}
	else if ( strcmp ( step, "ear" ) == 0 ) {						// Who has ordered the only job of the list, and against whom
		Company *client = NULL, *target = NULL;
		while ( !Relations::Ordinary ( client ) || !Relations::Ordinary ( target ) ) {
			while ( Uplink ()->missions.size () > 0 ) Uplink ()->RemoveMission ( 0 );
			Mission const *mission = MissionGenerator::GenerateTierMission ( 1 );
			if ( !mission ) continue;
			client = Named ( mission->employer );
			target = Named ( At ( mission->completionA )->companyname );
		}
		ShowList ();
		client->SetOpinion ( 60 );
		target->SetOpinion ( -80 );
		printf ( "Driver: check prototype ear %s;%s\n", client->name, target->name );
	}
	else if ( strcmp ( step, "visit" ) == 0 ) {					// A Magpie at a company with the three usual guards
		Me ()->rating.SetUplinkRating ( 5 );
		Computer *home = NULL;
		std::vector <Computer *> const servers = Servers ();
		for ( size_t i = 0; i < servers.size () && !home; ++i ) {
			Security const &guards = servers [i]->security;
			bool good = servers [i]->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE && servers [i]->isexternallyopen && !Routes::Limit ( servers [i] ) && guards.NumSystems () == 3;
			for ( int j = 0; j < 3 && good; ++j )
				good = guards.GetSystem (j)->TYPE == ( j == 0 ? SECURITY_TYPE_MONITOR : j == 1 ? SECURITY_TYPE_PROXY : SECURITY_TYPE_FIREWALL ) && guards.GetSystem (j)->level <= 3;
			if ( good ) home = servers [i];
		}
		if ( home ) {
			Empty ( home );
			Data *file = Program ( "Magpie", Prototypes::Get ( "Magpie" )->size );
			file->SetEncryption ( Prototypes::Encryption ( *Prototypes::Get ( "Magpie" ) ) );
			home->databank.insert ( file );
			home->databank.insert ( Program ( "Something_else", 2 ) );
		}
		if ( !home ) { printf ( "Driver: check prototype has no home\n" ); return; }
		Route ( home, 12 );
		printf ( "Driver: check prototype visit %s, %d files\n", home->name, (int) home->databank.NumDataFiles () );
	}
	else if ( strcmp ( step, "blame" ) == 0 ) {					// A visit with a trail home, and the tool with the first of its logs
		Forget ();
		Computer *comp = OpenServer ();
		comp->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_LEGAL );
		comp->security.RemoveAllSystems ();
		comp->SetTraceSpeed ( 1000 );
		comp->logbank.empty ();
		AccessLog *text = new AccessLog ();
		text->SetProperties ( &(world->date), IP_INTERNIC, "PLAYER" );
		text->SetData1 ( "Accessed File" );
		comp->logbank.AddLog ( text );
		Go ( comp->ip );
		Me ()->GetConnection ()->BeginTrace ();
		Mimic *mimic = (Mimic *) Task ( "Mimic" );
		std::string const other = Relations::Partners ( Named ( comp->companyname ) ) [0];
		EclGetButton ( mimic->PartName ( "name" ).c_str () )->SetCaption ( other.substr ( 0, other.size () - 1 ).c_str () );
		mimic->SetTarget ( &(comp->logbank), "", 0 );
		printf ( "Driver: check prototype other log %s\n", Caption ( mimic, "mimic_status" ).c_str () );
		game->GetInterface ()->GetTaskManager ()->SetProgramTarget ( &(comp->logbank), "", OpenedLog ( comp ) );
		mimic->Tick ( 1 );
		printf ( "Driver: check prototype chosen %s;%s;%s\n", comp->companyname, other.c_str (), Caption ( mimic, "mimic_company" ).c_str () );
	}
	else if ( strcmp ( step, "marked" ) == 0 ) {					// And what the people there make of it
		Computer *comp = OpenServer ();
		LogBank &bank = comp->logbank;
		int marked = 0, logs = 0;
		std::string name;
		for ( size_t i = 0; i < bank.logs.size (); ++i ) if ( bank.logs.valid (i) ) { ++logs; if ( Mimic::Blamed ( bank.logs.get (i), name ) ) ++marked; }
		Mimic *mimic = (Mimic *) Task ( "Mimic" );
		mimic->SetTarget ( &bank, "", OpenedLog ( comp ) );
		printf ( "Driver: check prototype marked %d of %d;%s;%s\n", marked, logs, name.c_str (), Caption ( mimic, "mimic_status" ).c_str () );
		Leave ();													// While the trace is on its way
		Company *victim = Named ( comp->companyname );
		size_t const news = Uplink ()->news.size ();
		int const jobs = TraceJobs ();
		Notice ( comp );
		std::string headline;
		for ( size_t i = 0; i < Uplink ()->news.size (); ++i ) if ( Speaks ( Uplink ()->news.get (i)->headline, name ) ) headline = Uplink ()->news.get (i)->headline;
		printf ( "Driver: check prototype blamed %d opinion, %d %d news, %d jobs, %s;%s;%s\n", victim->opinion, Uplink ()->news.size () > news, (int) ( Uplink ()->news.size () - news ) > 1, TraceJobs () - jobs,
				 Relations::Knows ( victim->name, name ) ? "known" : "unknown", name.c_str (), headline.c_str () );
		for ( int i = 0; i < 2; ++i ) {
			Hours ( i ? 48 : 59 * 24 );
			printf ( "Driver: check prototype feud %s, %s\n", Has ( Relations::Rivals ( victim ), name.c_str () ) && Has ( Relations::Rivals ( Named ( name ) ), victim->name ) ? "rivals" : "no rivals",
					 Has ( Relations::Partners ( victim ), name.c_str () ) ? "partners" : "no partners" );
		}
		Computer *bank2 = NULL;										// A bank has no rivals, and tells it once as well
		DArray <Computer *> *all = world->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size () && !bank2; ++i ) if ( all->valid (i) && all->get (i)->TYPE == COMPUTER_TYPE_PUBLICBANKSERVER ) bank2 = all->get (i);
		delete all;
		bank2->logbank.empty ();
		for ( int i = 0; i < 3; ++i ) Visit ( bank2 );
		for ( size_t i = 0; i < bank2->logbank.logs.size (); ++i ) if ( bank2->logbank.logs.valid (i) ) bank2->logbank.logs.get (i)->SetData3 ( ( "MIMIC " + name ).c_str () );
		Notice ( bank2 );
		int accused = 0, visits = 0;
		for ( size_t i = 0; i < bank2->logbank.logs.size (); ++i )
			if ( bank2->logbank.logs.valid (i) && bank2->logbank.logs.get (i)->SUSPICIOUS == LOG_UNDERINVESTIGATION ) ++visits;
		for ( size_t i = 0; i < Uplink ()->news.size (); ++i )
			if ( Speaks ( Uplink ()->news.get (i)->headline, name + " accused" ) && strcmp ( Uplink ()->news.get (i)->data1, bank2->ip ) == 0 ) ++accused;
		printf ( "Driver: check prototype bank %s, %d news, %d rivals\n", visits > 1 ? "several logs" : "one log", accused, (int) Relations::Rivals ( Named ( bank2->companyname ) ).size () );
		Forget ();													// The same visit without the tool
		bank.empty ();
		int const before = TraceJobs ();
		Go ( comp->ip );
		Me ()->GetConnection ()->BeginTrace ();
		Leave ();
		Notice ( comp );
		printf ( "Driver: check prototype honest %d opinion, %d jobs\n", victim->opinion, TraceJobs () - before );
	}
	else if ( strcmp ( step, "freeze" ) == 0 ) {
		Computer *mainframe = NULL;
		std::vector <Computer *> const servers = Servers ();
		for ( size_t i = 0; i < servers.size () && !mainframe; ++i )
			if ( servers [i]->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME && servers [i]->tracespeed > 0 && servers [i]->traceaction > 0 && !servers [i]->security.IsRunning_AccessControl () ) mainframe = servers [i];
		Connection *connection = Me ()->GetConnection ();
		DeepFreeze *task = (DeepFreeze *) Task ( "Deep_Freeze" );
		for ( int i = 0; i < 4; ++i ) {											// Twice at each of them
			Computer *comp = i < 2 ? OpenServer () : mainframe;
			comp->SetIsExternallyOpen ( true );
			comp->SetRouteLimit ( 0 );
			int const speed = comp->tracespeed;
			Go ( comp->ip );
			connection->BeginTrace ();
			connection->traceprogress = 1;
			connection->nexttrace.SetDate ( &(world->date) );
			connection->nexttrace.AdvanceSecond ( 10 );
			task->Start ();
			task->Start ();
			int steps [3];
			for ( int j = 0; j < 3; ++j ) {										// After 25, 29 and 32 seconds
				world->date.AdvanceSecond ( j == 0 ? 25 : j == 1 ? 4 : 3 );
				Me ()->Update ();
				steps [j] = connection->traceprogress;
			}
			printf ( "Driver: check prototype freeze %s %d %d %d;%s\n", i < 2 ? "server" : "mainframe", steps [0], steps [1], steps [2], speed == comp->tracespeed ? "same speed" : "other speed" );
			Leave ();
		}
	}
	else if ( strcmp ( step, "frozen" ) == 0 ) {					// While somebody looks at the tracker
		Computer *comp = OpenServer ();
		comp->SetTraceSpeed ( 30 );
		Route ( comp, 8 );
		Me ()->GetConnection ()->BeginTrace ();
		Me ()->GetConnection ()->traceprogress = 1;
	}
	else if ( strcmp ( step, "freezenow" ) == 0 ) ( (DeepFreeze *) Task ( "Deep_Freeze" ) )->Start ();
	else if ( strncmp ( step, "locks", 5 ) == 0 ) {
		SkeletonKey *key = (SkeletonKey *) Task ( "Skeleton_Key" );
		RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
		for ( int i = 0; i < 8; ++i ) {
			int page = 0;
			Computer *comp = WithLock ( i, page );
			if ( !comp ) { printf ( "Driver: check prototype lock %s;nowhere\n", LOCKNAMES [i] ); continue; }
			comp->SetRouteLimit ( 0 );
			Go ( comp->ip );
			remote->RunScreen ( page, comp );
			ComputerScreen *next = comp->GetComputerScreen ( comp->GetComputerScreen ( page )->nextpage );
			remote->SetSecurity ( " ", 10 );
			Things ().keyuses = 0;
			key->Start ();
			printf ( "Driver: check prototype lock %s;%s;level %d;trace %d of %d;%d left;%s\n", LOCKNAMES [i], remote->GetComputerScreen () == next ? "open" : "closed", remote->security_level,
					 Me ()->GetConnection ()->TraceInProgress (), comp->traceaction > 0 && ( i == 1 || comp->security.IsRunning_Monitor () ), Things ().KeyUsesLeft (), comp->name );
			Leave ();
		}
		Go ( IP_INTERNIC );
		int const before = Things ().KeyUsesLeft ();
		key->Start ();
		printf ( "Driver: check prototype no lock %d\n", before - Things ().KeyUsesLeft () );
		Leave ();
	}
	else if ( strcmp ( step, "bank" ) == 0 ) {						// The login needs an account, and what comes after it shows this one
		BankComputer *bank = NULL;
		BankAccount *account = NULL;
		DArray <Computer *> *all = world->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size () && !account; ++i ) {
			if ( !all->valid (i) || all->get (i)->TYPE != COMPUTER_TYPE_PUBLICBANKSERVER ) continue;
			bank = (BankComputer *) all->get (i);
			DArray <BankAccount *> *accounts = bank->accounts.ConvertToDArray ();
			for ( size_t j = 0; j < accounts->size () && !account; ++j ) if ( accounts->valid (j) ) account = accounts->get (j);
			delete accounts;
		}
		delete all;
		SkeletonKey *key = (SkeletonKey *) Task ( "Skeleton_Key" );
		RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
		char number [16];
		UplinkSnprintf ( number, sizeof ( number ), "%d", account->accountnumber );
		bank->SetRouteLimit ( 0 );
		Go ( bank->ip );
		remote->RunScreen ( 2, bank );
		Things ().keyuses = 0;
		for ( int i = 0; i < 2; ++i ) {
			EclGetButton ( "useridscreen_name" )->SetCaption ( i ? number : "nobody" );
			key->Start ();
			printf ( "Driver: check prototype account %s, %d left, %s\n", remote->GetComputerScreen ()->GetOBJECTID () == OID_USERIDSCREEN ? "closed" : "open", Things ().KeyUsesLeft (),
					 strcmp ( remote->security_name, number ) == 0 ? "theirs" : "not theirs" );
		}
		remote->RunScreen ( 12, bank );
		remote->RunScreen ( 11, bank );
		printf ( "Driver: check prototype account shown\n" );
		Leave ();
	}
	else if ( strncmp ( step, "use:", 4 ) == 0 ) {					// Two copies in the memory, and so many uses
		Me ()->rating.SetUplinkRating ( 8 );
		memory->setSize ( memory->GetSize () + 12 );
		for ( int i = 0; i < 2; ++i ) memory->insert ( Program ( "Skeleton_Key", 5 ) );
		LookDays ( 1 );
		Things ().keyuses = 0;
		int page = 0;
		Computer *comp = WithLock ( 1, page );
		SkeletonKey *key = (SkeletonKey *) Task ( "Skeleton_Key" );
		for ( int i = 0; i < number; ++i ) {
			Go ( comp->ip );
			game->GetInterface ()->GetRemoteInterface ()->RunScreen ( page, comp );
			key->Start ();
			int there = 0;
			for ( size_t j = 0; j < memory->GetDataSize (); ++j ) if ( memory->GetDataFile (j) && strcmp ( memory->GetDataFile (j)->title, "Skeleton_Key" ) == 0 ) ++there;
			printf ( "Driver: check prototype use %d;%d left;%d copies\n", i + 1, Things ().KeyUsesLeft (), there );
			Leave ();
		}
		if ( number < 3 ) return;
		int day = 0;
		while ( Things ().KeyUsesLeft () == 0 && day < 400 ) { LookDays ( 1 ); ++day; for ( int i = 0; i < 5; ++i ) if ( day % 3 == 0 ) DeleteFile ( At ( Things ().Where ( Prototypes::Get (i).title ).c_str () ) ? At ( Things ().Where ( Prototypes::Get (i).title ).c_str () ) : comp, Prototypes::Get (i).title ); }
		printf ( "Driver: check prototype new key %s, %d uses\n", day >= 60 && day < 400 ? "later" : "at once or never", Things ().KeyUsesLeft () );
	}
	else if ( strcmp ( step, "oldkey" ) == 0 ) {					// One copy was put away before the key broke
		Me ()->rating.SetUplinkRating ( 8 );
		memory->setSize ( memory->GetSize () + 12 );
		SkeletonKey *key = (SkeletonKey *) Task ( "Skeleton_Key" );
		Data *stored = NULL;
		int page = 0;
		Computer *comp = WithLock ( 1, page );
		for ( int round = 0; round < 2; ++round ) {
			int day = 0;											// Until there is a key, the others have to make room
			while ( Things ().Where ( "Skeleton_Key" ).empty () && ++day < 600 ) {
				LookDays ( 1 );
				for ( int i = 0; day % 3 == 0 && i < 5; ++i ) DeleteFile ( At ( Things ().Where ( Prototypes::Get (i).title ).c_str () ), Prototypes::Get (i).title );
			}
			Computer *home = At ( Things ().Where ( "Skeleton_Key" ).c_str () );
			if ( !home ) { printf ( "Driver: check prototype oldkey nowhere\n" ); return; }
			Data *found = home->databank.get ( "Skeleton_Key" );
			if ( round == 0 ) stored = new Data ( found );
			else {
				Data *old = new Data ( stored );
				old->SetEncryption ( 0 );
				old->position = -1;
				memory->insert ( old );
				LookDays ( 1 );
				printf ( "Driver: check prototype oldkey new one %s\n", home->databank.ContainsData ( "Skeleton_Key" ) ? "stays" : "gone" );
			}
			Data *copy = new Data ( found );
			copy->SetEncryption ( 0 );
			copy->position = -1;
			memory->insert ( copy );
			for ( int i = round ? 0 : 1; i < ( round ? 2 : 4 ); ++i ) {
				key->SetVersion ( round && !i ? stored->version : copy->version );
				Go ( comp->ip );
				game->GetInterface ()->GetRemoteInterface ()->RunScreen ( page, comp );
				key->Start ();
				bool const closed = game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen () == comp->GetComputerScreen ( page );
				if ( round ) printf ( "Driver: check prototype oldkey %s %s, %d left\n", i ? "new" : "old", closed ? "closed" : "open", Things ().KeyUsesLeft () );
				Leave ();
			}
			LookDays ( 1 );
		}
	}
	else if ( strcmp ( step, "show" ) == 0 ) {
		DataFormat data;
		Things ().Save ( &data );
		printf ( "Driver: check prototype show %s\n", OneLine ( data.getData ( "prototypes" ) ).c_str () );
	}

}

// ============================================================================
// How different kinds of agents live for three times 60 days, with a job on every second one

static double paid, plain;											// Received, and the same without everything that 1.2 adds

static void DoJob ( Mission *mission )								// Without leaving logs
{

	int part, parts, bonus;
	char name [SIZE_COMPANY_NAME];
	double const base = mission->payment * 100.0 / ( 100 + mission->bonus );
	bool const contract = ContractGenerator::IsPart ( mission, part, parts, bonus, name, sizeof ( name ) );
	double const last = contract && part == parts ? bonus : 0;
	paid += mission->payment + last + ( mission->race == Mission::RACE_RUNNING ? Rival::Extra ( mission ) : 0 );
	plain += base + last;

	std::string const ip = mission->completionA ? mission->completionA : "", file = mission->TYPE == MISSION_STEALFILE && mission->completionB ? mission->completionB : "";
	std::string first;
	if ( At ( ip.c_str () ) ) {
		Route ( At ( ip.c_str () ), 10 );
		if ( Me ()->GetConnection ()->GetSize () > 2 ) first = Me ()->GetConnection ()->vlocations.get (1);
		LogBank *bank = &(At ( ip.c_str () )->logbank);
		for ( size_t i = 0; i < bank->logs.size (); ++i )
			if ( bank->logs.valid (i) && strcmp ( bank->logs.get (i)->fromname, "PLAYER" ) == 0 ) bank->logs.get (i)->SetSuspicious ( LOG_SUSPICIOUS );
	}

	if ( CanDo ( mission ) ) Work ( mission );
	bool open = false;
	for ( size_t i = 0; i < Me ()->missions.size (); ++i ) if ( Me ()->missions.get (i) == mission ) open = true;
	if ( open ) {														// Of a kind that nobody can do here
		Message *report = new Message ();
		report->SetTo ( mission->contact );
		report->SetFrom ( "PLAYER" );
		MissionGenerator::MissionCompleted ( mission, Me (), report );
		report->Deleteme ( true );
		for ( size_t i = 0; i < Me ()->missions.size (); ++i ) if ( Me ()->missions.get (i) == mission ) { Me ()->RemoveMission ( (int) i ); break; }
	}

	Leave ();
	if ( At ( ip.c_str () ) ) CleanLogs ( At ( ip.c_str () ), 4 );
	if ( At ( first.c_str () ) ) CleanLogs ( At ( first.c_str () ), 4 );
	if ( !file.empty () ) DeleteFile ( Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE ), file.c_str () );

}

static void Unlist ( Mission const *mission )
{

	for ( size_t i = 0; i < Uplink ()->missions.size (); ++i )
		if ( Uplink ()->missions.get (i) == mission ) { Uplink ()->RemoveMission ( (int) i ); return; }

}

static bool Possible ( Mission const *mission )
{

	return mission->takenby.empty () && mission->payment > 0 && mission->minuplinkrating <= Me ()->rating.uplinkrating &&
		   !Relations::Refuses ( game->GetWorld ()->GetCompany ( mission->employer ) );

}

static void Days ( char const *profile )
{

	bool const friends = strcmp ( profile, "friends" ) == 0, disliked = strcmp ( profile, "disliked" ) == 0;
	Offers &offers = game->GetWorld ()->plotgenerator.offers;
	Rival &rival = TheRival ();
	std::vector <Company *> const companies = Companies ();
	Me ()->rating.SetUplinkRating ( 6 );
	Forget ();

	for ( int period = 0; period < 3; ++period ) {
		paid = plain = 0;
		int jobs = 0, answered = 0, contracts = 0, races = 0, least = 100, refused = 0, lowest = 0;
		for ( int day = 0; day < 60; ++day ) {

			if ( Me ()->GetBalance () < 50000 ) Me ()->ChangeBalance ( 50000, "Savings" );
			if ( disliked ) for ( int i = 0; i < 5; ++i ) companies [i * companies.size () / 5]->SetOpinion ( -60 );

			if ( friends && !offers.Waiting ().empty () ) {
				for ( size_t i = Me ()->messages.size (); i-- > 0; ) {
					Message *mail = Me ()->messages.get (i);
					if ( strcmp ( mail->GetSubject (), "Private offer" ) != 0 ) continue;
					size_t const before = Me ()->missions.size ();
					std::string const from = mail->from;
					Reply ( from.c_str (), "Private offer" );
					if ( Me ()->missions.size () > before ) ++answered;
					break;
				}
			}
			for ( size_t i = Me ()->messages.size (); friends && i-- > 0; ) {							// Every contract as well
				Message *mail = Me ()->messages.get (i);
				std::string const subject = mail->GetSubject (), from = mail->from;
				if ( subject.compare ( 0, 16, "Contract offer: " ) != 0 ) continue;
				size_t const before = Me ()->missions.size ();
				Message *answer = new Message ();
				answer->SetTo ( from.c_str () );
				answer->SetFrom ( "PLAYER" );
				answer->SetSubject ( "Re" );
				answer->SetBody ( subject.c_str () );
				ContractGenerator::PlayerWrites ( answer );
				answer->Deleteme ( true );
				if ( Me ()->missions.size () > before ) ++contracts;
				break;
			}

			if ( day % 2 == 0 ) {
				Mission *mission = Me ()->missions.size () > 0 ? Me ()->missions.get (0) : NULL;		// Of a contract, or an offer
				if ( !mission ) {
					std::vector <Mission *> open;
					bool others = true;									// Kinds that nobody can really do here, only for want of something better
					for ( size_t i = 0; i < Uplink ()->missions.size (); ++i )
						if ( Possible ( Uplink ()->missions.get (i) ) && CanDo ( Uplink ()->missions.get (i) ) ) others = false;
					for ( size_t i = 0; i < Uplink ()->missions.size (); ++i ) {
						Mission *other = Uplink ()->missions.get (i);
						if ( !Possible ( other ) || ( !others && !CanDo ( other ) ) ) continue;
						if ( friends && !open.empty () && other->bonus != open [0]->bonus ) {
							if ( other->bonus < open [0]->bonus ) continue;
							open.clear ();
						}
						open.push_back ( other );
					}
					if ( !open.empty () ) {
						mission = open [NumberGenerator::RandomNumber ( (int) open.size () )];
						Unlist ( mission );
						Me ()->GiveMission ( mission );
					}
				}
				if ( mission ) {
					if ( friends && mission->race == Mission::RACE_OFFERED ) rival.Start ( mission );
					if ( mission->race == Mission::RACE_RUNNING ) ++races;
					DoJob ( mission );
					++jobs;
				}
			}
			Day ();

			int all = 0, open = 0;
			for ( size_t i = 0; i < Uplink ()->missions.size (); ++i ) {
				Company const *client = game->GetWorld ()->GetCompany ( Uplink ()->missions.get (i)->employer );
				++all;
				if ( !Relations::Refuses ( client ) ) ++open;
			}
			if ( all > 0 ) least = std::min ( least, 100 * open / all );
			refused += all - open;
			for ( size_t i = 0; i < companies.size (); ++i ) lowest = std::min ( lowest, companies [i]->opinion );
		}
		printf ( "Driver: check days %s %d jobs, %d percent, %d lowest, %d least open, %d refused, %d offers, %d contracts, %d races, %d mails\n", profile, jobs,
				 plain > 0 ? (int) ( 100 * paid / plain + 0.5 ) : 0, lowest, least, refused, answered, contracts, races, (int) Me ()->messages.size () );
	}

	// And one visit with all of its logs left

	Computer *target = OpenServer ( true );
	Company *owner = Named ( target->companyname );
	int const before = owner->opinion;
	Visit ( target );
	Notice ( target );
	printf ( "Driver: check careless %d, %s, before %d, ordinary %d, alert %d\n", owner->opinion - before, owner->name, before, Relations::Ordinary ( owner ), game->GetWorld ()->plotgenerator.alerts.On ( owner->name ) );

}

// The texts in the files of 20 jobs of the list

static void Texts ()
{

	int twice = 0, files = 0;
	for ( int agent = 0; agent < 15; ++agent ) {
		std::map <std::string, int> read;								// Which text, and in which job
		for ( int i = 0; i < 20; ++i ) {
			Mission *mission = JobOf ( NULL, agent % 5 + 4 );
			if ( !mission || ( mission->TYPE != MISSION_STEALFILE && mission->TYPE != MISSION_DESTROYFILE ) || !At ( mission->completionA ) ) continue;
			Me ()->GiveMission ( mission );
			Computer *target = At ( mission->completionA );
			for ( size_t j = 0; j < target->databank.GetDataSize (); ++j ) {
				Data *file = target->databank.GetDataFile (j);
				if ( !file || ( strcmp ( mission->completionB, "ALL" ) != 0 && strcmp ( mission->completionB, file->title ) != 0 ) ) continue;
				if ( file->contents && *file->contents ) continue;		// Another job has been here
				FileTexts::Mark ( file, target );
				FileTexts::Mark_ mark;
				if ( !FileTexts::Parse ( file, mark ) ) continue;
				if ( mark.hint != FileTexts::JOB ) continue;
				++files;
				std::string const text = mark.argument.substr ( 0, mark.argument.find ( ',' ) );
				if ( read.count ( text ) && read [text] != i ) ++twice;
				read [text] = i;
			}
			Me ()->RemoveMission ( Me ()->missions.size () - 1 );
		}
	}
	printf ( "Driver: check days texts %d files, %d again\n", files, twice );

}

static void Planting ()
{

	Me ()->rating.SetUplinkRating ( 6 );
	Computer *target = OpenServer ();
	Mission *mission = NULL;										// None against the client itself
	for ( size_t i = 0; i < 10 && !mission; ++i ) mission = MissionGenerator::Generate_PlantFile ( Companies () [i], target, 1 );
	Unlist ( mission );
	Me ()->GiveMission ( mission );
	MissionGenerator::SendFileToPlant ( mission, Me () );
	printf ( "Driver: check days planting %s\n", OneLine ( LastMail ()->GetBody () ).c_str () );

}

// ============================================================================
// For the owner's saved agents, after "check new agent": somebody of this rating whom the world knows

static void Tester ( int rating )
{

	World *world = game->GetWorld ();
	PlotGenerator &plot = world->plotgenerator;
	DataBank *memory = &(Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank);
	Me ()->rating.SetUplinkRating ( rating );
	if ( rating == 8 ) Points ( 100 );

	struct Extra { int rating; char const *title; int TYPE; int size; float version; };
	static Extra const extras [] = {
		{ 4, "File_Viewer", SOFTWARETYPE_FILEUTIL, 1, 1.0f }, { 4, "Decrypter", SOFTWARETYPE_FILEUTIL, 2, 3.0f },
		{ 6, "Decrypter", SOFTWARETYPE_FILEUTIL, 3, 5.0f }, { 8, "Decrypter", SOFTWARETYPE_FILEUTIL, 5, 7.0f },
		{ 8, "Long_Ear", SOFTWARETYPE_OTHER, 2, 1.0f }, { 8, "Deep_Freeze", SOFTWARETYPE_SECURITY, 4, 1.0f }
	};
	memory->setSize ( memory->GetSize () + 16 );
	for ( size_t i = 0; i < sizeof ( extras ) / sizeof ( extras [0] ); ++i ) {
		if ( extras [i].rating > rating || ( strcmp ( extras [i].title, "Decrypter" ) == 0 && extras [i].rating != rating ) ) continue;
		Data *file = new Data ();
		file->SetTitle ( extras [i].title );
		file->SetDetails ( DATATYPE_PROGRAM, extras [i].size, 0, 0, 0, extras [i].version, extras [i].TYPE );
		memory->insert ( file );
	}

	// Two who like them and one who does not, none of them related to the others

	std::vector <Company *> const companies = Companies ();
	std::vector <Company *> chosen;
	for ( size_t i = NumberGenerator::RandomNumber ( 20 ); i < companies.size () && chosen.size () < 3; i += 3 ) {
		if ( !At ( world->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( companies [i]->name ) )->ip ) || Relations::Refuses ( companies [i] ) ) continue;
		chosen.push_back ( companies [i] );
	}
	chosen [0]->SetOpinion ( 60 );
	chosen [1]->SetOpinion ( 35 );
	chosen [2]->SetOpinion ( -50 );
	Relations::Discovered ( world->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( chosen [2]->name ) ) );
	Relations::Learn ( chosen [0]->name, Relations::Rivals ( chosen [0] ) [0] );
	Me ()->GiveLink ( world->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( chosen [2]->name ) )->ip );

	// A friend tells them about a program, and the rival writes.  In this order none lies with the rival

	for ( int day = 0; day < 10 && Placed ().size () < 2; ++day ) LookDays ( 1 );
	plot.rival.Update ();
	for ( int i = 0; i < 40; ++i ) {
		size_t const mails = Me ()->messages.size ();
		plot.prototypes.Tell ( chosen [0] );
		if ( Me ()->messages.size () > mails ) break;
	}
	bool const offer = rating == 8 && plot.offers.Send ();
	printf ( "Driver: check tester %d: trusts %s, friendly %s, hostile %s, rival %s, offer %d\n", rating, chosen [0]->name, chosen [1]->name, chosen [2]->name, plot.rival.Handle ().c_str (), offer );
	for ( int i = 0; i < Prototypes::Count (); ++i ) {
		std::string const ip = plot.prototypes.Where ( Prototypes::Get (i).title );
		if ( !ip.empty () && At ( ip.c_str () ) ) printf ( "Driver: check tester %d prototype %s on %s, %s\n", rating, Prototypes::Get (i).title, At ( ip.c_str () )->name, ip.c_str () );
	}

}

// ============================================================================
// Something for every kind of line in the diary

extern void specialkeyboard ( int key, int x, int y );

static void DiaryCheck ( char const *step )
{

	if ( strcmp ( step, "note" ) == 0 ) {
		specialkeyboard ( GCI_KEY_F10, 0, 0 );
		return;
	}
	if ( strcmp ( step, "days" ) == 0 ) {
		for ( int day = 0; day < 16; ++day ) {
			Day ();
			if ( day % 4 == 3 ) SaveNow ();
		}
		return;
	}

	Me ()->rating.ChangeUplinkScore ( 30 );
	for ( int i = 0; i < 3; ++i ) DoJobOfTheList ( true );
	Company *company = Companies () [0];
	Mission *mission = TestMission ( company, MISSION_STEALFILE );
	Me ()->GiveMission ( mission );
	MissionGenerator::MissionFailed ( mission, Me (), "Test" );
	Me ()->RemoveMission ( Me ()->missions.size () - 1 );
	game->GetWorld ()->plotgenerator.relations.Strike ( company, Relations::STRIKE_BLACKLIST );

	Computer *server = OpenServer ();
	Route ( server, 3 );
	Leave ();
	for ( size_t i = 0; i < server->logbank.logs.size (); ++i )
		if ( server->logbank.logs.valid (i) && strcmp ( server->logbank.logs.get (i)->fromname, "PLAYER" ) == 0 ) server->logbank.logs.get (i)->SetSuspicious ( LOG_SUSPICIOUS );
	server->CheckForSecurityBreaches ();

}

void WorldCheck ( char const *what, char const *step )
{

	if ( strcmp ( what, "busy" ) == 0 )				Busy ( atoi ( step ) );
	else if ( strcmp ( what, "pcforce" ) == 0 )		PcForce ( step );
	else if ( strcmp ( what, "music" ) == 0 )		Music ();
	else if ( strcmp ( what, "songs" ) == 0 )		SongSteps ( step );
	else if ( strcmp ( what, "relations" ) == 0 )	RelationsCheck ( step );
	else if ( strcmp ( what, "clients" ) == 0 )		Clients ( step );
	else if ( strcmp ( what, "strikes" ) == 0 )		Strikes ( step );
	else if ( strcmp ( what, "reputation" ) == 0 )	ReputationCheck ( step );
	else if ( strcmp ( what, "rival" ) == 0 )		RivalCheck ( step );
	else if ( strcmp ( what, "race" ) == 0 )		RaceCheck ( step );
	else if ( strcmp ( what, "prototype" ) == 0 )	PrototypeCheck ( step );
	else if ( strcmp ( what, "files" ) == 0 )		Files ( step );
	else if ( strcmp ( what, "diary" ) == 0 )		DiaryCheck ( step );
	else if ( strcmp ( what, "tester" ) == 0 )		Tester ( atoi ( step ) );
	else if ( strcmp ( what, "days" ) == 0 ) {
		if ( strcmp ( step, "texts" ) == 0 )			Texts ();
		else if ( strcmp ( step, "planting" ) == 0 )	Planting ();
		else											Days ( step );
	}
	else if ( strcmp ( what, "biometrics" ) == 0 )	Biometrics ( step );
	else if ( strcmp ( what, "pccontrol" ) == 0 )	PcControl ( step );
	else if ( strcmp ( what, "scheduler" ) == 0 )	Scheduler ( step );
	else if ( strcmp ( what, "scrollbar" ) == 0 ) {
		ScrollBox *box = ScrollBox::GetScrollBox ( step );
		int const top = box ? box->HandleTop () : 0, height = box ? box->HandleHeight () : 0;
		bool const inside = box && top >= box->y + 15 && height > 0 && top + height <= box->y + box->h - 15;
		if ( inside ) printf ( "Driver: check scrollbar inside\n" );
		else printf ( "Driver: check scrollbar %d high at %d\n", height, top );
	}
	else if ( strcmp ( what, "save" ) == 0 )		for ( int i = 0; i < atoi ( step ); ++i ) { game->GetWorld ()->Dirty (); SaveNow (); }
	else											printf ( "Driver: check world %s %s is unknown\n", what, step );

}

#endif
