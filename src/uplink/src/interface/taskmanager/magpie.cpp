#include <string.h>

#include <algorithm>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/filetexts.h"
#include "world/generator/satellites.h"

#include "interface/taskmanager/filecopier.h"
#include "interface/taskmanager/magpie.h"

#include "mmgr.h"

static int const WIDTH = 180;
static int const ROW = 15;


Magpie::Magpie () : WindowTask ( "magpie", "Magpie", WIDTH )
{

	source = NULL;
	index = 0;
	bounceid = 0;
	copied = 0;

}

void Magpie::CreateParts ()
{

	AddPart ( "file", 0, 0, 13, WIDTH, ROW, "Select a file on the server", "What it is copying" );
	EclRegisterButtonCallbacks ( PartName ( "file" ).c_str (), PanelDraw, NULL, NULL, NULL );
	AddPart ( "bar", 0, 0, 13 + ROW, 0, ROW, "", "How much of the file is there" );
	EclRegisterButtonCallbacks ( PartName ( "bar" ).c_str (), ProgressDraw, NULL, NULL, NULL );

}

static DataBank *Memory ()
{

	return &(game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_FILES )->databank);

}

void Magpie::Stop ( char const *text )
{

	source = NULL;
	SetText ( "file", 0, text );
	SetWidth ( "bar", 0, 0 );

}

bool Magpie::Next ()
{

	// What is there already does not come twice, so it can go on after it has stopped

	for ( ; index < source->GetDataSize (); ++index ) {
		Data const *file = source->GetDataFile ( index );
		if ( !file || Memory ()->ContainsData ( file->title ) ) continue;
		numticksrequired = std::max ( 1, (int) ( TICKSREQUIRED_COPY * ( (float) file->size / game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->GetBandwidth () ) / 2 ) );
		progress = 0;
		SetText ( "file", 0, file->title );
		return true;
	}
	return false;

}

void Magpie::SetTarget ( UplinkObject *uo, char const *uos, int uoi )
{

	if ( source || !uo || uo->GetOBJECTID () != OID_DATABANK ) return;
	if ( !strstr ( uos, "fileserverscreen" ) ) {
		Stop ( "Only for files on a server" );
		return;
	}

	source = (DataBank *) uo;
	index = 0;
	copied = 0;
	bounceid = game->GetWorld ()->GetPlayer ()->GetConnection ()->bounceid;
	if ( !Next () ) Stop ( "Nothing new here" );

}

void Magpie::Tick ( int n )
{

	if ( !source || !IsInterfaceVisible () ) return;

	Player *player = game->GetWorld ()->GetPlayer ();
	if ( !player->IsConnected () || player->GetConnection ()->bounceid != bounceid ) {
		Stop ( "Connection lost" );
		return;
	}

	for ( int i = 0; i < n; ++i ) {

		Data *file = source->GetDataFile ( index );
		if ( file && TheSatellites ().OverSatellite () ) {
			float done;
			bool const there = TheSatellites ().Receive ( file, false, done );
			progress = (int) ( done * numticksrequired );
			if ( !there ) break;
		}
		else if ( file && ++progress < numticksrequired ) continue;

		if ( file ) {
			int const place = (int) Memory ()->FindValidPlacement ( file );
			if ( place == -1 ) {
				char text [64];
				UplinkSnprintf ( text, sizeof ( text ), "Storage full, %d copied", copied );
				Stop ( text );
				return;
			}
			FileTexts::Mark ( file, player->GetRemoteHost ()->GetComputer () );
			FileCopier::Store ( new Data ( file ), Memory (), place );
			if ( TheSatellites ().OverSatellite () ) TheSatellites ().Received ( file, false );
			++copied;
		}

		++index;
		if ( !Next () ) {
			char text [64];
			UplinkSnprintf ( text, sizeof ( text ), "Finished, %d copied", copied );
			Stop ( text );
			return;
		}

	}

	SetWidth ( "bar", 0, WIDTH * progress / numticksrequired );

}
