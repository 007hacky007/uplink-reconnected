
#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "world/world.h"
#include "world/date.h"
#include "world/player.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/satellites.h"

#include "interface/taskmanager/sdrtuner.h"

#include "mmgr.h"

static char const *const NAME = "SDR_Tuner";
static int const WIDTH = 360;
static int const ROW = 15;
static int const COLUMNS = 176;							// Of the waterfall, two points each
static int const LINES = 58;							// The same, two seconds each
static int const SPECTRUM = 34;							// Height of the curve above it, in points
static int const HEIGHT = SPECTRUM + 2 * LINES;
static int const MARGIN = ( WIDTH - 2 * COLUMNS ) / 2;
static float const DOPPLER = 20.0f;						// Columns that a line goes to each side
static float const SEEN = 1.5f;							// Circles: farther away there is no signal
static int const CLICK = 9;								// Columns beside a line that still mean it


static long Now ()
{

	return Orbits::Seconds ( &(game->GetWorld ()->date) );

}

// The same place and time always have the same noise

static float Noise ( long a, long b )
{

	unsigned int n = (unsigned int) a * 374761393u + (unsigned int) b * 668265263u;
	n = ( n ^ ( n >> 13 ) ) * 1274126177u;
	return ( ( n ^ ( n >> 16 ) ) & 0xFFFF ) / 65535.0f;

}


SdrTuner::SdrTuner () : WindowTask ( "sdrtuner", "SDR Tuner", WIDTH )
{

	receiver = wanted = -1;
	since = 0;
	weak = false;
	lastdraw = 0;

}

SdrTuner::~SdrTuner ()
{

	TheSatellites ().Unlock ();														// Also during a pause

}

static int RoomOf ( float version )							// In the RAM
{

	DataBank const &memory = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Data const *file = memory.GetDataFile (i);
		if ( file && strcmp ( file->title, NAME ) == 0 && file->version == version ) return file->compressed ? file->size + file->compressed : ( file->size + 1 ) / 2;
	}
	return 0;

}

bool SdrTuner::Replace ( float version, bool byitself )
{

	SdrTuner *running = (SdrTuner *) SvbGetTask ( NAME );
	if ( !running ) return true;
	if ( running->version >= version ) {
		running->ShowInterface ();
		return false;
	}

	// The old one holds the line, so it stays when there is no room for the new one

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	gateway->AdjustRAM ();
	if ( RoomOf ( version ) > (int) gateway->freeram + RoomOf ( running->version ) ) {
		if ( !byitself ) create_msgbox ( "Error", "Could not initialise: Not enough RAM" );
		return false;
	}
	SvbRemoveTask ( running );
	return true;

}

int SdrTuner::Seconds ( float version )
{

	return TUNER_LOCK [std::max ( 1, std::min ( 3, (int) version ) ) - 1];

}

// ============================================================================
// Signals


float SdrTuner::Strength ( int slot, int receiver, int version, long seconds )
{

	Satellites const &satellites = TheSatellites ();
	if ( receiver == -1 || !satellites.Comp ( slot ) ) return 0;
	bool const listed = Satellites::Listed ( slot );
	if ( !listed && version < 2 ) return 0;
	float const away = Orbits::Distance ( satellites.Position ( slot, seconds ), satellites.ReceiverSpot ( receiver ) ) / ( SATELLITE_RADIUS * SEEN );
	if ( away >= 1 ) return 0;
	if ( Satellites::Kind ( slot ) == Satellites::NUMBERS && seconds / 2 % 4 == 3 ) return 0;				// It pauses between the digits
	return ( 1 - away * away ) * ( listed ? 1.0f : 0.4f );

}

float SdrTuner::Column ( int slot, int receiver, long seconds )
{

	// Higher while it comes, lower while it goes

	Satellites const &satellites = TheSatellites ();
	Orbits::Spot const here = satellites.ReceiverSpot ( receiver );
	float const speed = ( Orbits::Distance ( satellites.Position ( slot, seconds + 10 ), here ) - Orbits::Distance ( satellites.Position ( slot, seconds - 10 ), here ) ) / 20;
	float const middle = DOPPLER + 2 + ( slot * 7 % NUM_SATELLITES ) * ( COLUMNS - 2 * DOPPLER - 4 ) / ( NUM_SATELLITES - 1 );
	return middle - DOPPLER * std::max ( -1.0f, std::min ( 1.0f, speed / 0.35f ) );

}

std::string SdrTuner::NameOf ( int slot ) const
{

	Satellites const &satellites = TheSatellites ();
	return Satellites::Listed ( slot ) || satellites.Get ( slot ).found ? satellites.Name ( slot ) : "unknown signal";

}

int SdrTuner::SignalAt ( float column ) const
{

	int best = -1;
	float nearest = (float) CLICK;
	for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
		bool seen = false;
		for ( long i = 0; i < 8; i += 2 ) seen = seen || Strength ( slot, receiver, (int) version, Now () - i ) > 0;
		if ( !seen ) continue;
		float const away = fabsf ( Column ( slot, receiver, Now () ) - column );
		if ( away < nearest ) {
			nearest = away;
			best = slot;
		}
	}
	return best;

}

void SdrTuner::Choose ( int slot )
{

	Satellites &satellites = TheSatellites ();
	weak = false;
	if ( slot == -1 || receiver == -1 || ( slot == satellites.Locked () && receiver == satellites.LockedReceiver () ) ) return;

	// The line of the player would be lost

	if ( satellites.LineSlot () != -1 ) {
		if ( satellites.CanHopTo ( slot ) ) satellites.HopTo ( slot );
		return;
	}

	satellites.Unlock ();
	wanted = -1;
	if ( !satellites.InReach ( slot, satellites.ReceiverSpot ( receiver ), Satellites::HoldOf ( (int) version ) ) ) {
		weak = true;
		return;
	}
	wanted = slot;
	since = Now ();
	SgPlaySound ( "sounds/runsoftware.wav", true );

}

void SdrTuner::ChooseReceiver ( int step )
{

	// Not away from a signal that holds a line

	std::vector <int> const all = TheSatellites ().Receivers ();
	if ( TheSatellites ().LineSlot () != -1 || all.empty () ) return;
	int index = (int) ( std::find ( all.begin (), all.end (), receiver ) - all.begin () );
	index = index == (int) all.size () ? 0 : ( index + step + (int) all.size () ) % (int) all.size ();
	if ( all [index] == receiver ) return;
	receiver = all [index];
	wanted = -1;
	weak = false;
	TheSatellites ().Unlock ();

}

// ============================================================================
// The window


void SdrTuner::CreateParts ()
{

	int y = 13;
	AddPart ( "previous", -1, 0, y, 15, ROW, "<", "Another station or dish" );
	EclRegisterButtonCallback ( PartName ( "previous", -1 ).c_str (), ReceiverClick );
	AddPart ( "receiver", 0, 15, y, WIDTH - 30, ROW, "", "Where you listen" );
	EclRegisterButtonCallbacks ( PartName ( "receiver" ).c_str (), PanelDraw, NULL, NULL, NULL );
	AddPart ( "next", 1, WIDTH - 15, y, 15, ROW, ">", "Another station or dish" );
	EclRegisterButtonCallback ( PartName ( "next", 1 ).c_str (), ReceiverClick );
	y += ROW;

	AddPart ( "scale", 0, 0, y, WIDTH, ROW, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "scale" ).c_str (), ScaleDraw, NULL, NULL, NULL );
	y += ROW;

	AddPart ( "waterfall", 0, 0, y, WIDTH, HEIGHT, "", "Click on a signal to lock it" );
	EclRegisterButtonCallbacks ( PartName ( "waterfall" ).c_str (), WaterfallDraw, WaterfallClick, NULL, NULL );
	y += HEIGHT;

	AddPart ( "signal", 0, 0, y, WIDTH, ROW, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "signal" ).c_str (), PanelDraw, NULL, NULL, NULL );
	y += ROW;
	AddPart ( "link", 0, 0, y, 110, ROW, "", "What the line can carry now" );
	EclRegisterButtonCallbacks ( PartName ( "link" ).c_str (), PanelDraw, NULL, NULL, NULL );
	AddPart ( "sets", 0, 110, y, 110, ROW, "", "Then the line is cut" );
	EclRegisterButtonCallbacks ( PartName ( "sets" ).c_str (), StatusDraw, NULL, NULL, NULL );
	AddPart ( "hop", 0, 220, y, WIDTH - 220, ROW, "", "Go on over another satellite without losing the line" );
	EclRegisterButtonCallbacks ( PartName ( "hop" ).c_str (), HopDraw, HopClick, button_click, button_highlight );

}

void SdrTuner::ReceiverClick ( EclButton *button )
{

	int step;
	SdrTuner *task = (SdrTuner *) FromButton ( button, &step );
	task->ChooseReceiver ( step );

}

void SdrTuner::WaterfallClick ( EclButton *button )
{

	SdrTuner *task = (SdrTuner *) FromButton ( button );
	task->Choose ( task->SignalAt ( ( get_mouseX () - button->x - MARGIN ) / 2.0f ) );

}

void SdrTuner::HopClick ( EclButton *button )
{

	Satellites &satellites = TheSatellites ();
	for ( int slot = 0; slot < NUM_SATELLITES; ++slot )
		if ( satellites.CanHopTo ( slot ) ) {
			satellites.HopTo ( slot );
			SgPlaySound ( "sounds/runsoftware.wav", true );
			return;
		}

}

void SdrTuner::HopDraw ( EclButton *button, bool highlighted, bool clicked )
{

	if ( button->caption [0] )	button_draw ( button, highlighted, clicked );
	else						PanelDraw ( button, false, false );

}

void SdrTuner::ScaleDraw ( EclButton *button, bool highlighted, bool clicked )
{

	static char const *const TEXTS [] = { "435.2", "435.5", "435.8", "436.1", "436.4 MHz" };
	PanelBackground ( button );
	for ( int i = 0; i < 5; ++i ) {
		int const x = button->x + MARGIN + i * 2 * COLUMNS / 5;
		glBegin ( GL_LINES );
			glVertex2i ( x + 1, button->y + button->height - 4 );
			glVertex2i ( x + 1, button->y + button->height );
		glEnd ();
		GciDrawText ( x + 4, button->y + button->height / 2 + 3, TEXTS [i], HELVETICA_10 );
	}

}

void SdrTuner::StatusDraw ( EclButton *button, bool highlighted, bool clicked )
{

	PanelBackground ( button );
	int const left = TheSatellites ().SecondsLeft ();
	if ( left >= 0 && left <= PASS_WARNING ) glColor4f ( 1.0f, 0.2f, 0.2f, 1.0f );
	GciDrawText ( button->x + 5, button->y + button->height / 2 + 3, button->caption, HELVETICA_10 );
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

static void Cell ( float x, float y, float w, float h, float light )
{

	// Black, blue, light blue, white

	glColor3f ( std::max ( 0.0f, light * 1.6f - 0.75f ), std::max ( 0.02f, light * 1.3f - 0.25f ), std::min ( 1.0f, 0.10f + light * 1.3f ) );
	glVertex2f ( x, y );
	glVertex2f ( x + w, y );
	glVertex2f ( x + w, y + h );
	glVertex2f ( x, y + h );

}

void SdrTuner::WaterfallDraw ( EclButton *button, bool highlighted, bool clicked )
{

	SdrTuner *task = (SdrTuner *) FromButton ( button );
	PanelBackground ( button );

	float const left = (float) button->x + MARGIN, top = (float) button->y;
	long const now = Now () / 2 * 2, flicker = (int) EclGetAccurateTime () / 120;
	float curve [COLUMNS];

	glBegin ( GL_QUADS );
	for ( int line = 0; line < LINES; ++line ) {

		long const then = now - 2 * line;
		float light [COLUMNS];
		for ( int i = 0; i < COLUMNS; ++i ) {
			float const noise = Noise ( then, i );
			light [i] = 0.05f + 0.16f * noise * noise;
		}

		for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
			float const strength = Strength ( slot, task->receiver, (int) task->version, then );
			if ( strength <= 0 ) continue;
			float const middle = Column ( slot, task->receiver, then );
			for ( int i = std::max ( 0, (int) middle - 4 ); i <= std::min ( COLUMNS - 1, (int) middle + 4 ); ++i ) {
				float const away = ( i - middle ) / 1.3f;
				light [i] += strength * ( 0.75f + 0.25f * Noise ( then + slot, i + 977 ) ) * expf ( -away * away );
			}
		}
		if ( line == 0 ) for ( int i = 0; i < COLUMNS; ++i ) curve [i] = light [i];

		for ( int i = 0; i < COLUMNS; ++i ) Cell ( left + 2 * i, top + SPECTRUM + 2 * line, 2, 2, std::min ( 1.0f, light [i] ) );

	}

	// The signal that is locked

	Satellites const &satellites = TheSatellites ();
	int const chosen = task->wanted != -1 ? task->wanted : satellites.LockedReceiver () == task->receiver ? satellites.Locked () : -1;
	glEnd ();

	// The same as a curve, which never stands still

	glColor3f ( 0.5f, 0.8f, 1.0f );
	glBegin ( GL_LINE_STRIP );
	for ( int i = 0; i < COLUMNS; ++i )
		glVertex2f ( left + 2 * i + 1, top + SPECTRUM - 3 - ( SPECTRUM - 8 ) * std::min ( 1.0f, curve [i] * 0.85f + 0.14f * Noise ( flicker, i ) ) );
	glEnd ();

	if ( chosen != -1 && task->receiver != -1 ) {
		float const x = left + 2 * Column ( chosen, task->receiver, Now () ) + 1;
		if ( task->wanted == -1 || flicker % 4 < 2 ) {
			glColor3f ( 1.0f, 1.0f, 0.5f );
			glBegin ( GL_LINES );
				glVertex2f ( x - 9, top + 1 );	glVertex2f ( x - 9, top + SPECTRUM - 2 );
				glVertex2f ( x + 9, top + 1 );	glVertex2f ( x + 9, top + SPECTRUM - 2 );
			glEnd ();
		}
	}
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

void SdrTuner::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;
	Satellites &satellites = TheSatellites ();

	// The pass that was rented can be over

	std::vector <int> const all = satellites.Receivers ();
	if ( std::find ( all.begin (), all.end (), receiver ) == all.end () ) {
		receiver = all.empty () ? -1 : all [0];
		wanted = -1;
		weak = false;
		satellites.Unlock ();
	}

	if ( wanted != -1 && Now () >= since + Seconds ( version ) ) {
		int const slot = wanted;
		wanted = -1;
		if ( satellites.Lock ( receiver, slot, (int) version ) )	SgPlaySound ( "sounds/bypass.wav", false );
		else														weak = true;
	}

	int const now = (int) EclGetAccurateTime ();
	if ( now - lastdraw < 100 && now >= lastdraw ) return;
	lastdraw = now;

	int const slot = satellites.Locked ();
	std::string station, signal, sets, hop;
	char text [96], link [32] = "";
	if ( receiver == -1 )					station = satellites.HasDish () ? "Your dish is on its way." : "No receiver. Rent a pass at a ground station.";
	else if ( receiver == NUM_STATIONS )	station = "dish: " + satellites.ReceiverName ( receiver );
	else									station = "station: " + satellites.ReceiverName ( receiver );

	if ( wanted != -1 ) signal = "> " + NameOf ( wanted ) + "   locking...";
	else if ( slot != -1 ) {
		int const bars = 1 + (int) ( 7.99f * std::max ( 0.0f, 1 - Orbits::Distance ( satellites.Position ( slot, Now () ), satellites.ReceiverSpot ( receiver ) ) / satellites.Hold () ) );
		signal = "> " + satellites.Name ( slot ) + "   locked   signal " + std::string ( bars, '#' ) + std::string ( 8 - bars, '-' );
		int const left = satellites.SecondsLeft ();
		UplinkSnprintf ( text, sizeof ( text ), "sets in %02d:%02d", left / 60, left % 60 );
		sets = text;
		UplinkSnprintf ( link, sizeof ( link ), "link %d MB/s", (int) ( satellites.Speed () + 0.5f ) );
		for ( int i = 0; i < NUM_SATELLITES && hop.empty (); ++i ) if ( satellites.CanHopTo ( i ) ) hop = "Hop to " + satellites.Name ( i );
	}
	else if ( weak )			signal = "> The signal is too weak";
	else if ( receiver != -1 )	signal = "> Click on a signal";

	SetText ( "receiver", 0, station.c_str () );
	SetText ( "signal", 0, signal.c_str () );
	SetText ( "link", 0, link );
	SetText ( "sets", 0, sets.c_str () );
	SetText ( "hop", 0, hop.c_str () );
	EclDirtyButton ( PartName ( "waterfall" ).c_str () );

}
