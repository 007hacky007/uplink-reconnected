#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "soundgarden.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "interface/interface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/taskmanager/taskmanager.h"

#include "game/game.h"
#include "game/diary.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/agent.h"
#include "world/player.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/affairs.h"
#include "world/generator/breakin.h"
#include "world/generator/filetexts.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/relations.h"
#include "world/generator/trail.h"

#include "mmgr.h"


static char const WINDOW [] = "Intruder";
static char const DECOY [] = "DECOY";
static char const TRACER [] = "PC_TraceBack";

// Nobody needs these for a job, and Uplink sells them again

static char const *const SPARE [] = { "Compressor", "Defrag", "Encrypter", "File_Viewer", "IP_Lookup", "IP_Probe", "Ping", "Traceroute" };


static Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

}

static std::vector <std::string> Split ( std::string text, char mark )
{

	std::vector <std::string> parts;
	for ( size_t at = text.find ( mark ); at != std::string::npos; at = text.find ( mark ) ) {
		parts.push_back ( text.substr ( 0, at ) );
		text = text.substr ( at + 1 );
	}
	parts.push_back ( text );
	return parts;

}

static bool IsRunning ( char const *program )
{

	LList <TaskWrapper *> *tasks = SvbGetTaskList ();
	for ( size_t i = 0; i < tasks->size (); ++i )
		if ( tasks->valid (i) && strcmp ( tasks->get (i)->name, program ) == 0 ) return true;
	return false;

}

static void CloseWindow ( char const *window )
{

	LList <TaskWrapper *> *tasks = SvbGetTaskList ();
	for ( size_t i = 0; i < tasks->size (); ++i )
		if ( tasks->valid (i) && strcmp ( tasks->get (i)->name, window ) == 0 ) {
			SvbRemoveTask ( tasks->get (i)->pid );
			return;
		}

}


BreakIn::BreakIn ()
{

	step = NOBODY;
	seconds [0] = seconds [1] = seconds [2] = 0;
	unfinished = cut = tracing = traced = false;
	firewall = traceback = true;
	movingindex = from = to = -1;

}

void BreakIn::Dirty ()
{

	game->GetWorld ()->plotgenerator.Dirty ();

}

DataBank &BreakIn::Memory ()
{

	return Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank;

}

// ============================================================================
// What they want


bool BreakIn::IsDecoy ( Data const *file )
{

	return file && file->contents && strncmp ( file->contents, DECOY, strlen ( DECOY ) ) == 0;

}

int BreakIn::NumDecoys ()
{

	int count = 0;
	DataBank const &memory = Memory ();
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) if ( IsDecoy ( memory.GetDataFile (i) ) ) ++count;
	return count;

}

bool BreakIn::OfOpenJob ( Data const *file )
{

	for ( size_t i = 0; i < Me ()->missions.size (); ++i ) {
		Mission const *mission = Me ()->missions.get (i);
		char const *const needed [] = { mission->completionA, mission->completionB, mission->completionC, mission->completionD, mission->completionE };
		for ( int j = 0; j < 5; ++j ) if ( strstr ( needed [j], file->title ) ) return true;
	}
	return false;

}

bool BreakIn::Spare ( Data const *file )
{

	if ( file->TYPE != DATATYPE_PROGRAM || InVault ( file ) || IsRunning ( file->title ) ) return false;
	int const count = sizeof ( SPARE ) / sizeof ( SPARE [0] );
	bool known = false;
	for ( int i = 0; i < count; ++i ) known = known || strcmp ( file->title, SPARE [i] ) == 0;
	for ( int i = 0; known && i < NUM_STARTINGSOFTWAREUPGRADES; ++i ) {
		ComputerUpgrade const &sold = SOFTWARE_UPGRADES [i];
		if ( strcmp ( sold.name, file->title ) == 0 && sold.data == (int) file->version )
			return sold.cost <= BREAKIN_PROGRAM_MOST && sold.cost <= Me ()->GetBalance () / 100 * BREAKIN_PROGRAM_SHARE;
	}
	return false;

}

std::string BreakIn::Takes ()
{

	DataBank const &memory = Memory ();
	BreakIn const &breakin = game->GetWorld ()->plotgenerator.breakin;
	bool const knows = breakin.fooled.count ( breakin.agent ) != 0;				// This one has taken a decoy already
	std::vector <std::string> files, programs;

	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Data const *file = memory.GetDataFile (i);
		if ( !file ) continue;
		if ( IsDecoy ( file ) && !knows ) return std::string ( "decoy;" ) + file->title;
		if ( IsDecoy ( file ) ) continue;
		if ( file->TYPE == DATATYPE_DATA && !InVault ( file ) && !FileTexts::Owner ( file ).empty () && !OfOpenJob ( file ) ) files.push_back ( file->title );
		if ( Spare ( file ) ) programs.push_back ( file->title );
	}

	std::string result;
	for ( int i = 0; i < BREAKIN_FILES && !files.empty (); ++i ) {
		size_t const which = NumberGenerator::RandomNumber ( (int) files.size () );
		result += ( result.empty () ? "files;" : ";" ) + files [which];
		files.erase ( files.begin () + which );
	}
	if ( result.empty () && !programs.empty () ) result = "program;" + programs [NumberGenerator::RandomNumber ( (int) programs.size () )];
	return result;

}

void BreakIn::Take ()
{

	std::string const found = Takes ();
	std::vector <std::string> const parts = Split ( found, ';' );
	{
		CrissCross::System::MutexHolder lock ( &m );
		taken = found;
	}
	Dirty ();
	DataBank &memory = Memory ();

	if ( parts [0] == "files" ) {

		// They only take copies, but the owners hear where the files were

		std::vector <std::string> owners;
		for ( size_t i = 1; i < parts.size (); ++i ) {
			Data const *file = memory.get ( parts [i].c_str () );
			std::string const owner = file ? FileTexts::Owner ( file ) : "";
			if ( !owner.empty () && std::find ( owners.begin (), owners.end (), owner ) == owners.end () ) owners.push_back ( owner );
		}
		for ( size_t i = 0; i < owners.size (); ++i ) {
			Company *owner = game->GetWorld ()->GetCompany ( owners [i].c_str () );
			if ( Relations::Ordinary ( owner ) ) Relations::Change ( owner, BREAKIN_FILES_OPINION );
		}

	}
	else if ( parts [0] == "program" ) {

		for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
			Data const *file = memory.GetDataFile (i);
			if ( !file || parts [1] != file->title || !Spare ( file ) ) continue;
			memory.RemoveDataFile (i);
			break;
		}

	}

}

// ============================================================================
// PC Secure


int BreakIn::Version ( char const *title )
{

	int best = 0;
	for ( int i = 0; i < 2; ++i ) {
		DataBank const &memory = Me ()->GetGateway ( i ? GATEWAYSTATUS_SOFTWARE : GATEWAYSTATUS_FILES )->databank;
		for ( size_t j = 0; j < memory.GetDataSize (); ++j ) {
			Data const *file = memory.GetDataFile (j);
			if ( file && file->TYPE == DATATYPE_PROGRAM && strcmp ( file->title, title ) == 0 ) best = std::max ( best, (int) file->version );
		}
	}
	return best;

}

bool BreakIn::HasPanel ()
{

	return Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->HUDActive ( HUDUPGRADE_PCSECURE );

}

char const *BreakIn::Refused ( char const *title )
{

	if ( strcmp ( title, "PC_Firewall" ) != 0 && strcmp ( title, "PC_Vault" ) != 0 && strcmp ( title, TRACER ) != 0 ) return NULL;
	return Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->HasHUDUpgrade ( HUDUPGRADE_PCSECURE ) ? NULL : "You require a HUD_PcSecure upgrade before purchasing any PC Secure tools.";

}

int BreakIn::Lock ()
{

	return HasPanel () ? PCSECURE_LOCK_SECONDS : 0;

}

int BreakIn::Firewall () const
{

	return HasPanel () && firewall ? Version ( "PC_Firewall" ) * PCSECURE_FIREWALL_SECONDS : 0;

}

int BreakIn::VaultSize ()
{

	return HasPanel () ? std::min ( Version ( "PC_Vault" ), 2 ) * 4 : 0;

}

int BreakIn::Vaulted ()
{

	int count = 0;
	DataBank const &memory = Memory ();
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) if ( memory.GetDataFile (i) && memory.GetDataFile (i)->vault ) ++count;
	return count;

}

bool BreakIn::InVault ( Data const *file )
{

	return file->vault && VaultSize () > 0;

}

bool BreakIn::Protect ( Data *file )
{

	UplinkAssert ( file );
	if ( !file->vault && Vaulted () >= VaultSize () ) return false;
	file->SetVault ( !file->vault );
	return true;

}

void BreakIn::Switch ( bool wall )
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		if ( wall ) firewall = !firewall;
		else traceback = !traceback;
	}
	Dirty ();

}

bool BreakIn::CanTrace () const
{

	return HasPanel () && traceback && Version ( TRACER ) > 0;

}

int BreakIn::TraceSeconds () const
{

	static int const needed [] = { 0, 90, 60, 40 };
	Person const *person = agent.empty () ? NULL : game->GetWorld ()->GetPerson ( agent.c_str () );
	int const rating = person ? person->rating.uplinkrating : 0;
	return needed [std::min ( Version ( TRACER ), 3 )] * ( rating >= 13 ? 9 : rating >= 10 ? 6 : 4 ) / 4;

}

float BreakIn::TraceDone () const
{

	if ( !Running () || !tracing ) return -1.0f;
	if ( traced ) return 1.0f;
	Date now;
	now.SetDate ( &tracestart );
	int gone = 0, all = TraceSeconds ();
	while ( gone < all && now.Before ( &(game->GetWorld ()->date) ) ) {
		now.AdvanceSecond ( 1 );
		++gone;
	}
	return all <= 0 ? 0.0f : (float) gone / all;

}

std::string BreakIn::Name () const
{

	Person const *person = Traced () ? game->GetWorld ()->GetPerson ( agent.c_str () ) : NULL;
	return person && person->GetOBJECTID () == OID_AGENT ? ( (Agent const *) person )->handle : "";

}

// It follows the line for as long as it runs, and has to begin again when it was stopped

void BreakIn::Follow ()
{

	if ( traced ) return;
	bool const can = CanTrace ();
	if ( can != tracing ) {
		CrissCross::System::MutexHolder lock ( &m );
		tracing = can;
		tracestart.SetDate ( &(game->GetWorld ()->date) );
	}
	if ( !can ) {
		CloseWindow ( TRACER );
		return;
	}
	if ( !IsRunning ( TRACER ) ) game->GetInterface ()->GetTaskManager ()->RunSoftware ( TRACER, (float) Version ( TRACER ), true );

	// It has to be done before they leave, also when the game was fast

	Date end, over;
	end.SetDate ( &tracestart );
	end.AdvanceSecond ( TraceSeconds () );
	over.SetDate ( &begun );
	over.AdvanceSecond ( seconds [2] );
	if ( game->GetWorld ()->date.Before ( &end ) || over.Before ( &end ) ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		traced = true;
	}
	Dirty ();
	Person *person = game->GetWorld ()->GetPerson ( agent.c_str () );
	if ( !person || person->GetOBJECTID () != OID_AGENT ) return;
	Trail &trail = game->GetWorld ()->plotgenerator.trail;
	trail.Lay ( (Agent *) person, Me ()->GetGateway ( GATEWAYSTATUS_FILES ), company );
	trail.Reveal ();
	SgPlaySound ( "sounds/done.wav", true );

}

// ============================================================================
// Decoy_Maker


char const *BreakIn::MakeDecoy ()
{

	DataBank &memory = Memory ();
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) if ( IsDecoy ( memory.GetDataFile (i) ) ) return "There is one already";

	static char const *const names [] = { "Customer accounts", "Bank accounts", "List of customers", "Hidden accounts" };
	char title [64];
	UplinkSnprintf ( title, sizeof ( title ), "%s %d", names [NumberGenerator::RandomNumber ( 4 )], 100 + NumberGenerator::RandomNumber ( 900 ) );
	Data *file = new Data ();
	file->SetTitle ( title );
	file->SetDetails ( DATATYPE_DATA, 1, 0 );
	file->SetContents ( DECOY );
	if ( memory.insert ( file ) ) return NULL;
	file->Deleteme ( true );
	return "No room in storage";

}

void BreakIn::Report ()
{

	Date *now = &(game->GetWorld ()->date);
	for ( std::map <std::string, Date>::iterator i = fooled.begin (); i != fooled.end (); )
		if ( now->DaysSince ( i->second ) < DECOY_AGAIN_DAYS ) ++i;
		else {
			CrissCross::System::MutexHolder lock ( &m );
			fooled.erase ( i++ );
		}

	if ( reports.empty () || now->Before ( &report ) ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		reports = "";
	}
	Dirty ();
	Trail &trail = game->GetWorld ()->plotgenerator.trail;
	if ( !trail.Open () ) return;
	trail.Reveal ();
	Affairs::Write ( "Decoy_Maker", "The decoy has arrived", "DECOY MAKER V1.0\n\nSomebody has opened the file that was made for them. It says hello from\n\n" + trail.Home () + "\n\nThis address has been added to your links." );

}

// ============================================================================
// Terminal Server


bool BreakIn::HasTerminal ()
{

	return Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->HUDActive ( HUDUPGRADE_TERMINAL );

}

bool BreakIn::CutIsFree ()
{

	return HasTerminal () && Me ()->gateways.size () >= 2;

}

bool BreakIn::Visited ( Gateway const *gateway ) const
{

	return Running () && gateway == Me ()->GetGateway ( GATEWAYSTATUS_FILES );

}

int BreakIn::VisitsOf ( Gateway const *gateway ) const
{

	int count = 0;
	for ( size_t i = 0; i < visits.size (); ++i ) if ( visits [i].gateway == gateway->name ) ++count;
	return count;

}

void BreakIn::Stop ( std::string const &newnote )
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		moving = "";
		movingindex = from = to = -1;
	}
	note = newnote;
	Dirty ();

}

std::string BreakIn::Move ( Gateway *source, int index, Gateway *target )
{

	Data const *file = source->databank.GetDataFile ( index );
	if ( !file ) return "It is gone";
	if ( !moving.empty () ) return "Another file is on its way";
	if ( source == target ) return "It is there already";
	if ( Visited ( source ) || Visited ( target ) ) return "Somebody is connected";
	if ( file->TYPE == DATATYPE_PROGRAM && IsRunning ( file->title ) ) return std::string ( file->title ) + " is running";
	if ( target->databank.FindValidPlacement ( file ) == (size_t) -1 ) return "No room";

	{
		CrissCross::System::MutexHolder lock ( &m );
		moving = file->title;
		movingindex = index;
		LList <Gateway *> const &all = Me ()->gateways;
		for ( int i = 0; i < (int) all.size (); ++i ) {
			if ( all.get (i) == source ) from = i;
			if ( all.get (i) == target ) to = i;
		}
		arrives.SetDate ( &(game->GetWorld ()->date) );
		arrives.AdvanceSecond ( (int) file->size );
	}
	note = "";
	Dirty ();
	return "";

}

// It stays where it was until the last second, so nothing can get lost on the way

void BreakIn::Arrive ()
{

	if ( moving.empty () || game->GetWorld ()->date.Before ( &arrives ) ) return;
	LList <Gateway *> const &all = Me ()->gateways;
	if ( from < 0 || to < 0 || from >= (int) all.size () || to >= (int) all.size () ) {
		Stop ( moving + " did not arrive" );
		return;
	}
	Gateway *source = all.get ( from ), *target = all.get ( to );
	if ( Visited ( source ) || Visited ( target ) || IsRunning ( moving.c_str () ) ) return;

	DataBank &bank = source->databank;
	Data const *file = bank.GetDataFile ( movingindex );
	for ( size_t i = 0; i < bank.GetDataSize () && ( !file || moving != file->title ); ++i ) {	// The memory can have been put in order
		file = bank.GetDataFile (i);
		movingindex = (int) i;
	}
	if ( !file || moving != file->title ) {
		Stop ( moving + " is gone" );
		return;
	}
	Data *copy = new Data ( file );
	if ( !target->databank.insert ( copy ) ) {
		copy->Deleteme ( true );
		Stop ( "No room for " + moving );
		return;
	}
	bank.RemoveDataFile ( movingindex );
	Stop ( moving + " has arrived" );
	SgPlaySound ( "sounds/done.wav", true );

}

std::string BreakIn::State () const
{

	if ( moving.empty () ) return note;
	Date now;
	now.SetDate ( &(game->GetWorld ()->date) );
	int left = 0;
	for ( ; left < 1000 && now.Before ( &arrives ); ++left ) now.AdvanceSecond ( 1 );
	char text [128];
	UplinkSnprintf ( text, sizeof ( text ), "%s moves, %d s", moving.c_str (), left );
	return text;

}

// ============================================================================
// The course


void BreakIn::SetStep ( int newstep )
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		step = newstep;
	}
	Dirty ();
	if ( step == NOBODY ) {
		CloseWindow ( WINDOW );
		CloseWindow ( TRACER );
	}

}

void BreakIn::Begin ( ::Agent *who, std::string const &forwhom )
{

	UplinkAssert ( who );
	int const all = BREAKIN_LEAST + NumberGenerator::RandomNumber ( BREAKIN_SPREAD + 1 );
	{
		CrissCross::System::MutexHolder lock ( &m );
		agent = who->name;
		company = forwhom;
		taken = "";
		cut = unfinished = tracing = traced = false;
		begun.SetDate ( &(game->GetWorld ()->date) );
		int const held = Lock () + Firewall ();
		seconds [0] = held + all * BREAKIN_SHARE_IN / 100;
		seconds [1] = seconds [0] + all * BREAKIN_SHARE_LOOK / 100;
		seconds [2] = held + all;
	}
	SetStep ( GETSIN );
	HUDInterface::NormalSpeed ();
	SgPlaySound ( "sounds/tracebleep.wav", true );
	Update ();

}

int BreakIn::SecondsLeft () const
{

	if ( !Running () ) return 0;
	Date end;
	end.SetDate ( &begun );
	end.AdvanceSecond ( seconds [step - 1] );
	Date now;
	now.SetDate ( &(game->GetWorld ()->date) );
	int left = 0;
	while ( now.Before ( &end ) && left < 1000 ) {
		now.AdvanceSecond ( 1 );
		++left;
	}
	return left;

}

float BreakIn::Done () const
{

	if ( !Running () ) return 0.0f;
	int const length = seconds [step - 1] - ( step == GETSIN ? 0 : seconds [step - 2] );
	return length <= 0 ? 1.0f : 1.0f - std::min ( 1.0f, (float) SecondsLeft () / length );

}

void BreakIn::Remember ( std::string const &result )
{

	Visit visit;
	visit.date.SetDate ( &(game->GetWorld ()->date) );
	visit.gateway = Me ()->GetGateway ( GATEWAYSTATUS_FILES )->name;
	visit.result = result;
	{
		CrissCross::System::MutexHolder lock ( &m );
		visits.push_back ( visit );
	}
	Dirty ();

}

bool BreakIn::CutLine ()
{

	if ( !Running () ) return false;
	SetStep ( NOBODY );
	if ( !CutIsFree () ) {
		CrissCross::System::MutexHolder lock ( &m );
		cut = true;
		blocked.SetDate ( &(game->GetWorld ()->date) );
		blocked.AdvanceHour ( BREAKIN_BLOCKED_HOURS );
	}
	Remember ( "cut" );
	Diary::Write ( "affair", traced ? "The line is cut, the agent is known" : "The line is cut" );
	game->GetWorld ()->plotgenerator.affairs.End ( "the line was cut" );
	return true;

}

bool BreakIn::Blocked ( Date &until ) const
{

	if ( !cut || !game->GetWorld ()->date.Before ( &blocked ) ) return false;
	until.SetDate ( &blocked );
	return true;

}

void BreakIn::Leave ()
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		cut = false;
	}
	if ( Running () ) SetStep ( NOBODY );

}

void BreakIn::Lost ( Gateway const *gateway, bool removed )
{

	if ( !moving.empty () ) {
		LList <Gateway *> const &all = Me ()->gateways;
		int number = 0;
		while ( number < (int) all.size () && all.get ( number ) != gateway ) ++number;
		if ( number == from || number == to )	Stop ( moving + " did not arrive" );
		else if ( removed ) {
			CrissCross::System::MutexHolder lock ( &m );
			if ( from > number ) --from;
			if ( to > number ) --to;
		}
	}

	if ( !Running () || gateway != Me ()->GetGateway ( GATEWAYSTATUS_FILES ) ) return;
	Leave ();
	game->GetWorld ()->plotgenerator.affairs.End ( "the gateway is gone" );

}

// They are out again.  Whoever let them go on finds out where they came from

void BreakIn::Finish ()
{

	std::vector <std::string> const parts = Split ( taken, ';' );
	SetStep ( NOBODY );
	Remember ( parts [0].empty () ? "nothing" : parts [0] );
	if ( parts [0] == "decoy" ) {
		CrissCross::System::MutexHolder lock ( &m );
		fooled [agent].SetDate ( &(game->GetWorld ()->date) );
		reports = agent;
		report.SetDate ( &(game->GetWorld ()->date) );
		report.AdvanceHour ( DECOY_HOURS );
	}
	Diary::Write ( "affair", "Taken: " + taken );

	Trail &trail = game->GetWorld ()->plotgenerator.trail;
	Person *person = game->GetWorld ()->GetPerson ( agent.c_str () );
	if ( !traced && person && person->GetOBJECTID () == OID_AGENT ) trail.Lay ( (Agent *) person, Me ()->GetGateway ( GATEWAYSTATUS_FILES ), company );

	std::string text = "Somebody was in your gateway, and now they are gone. ";
	if ( parts [0] == "decoy" )			text += "They took the first thing they saw, " + parts [1] + ", and looked no further.";
	else if ( parts [0] == "files" )	text += "They have made a copy of " + parts [1] + ( parts.size () > 2 ? " and of " + parts [2] : std::string () ) + ". Your own files are all still there, but the owners will hear where they were.";
	else if ( parts [0] == "program" )	text += "They have deleted " + parts [1] + ". You can buy it again in our shop.";
	else								text += "They found nothing that was worth the trouble, and have left you a note:\n\n\"Is this all you have? I was told that you are somebody.\"";
	if ( trail.Open () && traced && person && person->GetOBJECTID () == OID_AGENT )
		text += "\n\nPC_TraceBack has followed them home. It was " + std::string ( ( (Agent *) person )->handle ) + ", at " + trail.Home () + ".";
	else if ( trail.Open () ) {
		text += "\n\nThe last address they came from was " + trail.First () + ". It is surely not their own, but its logs know the one before.";
		Me ()->GiveLink ( trail.First ().c_str () );
	}
	Affairs::Write ( "internal@uplinkcorp.net", "You had a visitor", text + "\n\nUplink Corporation" );
	game->GetWorld ()->plotgenerator.affairs.End ( "they have left" );

}

void BreakIn::Update ()
{

	if ( unfinished ) {
		unfinished = false;
		CutLine ();
	}

	if ( Running () ) {
		Follow ();
		while ( Running () && SecondsLeft () == 0 ) {
			if ( step == TAKES ) {									// Whoever cuts the line before has lost nothing
				Take ();
				Finish ();
			}
			else SetStep ( step + 1 );
		}
		if ( Running () && !IsRunning ( WINDOW ) ) game->GetInterface ()->GetTaskManager ()->RunSoftware ( WINDOW, 1.0f, true );	// Also when it was closed
	}

	Report ();
	Arrive ();
	if ( visits.empty () || game->GetWorld ()->date.DaysSince ( visits [0].date ) <= BREAKIN_VISIT_DAYS ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		visits.erase ( visits.begin () );
	}
	Dirty ();

}

// ============================================================================
// Lines: name;value, and visit;date;result;gateway


void BreakIn::Load ( DataFormat *data )
{

	char const *text = data->getData ( "breakin" );
	std::vector <std::string> const lines = Split ( text ? text : "", '\n' );

	for ( size_t i = 0; i < lines.size (); ++i ) {

		std::vector <std::string> const parts = Split ( lines [i], ';' );
		if ( parts.size () < 2 ) continue;
		if ( parts [0] == "running" ) {						// Whoever quits has pulled the plug
			unfinished = true;
			step = GETSIN;
			seconds [0] = seconds [1] = seconds [2] = 1000;
			begun.SetDate ( &(game->GetWorld ()->date) );
		}
		else if ( parts [0] == "firewall" )		firewall = parts [1] == "1";
		else if ( parts [0] == "traceback" )	traceback = parts [1] == "1";
		else if ( parts [0] == "fooled" && parts.size () >= 3 ) fooled [parts [1]].SetDate ( parts [2].c_str () );
		else if ( parts [0] == "report" && parts.size () >= 3 ) {
			reports = parts [1];
			report.SetDate ( parts [2].c_str () );
		}
		else if ( parts [0] == "move" && parts.size () >= 6 ) {
			from = atoi ( parts [1].c_str () );
			to = atoi ( parts [2].c_str () );
			movingindex = atoi ( parts [3].c_str () );
			arrives.SetDate ( parts [4].c_str () );
			moving = parts [5];
		}
		else if ( parts [0] == "blocked" ) {
			cut = true;
			blocked.SetDate ( parts [1].c_str () );
		}
		else if ( parts [0] == "visit" && parts.size () >= 4 ) {
			Visit visit;
			visit.date.SetDate ( parts [1].c_str () );
			visit.result = parts [2];
			visit.gateway = parts [3];
			visits.push_back ( visit );
		}

	}

}

void BreakIn::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::string text = std::string ( "firewall;" ) + ( firewall ? "1" : "0" ) + "\ntraceback;" + ( traceback ? "1" : "0" ) + "\n";
	if ( step != NOBODY ) text += "running;1\n";
	for ( std::map <std::string, Date>::const_iterator i = fooled.begin (); i != fooled.end (); ++i ) text += "fooled;" + i->first + ";" + i->second.GetSaveString () + "\n";
	if ( !reports.empty () ) text += "report;" + reports + ";" + report.GetSaveString () + "\n";
	if ( !moving.empty () ) {
		char numbers [64];
		UplinkSnprintf ( numbers, sizeof ( numbers ), "move;%d;%d;%d;", from, to, movingindex );
		text += numbers + arrives.GetSaveString () + ";" + moving + "\n";
	}
	if ( cut ) text += "blocked;" + blocked.GetSaveString () + "\n";
	for ( size_t i = 0; i < visits.size (); ++i ) text += "visit;" + visits [i].date.GetSaveString () + ";" + visits [i].result + ";" + visits [i].gateway + "\n";
	data->insert ( "breakin", text.c_str (), DataFormat::TYPE_STRING );

}
