
#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "lib/synchronizer/dataformat.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/lancomputer.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"

#include "world/generator/backdoors.h"
#include "world/generator/jobs.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/recordgenerator.h"
#include "world/generator/sniffers.h"

#include "mmgr.h"


static char const *const LOGTEXT = "Network card set to promiscuous mode";


static Computer *GetComputer ( std::string const &ip )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( ip.c_str () );
	Computer *comp = vl ? vl->GetComputer () : NULL;
	return comp && comp->isrunning ? comp : NULL;

}


int Sniffers::Detector ( Computer const *comp )
{

	UplinkAssert ( comp );
	if ( strcmp ( comp->companyname, "PLAYER" ) == 0 || strcmp ( comp->companyname, "Uplink" ) == 0 ) return 0;

	Company *company = game->GetWorld ()->GetCompany ( comp->companyname );
	if ( !company ) return 0;

	if ( comp->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME ) return 3;
	if ( comp->TYPE == COMPUTER_TYPE_LAN ) return company->size >= 65 ? 3 : 2;
	if ( comp->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE ) return company->size >= 60 ? 2 : 1;
	return 0;

}

bool Sniffers::Possible ( Computer *comp, int system )
{

	if ( Detector ( comp ) == 0 ) return false;
	if ( comp->TYPE != COMPUTER_TYPE_LAN ) return system == -1;
	return comp->GetOBJECTID () == OID_LANCOMPUTER && ( (LanComputer *) comp )->systems.valid ( system );

}

std::string Sniffers::Stamp ( Date const *date )
{

	char text [32];
	UplinkSnprintf ( text, sizeof ( text ), "%04d%02d%02d%02d%02d%02d", date->GetYear (), date->GetMonth (), date->GetDay (),
					 date->GetHour (), date->GetMinute (), date->GetSecond () );
	return text;

}

std::string Sniffers::Source ( char const *contents )
{

	std::string const text = contents;
	return text.substr ( 0, text.rfind ( ';' ) );

}

std::string Sniffers::Captured ( char const *contents )
{

	std::string const text = contents;
	return text.substr ( text.rfind ( ';' ) + 1 );

}

std::string Sniffers::Describe ( Data const *data )
{

	if ( !data || data->TYPE != DATATYPE_DATA || !data->contents || strncmp ( data->title, "capture_", 8 ) != 0 ) return "";
	std::string const source = Source ( data->contents );
	Computer const *comp = GetComputer ( source.substr ( 0, source.find ( ';' ) ) );
	return ( comp ? std::string ( "CAPTURED TRAFFIC OF " ) + comp->companyname + "\n\n" : "" ) + "There is no text in this file.\nOnly a program can put these packets together.";

}

int Sniffers::Index ( char const *ip, int system ) const
{

	for ( size_t i = 0; i < posts.size (); ++i )
		if ( posts [i].ip == ip && posts [i].system == system ) return (int) i;
	return -1;

}

Sniffers::Post const *Sniffers::Find ( char const *ip, int system ) const
{

	return Get ( Index ( ip, system ) );

}

Sniffers::Post const *Sniffers::Get ( size_t index ) const
{

	return index < posts.size () ? &posts [index] : NULL;

}

size_t Sniffers::Count () const
{

	return posts.size ();

}

void Sniffers::Erase ( int index )
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		posts.erase ( posts.begin () + index );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

char const *Sniffers::Install ( Computer *comp, int system, float version )
{

	UplinkAssert ( comp );
	if ( !Possible ( comp, system ) ) return "No traffic here";

	// One for each computer

	for ( size_t i = 0; i < posts.size (); ++i )
		if ( posts [i].ip == comp->ip ) return "Already installed";
	if ( posts.size () >= SNIFFER_MAXPOSTS ) return "Five are enough";

	Post post;
	post.ip = comp->ip;
	post.system = system;
	post.version = version;
	post.days = 0;
	post.suspicion = 0.0f;
	post.since.SetDate ( &(game->GetWorld ()->date) );
	post.nextday.SetDate ( &(game->GetWorld ()->date) );
	post.nextday.AdvanceDay ( 1 );

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	post.visit = connection->bounceid;
	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), connection->GetGhost (), "PLAYER" );
	log->SetData1 ( LOGTEXT );
	char route [16];										// As on the logs of the connection, so that it can be followed
	UplinkSnprintf ( route, sizeof ( route ), "%d", connection->bounceid );
	log->SetData2 ( route );
	comp->logbank.AddLog ( log );

	{
		CrissCross::System::MutexHolder lock ( &m );
		posts.push_back ( post );
	}
	game->GetWorld ()->plotgenerator.Dirty ();
	return NULL;

}

bool Sniffers::FindLogin ( Computer *comp, std::string &ip, std::string &name, std::string &code )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	std::vector <Computer *> others;
	std::vector <LogInRecord *> logins;

	DArray <VLocation *> *places = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i < places->size (); ++i ) {

		Computer *other = places->valid (i) ? places->get (i)->GetComputer () : NULL;
		if ( !other || other == comp || !other->isrunning || strcmp ( other->companyname, comp->companyname ) != 0 ) continue;
		if ( !Backdoors::Possible ( other ) || player->HasAccount ( other->ip ) != -1 ) continue;
		if ( other->TYPE == COMPUTER_TYPE_PUBLICBANKSERVER ) continue;					// Those are the accounts of its customers

		// Somebody who works there, never the administrator

		LogInRecord *login = NULL;
		for ( int j = other->recordbank.FindNextRecord ( OID_LOGINRECORD ); j != -1; j = other->recordbank.FindNextRecord ( OID_LOGINRECORD, j ) ) {
			LogInRecord *record = (LogInRecord *) other->recordbank.GetRecord ( j );
			if ( !login && record->getSecurity () != 1 && strcmp ( record->getName (), RECORDBANK_ADMIN ) != 0 ) login = record;
		}
		if ( !login ) continue;
		others.push_back ( other );
		logins.push_back ( login );

	}
	delete places;

	if ( others.empty () ) return false;
	int const index = NumberGenerator::RandomNumber ( (int) others.size () );
	ip = others [index]->ip;
	name = logins [index]->getName ();
	code = logins [index]->getPassword ();
	return true;

}

std::string Sniffers::GiveLogin ( Computer *comp )
{

	std::string ip, name, code;
	if ( !FindLogin ( comp, ip, name, code ) ) return "";
	game->GetWorld ()->GetPlayer ()->GiveOrRemoveCode ( ip.c_str (), name.c_str (), code.c_str () );
	return ip + "  " + name + " / " + code;

}

// Can more traffic of this source be added to a file?  Not if somebody has ordered such traffic later

static bool Ordered ( LList <Mission *> const &missions, std::string const &source, Data const *file, bool &fits )
{

	for ( size_t i = 0; i < missions.size (); ++i ) {
		Mission const *mission = missions.valid (i) ? missions.get (i) : NULL;
		if ( !mission || mission->TYPE != MISSION_HARVEST || source != std::string ( mission->completionA ) + ";" + mission->completionC ) continue;
		fits = Jobs::Fits ( mission, file );
		return true;
	}
	return false;

}

static bool Joins ( Data const *file, std::string const &source )
{

	if ( !file || file->TYPE != DATATYPE_DATA || !file->contents || strncmp ( file->title, "capture_", 8 ) != 0 || file->encrypted || file->compressed || file->corrupt ||
		 Sniffers::Source ( file->contents ) != source ) return false;
	bool fits = true;
	if ( !Ordered ( game->GetWorld ()->GetPlayer ()->missions, source, file, fits ) )
		Ordered ( ( (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" ) )->missions, source, file, fits );
	return fits;

}

// Takes them out of the memory, if one file of this size has a place then

static bool TakeOut ( DataBank &memory, std::vector <Data *> const &parts, int size )
{

	int room = 0;
	for ( size_t i = 0; i < memory.GetSize () && room < size; ++i ) {
		Data const *there = memory.get (i);
		room = !there || std::find ( parts.begin (), parts.end (), there ) != parts.end () ? room + 1 : 0;
	}
	if ( room < size ) return false;

	bool const wiped = memory.formatted;
	for ( size_t i = memory.GetDataSize (); i-- > 0; )
		if ( std::find ( parts.begin (), parts.end (), memory.GetDataFile (i) ) != parts.end () ) memory.RemoveDataFile (i);
	memory.setFormatted ( wiped );
	return true;

}

char const *Sniffers::Collect ( char const *ip, int system, std::string &login, int *total )
{

	login = "";
	int const index = Index ( ip, system );
	if ( index == -1 ) return "Nothing installed";
	int const days = posts [index].days;
	if ( days < 1 ) return "Nothing captured yet";

	DataBank &memory = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	char title [SIZE_DATA_TITLE];
	UplinkSnprintf ( title, sizeof ( title ), "capture_%06d", NumberGenerator::RandomNumber ( 1000000 ) );

	// The text tells the client whose traffic it is, and when it was fetched

	char contents [96];
	UplinkSnprintf ( contents, sizeof ( contents ), "%s;%d;", ip, system );
	std::string stamp = Stamp ( &(game->GetWorld ()->date) );

	// One file with what is there already.  It is as old as its oldest part

	int size = days;
	std::vector <Data *> parts;
	std::string const source = Source ( contents );
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Data *file = memory.GetDataFile (i);
		if ( !Joins ( file, source ) ) continue;
		parts.push_back ( file );
		size += file->size;
	}
	if ( !parts.empty () ) {
		std::string const first = parts [0]->title;
		std::string oldest = stamp;
		for ( size_t i = 0; i < parts.size (); ++i ) oldest = std::min ( oldest, Captured ( parts [i]->contents ) );
		if ( TakeOut ( memory, parts, size ) ) {
			UplinkStrncpy ( title, first.c_str (), sizeof ( title ) );
			stamp = oldest;
		}
		else size = days;
	}
	if ( total ) *total = size;

	Data *data = new Data ();
	data->SetTitle ( title );
	data->SetDetails ( DATATYPE_DATA, size, 0, 0, 0, 1.0f, SOFTWARETYPE_NONE, ( contents + stamp ).c_str () );
	if ( !memory.insert ( data ) ) {
		data->Deleteme ( true );
		return "Not enough free storage";
	}

	{
		CrissCross::System::MutexHolder lock ( &m );
		posts [index].days = 0;
	}
	game->GetWorld ()->plotgenerator.Dirty ();

	Computer *comp = GetComputer ( ip );
	if ( comp && days >= 3 && NumberGenerator::RandomNumber ( 3 ) == 0 ) login = GiveLogin ( comp );
	return NULL;

}

void Sniffers::Remove ( char const *ip, int system )
{

	int const index = Index ( ip, system );
	if ( index != -1 ) Erase ( index );

}

void Sniffers::Forget ( char const *ip )
{

	for ( size_t i = posts.size (); i-- > 0; ) if ( posts [i].ip == ip ) Erase ( (int) i );

}

void Sniffers::Noticed ( char const *ip, unsigned long visit )
{

	for ( size_t i = 0; i < posts.size (); ++i ) {
		if ( posts [i].ip != ip || visit <= posts [i].visit ) continue;
		{
			CrissCross::System::MutexHolder lock ( &m );
			posts [i].suspicion += SNIFFER_NOTICED;
		}
		game->GetWorld ()->plotgenerator.Dirty ();
	}

}

void Sniffers::MarkLog ( char const *ip )
{

	Computer *comp = GetComputer ( ip );
	if ( !comp ) return;

	// Who left it?  Without a log nobody knows

	for ( size_t i = 0; i < comp->logbank.logs.size (); ++i ) {
		AccessLog *log = comp->logbank.logs.valid (i) ? comp->logbank.logs.get (i) : NULL;
		if ( log && log->data1 && strcmp ( log->data1, LOGTEXT ) == 0 && log->SUSPICIOUS == LOG_NOTSUSPICIOUS )
			log->SetSuspicious ( LOG_SUSPICIOUS );
	}

}

void Sniffers::Update ()
{

	Player *player = game->GetWorld ()->GetPlayer ();

	for ( size_t i = 0; i < posts.size (); ++i ) {

		// Not while the player is inside

		if ( player->IsConnected () && posts [i].ip == player->GetConnection ()->GetTarget () ) continue;

		Computer *comp = GetComputer ( posts [i].ip );
		if ( !comp || !Possible ( comp, posts [i].system ) ) {
			Erase ( (int) i-- );
			continue;
		}

		float const daily = std::max ( (float) SNIFFER_LEAST, SNIFFER_BASE + SNIFFER_PERLEVEL * Detector ( comp ) - SNIFFER_PERVERSION * ( posts [i].version - 1 ) );

		while ( posts [i].suspicion < 100.0f && game->GetWorld ()->date.After ( &posts [i].nextday ) ) {
			float const chance = SNIFFER_LOW + ( SNIFFER_HIGH - SNIFFER_LOW ) * NumberGenerator::RandomNumber ( 1001 ) / 1000.0f;
			{
				CrissCross::System::MutexHolder lock ( &m );
				posts [i].nextday.AdvanceDay ( 1 );
				posts [i].suspicion += daily * chance;
				++posts [i].days;
			}
			game->GetWorld ()->plotgenerator.Dirty ();
		}

		if ( posts [i].suspicion >= 100.0f ) {
			std::string const ip = posts [i].ip;
			int const system = posts [i].system;
			MarkLog ( ip.c_str () );
			Erase ( (int) i-- );
			Jobs::SnifferFound ( ip, system );
		}

	}

}


// One text for all: address;system;version;days;suspicion;date|

void Sniffers::Load ( DataFormat *data )
{

	posts.clear ();
	char const *text = data->getData ( "sniffers" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t const end = rest.find ( '|' );
		std::string part = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );

		std::vector <std::string> fields;
		for ( size_t split = part.find ( ';' ); fields.size () < 5 && split != std::string::npos; split = part.find ( ';' ) ) {
			fields.push_back ( part.substr ( 0, split ) );
			part = part.substr ( split + 1 );
		}
		if ( fields.size () < 5 ) continue;

		Post post;
		post.ip = fields [0];
		post.system = atoi ( fields [1].c_str () );
		post.version = (float) atoi ( fields [2].c_str () );
		post.days = atoi ( fields [3].c_str () );
		post.suspicion = atoi ( fields [4].c_str () ) / 100.0f;		// No point or comma, whatever the language is
		size_t const since = part.find ( ';' );
		post.nextday.SetDate ( part.substr ( 0, since ).c_str () );
		if ( since == std::string::npos )	post.since.SetDate ( &(game->GetWorld ()->date) );
		else								post.since.SetDate ( part.substr ( since + 1 ).c_str () );
		size_t const visit = since == std::string::npos ? since : part.find ( ';', since + 1 );
		post.visit = visit == std::string::npos ? 0 : strtoul ( part.c_str () + visit + 1, NULL, 10 );
		posts.push_back ( post );

	}

}

void Sniffers::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::string text;
	for ( size_t i = 0; i < posts.size (); ++i ) {
		char numbers [96];
		UplinkSnprintf ( numbers, sizeof ( numbers ), ";%d;%d;%d;%d;", posts [i].system, (int) posts [i].version, posts [i].days,
						 (int) ( posts [i].suspicion * 100 + 0.5f ) );
		text += posts [i].ip + numbers + posts [i].nextday.GetSaveString () + ";" + posts [i].since.GetSaveString ();
		UplinkSnprintf ( numbers, sizeof ( numbers ), ";%lu|", posts [i].visit );
		text += numbers;
	}
	data->insert ( "sniffers", text.c_str (), DataFormat::TYPE_STRING );

}
