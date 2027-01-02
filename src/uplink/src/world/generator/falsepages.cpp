
#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/diary.h"
#include "game/data/data.h"

#include "interface/localinterface/hud_interface.h"

#include "lib/synchronizer/dataformat.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/logbank.h"

#include "world/generator/affairs.h"
#include "world/generator/consequencegenerator.h"
#include "world/generator/falsepages.h"
#include "world/generator/filetexts.h"
#include "world/generator/jobs.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/relations.h"
#include "world/generator/sniffers.h"
#include "world/generator/worldgenerator.h"

#include "mmgr.h"


static char const *const LOGTEXT = "Changed address of ";
static char const *const HEAD = "FALSEPAGE;";
static int const SHOWN = 8;							// Lines of a list, the File Viewer has 12


static Computer *GetComputer ( std::string const &ip )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( ip.c_str () );
	Computer *comp = vl ? vl->GetComputer () : NULL;
	return comp && comp->isrunning ? comp : NULL;

}

int FalsePages::Level ( Computer const *nameserver )
{

	UplinkAssert ( nameserver );
	if ( nameserver->TYPE != COMPUTER_TYPE_NAMESERVER ) return 0;
	Company const *company = game->GetWorld ()->GetCompany ( nameserver->companyname );
	if ( !company || strcmp ( company->name, "Uplink" ) == 0 || strcmp ( company->name, "Government" ) == 0 ) return 0;
	return company->size >= FALSEPAGE_SIZE3 ? 3 : company->size >= FALSEPAGE_SIZE2 ? 2 : 1;

}

int FalsePages::Index ( std::string const &company ) const
{

	for ( size_t i = 0; i < pages.size (); ++i ) if ( pages [i].company == company ) return (int) i;
	return -1;

}

FalsePages::Page const *FalsePages::Find ( std::string const &company ) const
{

	return Get ( Index ( company ) );

}

FalsePages::Page const *FalsePages::Get ( size_t index ) const
{

	return index < pages.size () ? &pages [index] : NULL;

}

size_t FalsePages::Count () const
{

	return pages.size ();

}

void FalsePages::Erase ( int index )
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		pages.erase ( pages.begin () + index );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

void FalsePages::NextVisitor ( Date &date )
{

	date.AdvanceSecond ( 60 * FALSEPAGE_SOONEST + NumberGenerator::RandomNumber ( 60 * ( FALSEPAGE_LATEST - FALSEPAGE_SOONEST ) + 1 ) );

}

char const *FalsePages::Plant ( Computer *nameserver, int version )
{

	UplinkAssert ( nameserver );
	if ( Level ( nameserver ) == 0 ) return "Only on the name server of a company";
	if ( nameserver->security.IsRunning_Proxy () ) return "Denied access by Proxy Server";		// As for every change of a record
	if ( Find ( nameserver->companyname ) ) return "Your page is there already";
	if ( pages.size () >= FALSEPAGE_MOST ) return "Three pages are enough";

	char address [SIZE_VLOCATION_IP];
	WorldGenerator::GenerateIP ( address, sizeof ( address ) );

	Page page;
	page.company = nameserver->companyname;
	page.server = nameserver->ip;
	page.address = address;
	page.version = version;
	page.logins = 0;
	page.suspicion = 0.0f;
	page.since.SetDate ( &(game->GetWorld ()->date) );
	page.next.SetDate ( &(game->GetWorld ()->date) );
	NextVisitor ( page.next );

	Connection const *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	page.visit = connection->bounceid;
	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), connection->GetGhost (), "PLAYER" );
	log->SetData1 ( ( LOGTEXT + page.company ).c_str () );
	nameserver->logbank.AddLog ( log );

	{
		CrissCross::System::MutexHolder lock ( &m );
		pages.push_back ( page );
	}
	game->GetWorld ()->plotgenerator.Dirty ();
	Diary::Write ( "false page", page.company );
	return NULL;

}

// ============================================================================
// The list
//
// contents: FALSEPAGE;address of the name server;time;name/code,name/code


static std::vector <std::string> Fields ( Data const *data )
{

	std::vector <std::string> fields;
	if ( !data || !data->contents || strncmp ( data->contents, HEAD, strlen ( HEAD ) ) != 0 ) return fields;
	std::string rest = data->contents + strlen ( HEAD );
	for ( int i = 0; i < 2; ++i ) {
		size_t const end = rest.find ( ';' );
		if ( end == std::string::npos ) return std::vector <std::string> ();
		fields.push_back ( rest.substr ( 0, end ) );
		rest = rest.substr ( end + 1 );
	}
	fields.push_back ( rest );
	return fields;

}

std::string FalsePages::Source ( Data const *data )
{

	std::vector <std::string> const fields = Fields ( data );
	return fields.empty () ? "" : fields [0];

}

std::string FalsePages::Collected ( Data const *data )
{

	std::vector <std::string> const fields = Fields ( data );
	return fields.empty () ? "" : fields [1];

}

int FalsePages::NumLogins ( Data const *data )
{

	std::vector <std::string> const fields = Fields ( data );
	return fields.empty () ? 0 : (int) std::count ( fields [2].begin (), fields [2].end (), '/' );

}

std::string FalsePages::Describe ( Data const *data )
{

	std::vector <std::string> const fields = Fields ( data );
	if ( fields.empty () ) return "";
	Computer const *comp = GetComputer ( fields [0] );

	// Two in a line when they fit, and the last line says how many there was no room for

	std::string text = comp ? std::string ( "CUSTOMERS OF " ) + comp->companyname + "\n\n" : "";
	std::string line, rest = fields [2];
	int lines = 0, left = NumLogins ( data );
	for ( ; left > 0 && lines < SHOWN; --left ) {
		size_t const end = rest.find ( ',' );
		std::string login = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );
		size_t const slash = login.find ( '/' );
		if ( slash != std::string::npos ) login.replace ( slash, 1, " / " );
		if ( !line.empty () && line.size () + 3 + login.size () > (size_t) FileTexts::COLUMNS ) {
			text += line + "\n";
			line = "";
			if ( ++lines == SHOWN ) break;
		}
		line += ( line.empty () ? "" : "   " ) + login;
	}
	if ( !line.empty () ) text += line + "\n";
	if ( left > 0 ) {
		char more [32];
		UplinkSnprintf ( more, sizeof ( more ), "... and %d more", left );
		text += more;
	}
	return text;

}

// The customers write their names as they like

static std::string Visitor ()
{

	std::string name = NameGenerator::AnyPersonName ( NumberGenerator::RandomNumber ( 2 ) == 0 );
	size_t const space = name.find ( ' ' );
	switch ( NumberGenerator::RandomNumber ( 3 ) ) {
		case 0:		name = name.substr ( 0, 1 ) + "." + name.substr ( space + 1 );		break;
		case 1:		name = name.substr ( space + 1 );									break;
		default:	name = name.substr ( 0, space ) + name.substr ( space + 1, 1 );		break;
	}
	for ( size_t i = 0; i < name.size (); ++i ) if ( name [i] >= 'A' && name [i] <= 'Z' ) name [i] += 'a' - 'A';
	char number [8];
	UplinkSnprintf ( number, sizeof ( number ), "%d", 10 + NumberGenerator::RandomNumber ( 90 ) );
	if ( NumberGenerator::RandomNumber ( 2 ) == 0 ) name += number;
	return name + "/" + NameGenerator::GeneratePassword ();

}

char const *FalsePages::Fetch ( std::string const &company, std::string &login )
{

	login = "";
	int const index = Index ( company );
	if ( index == -1 ) return "There is no page";
	Player *player = game->GetWorld ()->GetPlayer ();
	if ( player->IsConnected () ) return "Only from home";
	int const logins = pages [index].logins;
	if ( logins < 1 ) return "Nobody was there yet";

	char title [SIZE_DATA_TITLE];
	UplinkSnprintf ( title, sizeof ( title ), "logins_%06d", NumberGenerator::RandomNumber ( 1000000 ) );
	std::string contents = HEAD + pages [index].server + ";" + Sniffers::Stamp ( &(game->GetWorld ()->date) ) + ";";
	for ( int i = 0; i < logins; ++i ) contents += ( i ? "," : "" ) + Visitor ();

	Data *data = new Data ();
	data->SetTitle ( title );
	data->SetDetails ( DATATYPE_DATA, 1, 0, 0, 0, 1.0f, SOFTWARETYPE_NONE, contents.c_str () );
	if ( !player->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank.insert ( data ) ) {
		data->Deleteme ( true );
		return "Not enough free storage";
	}

	// Some who work there are customers as well, and use the same code twice

	Computer *comp = GetComputer ( pages [index].server );
	std::string ip, name, code;
	if ( comp && logins >= FALSEPAGE_LOGINFROM && NumberGenerator::RandomNumber ( 3 ) == 0 && Sniffers::FindLogin ( comp, ip, name, code ) ) {
		player->GiveLink ( ip.c_str () );
		player->GiveOrRemoveCode ( ip.c_str (), name.c_str (), code.c_str () );
		login = ip + "  " + name + " / " + code;
	}
	Erase ( index );
	return NULL;

}

// ============================================================================
// The administrator


void FalsePages::Noticed ( char const *ip, unsigned long visit )
{

	for ( size_t i = 0; i < pages.size (); ++i ) {
		if ( pages [i].server != ip || visit <= pages [i].visit ) continue;
		{
			CrissCross::System::MutexHolder lock ( &m );
			pages [i].suspicion += FALSEPAGE_NOTICED;
		}
		game->GetWorld ()->plotgenerator.Dirty ();
	}

}

void FalsePages::Forget ( char const *ip )
{

	for ( size_t i = pages.size (); i-- > 0; ) if ( pages [i].server == ip ) Erase ( (int) i );

}

void FalsePages::Blame ( Computer *nameserver )
{

	// The log of the change tells it.  Without one nobody knows

	LogBank &bank = nameserver->logbank;
	for ( size_t i = 0; i < bank.logs.size (); ++i ) {
		AccessLog const *log = bank.logs.valid (i) ? bank.logs.get (i) : NULL;
		if ( !log || log->TYPE == LOG_TYPE_DELETED ) continue;
		AccessLog const *first = log;
		while ( first->originallog ) first = first->originallog;
		if ( !first->data1 || strncmp ( first->data1, LOGTEXT, strlen ( LOGTEXT ) ) != 0 || strcmp ( first->fromname, "PLAYER" ) != 0 ) continue;
		if ( log != first ) continue;											// Somebody has changed it
		ConsequenceGenerator::CaughtHacking ( game->GetWorld ()->GetPlayer (), nameserver, false );
		return;
	}

}

// The jobs say it themselves

void FalsePages::Gone ( std::string const &company )
{

	LList <Mission *> const &missions = game->GetWorld ()->GetPlayer ()->missions;
	for ( size_t i = 0; i < missions.size (); ++i )
		if ( missions.get (i)->TYPE == MISSION_PHISHING && missions.get (i)->completionC && company == missions.get (i)->completionC ) return;
	Affairs::Write ( "DNS Poisoner", "Your false page is gone", "The name server of " + company + " does not answer any more, so nobody is sent to your page there. The page is closed, and the logins that it had collected are lost." );

}

void FalsePages::Update ()
{

	Player *player = game->GetWorld ()->GetPlayer ();

	for ( size_t i = 0; i < pages.size (); ++i ) {

		Computer *comp = GetComputer ( pages [i].server );
		if ( !comp || Level ( comp ) == 0 ) {
			std::string const company = pages [i].company;
			Erase ( (int) i-- );
			Gone ( company );
			continue;
		}

		// Not while the player is inside

		if ( player->IsConnected () && pages [i].server == player->GetConnection ()->GetTarget () ) continue;

		float const usual = std::max ( (float) FALSEPAGE_LEAST, (float) ( FALSEPAGE_BASE + FALSEPAGE_PERLEVEL * Level ( comp ) - FALSEPAGE_PERVERSION * ( pages [i].version - 1 ) ) );

		while ( pages [i].suspicion < 100.0f && game->GetWorld ()->date.After ( &pages [i].next ) ) {
			float const chance = SNIFFER_LOW + ( SNIFFER_HIGH - SNIFFER_LOW ) * NumberGenerator::RandomNumber ( 1001 ) / 1000.0f;
			{
				CrissCross::System::MutexHolder lock ( &m );
				NextVisitor ( pages [i].next );
				pages [i].suspicion += usual * chance;
				++pages [i].logins;
			}
			game->GetWorld ()->plotgenerator.Dirty ();
			if ( pages [i].suspicion < 100.0f && pages [i].logins == Jobs::LoginsOrdered ( pages [i].server ) ) HUDInterface::NormalSpeed ();
		}

		if ( pages [i].suspicion >= 100.0f ) {
			std::string const server = pages [i].server;
			Diary::Write ( "false page found", pages [i].company );
			Erase ( (int) i-- );
			Jobs::PageFound ( server );
			Blame ( comp );
		}

	}

}

// One text for all: company;server;address;version;logins;suspicion;next;since|

void FalsePages::Load ( DataFormat *data )
{

	pages.clear ();
	char const *text = data->getData ( "falsepages" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t const end = rest.find ( '|' );
		std::string part = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );

		std::vector <std::string> fields;
		for ( size_t split = part.find ( ';' ); split != std::string::npos; split = part.find ( ';' ) ) {
			fields.push_back ( part.substr ( 0, split ) );
			part = part.substr ( split + 1 );
		}
		fields.push_back ( part );
		if ( fields.size () != 9 ) continue;

		Page page;
		page.company = fields [0];
		page.server = fields [1];
		page.address = fields [2];
		page.version = atoi ( fields [3].c_str () );
		page.logins = atoi ( fields [4].c_str () );
		page.suspicion = atoi ( fields [5].c_str () ) / 100.0f;		// No point or comma, whatever the language is
		page.next.SetDate ( fields [6].c_str () );
		page.since.SetDate ( fields [7].c_str () );
		page.visit = strtoul ( fields [8].c_str (), NULL, 10 );
		pages.push_back ( page );

	}

}

void FalsePages::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::string text;
	for ( size_t i = 0; i < pages.size (); ++i ) {
		char numbers [64];
		UplinkSnprintf ( numbers, sizeof ( numbers ), ";%d;%d;%d;", pages [i].version, pages [i].logins, (int) ( pages [i].suspicion * 100 + 0.5f ) );
		text += pages [i].company + ";" + pages [i].server + ";" + pages [i].address + numbers;
		text += std::string ( pages [i].next.GetSaveString () ) + ";";
		text += pages [i].since.GetSaveString ();
		UplinkSnprintf ( numbers, sizeof ( numbers ), ";%lu|", pages [i].visit );
		text += numbers;
	}
	data->insert ( "falsepages", text.c_str (), DataFormat::TYPE_STRING );

}
