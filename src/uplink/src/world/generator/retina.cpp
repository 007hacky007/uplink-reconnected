
#include "stdafx.h"

#include <string.h>

#include <algorithm>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "lib/synchronizer/dataformat.h"

#include "world/world.h"
#include "world/person.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/recordbank.h"
#include "world/computer/computerscreen/highsecurityscreen.h"
#include "world/computer/computerscreen/menuscreen.h"

#include "world/generator/medical.h"
#include "world/generator/newsdatabase.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/retina.h"

#include "mmgr.h"

static int const SAMPLESIZE = 2;


Computer *Retina::Archive ()
{

	Computer *medical = game->GetWorld ()->GetComputer ( COMPUTERNAME_MEDICALDATABASE );
	return medical && medical->isrunning ? medical : game->GetWorld ()->GetComputer ( "International Social Security Database" );

}

bool Retina::CanWork ( char const *name )
{

	Person *person = game->GetWorld ()->GetPerson ( name );
	Computer *archive = Archive ();
	return person && person->GetOBJECTID () == OID_PERSON && person->istargetable && person->photoindex < 1000 &&			// Those are of stories
		   person->GetStatus () == PERSON_STATUS_NONE &&
		   archive && archive->recordbank.GetRecordFromName ( name );

}

void Retina::Fill ()
{

	std::vector <std::string> staff;
	for ( size_t i = 0; i < editors.size (); ++i )
		if ( CanWork ( editors [i].c_str () ) ) staff.push_back ( editors [i] );
	if ( staff.size () == NUM_EDITORS ) return;

	std::vector <std::string> others;
	DArray <char const *> *people = game->GetWorld ()->people.ConvertIndexToDArray ();
	for ( size_t i = 0; i < people->size (); ++i )
		if ( people->valid (i) && std::find ( staff.begin (), staff.end (), people->get (i) ) == staff.end () && CanWork ( people->get (i) ) )
			others.push_back ( people->get (i) );
	delete people;

	while ( staff.size () < NUM_EDITORS && !others.empty () ) {
		int const index = NumberGenerator::RandomNumber ( (int) others.size () );
		staff.push_back ( others [index] );
		others.erase ( others.begin () + index );
	}

	{
		CrissCross::System::MutexHolder lock ( &m );
		editors = staff;
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

void Retina::Change ()
{

	Fill ();

	std::vector <std::string> others;
	for ( size_t i = 0; i < editors.size (); ++i )
		if ( editors [i] != editor ) others.push_back ( editors [i] );

	{
		CrissCross::System::MutexHolder lock ( &m );
		editor = others.empty () ? "" : others [NumberGenerator::RandomNumber ( (int) others.size () )];
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

void Retina::Lock ( Computer *comp )
{

	UplinkAssert ( comp );

	// The page with the locks keeps what was opened

	for ( size_t i = 0; i < comp->screens.size (); ++i ) {
		ComputerScreen *page = comp->GetComputerScreen ( (int) i );
		if ( !page || page->GetOBJECTID () != OID_HIGHSECURITYSCREEN ) continue;
		LList <MenuScreenOption *> &systems = ( (HighSecurityScreen *) page )->systems;
		for ( size_t j = 0; j < systems.size (); ++j ) {
			ComputerScreen *lock = comp->GetComputerScreen ( systems.get (j)->nextpage );
			if ( lock && lock->GetOBJECTID () == OID_RETINASCREEN ) systems.get (j)->SetSecurity ( 10 );
		}
	}

}

Person *Retina::OnDuty ()
{

	Date const *now = &(game->GetWorld ()->date);

	if ( editor.empty () ) {
		CrissCross::System::MutexHolder lock ( &m );
		nextduty.SetDate ( now );
		nextduty.AdvanceDay ( DAYS_EDITORDUTY );
	}

	if ( editor.empty () || !CanWork ( editor.c_str () ) ) Change ();

	// Nobody goes home while the player is there

	Player *player = game->GetWorld ()->GetPlayer ();
	Computer *database = game->GetWorld ()->GetComputer ( COMPUTERNAME_NEWSDATABASE );
	bool const there = player->IsConnected () && database && strcmp ( player->GetConnection ()->GetTarget (), database->ip ) == 0;

	if ( now->After ( &nextduty ) && !there ) {
		{
			CrissCross::System::MutexHolder lock ( &m );
			while ( now->After ( &nextduty ) ) nextduty.AdvanceDay ( DAYS_EDITORDUTY );
		}
		Change ();
	}

	return editor.empty () ? NULL : game->GetWorld ()->GetPerson ( editor.c_str () );

}

void Retina::Noticed ()
{

	OnDuty ();
	Change ();

}


// ============================================================================
// Samples


std::string Retina::SampleName ( Person const *person )
{

	UplinkAssert ( person );
	std::string name = person->name;
	std::replace ( name.begin (), name.end (), ' ', '_' );
	return "retina_" + name + ".scan";

}

Data *Retina::MakeSample ( Person const *person )
{

	Data *data = new Data ();
	data->SetTitle ( SampleName ( person ).c_str () );
	data->SetDetails ( DATATYPE_DATA, SAMPLESIZE, 0, 0, 0, 1.0f, SOFTWARETYPE_NONE, person->name );		// The file name can be too long for all of it
	return data;

}

bool Retina::IsSample ( Data const *data )
{

	return data && data->contents && data->TYPE == DATATYPE_DATA && strncmp ( data->title, "retina_", 7 ) == 0;

}

void Retina::DownloadSample ( Person const *person )
{

	DataBank &memory = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	Data *sample = MakeSample ( person );
	std::string const title = sample->title;

	if ( memory.ContainsData ( title.c_str () ) ) {
		sample->Deleteme ( true );
		create_msgbox ( "Error", "This sample is in your storage already" );
	}
	else if ( !memory.insert ( sample ) ) {
		sample->Deleteme ( true );
		create_msgbox ( "Error", "Not enough free storage.\nA retina sample needs 2 GB" );
	}
	else create_msgbox ( "Success", ( "Copied " + title ).c_str () );

}


// ============================================================================
// Prints


float Retina::Speed ( float version )
{

	return version >= 3.0f ? 2.4f : version >= 2.0f ? 1.6f : 1.0f;

}

void Retina::KeepPrint ( Person const *person )
{

	UplinkAssert ( person );
	Date until;
	until.SetDate ( &(game->GetWorld ()->date) );
	until.AdvanceDay ( DAYS_PRINTKEPT );

	{
		CrissCross::System::MutexHolder lock ( &m );
		prints [person->name].SetDate ( &until );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

bool Retina::HasPrint ( Person const *person ) const
{

	if ( !person ) return false;
	std::map <std::string, Date>::const_iterator const found = prints.find ( person->name );
	return found != prints.end () && found->second.After ( &(game->GetWorld ()->date) );

}

std::vector <std::string> Retina::Printed () const
{

	std::vector <std::string> people;
	for ( std::map <std::string, Date>::const_iterator i = prints.begin (); i != prints.end (); ++i )
		if ( i->second.After ( &(game->GetWorld ()->date) ) ) people.push_back ( i->first );
	return people;

}

int Retina::PrintDays ( Person const *person ) const
{

	if ( !HasPrint ( person ) ) return 0;
	Date until;
	until.SetDate ( &(prints.find ( person->name )->second) );
	return until.DaysSince ( game->GetWorld ()->date ) + 1;

}


// ============================================================================
// Names and dates, each closed by ;


static std::vector <std::string> Split ( char const *text )
{

	std::vector <std::string> fields;
	std::string rest = text ? text : "";
	for ( size_t end = rest.find ( ';' ); end != std::string::npos; end = rest.find ( ';' ) ) {
		fields.push_back ( rest.substr ( 0, end ) );
		rest = rest.substr ( end + 1 );
	}
	return fields;

}

void Retina::Load ( DataFormat *data )
{

	editors = Split ( data->getData ( "editors" ) );

	std::vector <std::string> const duty = Split ( data->getData ( "editor" ) );
	editor = duty.size () == 2 ? duty [0] : "";
	if ( !editor.empty () ) nextduty.SetDate ( duty [1].c_str () );

	prints.clear ();
	std::vector <std::string> const kept = Split ( data->getData ( "prints" ) );
	for ( size_t i = 0; i + 1 < kept.size (); i += 2 ) prints [kept [i]].SetDate ( kept [i + 1].c_str () );

}

void Retina::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );

	std::string names, kept;
	for ( size_t i = 0; i < editors.size (); ++i ) names += editors [i] + ";";
	for ( std::map <std::string, Date>::const_iterator i = prints.begin (); i != prints.end (); ++i )
		if ( i->second.After ( &(game->GetWorld ()->date) ) ) kept += i->first + ";" + i->second.GetSaveString () + ";";

	data->insert ( "editors", names.c_str (), DataFormat::TYPE_STRING );
	data->insert ( "editor", editor.empty () ? "" : ( editor + ";" + nextduty.GetSaveString () + ";" ).c_str (), DataFormat::TYPE_STRING );
	data->insert ( "prints", kept.c_str (), DataFormat::TYPE_STRING );

}

