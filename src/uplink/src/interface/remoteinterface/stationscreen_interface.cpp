#include "stdafx.h"

#include <stdio.h>

#include <string>

#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "world/world.h"
#include "world/vlocation.h"
#include "world/date.h"
#include "world/player.h"
#include "world/computer/computer.h"
#include "world/generator/satellites.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/stationscreen_interface.h"

#include "mmgr.h"


static int const NUM_ROWS = 10;
static int const LEFT = 30;
static int const TOP = 145;
static int const ROW = 20;
static int const WIDTH = 420;
static int const COLUMNS [] = { 5, 105, 175, 240 };			// Satellite, rise, set, places


static std::string Name ( char const *part, int number )
{

	char name [64];
	UplinkSnprintf ( name, sizeof ( name ), "station_%s %d", part, number );
	return name;

}

static long Now ()
{

	return Orbits::Seconds ( &(game->GetWorld ()->date) );

}

static std::string Clock ( long seconds )
{

	Date date;
	Orbits::SetDate ( date, seconds );
	char text [16];
	UplinkSnprintf ( text, sizeof ( text ), "%02d:%02d:%02d", date.GetHour (), date.GetMinute (), date.GetSecond () );
	return text;

}


StationScreenInterface::StationScreenInterface ()
{

	shown = 0;
	lastupdate = 0;

}

StationScreenInterface *StationScreenInterface::Shown ()
{

	return (StationScreenInterface *) GetInterfaceScreen ( SCREEN_STATIONSCREEN );

}

int StationScreenInterface::Station () const
{

	return TheSatellites ().StationOf ( GetComputerScreen ()->GetComputer ()->ip );

}

void StationScreenInterface::RowDraw ( EclButton *button, bool highlighted, bool clicked )
{

	UplinkAssert (button);
	int row;
	sscanf ( button->name, "%*s %d", &row );
	StationScreenInterface *thisint = Shown ();
	clear_draw ( button->x, button->y, button->width, button->height );
	if ( row >= (int) thisint->passes.size () ) return;

	Satellites const &satellites = TheSatellites ();
	Orbits::Pass const &pass = thisint->passes [row];
	Satellites::Rent const *rent = satellites.FindRent ( thisint->Station (), pass.slot, ( pass.start + pass.end ) / 2 );
	bool const rented = rent && rent->paid;

	glBegin ( GL_QUADS );
		SetColour ( rented ? "PanelHighlightA" : "DarkPanelA" );	glVertex2i ( button->x, button->y + button->height );
		SetColour ( rented ? "PanelHighlightB" : "DarkPanelB" );	glVertex2i ( button->x, button->y );
		SetColour ( rented ? "PanelHighlightA" : "DarkPanelA" );	glVertex2i ( button->x + button->width, button->y );
		SetColour ( rented ? "PanelHighlightB" : "DarkPanelB" );	glVertex2i ( button->x + button->width, button->y + button->height );
	glEnd ();

	std::vector <int> const reached = satellites.Reaches ( thisint->Station (), pass );
	std::string places;
	for ( size_t i = 0; i < reached.size (); ++i ) {
		VLocation const *vl = game->GetWorld ()->GetVLocation ( satellites.GetPlace ( reached [i] ).ip.c_str () );
		if ( vl ) places += std::string ( places.empty () ? "" : ", " ) + vl->computer;
	}

	SetColour ( "DefaultText" );
	int const y = button->y + 12;
	GciDrawText ( button->x + COLUMNS [0], y, satellites.Name ( pass.slot ).c_str () );
	GciDrawText ( button->x + COLUMNS [1], y, pass.start <= Now () ? "now" : Clock ( pass.start ).c_str () );
	GciDrawText ( button->x + COLUMNS [2], y, Clock ( pass.end ).c_str () );
	char *shortened = shortenText ( places.c_str (), button->width - COLUMNS [3] - 5, HELVETICA_10 );
	GciDrawText ( button->x + COLUMNS [3], y, shortened );
	delete [] shortened;

}

void StationScreenInterface::RentClick ( EclButton *button )
{

	int row;
	sscanf ( button->name, "%*s %d", &row );
	StationScreenInterface *thisint = Shown ();
	if ( row >= (int) thisint->passes.size () ) return;

	Orbits::Pass const pass = thisint->passes [row];
	long const when = ( pass.start + pass.end ) / 2;
	Satellites &satellites = TheSatellites ();
	Satellites::Rent const *rent = satellites.FindRent ( thisint->Station (), pass.slot, when );

	char const *why;
	if ( rent && rent->paid )												create_msgbox ( "Ground station", "You have already rented this pass." );
	else if ( !game->GetWorld ()->GetPlayer ()->CanPay ( RENT_PRICE, &why ) )	create_msgbox ( "Ground station", why );
	else if ( !satellites.Comp ( pass.slot ) )								create_msgbox ( "Ground station", "This satellite is not there any more." );
	else if ( !satellites.RentPass ( thisint->Station (), pass.slot, when ) )	create_msgbox ( "Ground station", "You have rented enough passes. Use them first." );
	else create_msgbox ( "Ground station", ( "The dish follows " + satellites.Name ( pass.slot ) + " for you from " + Clock ( pass.start ) + " to " + Clock ( pass.end ) + ".\n\n"
											 "The clock goes back to normal speed one minute before. Start your SDR_Tuner then." ).c_str () );
	thisint->ShowPasses ();

}

void StationScreenInterface::ShowPasses ()
{

	shown = Now ();
	passes = TheSatellites ().Timetable ( Station (), NUM_ROWS );
	for ( int i = 0; i < NUM_ROWS; ++i ) {
		std::string const name = Name ( "rent", i );
		if ( i < (int) passes.size () && !EclGetButton ( name.c_str () ) ) {
			EclRegisterButton ( LEFT + WIDTH + 5, TOP + ROW * i, 50, 16, "Rent", "Rent this station for this pass: 500 credits", name.c_str () );
			EclRegisterButtonCallback ( name.c_str (), RentClick );
		}
		else if ( i >= (int) passes.size () ) EclRemoveButton ( name.c_str () );
		EclDirtyButton ( Name ( "row", i ).c_str () );
	}

}

void StationScreenInterface::Update ()
{

	if ( !IsVisible () || (int) EclGetAccurateTime () - lastupdate < 500 ) return;
	lastupdate = (int) EclGetAccurateTime ();

	// When one is over, or the clock has jumped

	if ( passes.empty () || Now () >= passes [0].end || Now () > shown + 60 ) ShowPasses ();

}

void StationScreenInterface::CloseClick ( EclButton *button )
{

	GenericScreen *gs = (GenericScreen *) game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ();
	UplinkAssert (gs);
	if ( gs->nextpage != -1 ) game->GetInterface ()->GetRemoteInterface ()->RunScreen ( gs->nextpage, gs->GetComputer () );

}

bool StationScreenInterface::EscapeKeyPressed ()
{

	CloseClick ( NULL );
	return true;

}

void StationScreenInterface::Create ( ComputerScreen *newcs )
{

	UplinkAssert (newcs);
	cs = newcs;

	if ( IsVisible () ) return;

	EclRegisterButton ( 80, 60, 350, 25, GetComputerScreen ()->maintitle, "", "station_maintitle" );
	EclRegisterButtonCallbacks ( "station_maintitle", DrawMainTitle, NULL, NULL, NULL );
	EclRegisterButton ( 80, 80, 350, 20, GetComputerScreen ()->subtitle, "", "station_subtitle" );
	EclRegisterButtonCallbacks ( "station_subtitle", DrawSubTitle, NULL, NULL, NULL );

	static char const *const TITLES [] = { "Satellite", "Rises", "Sets", "Places in reach" };
	for ( int i = 0; i < 4; ++i ) {
		EclRegisterButton ( LEFT + COLUMNS [i] - 5, TOP - 20, ( i < 3 ? COLUMNS [i + 1] : WIDTH + 5 ) - COLUMNS [i], 15, TITLES [i], "", Name ( "title", i ).c_str () );
		EclRegisterButtonCallbacks ( Name ( "title", i ).c_str (), text_draw, NULL, NULL, NULL );
	}
	for ( int i = 0; i < NUM_ROWS; ++i ) {
		EclRegisterButton ( LEFT, TOP + ROW * i, WIDTH, 16, "", "", Name ( "row", i ).c_str () );
		EclRegisterButtonCallbacks ( Name ( "row", i ).c_str (), RowDraw, NULL, NULL, NULL );
	}
	ShowPasses ();

	EclRegisterButton ( LEFT, TOP + ROW * NUM_ROWS + 15, 128, 15, "Done", "Close this screen", "station_close" );
	EclRegisterButtonCallback ( "station_close", CloseClick );

}

void StationScreenInterface::Remove ()
{

	if ( !IsVisible () ) return;

	EclRemoveButton ( "station_maintitle" );
	EclRemoveButton ( "station_subtitle" );
	EclRemoveButton ( "station_close" );
	for ( int i = 0; i < 4; ++i ) EclRemoveButton ( Name ( "title", i ).c_str () );
	for ( int i = 0; i < NUM_ROWS; ++i ) {
		EclRemoveButton ( Name ( "row", i ).c_str () );
		EclRemoveButton ( Name ( "rent", i ).c_str () );
	}

}

bool StationScreenInterface::IsVisible () const
{

	return ( EclGetButton ( "station_maintitle" ) != NULL );

}

GenericScreen *StationScreenInterface::GetComputerScreen () const
{

	UplinkAssert (cs);
	return (GenericScreen *) cs;

}

int StationScreenInterface::ScreenID () const
{

	return SCREEN_STATIONSCREEN;

}
