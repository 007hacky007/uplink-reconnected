
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <sstream>
#include <string>

#include "eclipse.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "game/game.h"

#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/memory_interface.h"
#include "interface/taskmanager/compiler.h"

#include "world/world.h"
#include "world/player.h"
#include "world/date.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/sources.h"
#include "world/scheduler/eventscheduler.h"
#include "world/scheduler/runplotsceneevent.h"

#include "mmgr.h"


Compiler::Compiler ( int newTYPE ) : UplinkTask ()
{

	source = NULL;
	index = -1;
	TYPE = newTYPE;

}

Compiler::~Compiler ()
{
}

bool Compiler::IsInterfaceVisible ()
{

	char border [128];
	sprintf ( border, "compiler_border %d", SvbLookupPID ( this ) );

	return ( EclGetButton ( border ) != NULL );

}

void Compiler::SetTarget ( UplinkObject *uo, char const *uos, int uoi )
{

	if ( status == COMPILER_WAITING ) {

		if ( uo->GetOBJECTID () == OID_DATABANK ) {

			DataBank *db = (DataBank *) uo;

			if ( strstr ( uos, "fileserverscreen" ) ) {
				create_msgbox ( "Error", "You can only use this tool on your own system." );
				return;
			}

			if ( db->get (uoi) ) {

				source = db;
				index = uoi;
				Data *data = db->get (uoi);
				UplinkAssert (data);

				progress = 0;
				remote = strstr ( uos, "fileserverscreen" ) != NULL;

				EclButton *button = EclGetButton ( uos );
				UplinkAssert (button);
				MoveTo ( button->x, button->y + button->height + 1, 1000 );

			}

		}

	}

}

void Compiler::MoveTo ( int x, int y, int time_ms )
{

	UplinkTask::MoveTo ( x, y, time_ms );

	char title [128];
	char border [128];
	char bar [128];
	char closebutton [128];

	int pid = SvbLookupPID ( this );
	sprintf ( title, "compiler_title %d", pid );
	sprintf ( border, "compiler_border %d", pid );
	sprintf ( bar, "compiler_progress %d", pid );
	sprintf ( closebutton, "compiler_close %d", pid );

	EclRegisterMovement ( title, x, y, time_ms );
	EclRegisterMovement ( border, x + 20, y, time_ms );
	EclRegisterMovement ( bar, x + 20, y + 1, time_ms );
	EclRegisterMovement ( closebutton, x + 140, y + 1, time_ms );

	EclButtonBringToFront ( title );
	EclButtonBringToFront ( border );
	EclButtonBringToFront ( bar );
	EclButtonBringToFront ( closebutton );

}

// Name of a library, taken from one of its three files. Empty if it is something else

static std::string LibraryName ( std::string const &title )
{

	char const *const PARTS [] = { "core.cpp", "spec.cpp", "data.cpp" };

	for ( int i = 0; i < 3; ++i ) {
		size_t const length = strlen ( PARTS [i] );
		if ( title.size () > length && title.compare ( title.size () - length, length, PARTS [i] ) == 0 )
			return title.substr ( 0, title.size () - length );
	}

	return "";

}

static DataBank *Memory ()
{

	return &game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_FILES )->databank;

}

// A file that the compilers can read, or the reason why not

static char const *Unreadable ( Data const *data )
{

	return data->encrypted > 0 ? "File is encrypted" : data->compressed > 0 ? "File is compressed" : NULL;

}

// The version of a program that a patch can be applied to, NULL if the player does not have it

static Data *PatchedProgram ( ProgramSource const *program )
{

	for ( size_t i = 0; i < Memory ()->GetDataSize (); ++i ) {
		Data *data = Memory ()->GetDataFile (i);
		if ( data && data->TYPE == DATATYPE_PROGRAM && strcmp ( data->title, program->title ) == 0 &&
			 (int) data->version == program->version - 1 && !Unreadable ( data ) ) return data;
	}

	return NULL;

}

// NULL if the work can begin, it takes that many ticks

char const *Compiler::Prepare ( Data const *data, float &ticks )
{

	std::string const title = data->title;

	if ( TYPE == COMPILER_LIBRARY ) {

		std::string const name = LibraryName ( title );
		if ( name.empty () ) return "Not a library source file";

		Data *core = Memory ()->get ( ( name + "core.cpp" ).c_str () );
		Data *spec = Memory ()->get ( ( name + "spec.cpp" ).c_str () );
		Data *file = Memory ()->get ( ( name + "data.cpp" ).c_str () );

		if ( !core ) return "Core file not found.";
		if ( !spec ) return "Specification not found.";
		if ( !file ) return "Data file not found.";
		if ( Unreadable ( core ) ) return Unreadable ( core );
		if ( Unreadable ( spec ) ) return Unreadable ( spec );
		if ( Unreadable ( file ) ) return Unreadable ( file );
		if ( name == "nagi" && !game->GetWorld ()->plotgenerator.nagi.CanBuild () ) return "Failed";

		ticks = ( core->size + spec->size + file->size ) * 300.0f;
		return NULL;

	}

	ticks = data->size * ( TYPE == COMPILER_CPP ? 300.0f : 100.0f );
	if ( TYPE == COMPILER_DEPENDENCY ) return NULL;
	if ( Unreadable ( data ) ) return Unreadable ( data );

	if ( TYPE == COMPILER_CPP ) {
		if ( !LibraryName ( title ).empty () ) return "Use Library Compiler";
		if ( !Sources::FindFile ( data->title, ".cpp" ) ) return "Not a source file";
	}
	else if ( TYPE == COMPILER_LINKER ) {
		if ( !Sources::FindFile ( data->title, ".o" ) ) return "Not an object file";
	}
	else if ( TYPE == COMPILER_PATCH ) {
		ProgramSource const *program = Sources::FindFile ( data->title, ".patch" );
		if ( !program ) return "Not a patch";
		if ( !PatchedProgram ( program ) ) return "Program not found";
	}

	return NULL;

}

// What the Dependency Check has to say about a file

static std::string Dependencies ( Data const *data )
{

	std::ostringstream text;
	std::string const name = LibraryName ( data->title );
	ProgramSource const *program;

	if ( !name.empty () ) {

		char const *const PARTS [] = { "core.cpp", "spec.cpp", "data.cpp" };
		text << name << ".lib needs the Library_Compiler and:\n\n";
		for ( int i = 0; i < 3; ++i )
			text << name << PARTS [i] << ( Memory ()->get ( ( name + PARTS [i] ).c_str () ) ? " - found\n" : " - missing\n" );

	}
	else if ( ( program = Sources::FindFile ( data->title, ".cpp" ) ) )
		text << "Source code of " << program->title << " v" << program->version << ".0\n\n"
			 << "C++_Compiler makes " << program->title << ".o of it, C++_Linker makes the program.";

	else if ( ( program = Sources::FindFile ( data->title, ".o" ) ) )
		text << "Object file of " << program->title << " v" << program->version << ".0\n\n"
			 << "C++_Linker makes the program.";

	else if ( ( program = Sources::FindFile ( data->title, ".patch" ) ) )
		text << "Patch for " << program->title << " v" << program->version - 1 << ".0"
			 << ( PatchedProgram ( program ) ? " - found\n\n" : " - missing\n\n" ) << "C++_PatchUtil makes v" << program->version << ".0 of it.";

	else
		text << data->title << " has no dependencies.";

	if ( Unreadable ( data ) ) text << "\n\n" << Unreadable ( data ) << ", it has to be unpacked first.";
	return text.str ();

}

static bool Store ( char const *title, int TYPE, int size, float version, int softwareTYPE = SOFTWARETYPE_NONE )
{

	Data *data = new Data ();
	data->SetTitle ( title );
	data->SetDetails ( TYPE, size, 0, 0, 0, version, softwareTYPE );

	if ( Memory ()->FindValidPlacement ( data ) != (size_t) -1 && Memory ()->insert ( data ) ) return true;

	data->Deleteme ( true );
	return false;

}

// The work is done.  Returns the text to show

char const *Compiler::Finish ( Data const *data )
{

	float unused;
	char const *problem = Prepare ( data, unused );
	if ( problem ) return problem;					// The other files can be gone by now

	if ( TYPE == COMPILER_DEPENDENCY ) {
		create_msgbox ( "Dependency Check", Dependencies ( data ).c_str () );
		return "Finished";
	}

	if ( TYPE == COMPILER_CPP ) {
		ProgramSource const *program = Sources::FindFile ( data->title, ".cpp" );
		return Store ( ( std::string ( program->title ) + ".o" ).c_str (), DATATYPE_OBJECT, program->size + 2, (float) program->version ) ?
			   "Finished" : "Not enough storage";
	}

	if ( TYPE == COMPILER_LINKER ) {
		ProgramSource const *program = Sources::FindFile ( data->title, ".o" );
		return Store ( program->title, DATATYPE_PROGRAM, program->size, (float) program->version, program->softwareTYPE ) ?
			   "Finished" : "Not enough storage";
	}

	if ( TYPE == COMPILER_PATCH ) {
		ProgramSource const *program = Sources::FindFile ( data->title, ".patch" );
		Data *patched = PatchedProgram ( program );
		patched->version = (float) program->version;
		patched->Dirty ();
		return "Finished";
	}

	//
	// A library. Its version is a little below the mean of those of core and spec
	//

	std::string const name = LibraryName ( data->title );
	Data *core = Memory ()->get ( ( name + "core.cpp" ).c_str () );
	Data *spec = Memory ()->get ( ( name + "spec.cpp" ).c_str () );
	Data *file = Memory ()->get ( ( name + "data.cpp" ).c_str () );

	char *lower = LowerCaseString ( name.c_str () );
	std::string const library = std::string ( lower ) + ".lib";
	delete [] lower;

	if ( library == "nagi.lib" ) {

		// The one the plot needs goes straight into the kernel

		Date date;
		date.SetDate ( &game->GetWorld ()->date );
		date.AdvanceSecond ( 30 );

		RunPlotSceneEvent *event = new RunPlotSceneEvent ();
		event->SetPlotActAndScene ( 1, 1, 12 );
		event->SetRunDate ( &date );
		game->GetWorld ()->scheduler.ScheduleEvent ( event );

		game->GetWorld ()->plotgenerator.nagi.Built ();
		return "Finished";

	}

	float const lowest = std::min ( core->version, spec->version );
	float const version = ( lowest + ( core->version + spec->version ) * 0.5f ) * 0.5f;
	return Store ( library.c_str (), DATATYPE_LIBRARY, (int) ( core->size + spec->size + file->size ) / 2, version ) ?
		   "Finished" : "Not enough storage";

}

void Compiler::Tick ( int n )
{

	if ( IsInterfaceVisible () ) {

		int pid = SvbLookupPID ( this );
		char sprogress [128];
		sprintf ( sprogress, "compiler_progress %d", pid );

		if ( status == COMPILER_WAITING ) {

			if ( source ) {
				status = COMPILER_CHECKING;
				EclRegisterCaptionChange ( sprogress, "Checking...", 0 );
			}

		}
		else if ( status == COMPILER_CHECKING ) {

			UplinkAssert (source);

			Data *data = source->get (index);
			char const *problem = data ? Prepare ( data, numticksrequired ) : "Failed";

			if ( problem ) {
				status = COMPILER_DONE;
				EclRegisterCaptionChange ( sprogress, problem );
				return;
			}

			static char const *const WORK [] = { "", "Building Library...", "Checking...", "Compiling...", "Linking...", "Patching..." };
			status = COMPILER_WORKING;
			EclRegisterCaptionChange ( sprogress, WORK [TYPE] );

		}
		else if ( status == COMPILER_WORKING ) {

			UplinkAssert ( EclGetButton ( sprogress ) );
			Data *data = source->get (index);

			progress = data ? std::min ( progress + n, numticksrequired ) : numticksrequired;
			EclGetButton ( sprogress )->width = (int) ( 120 * ( progress / numticksrequired ) );
			EclDirtyButton ( sprogress );

			if ( progress < numticksrequired ) return;

			status = COMPILER_DONE;
			EclRegisterCaptionChange ( sprogress, data ? Finish ( data ) : "Failed", 0 );

		}
		else if ( status == COMPILER_DONE ) {

			source = NULL;
			index = -1;
			progress = 0;
			numticksrequired = 0;
			status = COMPILER_WAITING;

			// The list of files on the screen can be an old one

			if ( game->GetInterface ()->GetLocalInterface ()->InScreen () == SCREEN_MEMORY ) {

				LocalInterfaceScreen *lis = game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
				UplinkAssert (lis);
				((MemoryInterface *) lis)->ForceUpdateAll ();

			}

		}

	}

}

void Compiler::CreateInterface ()
{

	if ( !IsInterfaceVisible () ) {

		char title [128];
		char border [128];
		char bar [128];
		char closebutton [128];

		int pid = SvbLookupPID ( this );
		sprintf ( title, "compiler_title %d", pid );
		sprintf ( border, "compiler_border %d", pid );
		sprintf ( bar, "compiler_progress %d", pid );
		sprintf ( closebutton, "compiler_close %d", pid );

		EclRegisterButton ( 265, 450, 20, 15, "", "Compiler", title );
		button_assignbitmap ( title, "software/cpp.png" );

		EclRegisterButton ( 285, 450, 120, 15, "", "", border );
		EclRegisterButtonCallbacks ( border, BorderDraw, BorderClick, button_click, button_highlight );

		EclRegisterButton ( 285, 450, 120, 13, "Select target", "Shows the progress", bar );
		EclRegisterButtonCallbacks ( bar, ProgressDraw, BorderClick, button_click, button_highlight );

		EclRegisterButton ( 405, 450, 13, 13, "", "Close the Compiler", closebutton );
		button_assignbitmaps ( closebutton, "close.png", "close_h.png", "close_c.png" );
		EclRegisterButtonCallback ( closebutton, CloseClick );

	}

}

void Compiler::RemoveInterface ()
{

	if ( IsInterfaceVisible () ) {

		char title [128];
		char border [128];
		char bar [128];
		char closebutton [128];

		int pid = SvbLookupPID ( this );
		sprintf ( title, "compiler_title %d", pid );
		sprintf ( border, "compiler_border %d", pid );
		sprintf ( bar, "compiler_progress %d", pid );
		sprintf ( closebutton, "compiler_close %d", pid );

		EclRemoveButton ( title );
		EclRemoveButton ( border );
		EclRemoveButton ( bar );
		EclRemoveButton ( closebutton );

	}

}

void Compiler::ShowInterface ()
{

	if ( !IsInterfaceVisible () ) CreateInterface ();

	char title [128];
	char border [128];
	char bar [128];
	char closebutton [128];

	int pid = SvbLookupPID ( this );
	sprintf ( title, "compiler_title %d", pid );
	sprintf ( border, "compiler_border %d", pid );
	sprintf ( bar, "compiler_progress %d", pid );
	sprintf ( closebutton, "compiler_close %d", pid );

	EclButtonBringToFront ( title );
	EclButtonBringToFront ( border );
	EclButtonBringToFront ( bar );
	EclButtonBringToFront ( closebutton );

}

