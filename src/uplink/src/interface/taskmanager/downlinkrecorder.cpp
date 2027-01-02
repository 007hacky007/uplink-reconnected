
#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <algorithm>

#include "vanbakel.h"
#include "eclipse.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/diary.h"
#include "game/game.h"
#include "game/data/data.h"
#include "game/data/satellitedata.h"

#include "world/world.h"
#include "world/player.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/satellites.h"
#include "world/generator/satellitetexts.h"

#include "interface/taskmanager/downlinkrecorder.h"

#include "mmgr.h"

static int const WIDTH = 270;
static int const ROW = 15;


DownlinkRecorder::DownlinkRecorder () : WindowTask ( "downlinkrecorder", "Downlink Recorder", WIDTH )
{

	slot = -1;
	last = 0;
	done = 0;

}

int DownlinkRecorder::Seconds ( float version )
{

	return RECORDING_SECONDS [version >= 2.0f ? 1 : 0];

}

void DownlinkRecorder::CreateParts ()
{

	AddPart ( "signal", 0, 0, 13, WIDTH - 70, ROW, "", "What the SDR_Tuner holds" );
	EclRegisterButtonCallbacks ( PartName ( "signal" ).c_str (), PanelDraw, NULL, NULL, NULL );
	AddPart ( "record", 0, WIDTH - 70, 13, 70, ROW, "Record", "Write down what this satellite sends" );
	EclRegisterButtonCallback ( PartName ( "record" ).c_str (), RecordClick );
	AddPart ( "bar", 0, 0, 13 + ROW, WIDTH, ROW, "", "How much of the recording is there" );
	EclRegisterButtonCallbacks ( PartName ( "bar" ).c_str (), BarDraw, NULL, NULL, NULL );
	AddPart ( "says", 0, 0, 13 + 2 * ROW, WIDTH, ROW, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "says" ).c_str (), PanelDraw, NULL, NULL, NULL );

}

void DownlinkRecorder::BarDraw ( EclButton *button, bool highlighted, bool clicked )
{

	DownlinkRecorder const *task = (DownlinkRecorder *) FromButton ( button );
	PanelBackground ( button );
	int const wide = button->width * std::min ( task->done, Seconds ( task->version ) ) / Seconds ( task->version );
	glColor3f ( 0.3f, 0.7f, 0.9f );
	glBegin ( GL_QUADS );
		glVertex2i ( button->x, button->y + 3 );
		glVertex2i ( button->x + wide, button->y + 3 );
		glVertex2i ( button->x + wide, button->y + button->height - 3 );
		glVertex2i ( button->x, button->y + button->height - 3 );
	glEnd ();
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

void DownlinkRecorder::RecordClick ( EclButton *button )
{

	( (DownlinkRecorder *) FromButton ( button ) )->Start ();

}

void DownlinkRecorder::Start ()
{

	if ( slot != -1 ) return;
	slot = TheSatellites ().Locked ();
	done = 0;
	last = Orbits::Seconds ( &(game->GetWorld ()->date) );
	says = slot == -1 ? "No signal. Lock one with the SDR_Tuner." : "Recording...";
	if ( slot != -1 ) SgPlaySound ( "sounds/runsoftware.wav", true );

}

bool DownlinkRecorder::Store ()
{

	Satellites const &satellites = TheSatellites ();
	Data *file = new Data ();
	file->SetTitle ( ( "downlink_" + satellites.Name ( slot ) + ".rec" ).c_str () );
	file->SetDetails ( DATATYPE_DATA, 1 );
	file->SetContents ( SatelliteTexts::Recording ( slot ).c_str () );
	if ( !game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_FILES )->databank.insert ( file ) ) {
		file->Deleteme ( true );
		return false;
	}
	Diary::Write ( "satellite", "recorded " + satellites.Name ( slot ) );
	return true;

}

void DownlinkRecorder::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;
	Satellites const &satellites = TheSatellites ();

	if ( slot != -1 ) {
		long const now = Orbits::Seconds ( &(game->GetWorld ()->date) );
		bool const complete = done >= Seconds ( version );
		if ( !satellites.Comp ( slot ) || ( !complete && satellites.Locked () != slot ) ) {
			slot = -1;
			done = 0;
			says = "The signal is gone. A recording has to begin anew.";
			SgPlaySound ( "sounds/failure.wav", false );
		}
		else {
			if ( !complete ) done += (int) std::max ( 0L, now - last );
			if ( done >= Seconds ( version ) ) {
				if ( Store () ) {
					says = "Saved. The File Viewer can read it.";
					slot = -1;
					done = 0;
					SgPlaySound ( "sounds/done.wav", false );
				}
				else says = "Your storage is full. Make room for 1 GB.";
			}
		}
		last = now;
		EclDirtyButton ( PartName ( "bar" ).c_str () );
	}

	int const shown = slot != -1 ? slot : satellites.Locked ();
	SetText ( "signal", 0, shown == -1 ? "No signal" : satellites.Name ( shown ).c_str () );
	SetText ( "says", 0, says.c_str () );

}
