#include "stdafx.h"

#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"
#include "game/data/data.h"
#include "game/data/satellitedata.h"

#include "world/company/sale.h"
#include "world/world.h"
#include "world/player.h"
#include "world/company/companyuplink.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/generator/satellites.h"

#include "interface/interface.h"
#include "interface/remoteinterface/dishcities.h"
#include "interface/remoteinterface/hwsalesscreen_interface.h"
#include "interface/remoteinterface/remoteinterface.h"

#include "mmgr.h"

static int const LEFT = 25;
static int const TOP = 75;
static int const ROW = 20;
static int const WIDTH = 450;

static Sale *sale = NULL;									// What is being bought
static std::vector <std::string> places;					// That each city reaches


static std::string Row ( int city )
{

	char name [32];
	UplinkSnprintf ( name, sizeof ( name ), "dish_city %d", city );
	return name;

}

bool DishCities::IsDish ( char const *hardware )
{

	return strcmp ( hardware, TRACKING_DISH ) == 0 || strcmp ( hardware, PHASED_ARRAY ) == 0;

}

bool DishCities::Visible ()
{

	return EclGetButton ( "dish_title" ) != NULL;

}

void DishCities::RowDraw ( EclButton *button, bool highlighted, bool clicked )
{

	int city;
	sscanf ( button->name, "%*s %d", &city );
	clear_draw ( button->x, button->y, button->width, button->height );
	if ( city >= (int) places.size () ) return;

	glBegin ( GL_QUADS );
		SetColour ( highlighted ? "PanelHighlightA" : "DarkPanelA" );	glVertex2i ( button->x, button->y + button->height );
		SetColour ( highlighted ? "PanelHighlightB" : "DarkPanelB" );	glVertex2i ( button->x, button->y );
		SetColour ( highlighted ? "PanelHighlightA" : "DarkPanelA" );	glVertex2i ( button->x + button->width, button->y );
		SetColour ( highlighted ? "PanelHighlightB" : "DarkPanelB" );	glVertex2i ( button->x + button->width, button->y + button->height );
	glEnd ();
	SetColour ( "DefaultText" );
	GciDrawText ( button->x + 5, button->y + 12, Satellites::CityName ( city ).c_str () );
	char *shortened = shortenText ( places [city].c_str (), button->width - 125, HELVETICA_10 );
	GciDrawText ( button->x + 120, button->y + 12, shortened );
	delete [] shortened;

}

void DishCities::RowClick ( EclButton *button )
{

	int city;
	sscanf ( button->name, "%*s %d", &city );
	Satellites &satellites = TheSatellites ();
	Sale *const wanted = sale;
	char const *why;

	if ( wanted ) {

		// Another account can be the current one since the shop has asked

		if ( !game->GetWorld ()->GetPlayer ()->CanPay ( wanted->GetVersion ( 1 )->cost, &why ) ) {
			create_msgbox ( "Dish", why );
			return;
		}
		satellites.PlaceDish ( city );
		BackClick ( NULL );
		HWSalesScreenInterface::Buy ( wanted );
		return;
	}

	if ( !game->GetWorld ()->GetPlayer ()->CanPay ( DISH_MOVE_PRICE, &why ) )	create_msgbox ( "Dish", why );
	else if ( !satellites.MoveDish ( city ) )								create_msgbox ( "Dish", "It stands there already, or it is on its way." );
	else {
		BackClick ( NULL );
		create_msgbox ( "Dish", ( "Your dish will stand in " + Satellites::CityName ( city ) + " tomorrow at this time." ).c_str () );
	}

}

void DishCities::BackClick ( EclButton *button )
{

	Hide ();
	HWSalesScreenInterface *shop = (HWSalesScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	shop->CreateSalesMenu ( shop->GetComputerScreen () );

}

void DishCities::Show ( Sale *newsale )
{

	if ( Visible () ) return;
	sale = newsale;
	( (HWSalesScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen () )->RemoveSalesMenu ();

	Satellites const &satellites = TheSatellites ();
	places.clear ();
	for ( int i = 0; i < Satellites::NumCities (); ++i ) {
		std::vector <int> const reached = satellites.CityReaches ( i );
		std::string text;
		for ( size_t j = 0; j < reached.size (); ++j ) text += ( j ? ", " : "" ) + satellites.PlaceName ( reached [j] );
		places.push_back ( text.empty () ? "none of the places that you know" : text );
	}

	EclRegisterButton ( LEFT, 30, WIDTH, 15, sale ? "Where shall the dish stand?" : "Where shall the dish stand from tomorrow on?  The move costs 2000 credits", "", "dish_title" );
	EclRegisterButtonCallbacks ( "dish_title", text_draw, NULL, NULL, NULL );
	EclRegisterButton ( LEFT, 50, WIDTH, 15, "City                         Places without a cable that it reaches", "", "dish_columns" );
	EclRegisterButtonCallbacks ( "dish_columns", text_draw, NULL, NULL, NULL );
	for ( int i = 0; i < (int) places.size (); ++i ) {
		EclRegisterButton ( LEFT, TOP + i * ROW, WIDTH, 16, "", "Put it there", Row ( i ).c_str () );
		EclRegisterButtonCallbacks ( Row ( i ).c_str (), RowDraw, RowClick, button_click, button_highlight );
	}
	EclRegisterButton ( LEFT, TOP + (int) places.size () * ROW + 10, 90, 15, "Back", "Return to the shop", "dish_back" );
	EclRegisterButtonCallback ( "dish_back", BackClick );

}

void DishCities::Hide ()
{

	if ( !Visible () ) return;
	EclRemoveButton ( "dish_title" );
	EclRemoveButton ( "dish_columns" );
	EclRemoveButton ( "dish_back" );
	for ( int i = 0; i < (int) places.size (); ++i ) EclRemoveButton ( Row ( i ).c_str () );

}
