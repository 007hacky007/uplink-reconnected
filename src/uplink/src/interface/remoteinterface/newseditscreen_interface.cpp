
#ifdef WIN32
#include "windows.h"
#endif

#include <GL/gl.h>

#include <GL/glu.h>

#include <stdio.h>
#include <string.h>

#include <string>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "game/game.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/company/companyuplink.h"
#include "world/company/news.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/generator/newsdatabase.h"

#include "interface/interface.h"
#include "interface/scrollbox.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/newseditscreen_interface.h"

#include "mmgr.h"

static int const NUM_ROWS = 8;
static int const NUM_FILES = 3;
static int const LEFT = 40;
static int const WIDTH = 460;
static int const TEXTTOP = 280;
static int const TEXTHEIGHT = 105;
static int const EDITTOP = TEXTTOP + TEXTHEIGHT + 10;


static CompanyUplink *Uplink ()
{

	return (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );

}

static std::string Name ( char const *part, int number )
{

	char name [64];
	UplinkSnprintf ( name, sizeof ( name ), "newsedit_%s %d", part, number );
	return name;

}


NewsEditScreenInterface::NewsEditScreenInterface ()
{

	offset = 0;
	shownnews = 0;
	shownfiles = -1;

}

NewsEditScreenInterface *NewsEditScreenInterface::Shown ()
{

	return (NewsEditScreenInterface *) GetInterfaceScreen ( SCREEN_NEWSEDITSCREEN );

}

News *NewsEditScreenInterface::Chosen () const
{

	return stamp.empty () ? NULL : NewsDatabase::Find ( headline.c_str (), stamp.c_str () );

}

Data *NewsEditScreenInterface::File ( int number ) const
{

	DataBank const &memory = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	for ( size_t i = 0; i < memory.GetDataSize (); ++i )
		if ( NewsDatabase::IsStory ( memory.GetDataFile (i) ) && number-- == 0 ) return memory.GetDataFile (i);
	return NULL;

}


// ============================================================================
// The list


void NewsEditScreenInterface::StoryDraw ( EclButton *button, bool highlighted, bool clicked )
{

	UplinkAssert (button);
	int row;
	sscanf ( button->name, "%*s %d", &row );
	NewsEditScreenInterface *thisint = Shown ();
	News *story = Uplink ()->GetNews ( row + thisint->offset );

	clear_draw ( button->x, button->y, button->width, button->height );
	if ( !story ) return;

	bool const chosen = story == thisint->Chosen ();
	glBegin ( GL_QUADS );
		SetColour ( chosen ? "PanelHighlightA" : "DarkPanelA" );	glVertex2i ( button->x, button->y + button->height );
		SetColour ( chosen ? "PanelHighlightB" : "DarkPanelB" );	glVertex2i ( button->x, button->y );
		SetColour ( chosen ? "PanelHighlightA" : "DarkPanelA" );	glVertex2i ( button->x + button->width, button->y );
		SetColour ( chosen ? "PanelHighlightB" : "DarkPanelB" );	glVertex2i ( button->x + button->width, button->y + button->height );
	glEnd ();

	SetColour ( "DefaultText" );
	GciDrawText ( button->x + 5, button->y + 12, story->date.GetShortString () );
	GciDrawText ( button->x + 115, button->y + 12, story->headline );

	if ( highlighted ) {
		SetColour ( "PanelHighlightBorder" );
		border_draw ( button );
	}

}

void NewsEditScreenInterface::ValueDraw ( EclButton *button, bool highlighted, bool clicked )
{

	textbutton_draw ( button, highlighted, true );

}

void NewsEditScreenInterface::ScrollChange ( char const *scrollname, int newvalue )
{

	Shown ()->offset = newvalue;
	for ( int i = 0; i < NUM_ROWS; ++i ) EclDirtyButton ( Name ( "story", i ).c_str () );

}

void NewsEditScreenInterface::StoryClick ( EclButton *button )
{

	int row;
	sscanf ( button->name, "%*s %d", &row );
	NewsEditScreenInterface *thisint = Shown ();
	News *story = Uplink ()->GetNews ( row + thisint->offset );
	if ( story ) thisint->Choose ( story );

}

void NewsEditScreenInterface::Choose ( News const *story )
{

	headline = story ? story->headline : "";
	stamp = story ? NewsDatabase::Stamp ( story ) : "";

	char const *details = story && story->GetDetails () ? story->GetDetails () : "";
	remove_stextbox ( "newsedit_details" );
	create_stextbox ( LEFT, TEXTTOP, WIDTH + 20, TEXTHEIGHT, details, "newsedit_details" );

	std::string const name = NewsDatabase::CanBeEdited ( story ) ? NewsDatabase::NameIn ( story ) : "";
	EclGetButton ( "newsedit_oldname" )->SetCaption ( name.empty () ? "-" : name.c_str () );
	EclDirtyButton ( "newsedit_oldname" );
	for ( int i = 0; i < NUM_ROWS; ++i ) EclDirtyButton ( Name ( "story", i ).c_str () );

}


// ============================================================================
// Changes


bool NewsEditScreenInterface::Allowed ( bool upload )
{

	Security const &security = GetComputerScreen ()->GetComputer ()->security;
	if ( security.IsRunning_Proxy () )					create_msgbox ( "Error", "Denied access by Proxy Server" );
	else if ( upload && security.IsRunning_Firewall () )	create_msgbox ( "Error", "Denied access by Firewall" );
	else return true;
	return false;

}

News *NewsEditScreenInterface::Editable ()
{

	if ( stamp.empty () ) {
		create_msgbox ( "Error", "Select a story first" );
		return NULL;
	}

	News *story = Chosen ();
	if ( !story ) create_msgbox ( "Error", "This story is not in the news any more" );
	else if ( !NewsDatabase::CanBeEdited ( story ) ) {
		create_msgbox ( "Error", "Only the publisher can change this story" );
		story = NULL;
	}
	return story;

}

void NewsEditScreenInterface::Done ( char const *action )
{

	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date),
						 game->GetWorld ()->GetPlayer ()->GetConnection ()->GetGhost (), "PLAYER" );
	log->SetData1 ( action );
	GetComputerScreen ()->GetComputer ()->logbank.AddLog ( log );

	ScrollBox::UpdateScrollBox ( "newsedit_scroll", Uplink ()->news.Size () );

}

void NewsEditScreenInterface::WithdrawClick ( EclButton *button )
{

	NewsEditScreenInterface *thisint = Shown ();
	if ( !thisint->Allowed ( false ) ) return;
	News *story = thisint->Editable ();
	if ( !story || !NewsDatabase::Withdraw ( story ) ) return;

	thisint->Choose ( NULL );
	thisint->Done ( "Withdrew a story" );
	create_msgbox ( "Success", "The story has been withdrawn" );

}

void NewsEditScreenInterface::ChangeClick ( EclButton *button )
{

	NewsEditScreenInterface *thisint = Shown ();
	if ( !thisint->Allowed ( false ) ) return;
	News *story = thisint->Editable ();
	if ( !story ) return;

	std::string const newname = EclGetButton ( "newsedit_newname" )->caption;
	if ( NewsDatabase::NameIn ( story ).empty () ) {
		create_msgbox ( "Error", "This story names nobody" );
		return;
	}
	if ( !NewsDatabase::ChangeName ( story, newname.c_str () ) ) {
		create_msgbox ( "Error", "Nobody knows this name, or it stands there already" );
		return;
	}

	thisint->Choose ( story );
	thisint->Done ( "Changed a story" );
	create_msgbox ( "Success", ( "The story names " + newname + " now" ).c_str () );

}

void NewsEditScreenInterface::SubmitClick ( EclButton *button )
{

	int number;
	sscanf ( button->name, "%*s %d", &number );
	NewsEditScreenInterface *thisint = Shown ();
	Data *file = thisint->File ( number );
	if ( !file || !thisint->Allowed ( true ) ) return;

	if ( !NewsDatabase::Submit ( file ) ) {
		create_msgbox ( "Error", "This story is in the news already" );
		return;
	}

	thisint->Done ( "Submitted a story" );
	create_msgbox ( "Success", "The story has been published" );

}

void NewsEditScreenInterface::CloseClick ( EclButton *button )
{

	GenericScreen *gs = (GenericScreen *) game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ();
	UplinkAssert (gs);
	game->GetInterface ()->GetRemoteInterface ()->RunScreen ( gs->nextpage, gs->GetComputer () );

}

bool NewsEditScreenInterface::EscapeKeyPressed ()
{

	CloseClick ( NULL );
	return true;

}


// ============================================================================
// The page


void NewsEditScreenInterface::ShowFiles ()
{

	int files = 0;
	while ( files < NUM_FILES && File ( files ) ) ++files;

	for ( int i = 0; i < NUM_FILES; ++i ) {
		std::string const name = Name ( "submit", i );
		Data const *file = File ( i );
		if ( !file ) {
			EclRemoveButton ( name.c_str () );
			continue;
		}
		std::string const caption = std::string ( "Submit " ) + file->title;
		if ( !EclGetButton ( name.c_str () ) ) {
			EclRegisterButton ( LEFT + 160 * i, EDITTOP + 45, 150, 15, caption.c_str (), "Publish this story from your storage", name.c_str () );
			EclRegisterButtonCallback ( name.c_str (), SubmitClick );
		}
		else if ( caption != EclGetButton ( name.c_str () )->caption ) {
			EclGetButton ( name.c_str () )->SetCaption ( caption.c_str () );
			EclDirtyButton ( name.c_str () );
		}
	}

	if ( ( files == 0 ) != ( shownfiles == 0 ) ) {
		EclGetButton ( "newsedit_nofile" )->SetCaption ( files ? "" : "There is no story in your storage that you could submit." );
		EclDirtyButton ( "newsedit_nofile" );
	}
	shownfiles = files;

}

void NewsEditScreenInterface::Create ( ComputerScreen *newcs )
{

	UplinkAssert (newcs);
	cs = newcs;

	if ( IsVisible () ) return;

	EclRegisterButton ( 80, 60, 350, 25, GetComputerScreen ()->maintitle, "", "newsedit_maintitle" );
	EclRegisterButtonCallbacks ( "newsedit_maintitle", DrawMainTitle, NULL, NULL, NULL );
	EclRegisterButton ( 80, 80, 350, 20, GetComputerScreen ()->subtitle, "", "newsedit_subtitle" );
	EclRegisterButtonCallbacks ( "newsedit_subtitle", DrawSubTitle, NULL, NULL, NULL );

	for ( int i = 0; i < NUM_ROWS; ++i ) {
		std::string const name = Name ( "story", i );
		EclRegisterButton ( LEFT, 110 + i * 20, WIDTH, 19, "", "Select this story", name.c_str () );
		EclRegisterButtonCallbacks ( name.c_str (), StoryDraw, StoryClick, button_click, button_highlight );
	}
	shownnews = Uplink ()->news.Size ();
	ScrollBox::CreateScrollBox ( "newsedit_scroll", LEFT + WIDTH + 5, 110, 15, NUM_ROWS * 20, shownnews, NUM_ROWS, 0, ScrollChange );

	create_stextbox ( LEFT, TEXTTOP, WIDTH + 20, TEXTHEIGHT, "", "newsedit_details" );

	EclRegisterButton ( LEFT, EDITTOP, 100, 15, "Withdraw", "Take the selected story out of the news", "newsedit_withdraw" );
	EclRegisterButtonCallback ( "newsedit_withdraw", WithdrawClick );

	EclRegisterButton ( LEFT + 120, EDITTOP, 130, 15, "Name in the story", "", "newsedit_oldnametitle" );
	EclRegisterButtonCallbacks ( "newsedit_oldnametitle", button_draw, NULL, NULL, NULL );
	EclRegisterButton ( LEFT + 120, EDITTOP + 16, 130, 15, "-", "", "newsedit_oldname" );
	EclRegisterButtonCallbacks ( "newsedit_oldname", ValueDraw, NULL, NULL, NULL );
	EclRegisterButton ( LEFT + 255, EDITTOP, 130, 15, "New name", "", "newsedit_newnametitle" );
	EclRegisterButtonCallbacks ( "newsedit_newnametitle", button_draw, NULL, NULL, NULL );
	EclRegisterButton ( LEFT + 255, EDITTOP + 16, 130, 15, "", "Type the name that shall stand there", "newsedit_newname" );
	EclRegisterButtonCallbacks ( "newsedit_newname", ValueDraw, NULL, button_click, button_highlight );
	EclMakeButtonEditable ( "newsedit_newname" );
	EclRegisterButton ( LEFT + 390, EDITTOP + 16, 90, 15, "Change name", "Change the name in the selected story", "newsedit_change" );
	EclRegisterButtonCallback ( "newsedit_change", ChangeClick );

	EclRegisterButton ( LEFT - 10, EDITTOP + 45, 330, 15, "", "", "newsedit_nofile" );
	EclRegisterButtonCallbacks ( "newsedit_nofile", text_draw, NULL, NULL, NULL );
	shownfiles = -1;
	ShowFiles ();

	EclRegisterButton ( LEFT, EDITTOP + 75, 100, 15, "Done", "Close this screen", "newsedit_close" );
	EclRegisterButtonCallback ( "newsedit_close", CloseClick );

}

void NewsEditScreenInterface::Remove ()
{

	if ( !IsVisible () ) return;

	char const *names [] = { "maintitle", "subtitle", "withdraw", "oldnametitle", "oldname", "newnametitle", "newname", "change", "nofile", "close" };
	for ( size_t i = 0; i < sizeof ( names ) / sizeof ( names [0] ); ++i ) EclRemoveButton ( ( std::string ( "newsedit_" ) + names [i] ).c_str () );
	for ( int i = 0; i < NUM_ROWS; ++i ) EclRemoveButton ( Name ( "story", i ).c_str () );
	for ( int i = 0; i < NUM_FILES; ++i ) EclRemoveButton ( Name ( "submit", i ).c_str () );
	remove_stextbox ( "newsedit_details" );
	ScrollBox::RemoveScrollBox ( "newsedit_scroll" );

}

void NewsEditScreenInterface::Update ()
{

	if ( !IsVisible () ) return;

	int const news = Uplink ()->news.Size ();
	if ( news != shownnews ) {
		shownnews = news;
		ScrollBox::UpdateScrollBox ( "newsedit_scroll", news );
		for ( int i = 0; i < NUM_ROWS; ++i ) EclDirtyButton ( Name ( "story", i ).c_str () );
	}
	ShowFiles ();

}

bool NewsEditScreenInterface::IsVisible ()
{

	return ( EclGetButton ( "newsedit_close" ) != NULL );

}

GenericScreen *NewsEditScreenInterface::GetComputerScreen () const
{

	UplinkAssert (cs);
	return (GenericScreen *) cs;

}

int NewsEditScreenInterface::ScreenID () const
{

	return SCREEN_NEWSEDITSCREEN;

}

