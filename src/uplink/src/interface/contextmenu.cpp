
#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <string.h>

#include <algorithm>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "options/options.h"

#include "game/game.h"
#include "game/data/data.h"

#include "interface/contextmenu.h"
#include "interface/dropdownmenu.h"
#include "interface/interface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/memory_interface.h"
#include "interface/remoteinterface/fileserverscreen_interface.h"
#include "interface/remoteinterface/logscreen_interface.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/taskmanager/uplinktask.h"

#include "world/computer/databank.h"

#include "mmgr.h"

static int const WIDTH = 100, ROW = 16;						// As the lists of DropDownMenu

static char const *const SERVER = "fileserverscreen_file ";
static char const *const MEMORY = "memory_block ";
static char const *const LOGS = "logscreen_log ";

std::vector <ContextMenu::Entry> ContextMenu::entries;
void const *ContextMenu::chosenfile = NULL;
std::string ContextMenu::row;
int ContextMenu::left = 0, ContextMenu::top = 0, ContextMenu::wide = 0, ContextMenu::high = 0;


static bool Is ( char const *button, char const *kind )
{

	return strncmp ( button, kind, strlen ( kind ) ) == 0;

}

static std::string EntryName ( size_t index )
{

	char name [32];
	UplinkSnprintf ( name, sizeof ( name ), "contextmenu_entry %lu", index );
	return name;

}

void const *ContextMenu::ShownBy ( EclButton *button )
{

	if ( Is ( button->name, SERVER ) )	return FileServerScreenInterface::FileIn ( button );
	if ( Is ( button->name, MEMORY ) )	return MemoryInterface::FileIn ( button );
	if ( Is ( button->name, LOGS ) )	return LogScreenInterface::LogIn ( button );
	return NULL;

}

EclButton *ContextMenu::FindRow ()
{

	EclButton *button = EclGetButton ( row.c_str () );
	if ( !button ) return NULL;
	if ( ShownBy ( button ) == chosenfile ) return button;

	std::string const kind = row.substr ( 0, row.find ( ' ' ) + 1 );
	for ( int i = 0; ; ++i ) {
		char number [16];
		UplinkSnprintf ( number, sizeof ( number ), "%d", i );
		button = EclGetButton ( ( kind + number ).c_str () );
		if ( !button || ShownBy ( button ) == chosenfile ) return button;
	}

}

void ContextMenu::Offer ( char const *caption, char const *program )
{

	if ( TaskManager::BestVersion ( program ) <= 0.0f ) return;
	Entry entry;
	entry.caption = caption;
	entry.program = program;
	entries.push_back ( entry );

}

bool ContextMenu::Open ( int x, int y )
{

	Close ();
	if ( game->GetInterface ()->GetLocalInterface ()->GetHUD ()->IsFrozen () ) return false;

	char const *name = EclGetButtonAtCoord ( x, y );
	EclButton *button = name ? EclGetButton ( name ) : NULL;
	void const *shown = button ? ShownBy ( button ) : NULL;
	if ( !shown ) return false;

	if ( Is ( name, LOGS ) ) {
		Offer ( "Delete", "Log_Deleter" );
		Offer ( "Undelete", "Log_UnDeleter" );
		Offer ( "Modify", "Log_Modifier" );
	}
	else {
		Data const *data = (Data const *) shown;
		if ( Is ( name, SERVER ) )					Offer ( "Copy", "File_Copier" );
		else if ( data->TYPE == DATATYPE_DATA )		Offer ( "View", "File_Viewer" );
		Offer ( "Delete", "File_Deleter" );
		if ( data->encrypted )						Offer ( "Decrypt", "Decrypter" );
		else										Offer ( "Encrypt", "Encrypter" );
		if ( data->compressed )						Offer ( "Decompress", "Decompressor" );
		else										Offer ( "Compress", "Compressor" );
	}
	if ( entries.empty () ) return false;

	chosenfile = shown;
	row = name;

	// Beside the pointer, and always inside the window

	wide = WIDTH;
	high = (int) entries.size () * ROW + 3;
	left = std::min ( x + 2, app->GetOptions ()->GetOptionValue ( "graphics_screenwidth" ) - wide - 2 );
	top = std::min ( y + 2, app->GetOptions ()->GetOptionValue ( "graphics_screenheight" ) - high - 2 );

	EclRegisterButton ( left, top, wide, high, "", "", "contextmenu_back" );
	EclRegisterButtonCallbacks ( "contextmenu_back", DropDownMenu::BackgroundDraw, NULL, NULL, NULL );
	for ( size_t i = 0; i < entries.size (); ++i ) {
		EclRegisterButton ( left + 2, top + 2 + (int) i * ROW, wide - 4, ROW - 1, entries [i].caption.c_str (), "Start the program for it", EntryName ( i ).c_str () );
		EclRegisterButtonCallback ( EntryName ( i ).c_str (), EntryClick );
	}
	return true;

}

void ContextMenu::Close ()
{

	if ( IsOpen () ) EclRemoveButton ( "contextmenu_back" );
	for ( size_t i = 0; i < entries.size (); ++i ) EclRemoveButton ( EntryName ( i ).c_str () );
	entries.clear ();
	chosenfile = NULL;

}

bool ContextMenu::IsOpen ()
{

	return !entries.empty () && EclGetButton ( "contextmenu_back" ) != NULL;

}

bool ContextMenu::Covers ( int x, int y )
{

	return IsOpen () && x >= left && x <= left + wide && y >= top && y <= top + high;

}

void ContextMenu::EntryClick ( EclButton *button )
{

	int index = -1;
	sscanf ( button->name, "%*s %d", &index );
	Choose ( index );

}

void ContextMenu::Choose ( int entry )
{

	if ( !IsOpen () || entry < 0 || entry >= (int) entries.size () ) return;

	std::string const program = entries [entry].program;
	EclButton *button = FindRow ();
	Close ();
	if ( !button ) return;

	// As by hand: first the program, then a click on the file. Each says itself why it refuses

	TaskManager *tasks = game->GetInterface ()->GetTaskManager ();
	UplinkTask const *before = tasks->GetTargetProgram ();
	tasks->RunSoftware ( program.c_str (), TaskManager::BestVersion ( program.c_str () ) );
	UplinkTask *task = tasks->GetTargetProgram ();
	if ( !task || task == before || program != tasks->GetTargetProgramName () ) return;

	task->closewhendone = true;
	button->MouseUp ();
	tasks->CloseFinished ();									// If it was refused

}

void ContextMenu::Update ()
{

	if ( !IsOpen () ) return;

	if ( !FindRow () ) {
		Close ();
		return;
	}

	// Windows and lists that came later lie below it

	EclButtonBringToFront ( "contextmenu_back" );
	for ( size_t i = 0; i < entries.size (); ++i ) EclButtonBringToFront ( EntryName ( i ).c_str () );

}
