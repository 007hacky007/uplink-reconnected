
#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <string.h>

#include <GL/gl.h>

#include "eclipse.h"
#include "gucci.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "world/world.h"
#include "world/note.h"
#include "world/player.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/filetexts.h"
#include "world/generator/pictures.h"

#include "interface/taskmanager/fileviewer.h"

#include "mmgr.h"

static int const WIDTH = 330;
static int const ROW = 13;


FileViewer::FileViewer () : WindowTask ( "fileviewer", "File Viewer", WIDTH )
{

	source = NULL;
	sourceindex = -1;

}

void FileViewer::CreateParts ()
{

	int y = ROW;

	AddPart ( "file", 0, 0, y, WIDTH, ROW + 2, "Select a file in your storage", "The file that is open" );
	EclRegisterButtonCallbacks ( PartName ( "file" ).c_str (), PanelDraw, NULL, NULL, NULL );
	y += ROW + 2;

	for ( int i = 0; i < FileTexts::LINES; ++i ) {
		AddPart ( "line", i, 0, y, WIDTH, ROW, "", " " );
		EclRegisterButtonCallbacks ( PartName ( "line", i ).c_str (), LineDraw, NULL, NULL, NULL );
		y += ROW;
	}

	AddPart ( "copy", 0, 0, y, WIDTH, 15, "", " " );
	EclRegisterButtonCallbacks ( PartName ( "copy" ).c_str (), PanelDraw, NULL, NULL, NULL );

}

void FileViewer::LineDraw ( EclButton *button, bool highlighted, bool clicked )
{

	// A picture lies over all the lines, each of them draws its part

	int line;
	FileViewer const *task = (FileViewer *) FromButton ( button, &line );
	if ( !task->picture.empty () ) {
		int const strip = Pictures::LINES / FileTexts::LINES;
		Pictures::DrawStrip ( task->picture.c_str (), button->x, button->y, button->width, button->height, line * strip, strip );
		return;
	}

	glBegin ( GL_QUADS );
		glColor3ub ( 0, 0, 0 );
		glVertex2i ( button->x, button->y );
		glVertex2i ( button->x + button->width, button->y );
		glVertex2i ( button->x + button->width, button->y + button->height );
		glVertex2i ( button->x, button->y + button->height );
	glEnd ();
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );
	GciDrawText ( button->x + 5, button->y + button->height / 2 + 3, button->caption, HELVETICA_10 );

}

void FileViewer::Say ( char const *text )
{

	source = NULL;
	title = "";
	SetText ( "file", 0, text );
	shown = "";
	picture = "";
	ShowText ();

}

bool FileViewer::NoteExists ( std::string const &body ) const
{

	LList <Note *> &notes = game->GetWorld ()->GetPlayer ()->notes;
	for ( size_t i = 0; i < notes.size (); ++i )
		if ( notes.valid (i) && notes.get (i) && notes.get (i)->GetBody () && body == notes.get (i)->GetBody () ) return true;
	return false;

}

void FileViewer::ShowText ()
{

	size_t start = 0;
	for ( int i = 0; i < FileTexts::LINES; ++i ) {
		size_t const end = start == std::string::npos ? start : shown.find ( '\n', start );
		SetText ( "line", i, start == std::string::npos ? "" : shown.substr ( start, end == std::string::npos ? end : end - start ).c_str () );
		start = end == std::string::npos ? end : end + 1;
		EclDirtyButton ( PartName ( "line", i ).c_str () );
	}

	// The button is only there when the file is worth it

	std::string note;
	Data *data = source ? source->get ( sourceindex ) : NULL;
	bool const useful = data && FileTexts::Hint ( data, note ) != FileTexts::NOTHING && !NoteExists ( note );
	std::string const copy = PartName ( "copy" );
	SetText ( "copy", 0, useful ? "Copy to notes" : "" );
	if ( useful )	EclRegisterButtonCallbacks ( copy.c_str (), button_draw, CopyClick, button_click, button_highlight );
	else			EclRegisterButtonCallbacks ( copy.c_str (), PanelDraw, NULL, NULL, NULL );
	EclDirtyButton ( copy.c_str () );

}

void FileViewer::CopyClick ( EclButton *button )
{

	FileViewer *task = (FileViewer *) FromButton ( button );
	Data *data = task->source ? task->source->get ( task->sourceindex ) : NULL;
	std::string text;
	if ( !data || FileTexts::Hint ( data, text ) == FileTexts::NOTHING ) return;

	Note *note = new Note ();
	note->SetTitle ( text.substr ( 0, text.find ( '\n' ) ).c_str () );
	note->SetBody ( text.c_str () );
	note->SetDate ( &(game->GetWorld ()->date) );
	note->SaveNote ();
	task->ShowText ();

}

void FileViewer::SetTarget ( UplinkObject *uo, char const *uos, int uoi )
{

	if ( !uo || uo->GetOBJECTID () != OID_DATABANK ) return;

	Player *player = game->GetWorld ()->GetPlayer ();
	DataBank *bank = (DataBank *) uo;
	if ( bank != &(player->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank) && bank != &(player->GetGateway ( GATEWAYSTATUS_FILES )->databank) ) {
		Say ( "Copy the file into your storage first" );
		return;
	}

	Data *data = bank->get ( uoi );
	if ( !data ) return;
	if ( data->TYPE != DATATYPE_DATA ) {
		Say ( "This is not a data file" );
		return;
	}

	source = bank;
	sourceindex = uoi;
	title = data->title;
	SetText ( "file", 0, title.c_str () );
	Open ( data );

}

void FileViewer::Open ( Data const *data )
{

	picture = Pictures::IsPicture ( data ) ? data->contents : "";
	shown = picture.empty () ? FileTexts::Read ( data ) : "";
	FileTexts::Opened ( data );
	ShowText ();

}

void FileViewer::Tick ( int n )
{

	// A file can be deleted, moved or decrypted while it is open

	if ( !source || !IsInterfaceVisible () ) return;
	Player *player = game->GetWorld ()->GetPlayer ();
	bool const ours = source == &(player->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank) || source == &(player->GetGateway ( GATEWAYSTATUS_FILES )->databank);
	Data *data = ours ? source->get ( sourceindex ) : NULL;
	if ( !data || title != data->title ) {
		Say ( "Select a file in your storage" );
		return;
	}

	bool const seen = Pictures::IsPicture ( data );
	if ( seen ? picture != data->contents : !picture.empty () || FileTexts::Read ( data ) != shown ) Open ( data );

}
