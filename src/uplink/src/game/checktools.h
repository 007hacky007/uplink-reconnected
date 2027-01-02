/*

  Check tools

	What the checks of a test build have in common: a visit, a job, a day.
	Builds for players leave it out

  */

#ifndef _included_checktools_h
#define _included_checktools_h

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "eclipse.h"
#include "gucci.h"
#include "sgplaylist.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "options/options.h"

#include "game/game.h"
#include "game/data/data.h"
#include "game/scriptlibrary.h"

#define protected public
#include "world/generator/surprises.h"
#include "world/generator/filetexts.h"
#include "world/generator/prototypes.h"
#include "interface/taskmanager/mimic.h"
#include "interface/taskmanager/skeletonkey.h"
#include "interface/taskmanager/smalltools.h"
#undef protected

#include "world/world.h"
#include "world/connection.h"
#include "world/message.h"
#include "world/note.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/computer/bankaccount.h"
#include "world/computer/bankcomputer.h"
#include "world/computer/computer.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/lancomputer.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/generator/affairs.h"
#include "world/generator/backdoors.h"
#include "world/generator/computergenerator.h"
#include "world/generator/contracts.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/newsgenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/offers.h"
#include "world/generator/relations.h"
#include "world/generator/recordgenerator.h"
#include "world/generator/retina.h"
#include "world/generator/rival.h"
#include "world/generator/routes.h"
#include "world/generator/sniffers.h"
#include "world/generator/worldgenerator.h"
#include "world/scheduler/arrestevent.h"

#include "interface/interface.h"
#include "interface/scrollbox.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/taskmanager/filecopier.h"
#include "interface/taskmanager/taskmanager.h"

#include "mmgr.h"


// As if the player ran the viewer and clicked on the file

static inline void FileViewerOpen ( int index )
{

	TaskManager *tasks = game->GetInterface ()->GetTaskManager ();
	if ( !SvbGetTask ( "File_Viewer" ) ) tasks->RunSoftware ( "File_Viewer", 1.0f );
	tasks->SetTargetProgram ( SvbLookupPID ( SvbGetTask ( "File_Viewer" ) ) );
	tasks->SetProgramTarget ( &(game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank), "hud_memory", index );

}

static inline Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

}

static inline CompanyUplink *Uplink ()
{

	return (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );

}

static inline Computer *At ( char const *ip )
{

	VLocation *vl = ip ? game->GetWorld ()->GetVLocation ( ip ) : NULL;
	return vl ? vl->GetComputer () : NULL;

}

// Four times a day the game does what was planned

static inline void Day ()
{

	for ( int i = 0; i < 4; ++i ) {
		game->GetWorld ()->date.AdvanceHour ( 6 );
		game->GetWorld ()->Update ();
	}

}

// Until everything that has changed is in the file

static inline void SaveNow ()
{

	for ( int i = 0; i < 600; ++i ) {
		app->sync.forceSync ( app->savegameid );
		usleep ( 20000 );
		if ( app->sync.isReady ( app->savegameid ) ) return;
	}
	printf ( "Driver: check world could not save\n" );

}

// Over so many other computers to this one

static inline void Route ( Computer *target, int hops )
{

	Connection *connection = Me ()->GetConnection ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();

	std::vector <VLocation *> others;
	DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && all->get (i)->listed && !strchr ( all->get (i)->ip, '-' ) && all->get (i)->GetComputer () &&
			 all->get (i)->GetComputer () != target && !( all->get (i)->GetComputer ()->TYPE & ( COMPUTER_TYPE_LOCALMACHINE | COMPUTER_TYPE_SATELLITEPLACE ) ) ) others.push_back ( all->get (i) );
	delete all;

	for ( int i = 0; i < hops && !others.empty (); ++i ) {
		size_t const next = NumberGenerator::RandomNumber ( (int) others.size () );
		connection->AddVLocation ( others [next]->ip );
		others.erase ( others.begin () + next );
	}

	connection->AddVLocation ( target->ip );
	connection->Connect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

}

static inline void Leave ()
{

	Me ()->GetConnection ()->Disconnect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

}

// What the Log Deleter of this version leaves of the player's logs

static inline void CleanLogs ( Computer *comp, int version )
{

	LogBank *bank = &(comp->logbank);
	for ( size_t i = bank->logs.size (); i-- > 0; ) {
		if ( !bank->logs.valid (i) || strcmp ( bank->logs.get (i)->fromname, "PLAYER" ) != 0 ) continue;
		if ( version == 4 ) {
			bank->RemoveLog ( (int) i );
			for ( size_t j = i; j + 1 < bank->logs.size (); ++j ) {
				if ( !bank->logs.valid (j + 1) ) continue;
				bank->AddLog ( bank->logs.get (j + 1), j );
				bank->logs.remove (j + 1);
			}
			bank->logs.setSize ( bank->logs.size () - 1 );
		}
		else {
			AccessLog *log = new AccessLog ();
			char const *from = version == 1 ? "Unknown" : version == 2 ? " " : IP_INTERNIC;
			log->SetProperties ( &(bank->logs.get (i)->date), from, " ", LOG_NOTSUSPICIOUS, version == 3 ? LOG_TYPE_TEXT : LOG_TYPE_DELETED );
			if ( version == 3 ) log->SetData1 ( "Accessed File" );
			bank->AddLog ( log, i );
		}
	}

}

static inline void DeleteFile ( Computer *comp, char const *title )
{

	for ( size_t i = 0; comp && i < comp->databank.GetDataSize (); ++i ) {
		Data *data = comp->databank.GetDataFile (i);
		if ( data && strcmp ( data->title, title ) == 0 ) comp->databank.RemoveDataFile (i);
	}

}

static inline bool CanDo ( Mission const *mission )
{

	if ( !At ( mission->completionA ) || !At ( mission->completionA )->isrunning ) return false;
	if ( mission->TYPE == MISSION_REMOVECOMPUTER ) return true;
	if ( mission->TYPE != MISSION_STEALFILE && mission->TYPE != MISSION_DESTROYFILE && mission->TYPE != MISSION_CHANGEDATA ) return false;

	Computer *target = At ( mission->completionA );
	if ( !mission->completionB || strcmp ( mission->completionB, "ALL" ) == 0 ) return false;
	return mission->TYPE == MISSION_CHANGEDATA ? target->recordbank.GetRecordFromName ( mission->completionB ) != NULL
											   : target->databank.get ( mission->completionB ) != NULL;

}

// Does what the job asks for on its computer, and writes to the client

static inline void Work ( Mission *mission )
{

	Computer *target = At ( mission->completionA );
	Message *report = new Message ();
	report->SetTo ( mission->contact );
	report->SetFrom ( "PLAYER" );
	report->SetSubject ( mission->description );
	report->SetBody ( mission->description );

	if ( mission->TYPE == MISSION_STEALFILE ) {
		Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
		Data *copy = new Data ( target->databank.get ( mission->completionB ) );
		copy->SetEncryption ( 0 );
		if ( !gateway->databank.insert ( copy ) ) copy->Deleteme ( true );
		copy = new Data ( target->databank.get ( mission->completionB ) );
		copy->SetEncryption ( 0 );
		report->AttachData ( copy );
	}
	else if ( mission->TYPE == MISSION_DESTROYFILE ) {
		if ( target->gatewayip [0] != 0 ) DeleteFile ( At ( target->gatewayip ), mission->completionB );
		DeleteFile ( target, mission->completionB );
	}
	else if ( mission->TYPE == MISSION_CHANGEDATA )
		target->recordbank.GetRecordFromName ( mission->completionB )->setFieldValue ( mission->completionC, mission->completionD );
	else
		NewsGenerator::ComputerDestroyed ( target, true, true );

	report->Send ();

}

// File Viewer

static inline std::vector <Computer *> Servers ()							// Of ordinary companies, all kinds that keep files
{

	std::vector <Computer *> found;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && all->get (i)->isrunning && ( all->get (i)->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE || all->get (i)->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME ) &&
			 game->GetWorld ()->GetCompany ( all->get (i)->companyname ) ) found.push_back ( all->get (i) );
	delete all;
	return found;

}

static inline Data *NewFile ( Computer *comp )
{

	Data *file = new Data ();
	file->SetTitle ( NameGenerator::GenerateDataName ( comp->companyname, DATATYPE_DATA ) );
	file->SetDetails ( DATATYPE_DATA, 1 );
	return file;

}

static inline std::string OneLine ( std::string text )
{

	for ( size_t i = 0; i < text.size (); ++i ) if ( text [i] == '\n' ) text [i] = '|';
	return text;

}

// Relations

static inline std::vector <Company *> Companies ()							// With partners and rivals
{

	std::vector <Company *> found;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && !all->get (i)->partners.empty () ) found.push_back ( all->get (i) );
	delete all;
	return found;

}

static inline Company *Named ( std::string const &name )
{

	return game->GetWorld ()->GetCompany ( name.c_str () );

}

static inline bool Has ( std::vector <std::string> const &names, char const *name )
{

	return std::find ( names.begin (), names.end (), name ) != names.end ();

}

static inline void Forget ()												// Nobody has an opinion
{

	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) if ( all->valid (i) ) all->get (i)->SetOpinion ( 0 );
	delete all;

	// And nobody hunts the player

	for ( size_t i = Uplink ()->missions.size (); i-- > 0; ) {
		Mission const *mission = Uplink ()->missions.get (i);
		if ( mission->TYPE == MISSION_TRACEUSER && strcmp ( mission->completionC, "PLAYER" ) == 0 ) Uplink ()->RemoveMission ( (int) i )->Deleteme ( true );
	}

}

static inline std::string Opinions ( Company *company )
{

	std::string text;
	std::vector <std::string> names = Relations::Partners ( company ), rivals = Relations::Rivals ( company );
	names.insert ( names.end (), rivals.begin (), rivals.end () );
	names.insert ( names.begin (), company->name );
	for ( size_t i = 0; i < names.size (); ++i ) {
		char number [16];
		UplinkSnprintf ( number, sizeof ( number ), "%s%d", i ? " " : "", Named ( names [i] )->opinion );
		text += number;
	}
	return text;

}

static inline Mission *TestMission ( Company const *employer, int TYPE )
{

	Mission *mission = new Mission ();
	mission->SetTYPE ( TYPE );
	mission->SetEmployer ( employer->name );
	mission->SetContact ( "internal@uplinkcorp.net" );
	mission->SetCompletion ( IP_INTERNIC, "nothing", NULL, NULL, NULL );
	mission->SetDescription ( "Test" );
	mission->SetDetails ( "Test" );
	mission->SetFullDetails ( "Test" );
	mission->SetPayment ( 1000, 1100 );
	return mission;

}

static inline void Finish ( Mission *mission )
{

	Message *report = new Message ();
	report->SetTo ( mission->contact );
	report->SetFrom ( "PLAYER" );
	report->SetSubject ( "Test" );
	report->SetBody ( "Test" );
	MissionGenerator::MissionCompleted ( mission, Me (), report );
	report->Deleteme ( true );

}

// Clients

static inline Mission *JobOf ( Company *client, int tier )					// Not left in the list
{

	Mission *mission = NULL;
	for ( int i = 0; !mission && i < 50; ++i ) mission = MissionGenerator::GenerateTierMission ( tier, client );
	UplinkAssert ( mission );
	Uplink ()->RemoveMission ( Uplink ()->missions.find ( mission ) );
	return mission;

}

static inline void Go ( char const *ip )
{

	Connection *connection = Me ()->GetConnection ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();
	connection->AddVLocation ( Me ()->localhost );
	connection->AddVLocation ( IP_INTERNIC );
	connection->AddVLocation ( ip );
	connection->Connect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

}

static inline Message *LastMail ()
{

	return Me ()->messages.get ( Me ()->messages.size () - 1 );

}

// The rival agent

static inline Rival &TheRival ()
{

	return game->GetWorld ()->plotgenerator.rival;

}

static inline Mission *Accept ( int TYPE = MISSION_STEALFILE )				// The mission is the last one of the player then
{

	Mission *mission = TestMission ( Companies () [0], TYPE );
	mission->SetPayment ( 4000, 4400 );
	Me ()->GiveMission ( mission, 14 );
	return mission;

}

static inline void Drop ()
{

	Me ()->RemoveMission ( Me ()->missions.size () - 1 );

}

static inline int HoursLeft ( Mission const *mission )
{

	Date day;
	day.SetDate ( &(game->GetWorld ()->date) );
	int hours = 0;
	while ( day.Before ( mission->GetDueDate () ) && hours < 1000 ) { day.AdvanceHour ( 1 ); ++hours; }
	return hours;

}

static inline Data *Program ( char const *title, int size )
{

	Data *file = new Data ();
	file->SetTitle ( title );
	file->SetDetails ( DATATYPE_PROGRAM, size, 0, 0, 0, 1.0f, SOFTWARETYPE_OTHER );
	return file;

}

static inline UplinkTask *Task ( char const *name )
{

	LList <TaskWrapper *> *tasks = SvbGetTaskList ();
	for ( size_t i = 0; i < tasks->size (); ++i )
		if ( tasks->valid (i) && strcmp ( tasks->get (i)->name, name ) == 0 ) return (UplinkTask *) SvbGetTask ( tasks->get (i)->pid );
	return NULL;

}

static inline Computer *OpenServer ( bool ordinary = false )				// That lets everybody connect, and copy.  Ordinary: of a company with opinions
{

	std::vector <Computer *> const servers = Servers ();
	for ( size_t i = 0; i < servers.size (); ++i )
		if ( ( !ordinary || Relations::Ordinary ( game->GetWorld ()->GetCompany ( servers [i]->companyname ) ) ) && servers [i]->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE && !Routes::Limit ( servers [i] ) && !servers [i]->security.IsRunning_AccessControl () && servers [i]->isexternallyopen && !servers [i]->security.IsRunning_Gateway () && !servers [i]->security.IsRunning_Encryption () ) return servers [i];
	return NULL;

}

static inline void Empty ( Computer *comp )
{

	comp->databank.setGenerate ( false );
	for ( size_t i = 0; i < comp->databank.GetDataSize (); ++i ) if ( comp->databank.GetDataFile (i) ) comp->databank.RemoveDataFile (i);
	comp->databank.setSize ( 40 );

}

static inline bool Speaks ( char const *text, std::string const &name )
{

	return text && strstr ( text, name.c_str () ) != NULL;

}

static inline void Points ( int points )
{

	Me ()->rating.ChangeNeuromancerScore ( points - Me ()->rating.neuromancerscore );

}


#endif
