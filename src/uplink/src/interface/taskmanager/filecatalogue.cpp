#include <stdio.h>
#include <string.h>
#include <time.h>

#include "eclipse.h"
#include "vanbakel.h"
#include "gucci.h"

#include "talloc.h"
#include "utility/tstring.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "interface/interface.h"
#include "interface/scrollbox.h"
#include "interface/interfacescreen.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/taskmanager/filecatalogue.h"

#include "world/generator/satellites.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"

#include "mmgr.h"


FileCatalogue::FileCatalogue ()
	: UplinkTask (), copiermemory ( 0 ), finishtime ( 0 )
{

	scrollposition = 0;
	listselected = false;
	source = NULL;
	catalogue = NULL;
	ticksdone = 0;
	status = FILECATALOGUE_NONE;
	numticksrequired = 0;
	progress = 0;
	currentfile = 0;
	sourceindex = 0;
	remote = false;

}

FileCatalogue::~FileCatalogue ()
{

	if ( catalogue ) {
		delete catalogue;
		catalogue = NULL;
	}

	while ( files.size () != 0 ) {
		char *name = files.get ( 0 );
		files.remove ( 0 );
		TFree ( name );
	}

}

char const *FileCatalogue::GetName ()
{

	return "File_Catalogue";

}

size_t FileCatalogue::NumItems ()
{

	return 5;

}

void FileCatalogue::Reset ()
{

	files.empty ();
	source = NULL;

	int pid = SvbLookupPID ( this );

	for ( size_t i = 0; i < NumItems (); i++ ) {

		char sitem  [128];
		char sclose [128];

		UplinkSnprintf ( sitem, sizeof ( sitem ), "filecatalogue_list_item %d %d", i, pid );
		UplinkSnprintf ( sclose, sizeof ( sclose ), "filecatalogue_list_close %d %d", i, pid );

		EclRemoveButton ( sitem );
		EclRemoveButton ( sclose );

	}

}

void FileCatalogue::SetFinish ( char const *text )
{

	int pid = SvbLookupPID ( this );

	char sprogress [128];
	UplinkSnprintf ( sprogress, sizeof ( sprogress ), "filecatalogue_progress %d", pid );

	status = FILECATALOGUE_FINISHED;
	EclRegisterCaptionChange ( sprogress, text, 0 );
	finishtime = time ( NULL ) + 3;
	EclGetButton ( sprogress )->width = 120;

}

void FileCatalogue::AddItem ( char const *name )
{

	files.insert ( TStringCopy ( name ) );

	int pid = SvbLookupPID ( this );

	char sbox [128];
	UplinkSnprintf ( sbox, sizeof ( sbox ), "filecatalogue_list_scrollbox_%d", pid );
	ScrollBox::UpdateScrollBox ( sbox, files.size () );

	size_t index = files.size ();

	if ( index <= NumItems () ) {

		index--;

		UplinkSnprintf ( sbox, sizeof ( sbox ), "filecatalogue_list_box %d", pid );
		EclButton *box = EclGetButton ( sbox );
		int x = box->x;
		int y = box->y;

		char sclose [128];

		UplinkSnprintf ( sbox, sizeof ( sbox ), "filecatalogue_list_item %d %d", index, pid );
		EclRegisterButton ( x + 5, y + index * 15 + 2, 108, 15, "", "", sbox );
		EclRegisterButtonCallbacks ( sbox, DrawItem, NULL, NULL, NULL );

		UplinkSnprintf ( sclose, sizeof ( sclose ), "filecatalogue_list_close %d %d", index, pid );
		EclRegisterButton ( x + 120, y + index * 15 + 3, 13, 13, "", "Remove this file from the catalogue.", sclose );
		button_assignbitmaps ( sclose, "close.png", "close_h.png", "close_c.png" );
		EclRegisterButtonCallback ( sclose, RemoveClick );

	}

}

void FileCatalogue::RemoveItem ( size_t index )
{

	TFree ( files.get ( index ) );
	files.remove ( index );

	int pid = SvbLookupPID ( this );

	char sitem [128];
	UplinkSnprintf ( sitem, sizeof ( sitem ), "filecatalogue_list_scrollbox_%d", pid );
	ScrollBox::UpdateScrollBox ( sitem, files.size () );

	size_t numfiles = files.size ();

	if ( numfiles <= NumItems () ) {

		char sclose [128];

		UplinkSnprintf ( sitem, sizeof ( sitem ), "filecatalogue_list_item %d %d", numfiles, pid );
		UplinkSnprintf ( sclose, sizeof ( sclose ), "filecatalogue_list_close %d %d", numfiles, pid );

		EclRemoveButton ( sitem );
		EclRemoveButton ( sclose );

		if ( files.size () == 0 )
			Reset ();

	}

}

void FileCatalogue::DrawItem ( EclButton *button, bool highlighted, bool clicked )
{

	int x = button->x;
	int y = button->y + 10;

	int pid;
	size_t index;
	sscanf ( button->name, "%*s %d %d", (int *) &index, &pid );

	FileCatalogue *task = (FileCatalogue *) SvbGetTask ( pid );
	index += task->scrollposition;

	char *name = task->files.get ( index );

	if ( name ) {
		SetColour ( "DefaultText" );
		GciDrawText ( button->x, y, name );
	}

}

void FileCatalogue::RemoveClick ( EclButton *button )
{

	int pid;
	size_t index;
	sscanf ( button->name, "%*s %d %d", (int *) &index, &pid );

	FileCatalogue *task = (FileCatalogue *) SvbGetTask ( pid );
	task->RemoveItem ( index + task->scrollposition );

}

void FileCatalogue::BaseBorderClick ( EclButton *button )
{

	int pid;
	sscanf ( button->name, "%*s %d", &pid );

	( (FileCatalogue *) SvbGetTask ( pid ) )->listselected = false;
	game->GetInterface ()->GetTaskManager ()->SetTargetProgram ( pid );

}

void FileCatalogue::ListBorderClick ( EclButton *button )
{

	int pid;
	sscanf ( button->name, "%*s %d", &pid );

	( (FileCatalogue *) SvbGetTask ( pid ) )->listselected = true;
	game->GetInterface ()->GetTaskManager ()->SetTargetProgram ( pid );

}

void FileCatalogue::ScrollChange ( char const *name, int newposition )
{

	int pid;
	sscanf ( name, "filecatalogue_list_scrollbox_%d", &pid );

	( (FileCatalogue *) SvbGetTask ( pid ) )->scrollposition = newposition;

}

void FileCatalogue::MoveTo ( int x, int y, int time_ms )
{

	int pid = SvbLookupPID ( this );

	char stitle    [128];
	char sborder   [128];
	char sclose    [128];
	char sprogress [128];

	if ( !listselected ) {

		UplinkTask::MoveTo ( x, y, time_ms );

		UplinkSnprintf ( stitle, sizeof ( stitle ), "filecatalogue_title %d", pid );
		UplinkSnprintf ( sborder, sizeof ( sborder ), "filecatalogue_border %d", pid );
		UplinkSnprintf ( sprogress, sizeof ( sprogress ), "filecatalogue_progress %d", pid );
		UplinkSnprintf ( sclose, sizeof ( sclose ), "filecatalogue_close %d", pid );

		EclRegisterMovement ( stitle, x, y, time_ms );
		EclRegisterMovement ( sborder, x + 20, y, time_ms );
		EclRegisterMovement ( sprogress, x + 20, y + 1, time_ms );
		EclRegisterMovement ( sclose, x + 140, y + 1, time_ms );

		EclButtonBringToFront ( stitle );
		EclButtonBringToFront ( sborder );
		EclButtonBringToFront ( sprogress );
		EclButtonBringToFront ( sclose );

	}
	else {

		UplinkSnprintf ( stitle, sizeof ( stitle ), "filecatalogue_list_title %d", pid );
		UplinkSnprintf ( sclose, sizeof ( sclose ), "filecatalogue_list_close %d", pid );
		UplinkSnprintf ( sborder, sizeof ( sborder ), "filecatalogue_list_box %d", pid );

		EclRegisterMovement ( stitle, x, y, time_ms );
		EclRegisterMovement ( sclose, x + 140, y, time_ms );
		EclRegisterMovement ( sborder, x, y + 15, time_ms );

		UplinkSnprintf ( stitle, sizeof ( stitle ), "filecatalogue_list_scrollbox_%d", pid );
		ScrollBox::GetScrollBox ( stitle )->MoveTo ( x + 138, y + 15, time_ms );

		for ( size_t i = 0; i < NumItems (); i++ ) {

			UplinkSnprintf ( stitle, sizeof ( stitle ), "filecatalogue_list_item %d %d", i, pid );
			UplinkSnprintf ( sclose, sizeof ( sclose ), "filecatalogue_list_close %d %d", i, pid );

			if ( EclRegisterMovement ( stitle, x + 5, y + 17 + i * 15, time_ms ) == -1 ) break;
			EclRegisterMovement ( sclose, x + 111, y + 18 + i * 15, time_ms );

		}

	}

}

void FileCatalogue::SetTarget ( UplinkObject *uo, char const *uos, int uoi )
{

	if ( status != FILECATALOGUE_NONE || listselected ) return;
	if ( uo->GetOBJECTID () != OID_DATABANK ) return;

	int pid = SvbLookupPID ( this );

	char sprogress [128];
	UplinkSnprintf ( sprogress, sizeof ( sprogress ), "filecatalogue_progress %d", pid );

	Gateway *software = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	Gateway *storage = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_FILES );

	DataBank *db = (DataBank *) uo;
	Data *data = db->get ( uoi );

	if ( data ) {

		if ( data->TYPE == DATATYPE_CATALOGUE ) {

			// Load this catalogue

			Reset ();

			source = db;
			sourceindex = uoi;
			remote = ( source != &storage->databank );

			size_t numfiles = TStringNumOccurences ( data->contents, "," ) + 1;

			size_t speed = remote ? software->GetBandwidth () : software->GetCPUSpeed ();

			numticksrequired = (float) numfiles / (float) speed * TICKSREQUIRED_CATALOGUE;
			progress = 0;
			status = FILECATALOGUE_LOADING;

			EclRegisterCaptionChange ( sprogress, "Loading Content...", 0 );

		}
		else {

			// Add this file.  All of them have to come from the same place

			if ( !source || source == db ) {

				source = db;
				sourceindex = uoi;
				remote = ( &storage->databank != source );

				size_t speed = remote ? software->GetBandwidth () * software->GetCPUSpeed () : software->GetCPUSpeed ();

				numticksrequired = 1.0f / (float) speed * TICKSREQUIRED_CATALOGUE;
				progress = 0;
				status = FILECATALOGUE_STORING;

				EclRegisterCaptionChange ( sprogress, "Storing File...", 0 );

			}
			else {

				EclRegisterCaptionChange ( sprogress, "File Rejected.", 0 );

			}

		}

		return;

	}

	EclButton *button = EclGetButton ( uos );
	UplinkAssert (button);

	if ( db == &storage->databank )
		MoveTo ( button->x + 30, button->y, 1000 );
	else
		MoveTo ( button->x, button->y, 1000 );

	if ( files.size () == 0 ) {
		SetFinish ( "No Files in Catalog." );
		return;
	}

	sourceindex = uoi;

	if ( source == db ) {

		// Write the list to the computer that the files are on

		catalogue = new Data ();

		size_t numfiles = files.size ();
		size_t length = 0;

		for ( size_t i = 0; i < numfiles; i++ ) {

			if ( !catalogue->contents ) {

				catalogue->contents = cc_newstr ( files.get ( i ) );
				length = strlen ( catalogue->contents );

			}
			else {

				length += strlen ( files.get ( i ) ) + 1;

				char *newcontents = new char [length + 1];
				UplinkSnprintf ( newcontents, length + 1, "%s,%s", catalogue->contents, files.get ( i ) );

				delete [] catalogue->contents;
				catalogue->contents = newcontents;

			}

		}

		size_t size = (size_t) ( files.size () / 5.0f );
		if ( size == 0 ) size = 1;
		catalogue->size = size;

		if ( source->IsValidPlacement ( catalogue->size, sourceindex ) != 0 ) {

			sourceindex = source->FindValidPlacement ( catalogue->size );

			if ( sourceindex == -1 ) {
				delete catalogue;
				catalogue = NULL;
				SetFinish ( "Not Enough Space." );
				return;
			}

		}

		numticksrequired = (float) catalogue->size / (float) storage->GetBandwidth () * TICKSREQUIRED_COPY;
		progress = 0;

		EclRegisterCaptionChange ( sprogress, "Creating catalog...", 0 );
		status = FILECATALOGUE_CREATING;

	}
	else {

		// Copy the files to the other computer, those that are still there

		for ( size_t i = files.size (); i-- > 0; ) {
			if ( !source->get ( files.get ( i ) ) ) {
				char *name = files.get ( i );
				files.remove ( i );
				TFree ( name );
			}
		}

		if ( files.size () == 0 ) {
			SetFinish ( "No Files in Catalog." );
			return;
		}

		Data *copier = software->databank.get ( "File_Copier" );

		if ( !copier ) {
			SetFinish ( "File Copier Missing." );
			return;
		}

		if ( copier->encrypted != 0 ) {
			SetFinish ( "File Copier Encrypted." );
			return;
		}

		if ( copier->compressed != 0 ) {

			if ( !software->SYSActive ( SYSUPGRADE_FILESYSTEM ) ) {
				SetFinish ( "File Copier Compressed." );
				return;
			}

			copiermemory = copier->size + copier->compressed;

		}
		else {

			copiermemory = copier->size / 2 + copier->size % 2;

		}

		if ( copiermemory > software->freeram ) {
			SetFinish ( "Not enough RAM." );
			return;
		}

		memoryused += copiermemory;
		software->AllocateRAM ( copiermemory );

		numticksrequired = 0;

		size_t numfiles = files.size ();

		for ( size_t i = 0; i < numfiles; i++ ) {

			Data *file = source->get ( files.get ( i ) );

			numticksrequired += (float) file->size / (float) ( remote ? storage->GetBandwidth () : software->GetBandwidth () ) * TICKSREQUIRED_COPY;

		}

		progress = 0;
		currentfile = 0;
		ticksdone = 0;
		status = FILECATALOGUE_COPYING;

		EclRegisterCaptionChange ( sprogress, "Copying Files...", 0 );

	}

}

void FileCatalogue::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	int pid = SvbLookupPID ( this );

	char sprogress [128];
	UplinkSnprintf ( sprogress, sizeof ( sprogress ), "filecatalogue_progress %d", pid );

	if ( status == FILECATALOGUE_NONE ) {

		return;

	}
	else if ( status == FILECATALOGUE_LOADING ) {

		if ( remote ) {

			if ( !game->GetWorld ()->GetPlayer ()->IsConnected () ) {
				SvbRemoveTask ( pid );
				return;
			}

			if ( game->GetWorld ()->GetPlayer ()->GetRemoteHost ()->GetComputer ()->security.IsRunning_Encryption () ) {
				SetFinish ( "Error." );
				return;
			}

		}

		Data *data = source->get ( sourceindex );

		if ( !data ) {
			SetFinish ( "File Missing." );
			return;
		}

		progress += n;
		if ( progress > numticksrequired ) progress = numticksrequired;

		UplinkAssert (EclGetButton(sprogress));
		EclGetButton ( sprogress )->width = (int) ( progress / numticksrequired * 120 );
		EclDirtyButton ( sprogress );

		if ( progress >= numticksrequired ) {

			status = FILECATALOGUE_NONE;
			EclRegisterCaptionChange ( sprogress, "Files Loaded." );

			char **split = TStringSplit ( data->contents, ",", 0 );
			UplinkAssert (split);

			for ( char **name = split; *name; name++ )
				AddItem ( *name );

			TFree ( split );

			ResetTargetProgram ( pid );

		}

	}
	else if ( status == FILECATALOGUE_STORING ) {

		if ( remote ) {

			if ( !game->GetWorld ()->GetPlayer ()->IsConnected () ) {
				SvbRemoveTask ( pid );
				return;
			}

			if ( game->GetWorld ()->GetPlayer ()->GetRemoteHost ()->GetComputer ()->security.IsRunning_Encryption () ) {
				SetFinish ( "Error." );
				return;
			}

		}

		Data *data = source->get ( sourceindex );

		if ( !data ) {
			SetFinish ( "File Missing." );
			return;
		}

		progress += n;
		if ( progress > numticksrequired ) progress = numticksrequired;

		UplinkAssert (EclGetButton(sprogress));
		EclGetButton ( sprogress )->width = (int) ( progress / numticksrequired * 120 );
		EclDirtyButton ( sprogress );

		if ( progress >= numticksrequired ) {

			status = FILECATALOGUE_NONE;

			if ( files.size () != 0 && files.find ( data->title ) != -1 ) {

				EclRegisterCaptionChange ( sprogress, "File Already Exists." );

			}
			else {

				EclRegisterCaptionChange ( sprogress, "File Added." );
				AddItem ( data->title );

			}

			ResetTargetProgram ( pid );

		}

	}
	else if ( status == FILECATALOGUE_CREATING ) {

		if ( remote ) {

			if ( !game->GetWorld ()->GetPlayer ()->IsConnected () ) {
				SvbRemoveTask ( pid );
				return;
			}

			if ( game->GetWorld ()->GetPlayer ()->GetRemoteHost ()->GetComputer ()->security.IsRunning_Encryption () ) {
				delete catalogue;
				catalogue = NULL;
				SetFinish ( "Error." );
				return;
			}

		}

		progress += n;
		if ( progress > numticksrequired ) progress = numticksrequired;

		UplinkAssert (EclGetButton(sprogress));
		EclGetButton ( sprogress )->width = (int) ( progress / numticksrequired * 120 );
		EclDirtyButton ( sprogress );

		if ( progress >= numticksrequired ) {

			char title [128];
			UplinkSnprintf ( title, sizeof ( title ), "Ctg %s", game->GetWorld ()->date.GetShortString () );

			if ( source->IsValidPlacement ( catalogue->size, sourceindex ) != 0 ) {

				sourceindex = source->FindValidPlacement ( catalogue->size );

				if ( sourceindex == -1 ) {
					delete catalogue;
					catalogue = NULL;
					SetFinish ( "Not enough space." );
					return;
				}

			}

			catalogue->TYPE = DATATYPE_CATALOGUE;
			catalogue->SetTitle ( title );
			catalogue->SetByPlayer ( remote );
			source->insert ( catalogue, sourceindex );
			catalogue = NULL;

			SetFinish ( "Catalog created." );

		}

	}
	else if ( status == FILECATALOGUE_COPYING ) {

		Computer *target = game->GetWorld ()->GetPlayer ()->GetRemoteHost ()->GetComputer ();

		if ( remote ) {

			if ( !game->GetWorld ()->GetPlayer ()->IsConnected () ) {
				SvbRemoveTask ( pid );
				return;
			}

			if ( target->security.IsRunning_Encryption () ) {
				SetFinish ( "Error." );
				return;
			}

		}

		size_t bandwidth;
		DataBank *db;

		if ( remote ) {

			Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_FILES );
			bandwidth = gateway->GetBandwidth ();
			db = &gateway->databank;

		}
		else {

			bandwidth = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->GetBandwidth ();
			db = &target->databank;

		}

		bool const over = TheSatellites ().OverSatellite ();
		float done = 0;
		if ( !over ) ticksdone += n;

		while ( currentfile < files.size () ) {

			Data *data = source->bestVersion ( files.get ( currentfile ) );

			if ( !data ) {
				currentfile++;
				continue;
			}

			int needed = (int) ( (float) data->size / (float) bandwidth * TICKSREQUIRED_COPY );

			if ( over ? TheSatellites ().Receive ( data, !remote, done ) : ticksdone > needed ) {

			size_t memoryindex = db->FindValidPlacement ( data->size );

			if ( memoryindex == -1 ) {
				SetFinish ( "Not enough space." );
				return;
			}

			Data *copy = new Data ( data );
			copy->SetByPlayer ( !remote );
			db->insert ( copy, memoryindex );
			if ( over ) TheSatellites ().Received ( data, !remote );
			done = 0;
			if ( !over ) ticksdone -= needed;
			currentfile++;
			}
			else break;

		}

		if ( over ) {

			progress = numticksrequired * ( currentfile + done ) / files.size ();

		}
		else {

			// What the rest will take

			int left = -ticksdone;

			int numfiles = files.size ();

			for ( int i = currentfile; i < numfiles; i++ ) {

				Data *data = source->get ( files.get ( i ) );
				if ( data ) left += (int) ( (float) data->size / (float) bandwidth * TICKSREQUIRED_COPY );

			}

			progress = std::max ( 0.0f, numticksrequired - left );

		}
		if ( currentfile >= files.size () ) progress = numticksrequired;

		UplinkAssert (EclGetButton(sprogress));
		EclGetButton ( sprogress )->width = (int) ( progress / numticksrequired * 120 );
		EclDirtyButton ( sprogress );

		if ( currentfile >= files.size () ) {

			SetFinish ( "Files Copied." );
			ResetTargetProgram ( pid );

		}

	}
	else if ( status == FILECATALOGUE_FINISHED ) {

		if ( time ( NULL ) > finishtime ) {

			EclGetButton ( sprogress )->width = 120;
			ResetTargetProgram ( pid );
			status = FILECATALOGUE_NONE;
			EclRegisterCaptionChange ( sprogress, "Select source" );

		}

	}

}

void FileCatalogue::CreateInterface ()
{

	if ( !IsInterfaceVisible () ) {

		int pid = SvbLookupPID ( this );

		char sname [128];

		// The title

		UplinkSnprintf ( sname, sizeof ( sname ), "filecatalogue_title %d", pid );
		EclRegisterButton ( 265, 432, 20, 15, "", "File Catalogue", sname );
		button_assignbitmap ( sname, "software/ctg.png" );
		EclRegisterButtonCallback ( sname, BaseBorderClick );

		UplinkSnprintf ( sname, sizeof ( sname ), "filecatalogue_border %d", pid );
		EclRegisterButton ( 285, 432, 120, 15, "", "", sname );
		EclRegisterButtonCallbacks ( sname, BorderDraw, BaseBorderClick, button_click, button_highlight );

		UplinkSnprintf ( sname, sizeof ( sname ), "filecatalogue_progress %d", pid );
		EclRegisterButton ( 285, 433, 120, 13, "Select source", "Shows the status of the file catalogue.", sname );
		EclRegisterButtonCallbacks ( sname, ProgressDraw, BaseBorderClick, button_click, button_highlight );

		UplinkSnprintf ( sname, sizeof ( sname ), "filecatalogue_close %d", pid );
		EclRegisterButton ( 405, 433, 13, 13, "", "Closes the file catalogue (and interrupts progress).", sname );
		button_assignbitmaps ( sname, "close.png", "close_h.png", "close_c.png" );
		EclRegisterButtonCallback ( sname, CloseClick );

		// The list

		UplinkSnprintf ( sname, sizeof ( sname ), "filecatalogue_list_title %d", pid );
		EclRegisterButton ( 265, 432, 140, 15, "File Catalogue List", "", sname );
		EclRegisterButtonCallback ( sname, ListBorderClick );

		UplinkSnprintf ( sname, sizeof ( sname ), "filecatalogue_list_close %d", pid );
		EclRegisterButton ( 405, 433, 13, 13, "", "Closes the file catalogue (and interrupts progress).", sname );
		button_assignbitmaps ( sname, "close.png", "close_h.png", "close_c.png" );
		EclRegisterButtonCallback ( sname, CloseClick );

		UplinkSnprintf ( sname, sizeof ( sname ), "filecatalogue_list_box %d", pid );
		EclRegisterButton ( 265, 447, 138, 79, "", "", sname );
		EclRegisterButtonCallbacks ( sname, InterfaceScreen::BackgroundDraw, NULL, NULL, NULL );

		UplinkSnprintf ( sname, sizeof ( sname ), "filecatalogue_list_scrollbox_%d", pid );
		ScrollBox::CreateScrollBox ( sname, 403, 447, 15, 79, 0, NumItems (), 0, ScrollChange );

	}

}

void FileCatalogue::RemoveInterface ()
{

	if ( !IsInterfaceVisible () ) return;

	int pid = SvbLookupPID ( this );

	char stitle    [128];
	char sborder   [128];
	char sprogress [128];
	char sclose    [128];

	UplinkSnprintf ( stitle, sizeof ( stitle ), "filecatalogue_title %d", pid );
	UplinkSnprintf ( sborder, sizeof ( sborder ), "filecatalogue_border %d", pid );
	UplinkSnprintf ( sprogress, sizeof ( sprogress ), "filecatalogue_progress %d", pid );
	UplinkSnprintf ( sclose, sizeof ( sclose ), "filecatalogue_close %d", pid );

	EclRemoveButton ( stitle );
	EclRemoveButton ( sborder );
	EclRemoveButton ( sprogress );
	EclRemoveButton ( sclose );

	UplinkSnprintf ( stitle, sizeof ( stitle ), "filecatalogue_list_title %d", pid );
	UplinkSnprintf ( sclose, sizeof ( sclose ), "filecatalogue_list_close %d", pid );
	UplinkSnprintf ( sborder, sizeof ( sborder ), "filecatalogue_list_box %d", pid );

	EclRemoveButton ( stitle );
	EclRemoveButton ( sborder );
	EclRemoveButton ( sclose );

	UplinkSnprintf ( stitle, sizeof ( stitle ), "filecatalogue_list_scrollbox_%d", pid );
	ScrollBox::RemoveScrollBox ( stitle );

	for ( size_t i = 0; i < NumItems (); i++ ) {

		UplinkSnprintf ( stitle, sizeof ( stitle ), "filecatalogue_list_item %d %d", i, pid );
		UplinkSnprintf ( sclose, sizeof ( sclose ), "filecatalogue_list_close %d %d", i, pid );

		EclRemoveButton ( stitle );
		EclRemoveButton ( sclose );

	}

}

void FileCatalogue::ShowInterface ()
{

	if ( !IsInterfaceVisible () ) CreateInterface ();

	int pid = SvbLookupPID ( this );

	char stitle    [128];
	char sborder   [128];
	char sprogress [128];
	char sclose    [128];

	UplinkSnprintf ( stitle, sizeof ( stitle ), "filecatalogue_title %d", pid );
	UplinkSnprintf ( sborder, sizeof ( sborder ), "filecatalogue_border %d", pid );
	UplinkSnprintf ( sprogress, sizeof ( sprogress ), "filecatalogue_progress %d", pid );
	UplinkSnprintf ( sclose, sizeof ( sclose ), "filecatalogue_close %d", pid );

	EclButtonBringToFront ( stitle );
	EclButtonBringToFront ( sborder );
	EclButtonBringToFront ( sprogress );
	EclButtonBringToFront ( sclose );

	UplinkSnprintf ( stitle, sizeof ( stitle ), "filecatalogue_list_title %d", pid );
	UplinkSnprintf ( sclose, sizeof ( sclose ), "filecatalogue_list_close %d", pid );
	UplinkSnprintf ( sborder, sizeof ( sborder ), "filecatalogue_list_box %d", pid );

	EclButtonBringToFront ( stitle );
	EclButtonBringToFront ( sborder );
	EclButtonBringToFront ( sclose );

	UplinkSnprintf ( stitle, sizeof ( stitle ), "filecatalogue_list_scrollbox_%d", pid );
	ScrollBox::ShowScrollBox ( stitle );

	for ( size_t i = 0; i < NumItems (); i++ ) {

		UplinkSnprintf ( stitle, sizeof ( stitle ), "filecatalogue_list_item %d %d", i, pid );
		UplinkSnprintf ( sclose, sizeof ( sclose ), "filecatalogue_list_close %d %d", i, pid );

		EclButtonBringToFront ( stitle );
		EclButtonBringToFront ( sclose );

	}

}

bool FileCatalogue::IsInterfaceVisible ()
{

	int pid = SvbLookupPID ( this );

	char sborder [128];
	UplinkSnprintf ( sborder, sizeof ( sborder ), "filecatalogue_border %d", pid );

	return ( EclGetButton ( sborder ) != NULL );

}
