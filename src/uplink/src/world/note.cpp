
#include "stdafx.h"

#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/note.h"

#include "mmgr.h"

static CrissCross::System::Mutex m;


Note::Note ()
{

	title = NULL;
	body = NULL;
	locked = false;
	kept = false;

	SetTitle ( "" );
	SetBody ( "" );

}

Note::~Note ()
{

	delete [] title;
	delete [] body;

}

void Note::Keep ()
{

	kept = true;

}

void Note::Changed ()
{

	if ( kept ) Dirty ();

}

void Note::SetTitle ( char const *newtitle )
{

	CrissCross::System::MutexHolder lock ( &m );

	delete [] title;
	title = new char [strlen ( newtitle ) + 1];
	strcpy ( title, newtitle );
	Changed ();

}

void Note::SetBody ( char const *newbody )
{

	CrissCross::System::MutexHolder lock ( &m );

	delete [] body;
	body = new char [strlen ( newbody ) + 1];
	strcpy ( body, newbody );
	Changed ();

}

void Note::SetDate ( Date const *newdate )
{

	CrissCross::System::MutexHolder lock ( &m );
	date.SetDate ( newdate );
	Changed ();

}

char const *Note::GetTitle () const
{

	UplinkAssert ( title );
	return title;

}

char const *Note::GetBody () const
{

	UplinkAssert ( body );
	return body;

}

void Note::SaveNote ()
{

	SetDate ( &(game->GetWorld ()->date) );

	SgPlaySound ( "sounds/newmail.wav", false );

	game->GetWorld ()->GetPlayer ()->GiveNote ( this );

}

void Note::Load ( DataFormat *data )
{

	UplinkObject::Load ( data );
	kept = true;

	char const *text = data->getData ( "title" );
	title = text ? cc_newstr ( text ) : NULL;
	text = data->getData ( "body" );
	body = text ? cc_newstr ( text ) : NULL;
	date.SetDate ( data->getData ( "date" ) );

}

DataFormat *Note::Save ( bool &children, bool &removed )
{

	CrissCross::System::MutexHolder lock ( &m );

	DataFormat *data = UplinkObject::Save ( children, removed );

	data->insert ( "title", title, DataFormat::TYPE_STRING );
	data->insert ( "body", body, DataFormat::TYPE_STRING );
	data->insert ( "date", date.GetSaveString ().c_str (), DataFormat::TYPE_STRING );

	return data;

}

int Note::GetOBJECTID () const
{

	return OID_NOTE;

}
