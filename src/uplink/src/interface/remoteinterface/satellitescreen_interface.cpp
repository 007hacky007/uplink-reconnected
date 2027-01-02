#include "stdafx.h"

#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>

#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl.h"
#include "app/opengl_interface.h"

#include "game/activetime.h"
#include "game/game.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/date.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/pictures.h"
#include "world/generator/satellites.h"
#include "world/generator/worldgenerator.h"

#include "interface/interface.h"
#include "interface/scrollbox.h"
#include "interface/remoteinterface/keyanimation.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/satellitescreen_interface.h"

#include "mmgr.h"

static int const LEFT = 30;
static int const TOP = 130;
static int const TAB = 90;									// Width of the tabs
static int const PANEL = LEFT + TAB + 8;
static int const WIDTH = 400;								// Of the panel
static int const HEIGHT = 250;
static int const MAP = 230;									// Side of the map in it
static int const SEEN = 82;									// Units from its middle to its edge
static float const SCALE = MAP / ( 2.0f * SEEN );

static int const NUM_CONTROLS = 7;
static int const CONTROLS [NUM_CONTROLS] = { Satellites::TRANSPONDER, Satellites::CAMERA, Satellites::ORBIT, Satellites::POWER, Satellites::KEY, Satellites::MEMORY, Satellites::LOG };
static char const *const CONTROLNAMES [NUM_CONTROLS] = { "Transponder", "Camera", "Orbit", "Power", "Key", "Storage", "Log" };

static int const FIELD = 180;								// Side of the lock on the Key page
static int const FILES = 190;								// Width of the list beside it
static int const FILEHEIGHT = 15;
static int const NUM_FILES = FIELD / FILEHEIGHT;
static char const *const SCROLL = "satellite_files";


static long Now ()
{

	return Orbits::Seconds ( &(game->GetWorld ()->date) );

}

static std::string Number ( char const *part, int number )
{

	char name [64];
	UplinkSnprintf ( name, sizeof ( name ), "satellite_%s %d", part, number );
	return name;

}

static int NumberOf ( EclButton const *button )
{

	int number = 0;
	sscanf ( button->name, "%*s %d", &number );
	return number;

}

// On the map in the panel, whose middle is the satellite

static void ToMap ( Orbits::Spot const &middle, Orbits::Spot const &spot, float &x, float &y )
{

	float way = spot.x - middle.x;
	if ( way > VIRTUAL_WIDTH / 2 ) way -= VIRTUAL_WIDTH;
	if ( way < -VIRTUAL_WIDTH / 2 ) way += VIRTUAL_WIDTH;
	x = MAP / 2 + way * SCALE;
	y = MAP / 2 + ( spot.y - middle.y ) * SCALE;

}

static std::string Broken ( std::string text )				// A sentence in each line
{

	for ( size_t at = text.find ( ". " ); at != std::string::npos; at = text.find ( ". ", at + 2 ) ) text.replace ( at, 2, ".\n" );
	return text;

}


SatelliteScreenInterface::SatelliteScreenInterface ()
{

	control = 0;
	lastupdate = 0;
	firstfile = 0;
	handed = NULL;
	ending = began = from = answered = ticks = 0;

}

SatelliteScreenInterface *SatelliteScreenInterface::Shown ()
{

	return (SatelliteScreenInterface *) GetInterfaceScreen ( SCREEN_SATELLITESCREEN );

}

int SatelliteScreenInterface::Slot () const
{

	return TheSatellites ().SlotOf ( GetComputerScreen ()->GetComputer ()->ip );

}

// ============================================================================
// Parts


void SatelliteScreenInterface::AddPart ( std::string const &name, int x, int y, int w, int h, char const *caption, char const *tooltip,
										 void (*draw) (EclButton *, bool, bool), void (*click) (EclButton *) )
{

	EclRegisterButton ( x, y, w, h, caption, tooltip, name.c_str () );
	if ( draw )			EclRegisterButtonCallbacks ( name.c_str (), draw, click, click ? button_click : NULL, click ? button_highlight : NULL );
	else if ( click )	EclRegisterButtonCallback ( name.c_str (), click );
	parts.push_back ( name );

}

void SatelliteScreenInterface::SetText ( std::string const &name, std::string const &text )
{

	EclButton *button = EclGetButton ( name.c_str () );
	if ( !button || text == button->caption ) return;
	button->SetCaption ( text.c_str () );
	EclDirtyButton ( name.c_str () );

}

void SatelliteScreenInterface::Hide ()
{

	ForgetKey ();
	if ( ScrollBox::GetScrollBox ( SCROLL ) ) ScrollBox::RemoveScrollBox ( SCROLL );
	for ( size_t i = 0; i < parts.size (); ++i ) EclRemoveButton ( parts [i].c_str () );
	parts.clear ();
	for ( int i = 0; i < NUM_PLACES; ++i ) EclRemoveButton ( Number ( "place", i ).c_str () );

}

void SatelliteScreenInterface::Show ( int newcontrol )
{

	int const slot = Slot ();
	if ( slot == -1 ) return;
	Hide ();
	control = newcontrol;
	answer = "";

	AddPart ( "satellite_panel", PANEL, TOP, WIDTH, HEIGHT, "", "", PanelDraw, NULL );
	int const x = PANEL + 10, y = TOP + 10;

	if ( control == Satellites::TRANSPONDER ) {
		AddPart ( "satellite_map", x, y, MAP, MAP, "", "What is in reach below", MapDraw, NULL );
		AddPart ( "satellite_text", x + MAP + 10, y, WIDTH - MAP - 30, MAP, "", "", TextDraw, NULL );
	}
	else if ( control == Satellites::CAMERA ) {
		int const right = x + MAP + 10, wide = WIDTH - MAP - 30;
		AddPart ( "satellite_map", x, y, MAP, MAP, "", "Click on a place to turn the camera there", MapDraw, MapClick );
		AddPart ( "satellite_take", right, y, wide, 18, "Take picture", "2 GB, as fast as the line is", NULL, TakeClick );
		AddPart ( "satellite_picture", right, y + 25, wide, wide / 2, "", "What has arrived", PictureDraw, NULL );
		AddPart ( "satellite_text", right, y + 35 + wide / 2, wide, MAP - 35 - wide / 2, "", "", TextDraw, NULL );
	}
	else if ( control == Satellites::ORBIT ) {
		AddPart ( "satellite_info", x, y, WIDTH - 20, 50, "All passes come later or earlier, by so many minutes.\nAfter 3 days the operator corrects it.", "", TextDraw, NULL );
		for ( int i = 0; i < 2 * ORBIT_MOST_MINUTES / ORBIT_STEP; ++i ) {
			int const minutes = ( i < ORBIT_MOST_MINUTES / ORBIT_STEP ? i : i + 1 ) * ORBIT_STEP - ORBIT_MOST_MINUTES;
			char caption [16];
			UplinkSnprintf ( caption, sizeof ( caption ), "%+d", minutes );
			AddPart ( Number ( "orbit", minutes ), x + i * 47, y + 55, 43, 18, caption, "Move all later passes", NULL, OrbitClick );
		}
		AddPart ( "satellite_text", x, y + 90, WIDTH - 20, 70, "", "", TextDraw, NULL );
		if ( TheSatellites ().CanBurn ( slot ) ) AddPart ( "satellite_burn", x, TOP + HEIGHT - 30, 128, 18, "Burn", "Change the orbit so far that it comes down", NULL, BurnClick );
	}
	else if ( control == Satellites::POWER ) {
		static char const *const NAMES [] = { "Normal", "Link", "Camera" };
		static char const *const TEXTS [] = { "As its operator wants it", "The link is half as fast again, the camera is off", "Pictures come twice as fast, the link is slow" };
		for ( int i = 0; i < 3; ++i )
			if ( i != Satellites::POWER_CAMERA || Satellites::Controls ( slot ) & Satellites::CAMERA ) {
				AddPart ( Number ( "power", i ), x, y + i * 28, 90, 18, NAMES [i], TEXTS [i], PowerDraw, PowerClick );
				AddPart ( Number ( "powertext", i ), x + 100, y + i * 28, WIDTH - 130, 18, TEXTS [i], "", TextDraw, NULL );
			}
		AddPart ( "satellite_text", x, y + 100, WIDTH - 20, 70, "", "", TextDraw, NULL );
	}
	else if ( control == Satellites::KEY ) {
		AddPart ( "satellite_nofiles", x, y, FILES, FIELD, "", "", TextDraw, NULL );
		AddPart ( "satellite_key", PANEL + WIDTH - 10 - FIELD, y, FIELD, FIELD, "", "The lock of this satellite", KeyDraw, NULL );
		AddPart ( "satellite_text", x, y + FIELD + 6, WIDTH - 20, HEIGHT - 26 - FIELD, "", "", TextDraw, NULL );
		firstfile = 0;
		UpdateFiles ();
	}
	UpdateTexts ();
	UpdatePlaces ();
	for ( int i = 0; i < NUM_CONTROLS; ++i ) EclDirtyButton ( Number ( "tab", i ).c_str () );

}

// Places lie still and the satellite moves, so here they move

void SatelliteScreenInterface::UpdatePlaces ()
{

	if ( control != Satellites::TRANSPONDER || !EclGetButton ( "satellite_map" ) ) return;
	Satellites const &satellites = TheSatellites ();
	int const slot = Slot ();
	Orbits::Spot const middle = satellites.Position ( slot, Now () );

	for ( int i = 0; i < NUM_PLACES; ++i ) {
		std::string const name = Number ( "place", i );
		bool const there = i < (int) satellites.NumPlaces () && satellites.InReach ( slot, satellites.PlaceSpot ( i, Now () ), satellites.Hold () );
		if ( !there ) {
			EclRemoveButton ( name.c_str () );
			continue;
		}
		float x, y;
		ToMap ( middle, satellites.PlaceSpot ( i, Now () ), x, y );
		int const left = PANEL + 10 + (int) x - 5, top = TOP + 10 + (int) y - 5;
		EclButton *button = EclGetButton ( name.c_str () );
		if ( !button ) {
			EclRegisterButton ( left, top, 11, 11, "", "Open the link to this place", name.c_str () );
			EclRegisterButtonCallbacks ( name.c_str (), PlaceDraw, PlaceClick, button_click, button_highlight );
		}
		else if ( button->x != left || button->y != top ) {
			button->x = left;
			button->y = top;
		}
		EclDirtyButton ( name.c_str () );
	}

}

void SatelliteScreenInterface::UpdateTexts ()
{

	Satellites const &satellites = TheSatellites ();
	int const slot = Slot ();
	std::string text;
	char line [128];

	if ( control == Satellites::TRANSPONDER ) {
		text = "In reach now:\n";
		bool any = false;
		for ( int i = 0; i < (int) satellites.NumPlaces (); ++i )
			if ( satellites.InReach ( slot, satellites.PlaceSpot ( i, Now () ), satellites.Hold () ) ) {
				text += "\n" + satellites.PlaceName ( i );
				any = true;
			}
		if ( !any ) text += "\nnothing";
		else text += "\n\nClick on a place\nto open the link.";
	}
	else if ( control == Satellites::CAMERA ) {
		text = satellites.NeedsKey ( slot );
		if ( text.empty () ) {
			text = !satellites.CameraSays ().empty () ? satellites.CameraSays () : answer;
			int const lines = satellites.PictureLines ( slot );
			if ( satellites.Shooting () ) {
				UplinkSnprintf ( line, sizeof ( line ), "Receiving... %d%%", lines * 100 / Pictures::LINES );
				text = line;
			}
			else if ( text.empty () ) text = lines ? "Part of a picture waits. Take it again to go on." : Now () < satellites.Get ( slot ).aimuntil ? "The camera is ready." : "Click on the map. The camera stays there for 12 hours.";
		}
	}
	else if ( control == Satellites::ORBIT ) {
		text = satellites.NeedsKey ( slot );
		if ( text.empty () ) {
			Orbits::Orbit const &orbit = satellites.Get ( slot ).orbit;
			if ( orbit.minutes ) {
				Date date;
				Orbits::SetDate ( date, orbit.changed + ORBIT_DAYS * 86400L );
				UplinkSnprintf ( line, sizeof ( line ), "Changed by %+d minutes. The operator corrects it on %s.", orbit.minutes, date.GetLongString () );
				text = line;
			}
			else text = answer.empty () ? "The orbit is as it should be." : answer;
		}
	}
	else if ( control == Satellites::POWER ) {
		text = satellites.NeedsKey ( slot );
		if ( text.empty () ) {
			UplinkSnprintf ( line, sizeof ( line ), "The line carries %d MB/s now. It goes back to normal after this pass.", (int) ( satellites.Speed () + 0.5f ) );
			text = answer.empty () ? line : answer;
		}
	}
	else if ( control == Satellites::KEY ) {

		// While a file is tried nothing is said, then the sentence is typed

		if ( handed ) ;
		else if ( satellites.KeyAccepted ( slot ) && ( keysays.empty () || ending == KeyAnimation::ACCEPTED ) )
			text = "Command key accepted. " + Satellites::KeyOpens ( slot ) + " are open until you disconnect.";
		else if ( !keysays.empty () )	text = keysays;
		else {
			text = satellites.NeedsKey ( slot );
			if ( text.compare ( 0, 11, "Command key" ) == 0 ) text = "Select the command key of this satellite. It comes from the storage of your gateway.";
		}
		if ( began && !handed ) text = text.substr ( 0, std::max ( 0, ActiveTime::Now () - answered ) / 12 );

	}
	SetText ( "satellite_text", Broken ( text ) );

	int const left = satellites.SecondsLeft ();
	if ( left >= 0 )	UplinkSnprintf ( line, sizeof ( line ), "sets in %02d:%02d", left / 60, left % 60 );
	else				line [0] = '\0';
	SetText ( "satellite_sets", line );

}

// ============================================================================
// Drawing


void SatelliteScreenInterface::TabDraw ( EclButton *button, bool highlighted, bool clicked )
{

	SatelliteScreenInterface const *thisint = Shown ();
	int const tab = CONTROLS [NumberOf ( button )], slot = thisint->Slot ();
	bool const open = thisint->control == tab;
	button_draw ( button, highlighted || open, clicked );
	if ( open ) border_draw ( button );

	// Lit while the command key opens it, one after the other when the rings of the lock stop

	if ( slot == -1 || !( tab & ( Satellites::CAMERA | Satellites::ORBIT | Satellites::POWER ) ) ) return;
	bool lit = TheSatellites ().KeyAccepted ( slot );
	if ( !lit && thisint->handed && thisint->ending == KeyAnimation::ACCEPTED ) {
		int ring = 0;
		for ( int i = 0; CONTROLS [i] != tab; ++i ) if ( Satellites::Controls ( slot ) & CONTROLS [i] & ( Satellites::CAMERA | Satellites::ORBIT | Satellites::POWER ) ) ++ring;
		lit = thisint->KeyTime () >= KeyAnimation::RingStops ( ring );
	}
	if ( !lit ) return;
	glColor3f ( 0.5f, 1.0f, 1.0f );
	glBegin ( GL_QUADS );
		glVertex2i ( button->x + 2, button->y + 4 );
		glVertex2i ( button->x + 5, button->y + 4 );
		glVertex2i ( button->x + 5, button->y + button->height - 4 );
		glVertex2i ( button->x + 2, button->y + button->height - 4 );
	glEnd ();
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

void SatelliteScreenInterface::PanelDraw ( EclButton *button, bool highlighted, bool clicked )
{

	clear_draw ( button->x, button->y, button->width, button->height );
	glBegin ( GL_QUADS );
		SetColour ( "DarkPanelA" );	glVertex2i ( button->x, button->y + button->height );
		SetColour ( "DarkPanelB" );	glVertex2i ( button->x, button->y );
		SetColour ( "DarkPanelA" );	glVertex2i ( button->x + button->width, button->y );
		SetColour ( "DarkPanelB" );	glVertex2i ( button->x + button->width, button->y + button->height );
	glEnd ();
	SetColour ( "PanelBorder" );
	border_draw ( button );

}

static void Ground ( int x, int y, int w, int h )
{

	glColor3f ( 0.01f, 0.03f, 0.09f );
	glBegin ( GL_QUADS );
		glVertex2i ( x, y );
		glVertex2i ( x + w, y );
		glVertex2i ( x + w, y + h );
		glVertex2i ( x, y + h );
	glEnd ();

}

void SatelliteScreenInterface::TextDraw ( EclButton *button, bool highlighted, bool clicked )
{

	Ground ( button->x, button->y, button->width, button->height );
	SetColour ( "DefaultText" );

	// Breaks what is too long for the button

	std::string const text = button->caption;
	int y = button->y + 11;
	size_t start = 0;
	while ( start <= text.size () && y <= button->y + button->height ) {
		size_t end = text.find ( '\n', start );
		if ( end == std::string::npos ) end = text.size ();
		std::string line = text.substr ( start, end - start );
		size_t next = end + 1;
		while ( GciTextWidth ( line.c_str (), HELVETICA_10 ) > button->width - 8 && line.rfind ( ' ' ) != std::string::npos ) {
			line = line.substr ( 0, line.rfind ( ' ' ) );
			next = start + line.size () + 1;
		}
		GciDrawText ( button->x + 4, y, line.c_str (), HELVETICA_10 );
		y += 13;
		start = next;
	}
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

void SatelliteScreenInterface::SetsDraw ( EclButton *button, bool highlighted, bool clicked )
{

	clear_draw ( button->x, button->y, button->width, button->height );
	int const left = TheSatellites ().SecondsLeft ();
	if ( left >= 0 && left <= PASS_WARNING )	glColor4f ( 1.0f, 0.2f, 0.2f, 1.0f );
	else										SetColour ( "DefaultText" );
	GciDrawText ( button->x + 5, button->y + 12, button->caption, HELVETICA_12 );
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

static void Ring ( float x, float y, float radius )
{

	glBegin ( GL_LINE_LOOP );
	for ( int i = 0; i < 64; ++i ) glVertex2f ( x + radius * cosf ( i * 0.0981748f ), y + radius * sinf ( i * 0.0981748f ) );
	glEnd ();

}

void SatelliteScreenInterface::MapDraw ( EclButton *button, bool highlighted, bool clicked )
{

	SatelliteScreenInterface *thisint = Shown ();
	Satellites const &satellites = TheSatellites ();
	int const slot = thisint->Slot ();
	Ground ( button->x, button->y, button->width, button->height );
	if ( slot == -1 ) return;

	// The land below, one strip for each row

	Orbits::Spot const middle = satellites.Position ( slot, Now () );
	int const left = (int) floorf ( middle.x ) - SEEN, top = (int) floorf ( middle.y ) - SEEN;
	glColor3f ( 0.10f, 0.24f, 0.34f );
	glBegin ( GL_QUADS );
	for ( int row = 0; row < 2 * SEEN; ++row )
		for ( int column = 0; column < 2 * SEEN; ++column ) {
			if ( !WorldGenerator::IsLand ( ( left + column + VIRTUAL_WIDTH ) % VIRTUAL_WIDTH, top + row ) ) continue;
			int const first = column;
			while ( column < 2 * SEEN && WorldGenerator::IsLand ( ( left + column + VIRTUAL_WIDTH ) % VIRTUAL_WIDTH, top + row ) ) ++column;
			glVertex2f ( button->x + first * SCALE, button->y + row * SCALE );
			glVertex2f ( button->x + column * SCALE, button->y + row * SCALE );
			glVertex2f ( button->x + column * SCALE, button->y + ( row + 1 ) * SCALE );
			glVertex2f ( button->x + first * SCALE, button->y + ( row + 1 ) * SCALE );
		}
	glEnd ();

	float const x = button->x + MAP / 2.0f, y = button->y + MAP / 2.0f;
	glColor3f ( 0.25f, 0.6f, 0.8f );
	Ring ( x, y, SATELLITE_RADIUS * SCALE );
	if ( satellites.Hold () < SATELLITE_RADIUS && thisint->control == Satellites::TRANSPONDER ) {
		glLineStipple ( 1, 0x3333 );
		glEnable ( GL_LINE_STIPPLE );
		Ring ( x, y, satellites.Hold () * SCALE );
		glDisable ( GL_LINE_STIPPLE );
	}
	glBegin ( GL_LINES );
		glVertex2f ( x - 4, y );	glVertex2f ( x + 5, y );
		glVertex2f ( x, y - 4 );	glVertex2f ( x, y + 5 );
	glEnd ();

	if ( thisint->control == Satellites::CAMERA ) {

		// Known places, and where the camera looks

		for ( int i = 0; i < (int) satellites.NumPlaces (); ++i ) {
			if ( !satellites.GetPlace ( i ).known || !satellites.InReach ( slot, satellites.PlaceSpot ( i, Now () ), SATELLITE_RADIUS ) ) continue;
			float px, py;
			ToMap ( middle, satellites.PlaceSpot ( i, Now () ), px, py );
			glColor3f ( 0.5f, 1.0f, 0.6f );
			glBegin ( GL_QUADS );
				glVertex2f ( button->x + px - 2, button->y + py - 2 );
				glVertex2f ( button->x + px + 2, button->y + py - 2 );
				glVertex2f ( button->x + px + 2, button->y + py + 2 );
				glVertex2f ( button->x + px - 2, button->y + py + 2 );
			glEnd ();
			std::string const name = satellites.PlaceName ( i );
			int const wide = GciTextWidth ( name.c_str (), HELVETICA_10 );
			GciDrawText ( button->x + std::max ( 2, std::min ( MAP - wide - 2, (int) px + 6 ) ), button->y + (int) py + 3, name.c_str (), HELVETICA_10 );
		}
		if ( Now () < satellites.Get ( slot ).aimuntil && satellites.InReach ( slot, satellites.Get ( slot ).aim, SATELLITE_RADIUS ) ) {
			float ax, ay;
			ToMap ( middle, satellites.Get ( slot ).aim, ax, ay );
			float const w = PICTURE_WIDTH * SCALE / 2, h = PICTURE_HEIGHT * SCALE / 2;
			glColor3f ( 1.0f, 1.0f, 0.5f );
			glBegin ( GL_LINE_LOOP );
				glVertex2f ( button->x + ax - w, button->y + ay - h );
				glVertex2f ( button->x + ax + w, button->y + ay - h );
				glVertex2f ( button->x + ax + w, button->y + ay + h );
				glVertex2f ( button->x + ax - w, button->y + ay + h );
			glEnd ();
		}
	}
	SetColour ( "PanelBorder" );
	border_draw ( button );
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

void SatelliteScreenInterface::PlaceDraw ( EclButton *button, bool highlighted, bool clicked )
{

	Satellites const &satellites = TheSatellites ();
	int const place = NumberOf ( button );
	if ( place >= (int) satellites.NumPlaces () ) return;
	if ( highlighted || clicked )				glColor3f ( 1.0f, 1.0f, 1.0f );
	else if ( satellites.GetPlace ( place ).known )	glColor3f ( 0.5f, 1.0f, 0.6f );
	else										glColor3f ( 1.0f, 0.7f, 0.2f );
	glBegin ( GL_QUADS );
		glVertex2i ( button->x + 1, button->y + 5 );
		glVertex2i ( button->x + 5, button->y + 10 );
		glVertex2i ( button->x + 10, button->y + 5 );
		glVertex2i ( button->x + 5, button->y + 1 );
	glEnd ();

	// Its name, always inside the map

	std::string const name = satellites.PlaceName ( place );
	int const wide = GciTextWidth ( name.c_str (), HELVETICA_10 );
	GciDrawText ( std::min ( PANEL + 10 + MAP - wide - 2, button->x + 14 ), button->y + 9 + ( button->x + 14 + wide > PANEL + 10 + MAP - 2 ? 12 : 0 ), name.c_str (), HELVETICA_10 );
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

void SatelliteScreenInterface::PictureDraw ( EclButton *button, bool highlighted, bool clicked )
{

	// The same picture as long as it comes: the number in it belongs to the place

	Satellites const &satellites = TheSatellites ();
	int const slot = Shown ()->Slot ();
	int const lines = slot == -1 ? 0 : satellites.PictureLines ( slot );
	if ( lines )	Pictures::Draw ( satellites.PictureOf ( slot, satellites.Get ( slot ).shotat ).c_str (), button->x, button->y, button->width, button->height, lines );
	else			Ground ( button->x, button->y, button->width, button->height );
	SetColour ( "PanelBorder" );
	border_draw ( button );
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

void SatelliteScreenInterface::PowerDraw ( EclButton *button, bool highlighted, bool clicked )
{

	bool const on = TheSatellites ().Power ( Shown ()->Slot () ) == NumberOf ( button );
	button_draw ( button, highlighted || on, clicked );
	if ( on ) border_draw ( button );

}

// ============================================================================
// The command key


static int Rings ( int slot )
{

	int const controls = Satellites::Controls ( slot );
	return ( controls & Satellites::CAMERA ? 1 : 0 ) + ( controls & Satellites::ORBIT ? 1 : 0 ) + ( controls & Satellites::POWER ? 1 : 0 );

}

static DataBank const &Memory ()
{

	return game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_FILES )->databank;

}

int SatelliteScreenInterface::KeyTime () const
{

	return began ? std::max ( 0, ActiveTime::Now () - began ) : -1;

}

int SatelliteScreenInterface::KeyEnding () const
{

	// A key that was accepted can become old while the page is open

	return began && !handed && ending == KeyAnimation::ACCEPTED && !TheSatellites ().KeyAccepted ( Slot () ) ? (int) KeyAnimation::OLD : ending;

}

void SatelliteScreenInterface::ForgetKey ()
{

	if ( handed ) handed->Deleteme ( true );
	handed = NULL;
	began = 0;
	keysays = "";

}

// All data files of the gateway, not only keys

void SatelliteScreenInterface::UpdateFiles ()
{

	if ( control != Satellites::KEY || !EclGetButton ( "satellite_nofiles" ) ) return;

	std::vector <Data const *> all;
	for ( size_t i = 0; i < Memory ().GetDataSize (); ++i ) {
		Data const *file = Memory ().GetDataFile (i);
		if ( file && file->TYPE == DATATYPE_DATA ) all.push_back ( file );
	}
	int const count = (int) all.size (), x = PANEL + 10, y = TOP + 10;
	firstfile = std::max ( 0, std::min ( firstfile, count - NUM_FILES ) );

	if ( count > NUM_FILES ) {
		if ( !ScrollBox::GetScrollBox ( SCROLL ) ) ScrollBox::CreateScrollBox ( SCROLL, x + FILES - 15, y, 15, FIELD, count, NUM_FILES, firstfile, FilesScroll );
		else if ( ScrollBox::GetScrollBox ( SCROLL )->numItems != count ) ScrollBox::UpdateScrollBox ( SCROLL, count );
	}
	else if ( ScrollBox::GetScrollBox ( SCROLL ) ) ScrollBox::RemoveScrollBox ( SCROLL );

	int const rows = std::min ( count, NUM_FILES ), wide = count > NUM_FILES ? FILES - 17 : FILES;
	files.clear ();
	titles.clear ();
	for ( int i = 0; i < NUM_FILES; ++i ) {
		std::string const name = Number ( "file", i );
		EclButton *button = EclGetButton ( name.c_str () );
		if ( i >= rows || ( button && button->width != wide ) ) {
			EclRemoveButton ( name.c_str () );
			parts.erase ( std::remove ( parts.begin (), parts.end (), name ), parts.end () );
			if ( i >= rows ) continue;
		}
		Data const *file = all [firstfile + i];
		files.push_back ( file );
		titles.push_back ( file->title );
		if ( !EclGetButton ( name.c_str () ) ) AddPart ( name, x, y + i * FILEHEIGHT, wide, FILEHEIGHT, "", "Hand this file to the satellite", FileDraw, FileClick );
		std::string text = file->title;
		if ( file->encrypted || file->compressed ) text += std::string ( " " ) + ( file->encrypted ? "(encrypted)" : "" ) + ( file->compressed ? "(zipped)" : "" );
		SetText ( name, text );
	}
	SetText ( "satellite_nofiles", count ? "" : "There are no files in your storage." );

}

void SatelliteScreenInterface::FilesScroll ( char const *name, int value )
{

	SatelliteScreenInterface *thisint = Shown ();
	thisint->firstfile = value;
	thisint->UpdateFiles ();

}

void SatelliteScreenInterface::FileDraw ( EclButton *button, bool highlighted, bool clicked )
{

	if ( highlighted || clicked )	glColor3f ( 0.08f, 0.22f, 0.45f );
	else							glColor3f ( 0.02f, 0.06f, 0.16f );
	glBegin ( GL_QUADS );
		glVertex2i ( button->x, button->y );
		glVertex2i ( button->x + button->width, button->y );
		glVertex2i ( button->x + button->width, button->y + button->height - 1 );
		glVertex2i ( button->x, button->y + button->height - 1 );
	glEnd ();

	// A long title loses its start, because the end of a key has the name of the satellite. The marks always stay

	std::string text = button->caption;
	while ( text.size () > 8 && GciTextWidth ( text.c_str (), HELVETICA_10 ) > button->width - 8 ) text = ".." + text.substr ( text.compare ( 0, 2, ".." ) == 0 ? 3 : 1 );
	SetColour ( "DefaultText" );
	GciDrawText ( button->x + 4, button->y + 11, text.c_str (), HELVETICA_10 );
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

void SatelliteScreenInterface::FileClick ( EclButton *button )
{

	// The list can have changed since it was drawn. Only the file that was shown in the row is handed over

	SatelliteScreenInterface *thisint = Shown ();
	int const row = NumberOf ( button ), slot = thisint->Slot ();
	Data const *file = NULL;
	if ( slot != -1 && row < (int) thisint->files.size () )
		for ( size_t i = 0; i < Memory ().GetDataSize () && !file; ++i )
			if ( Memory ().GetDataFile (i) == thisint->files [row] && Memory ().GetDataFile (i)->title == thisint->titles [row] ) file = Memory ().GetDataFile (i);
	if ( !file ) {
		thisint->UpdateFiles ();
		return;
	}

	thisint->ForgetKey ();
	thisint->handed = new Data ( file );
	thisint->ending = TheSatellites ().CheckKey ( slot, file );
	thisint->from = button->y + button->height / 2 - TOP - 10;
	thisint->keytitle = file->title;
	thisint->ticks = 0;
	thisint->began = ActiveTime::Now ();
	if ( !thisint->began ) thisint->began = 1;
	SgPlaySound ( "sounds/runsoftware.wav", true );
	thisint->UpdateTexts ();
	EclDirtyButton ( "satellite_key" );

}

void SatelliteScreenInterface::KeyDraw ( EclButton *button, bool highlighted, bool clicked )
{

	SatelliteScreenInterface const *thisint = Shown ();
	int const slot = thisint->Slot ();
	if ( slot == -1 ) return;
	int ms = thisint->KeyTime (), ending = thisint->KeyEnding ();
	if ( ms >= KeyAnimation::LENGTH && ending != KeyAnimation::ACCEPTED ) ms = KeyAnimation::LENGTH;
	if ( ms < 0 && TheSatellites ().KeyAccepted ( slot ) ) {										// Somebody has come back to this page
		ms = KeyAnimation::LENGTH + 1000 + ActiveTime::Now () % 30000;
		ending = KeyAnimation::ACCEPTED;
	}
	KeyAnimation::Draw ( button->x, button->y, button->width, ms, ending, Rings ( slot ), thisint->from, thisint->keytitle.c_str (), TheSatellites ().Name ( slot ).c_str () );
	SetColour ( "PanelBorder" );
	border_draw ( button );
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

// On every frame: the animation, its sounds, and the answer when it is over

void SatelliteScreenInterface::UpdateKey ()
{

	if ( control != Satellites::KEY || !began ) return;
	int const slot = Slot (), ms = KeyTime ();

	if ( handed ) {
		EclDirtyButton ( "satellite_key" );
		if ( ending == KeyAnimation::ACCEPTED && ticks < Rings ( slot ) && ms >= KeyAnimation::RingStops ( ticks ) ) {
			++ticks;
			SgPlaySound ( "sounds/dot.wav", true );
			for ( int i = 0; i < NUM_CONTROLS; ++i ) EclDirtyButton ( Number ( "tab", i ).c_str () );
		}
		if ( ms < KeyAnimation::LENGTH ) return;

		// The key can have changed in these seconds

		ending = TheSatellites ().CheckKey ( slot, handed );
		keysays = TheSatellites ().UseKey ( slot, handed );
		handed->Deleteme ( true );
		handed = NULL;
		answered = ActiveTime::Now ();
		SgPlaySound ( ending == KeyAnimation::ACCEPTED ? "sounds/done.wav" : "sounds/failure.wav", true );
		for ( int i = 0; i < NUM_CONTROLS; ++i ) EclDirtyButton ( Number ( "tab", i ).c_str () );
	}
	if ( ms < KeyAnimation::LENGTH + 1500 ) {
		if ( ending == KeyAnimation::ACCEPTED ) EclDirtyButton ( "satellite_key" );
		UpdateTexts ();
	}

}

// ============================================================================
// Clicks


void SatelliteScreenInterface::TabClick ( EclButton *button )
{

	int const chosen = CONTROLS [NumberOf ( button )];
	SatelliteScreenInterface *thisint = Shown ();
	if ( chosen == Satellites::MEMORY || chosen == Satellites::LOG )
		game->GetInterface ()->GetRemoteInterface ()->RunScreen ( chosen == Satellites::MEMORY ? 2 : 3, thisint->GetComputerScreen ()->GetComputer () );
	else thisint->Show ( chosen );

}

void SatelliteScreenInterface::PlaceClick ( EclButton *button )
{

	// The page is another one afterwards

	Satellites &satellites = TheSatellites ();
	int const place = NumberOf ( button );
	if ( place < (int) satellites.NumPlaces () && !satellites.OpenLink ( satellites.GetPlace ( place ).ip.c_str () ) && game->GetWorld ()->GetPlayer ()->IsConnected () )
		create_msgbox ( "Transponder", "The place does not answer." );

}

void SatelliteScreenInterface::MapClick ( EclButton *button )
{

	SatelliteScreenInterface *thisint = Shown ();
	Satellites &satellites = TheSatellites ();
	int const slot = thisint->Slot ();
	Orbits::Spot const middle = satellites.Position ( slot, Now () );
	float x = middle.x + ( get_mouseX () - button->x - MAP / 2 ) / SCALE;
	float const y = middle.y + ( get_mouseY () - button->y - MAP / 2 ) / SCALE;
	if ( x < 0 ) x += VIRTUAL_WIDTH;
	if ( x >= VIRTUAL_WIDTH ) x -= VIRTUAL_WIDTH;

	// Close to a place it means the place

	Orbits::Spot spot ( x, y );
	for ( int i = 0; i < (int) satellites.NumPlaces (); ++i )
		if ( satellites.GetPlace ( i ).known && Orbits::Distance ( satellites.PlaceSpot ( i, Now () ), spot ) <= 5 ) {
			spot = satellites.PlaceSpot ( i, Now () );
			break;
		}
	thisint->answer = satellites.Aim ( slot, spot.x, spot.y );
	thisint->UpdateTexts ();
	EclDirtyButton ( "satellite_map" );

}

void SatelliteScreenInterface::TakeClick ( EclButton *button )
{

	SatelliteScreenInterface *thisint = Shown ();
	thisint->answer = TheSatellites ().TakePicture ( thisint->Slot () );
	thisint->UpdateTexts ();

}

void SatelliteScreenInterface::OrbitClick ( EclButton *button )
{

	SatelliteScreenInterface *thisint = Shown ();
	thisint->answer = TheSatellites ().ChangeOrbit ( thisint->Slot (), NumberOf ( button ) );
	if ( !thisint->answer.empty () ) create_msgbox ( "Orbit", thisint->answer.c_str () );
	thisint->UpdateTexts ();

}

void SatelliteScreenInterface::BurnClick ( EclButton *button )
{

	SatelliteScreenInterface *thisint = Shown ();
	int const slot = thisint->Slot ();
	std::string const needs = TheSatellites ().NeedsKey ( slot );
	if ( !needs.empty () )	create_msgbox ( "Orbit", needs.c_str () );
	else					create_yesnomsgbox ( "Orbit", ( TheSatellites ().Name ( slot ) + " will leave its orbit and burn up. It cannot be called back.\n\nBring it down?" ).c_str (), BurnYes );

}

void SatelliteScreenInterface::BurnYes ( EclButton *button )
{

	remove_msgbox ();
	Satellites &satellites = TheSatellites ();
	int const slot = satellites.LineSlot ();
	if ( slot != -1 && satellites.LinePlace () == -1 && satellites.KeyAccepted ( slot ) ) satellites.BringDown ( slot );

}

void SatelliteScreenInterface::PowerClick ( EclButton *button )
{

	SatelliteScreenInterface *thisint = Shown ();
	thisint->answer = TheSatellites ().SetPower ( thisint->Slot (), NumberOf ( button ) );
	thisint->UpdateTexts ();
	for ( int i = 0; i < 3; ++i ) EclDirtyButton ( Number ( "power", i ).c_str () );

}

void SatelliteScreenInterface::CloseClick ( EclButton *button )
{

	game->GetWorld ()->GetPlayer ()->GetConnection ()->Disconnect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

}

bool SatelliteScreenInterface::EscapeKeyPressed ()
{

	CloseClick ( NULL );
	return true;

}

// ============================================================================


void SatelliteScreenInterface::Create ( ComputerScreen *newcs )
{

	UplinkAssert (newcs);
	cs = newcs;

	if ( IsVisible () ) return;

	EclRegisterButton ( 80, 60, 350, 25, GetComputerScreen ()->maintitle, "", "satellite_maintitle" );
	EclRegisterButtonCallbacks ( "satellite_maintitle", DrawMainTitle, NULL, NULL, NULL );
	EclRegisterButton ( 80, 80, 350, 20, GetComputerScreen ()->subtitle, "", "satellite_subtitle" );
	EclRegisterButtonCallbacks ( "satellite_subtitle", DrawSubTitle, NULL, NULL, NULL );
	EclRegisterButton ( PANEL + WIDTH - 100, TOP - 22, 100, 18, "", "Then the line is cut", "satellite_sets" );
	EclRegisterButtonCallbacks ( "satellite_sets", SetsDraw, NULL, NULL, NULL );

	int const slot = Slot ();
	int controls = slot == -1 ? 0 : Satellites::Controls ( slot );
	if ( controls & ( Satellites::CAMERA | Satellites::ORBIT | Satellites::POWER ) ) controls |= Satellites::KEY;
	int row = 0, first = 0;
	for ( int i = 0; i < NUM_CONTROLS; ++i ) {
		if ( !( controls & CONTROLS [i] ) ) continue;
		std::string const name = Number ( "tab", i );
		EclRegisterButton ( LEFT, TOP + 24 * row++, TAB, 20, CONTROLNAMES [i], "", name.c_str () );
		EclRegisterButtonCallbacks ( name.c_str (), TabDraw, TabClick, button_click, button_highlight );
		if ( !first && CONTROLS [i] < Satellites::MEMORY ) first = CONTROLS [i];
	}
	EclRegisterButton ( LEFT, TOP + HEIGHT - 20, TAB, 20, "Disconnect", "Give up the line", "satellite_close" );
	EclRegisterButtonCallback ( "satellite_close", CloseClick );

	Show ( first );

}

void SatelliteScreenInterface::Remove ()
{

	if ( !IsVisible () ) return;

	Hide ();
	for ( int i = 0; i < NUM_CONTROLS; ++i ) EclRemoveButton ( Number ( "tab", i ).c_str () );
	EclRemoveButton ( "satellite_close" );
	EclRemoveButton ( "satellite_sets" );
	EclRemoveButton ( "satellite_maintitle" );
	EclRemoveButton ( "satellite_subtitle" );

}

void SatelliteScreenInterface::Update ()
{

	int const now = (int) EclGetAccurateTime ();
	if ( IsVisible () && Slot () != -1 ) UpdateKey ();
	if ( !IsVisible () || Slot () == -1 || ( now - lastupdate < 250 && now >= lastupdate ) ) return;
	lastupdate = now;
	UpdateTexts ();
	EclDirtyButton ( "satellite_sets" );
	if ( control == Satellites::KEY ) {
		UpdateFiles ();
		if ( TheSatellites ().KeyAccepted ( Slot () ) ) EclDirtyButton ( "satellite_key" );		// The open lock turns
	}
	if ( control == Satellites::TRANSPONDER || control == Satellites::CAMERA ) {
		EclDirtyButton ( "satellite_map" );
		UpdatePlaces ();
	}
	if ( control == Satellites::CAMERA && TheSatellites ().Shooting () ) EclDirtyButton ( "satellite_picture" );

}

bool SatelliteScreenInterface::IsVisible () const
{

	return ( EclGetButton ( "satellite_maintitle" ) != NULL );

}

GenericScreen *SatelliteScreenInterface::GetComputerScreen () const
{

	UplinkAssert (cs);
	return (GenericScreen *) cs;

}

int SatelliteScreenInterface::ScreenID () const
{

	return SCREEN_SATELLITESCREEN;

}
