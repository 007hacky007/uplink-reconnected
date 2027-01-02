
#ifdef WIN32
#include <windows.h>
#endif

#include <string.h>

#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"

#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/lan_interface.h"
#include "interface/localinterface/mapdrag.h"
#include "interface/localinterface/worldmap/worldmap_interface.h"

#include "mmgr.h"

static int const CLICK = 4;									// Pixels that are no click any more
static int const LAN_STEP = 50;								// Of the wheel

enum MapKind { MAP_NONE, MAP_WORLD, MAP_LAN };

static MapKind held = MAP_NONE;
static bool dragging = false, turned = false, edgesrest = false;
static int lastx = 0, lasty = 0;


static bool Begins ( char const *name, char const *start )
{

	return strncmp ( name, start, strlen ( start ) ) == 0;

}

// The map whose own button lies on top at this place. Windows over it keep their clicks

static MapKind MapAt ( int x, int y )
{

	if ( !game->IsRunning () ) return MAP_NONE;
	char const *name = EclGetButtonAtCoord ( x, y );
	if ( !name ) return MAP_NONE;

	if ( EclGetButton ( "worldmap_largemap" ) &&
		 ( strcmp ( name, "worldmap_largemap" ) == 0 || Begins ( name, "worldmap " ) || Begins ( name, "worldmaptempcon " ) || Begins ( name, "satellitemap " ) ) )
		return MAP_WORLD;

	if ( EclGetButton ( "lan_background" ) && ( strcmp ( name, "lan_background" ) == 0 || Begins ( name, "lansystem " ) ) )
		return MAP_LAN;

	return MAP_NONE;

}

// It can be closed while the button is down

static bool IsOpen ( MapKind kind )
{

	return game->IsRunning () && kind != MAP_NONE && EclGetButton ( kind == MAP_WORLD ? "worldmap_largemap" : "lan_background" ) != NULL;

}

static WorldMapInterface &World ()
{

	return game->GetInterface ()->GetLocalInterface ()->GetHUD ()->wmi;

}

static LanInterface *Lan ()
{

	return (LanInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();

}

void MapDrag::Press ( int x, int y )
{

	held = MapAt ( x, y );
	dragging = false;
	lastx = x;
	lasty = y;

}

void MapDrag::Move ( int x, int y )
{

	if ( held == MAP_NONE ) return;
	int const dx = x - lastx, dy = y - lasty;

	if ( !dragging ) {
		if ( dx * dx + dy * dy < CLICK * CLICK ) return;
		dragging = true;
		EclUnClickButton ();
		EclUnHighlightButton ();
	}

	lastx = x;
	lasty = y;
	if ( !IsOpen ( held ) ) return;
	if ( held == MAP_WORLD )	World ().MoveBy ( dx, dy );
	else						Lan ()->Scroll ( dx, dy );

}

bool MapDrag::Release ()
{

	bool const dragged = dragging;
	if ( dragged && held == MAP_WORLD ) edgesrest = true;
	held = MAP_NONE;
	dragging = false;
	return dragged;

}

bool MapDrag::IsDragging ()
{

	return dragging;

}

bool MapDrag::Wheel ( int x, int y, int step, bool shift )
{

	MapKind const kind = MapAt ( x, y );
	if ( kind == MAP_NONE ) return false;
	if ( step == 0 || turned ) return true;
	turned = true;

	if ( kind == MAP_WORLD )	World ().ZoomAt ( x, y, step * 0.1f );
	else if ( shift )			Lan ()->Scroll ( step * LAN_STEP, 0 );
	else						Lan ()->Scroll ( 0, step * LAN_STEP );
	return true;

}

void MapDrag::NewFrame ()
{

	turned = false;

}

bool MapDrag::EdgesRest ( bool atedge )
{

	if ( dragging ) return true;
	if ( !atedge ) edgesrest = false;
	return edgesrest;

}
