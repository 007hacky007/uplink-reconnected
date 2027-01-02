
#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <GL/glu.h> /*_glu_extention_library_*/

#include <math.h>
#include <string.h>
#include <stdio.h>

#include "soundgarden.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"
#include "app/opengl_interface.h"
#include "app/opengl.h"

#include "options/options.h"

#include "game/game.h"
#include "game/data/data.h"
#include "game/scriptlibrary.h"

#include "interface/scrollbox.h"
#include "interface/localinterface/connection_interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/remoteinterface/remoteinterface.h"

#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/worldmap/worldmap_interface.h"

#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/gateway.h"
#include "world/computer/recordbank.h"
#include "world/generator/routes.h"

#include "interface/interface.h"

#include "mmgr.h"

// === Initialise static variables here =======================================


char ConnectionInterface::buttonnames [][12] = { "zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "dot", "dash" };
char ConnectionInterface::ip [24];


// ======================================================================================

ConnectionInterface::ConnectionInterface ()
{

	numrows = 0;
	nextscene = -1;
	lastupdate = 0;
	curnumber = -1;
	linkoffset = 0;
	selectedlink = -1;
	connectionoffset = 0;
	selectedconnection = -1;
	filterlength = 0;
	filtertarget = 0;
	infosup = NULL;
	linkfilter = NULL;
	connectionfilter = NULL;
	fulllist = NULL;
	connection = NULL;

}

ConnectionInterface::~ConnectionInterface ()
{

	if ( curnumber >= 0 && !app->Closed () ) {					// Not on the way out

		ConnectionInterface *dialler = new ConnectionInterface ();
		dialler->infosup = cc_newstr ( infosup );
		dialler->nextscene = nextscene;
		dialler->lastupdate = lastupdate;
		dialler->curnumber = curnumber;
		strncpy ( ip, ip, sizeof ( ip ) );

		app->RegisterPhoneDialler ( dialler );
		dialler->CreatePhoneDialler ( 100, 100, true );

	}

	delete [] infosup;
	delete [] linkfilter;
	delete [] connectionfilter;

}

bool ConnectionInterface::UseRemoteSpace () const
{

	return true;

}

int ConnectionInterface::ScreenID () const
{

	return 5;

}

bool ConnectionInterface::IsVisible () const
{

	return ( EclGetButton ( "dialler_bg" ) != NULL );

}

void ConnectionInterface::CreatePhoneDialler ( int x, int y, bool standalone )
{

	RegisterButton ( x, y, 120, standalone ? 176 : 216, "", "", "dialler_bg" );
	EclRegisterButtonCallbacks ( "dialler_bg", BackgroundDraw, NULL, NULL, NULL );

	RegisterButton ( x + 10, y + 10, 29, 29, "1", "one" );
	RegisterButton ( x + 46, y + 10, 29, 29, "2", "two" );
	RegisterButton ( x + 82, y + 10, 29, 29, "3", "three" );
	RegisterButton ( x + 10, y + 46, 29, 29, "4", "four" );
	RegisterButton ( x + 46, y + 46, 29, 29, "5", "five" );
	RegisterButton ( x + 82, y + 46, 29, 29, "6", "six" );
	RegisterButton ( x + 10, y + 82, 29, 29, "7", "seven" );
	RegisterButton ( x + 46, y + 82, 29, 29, "8", "eight" );
	RegisterButton ( x + 82, y + 82, 29, 29, "9", "nine" );
	RegisterButton ( x + 10, y + 118, 29, 29, ".", "dot" );
	RegisterButton ( x + 46, y + 118, 29, 29, "0", "zero" );
	RegisterButton ( x + 82, y + 118, 29, 29, "-", "dash" );

	RegisterButton ( x + 10, y + 151, 101, 15, "", "dialler_number" );
	EclRegisterButtonCallback ( "dialler_number", NULL );

	button_assignbitmaps ( "one", "dialler/one.png", "dialler/one.png", "dialler/one_h.png" );
	button_assignbitmaps ( "two", "dialler/two.png", "dialler/two.png", "dialler/two_h.png" );
	button_assignbitmaps ( "three", "dialler/three.png", "dialler/three.png", "dialler/three_h.png" );
	button_assignbitmaps ( "four", "dialler/four.png", "dialler/four.png", "dialler/four_h.png" );
	button_assignbitmaps ( "five", "dialler/five.png", "dialler/five.png", "dialler/five_h.png" );
	button_assignbitmaps ( "six", "dialler/six.png", "dialler/six.png", "dialler/six_h.png" );
	button_assignbitmaps ( "seven", "dialler/seven.png", "dialler/seven.png", "dialler/seven_h.png" );
	button_assignbitmaps ( "eight", "dialler/eight.png", "dialler/eight.png", "dialler/eight_h.png" );
	button_assignbitmaps ( "nine", "dialler/nine.png", "dialler/nine.png", "dialler/nine_h.png" );
	button_assignbitmaps ( "dot", "dialler/dot.png", "dialler/dot.png", "dialler/dot_h.png" );
	button_assignbitmaps ( "zero", "dialler/zero.png", "dialler/zero.png", "dialler/zero_h.png" );
	button_assignbitmaps ( "dash", "dialler/dash.png", "dialler/dash.png", "dialler/dash_h.png" );

	if ( standalone ) {

		for ( int i = 0; i < 12; ++i )
			EclRegisterButtonCallbacks ( buttonnames [i], imagebutton_draw, NULL, NULL, NULL );

		return;

	}

	RegisterButton ( x + 10, y + 170, 48, 15, "Undo", "dialler_undo" );
	EclRegisterButtonCallback ( "dialler_undo", UndoClick );
	RegisterButton ( x + 63, y + 170, 48, 15, "Clear", "dialler_clear" );
	EclRegisterButtonCallback ( "dialler_clear", ClearClick );
	RegisterButton ( x + 10, y + 190, 48, 15, "Direct", "dialler_direct" );
	EclRegisterButtonCallback ( "dialler_direct", DirectClick );
	RegisterButton ( x + 63, y + 190, 48, 15, "Bounce", "dialler_bounce" );
	EclRegisterButtonCallback ( "dialler_bounce", BounceClick );

	for ( int i = 0; i < 12; ++i )
		EclRegisterButtonCallbacks ( buttonnames [i], imagebutton_draw, DialNumber, button_click, button_highlight );

}

void ConnectionInterface::StopDialling ()
{

	curnumber = -1;

}

void ConnectionInterface::AddNumber ( char number )
{

	game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();

	if ( strlen ( ip ) < 15 ) {

		sprintf ( ip, "%s%c", ip, number );

		if ( number >= '0' && number <= '9' ) {

			EclClickButton ( buttonnames [number - '0'] );

			char filename [256];
			UplinkSnprintf ( filename, sizeof ( filename ), "sounds/%d.wav", number - '0' );
			SgPlaySound ( filename, true );

		}
		else if ( number == '.' ) {

			EclClickButton ( "dot" );
			SgPlaySound ( "sounds/dot.wav", true );

		}
		else if ( number == '-' ) {

			EclClickButton ( "dash" );
			SgPlaySound ( "sounds/dash.wav", true );

		}

		EclGetButton ( "dialler_number" )->SetCaption ( ip );

	}

}

void ConnectionInterface::DialNumber ( EclButton *button )
{

	ConnectionInterface *screen = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();

	if ( strlen ( ip ) < 15 ) {

		if ( screen->connection->Connected () )
			tooltip_update ( "You cannot alter a connection while connected. Please disconnect first." );
		else
			screen->AddNumber ( button->caption [0] );

	}

}

void ConnectionInterface::DialNumber ( char number )
{

	ConnectionInterface *screen = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();

	if ( strlen ( ip ) < 15 )
		screen->AddNumber ( number );

}

void ConnectionInterface::ResetIP ()
{

	game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();

	ip [0] = '\0';
	EclGetButton ( "dialler_number" )->SetCaption ( ip );

}

void ConnectionInterface::ClearClick ( EclButton *button )
{

	ConnectionInterface *screen = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();

	if ( screen->connection->Connected () )
		tooltip_update ( "You cannot alter a connection while connected. Please disconnect first." );
	else
		ResetIP ();

}

void ConnectionInterface::DialNumber ( int x, int y, char const *number, int scenario, char const *info )
{

	UplinkAssert ( number );

	ConnectionInterface *dialler = NULL;

	if ( game && game->IsRunning () && game->GetInterface ()->GetLocalInterface ()->InScreen () == 5 ) {

		dialler = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
		ResetIP ();

	}
	else dialler = app->phoneDial;

	if ( !dialler ) {

		dialler = new ConnectionInterface ();
		dialler->infosup = cc_newstr ( info );
		dialler->nextscene = scenario;
		dialler->lastupdate = 0;
		dialler->curnumber = 0;
		UplinkStrncpy ( ip, number, sizeof ( ip ) );

		app->RegisterPhoneDialler ( dialler );
		dialler->CreatePhoneDialler ( x, y, true );
		return;

	}

	delete [] dialler->infosup;
	dialler->infosup = cc_newstr ( info );
	dialler->nextscene = scenario;
	dialler->lastupdate = 0;
	dialler->curnumber = 0;
	UplinkStrncpy ( ip, number, sizeof ( ip ) );

}

void ConnectionInterface::DialConnect ()
{

	Routes::Open ();

}

// Also by its address in the world

static bool OwnGateway ( char const *number )
{

	VLocation const *place = game->GetWorld ()->GetVLocation ( number );
	return place && strcmp ( place->ip, IP_LOCALHOST ) == 0;

}

static void ShowOwnGateway ()
{

	game->GetWorld ()->GetPlayer ()->GetConnection ()->Disconnect ();
	Routes::ShowOwn ();

}

void ConnectionInterface::DialReconnect ()
{

	if ( !OwnGateway ( ip ) ) {

		game->GetWorld ()->GetPlayer ()->GetConnection ()->Disconnect ();
		game->GetWorld ()->GetPlayer ()->GetConnection ()->AddVLocation ( ip );
		Routes::Open ();

	}

}

void ConnectionInterface::DialAccountConnect ()
{

	UplinkAssert ( strlen(ip) );
	UplinkAssert ( infosup );

	game->GetWorld ()->GetPlayer ()->GetConnection ()->Disconnect ();
	game->GetWorld ()->GetPlayer ()->GetConnection ()->AddVLocation ( ip );
	if ( !Routes::Open () ) return;

	Computer *bank = game->GetWorld ()->GetVLocation ( ip )->GetComputer ();
	UplinkAssert ( bank );

	LogInRecord *rec = (LogInRecord *) bank->recordbank.GetRecordFromName ( infosup );
	UplinkAssert ( rec );

	game->GetInterface ()->GetRemoteInterface ()->SetSecurity ( rec->getName (), rec->getSecurity () );
	game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 3, bank );

}

void ConnectionInterface::UpdateDisplay ()
{

	EclButton *button = EclGetButton ( "dialler_number" );

	if ( curnumber != -1 && button ) {

		if ( curnumber < (int) strlen ( ip ) ) {

			char ch;
			do {
				ch = ip [curnumber];
				curnumber++;
			} while ( curnumber < (int) strlen ( ip ) && !( ( ch >= '0' && ch <= '9' ) || ch == '.' || ch == '-' ) );

			char caption [256];

			if ( ch >= '0' && ch <= '9' ) {
				EclClickButton ( buttonnames [ch - '0'] );
				UplinkSnprintf ( caption, sizeof ( caption ), "sounds/%d.wav", ch - '0' );
				SgPlaySound ( caption, true );
			}
			else if ( ch == '.' ) {
				EclClickButton ( "dot" );
				SgPlaySound ( "sounds/dot.wav", true );
			}
			else if ( ch == '-' ) {
				EclClickButton ( "dash" );
				SgPlaySound ( "sounds/dash.wav", true );
			}

			strncpy ( caption, ip, 64 );
			caption [curnumber] = '\0';
			button->SetCaption ( caption );

		}
		else {

			ScriptLibrary::RunScript ( nextscene );
			curnumber = -1;

		}

	}
	else
		curnumber = -1;

	lastupdate = (int) EclGetAccurateTime ();

}

bool ConnectionInterface::UpdateSpecial ()
{

	if ( (int) ( EclGetAccurateTime () - lastupdate ) >= 110 )
		UpdateDisplay ();

	return ( curnumber == -1 );

}

void ConnectionInterface::BorderDraw ( EclButton *button, bool highlighted, bool clicked )
{

	SetColour ( "PanelBorder" );
	border_draw ( button );

}

void ConnectionInterface::TitleDraw ( EclButton *button, bool highlighted, bool clicked )
{

	UplinkAssert (button);

	glColor3f ( 1.0f, 1.0f, 1.0f );
	GciDrawText ( button->x, button->y + 10, button->caption );

}

void ConnectionInterface::FilterDraw ( EclButton *button, bool highlighted, bool clicked )
{

	UplinkAssert (button);

	textbutton_draw ( button, highlighted, clicked );
	glColor3f ( 1.0f, 1.0f, 1.0f );
	border_draw ( button );

}

static inline char *formatCaption ( char const *name, int width )
{

	static char caption [SIZE_COMPUTER_NAME];

	if ( name ) strncpy ( caption, name, sizeof ( caption ) );
	else strncpy ( caption, "This link has expired", sizeof ( caption ) );

	// Cut whole words until it fits

	while ( GciTextWidth ( caption ) > width ) {

		char *space = strrchr ( caption, ' ' );
		if ( !space ) break;

		*space = '.';

		if ( space [1] != '\0' && space [2] != '\0' ) {
			space [1] = '.';
			space [2] = '.';
			space [3] = '\0';
		}

	}

	return caption;

}

void ConnectionInterface::LinkDraw ( EclButton *button, bool highlighted, bool clicked )
{

	UplinkAssert (button);

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	if ( !button->caption || button->caption [0] == '\0' ) return;

	char *link = button->caption;
	int width = button->width;
	VLocation *vl = game->GetWorld ()->GetVLocation ( link );
	char *caption = formatCaption ( vl ? vl->computer : NULL, width );

	bool denied = false;
	float r, g, b;

	if ( vl ) {

		if ( vl->colored ) {

			r = vl->r / 255.0f;
			g = vl->g / 255.0f;
			b = vl->b / 255.0f;

		}
		else {

			Player *player = game->GetWorld ()->GetPlayer ();

			if ( player->HasMissionLink ( link ) || player->HasMessageLink ( link ) ) {

				r = app->GetOptions ()->GetOptionValue ( "game_mission_r" ) / 255.0f;
				g = app->GetOptions ()->GetOptionValue ( "game_mission_g" ) / 255.0f;
				b = app->GetOptions ()->GetOptionValue ( "game_mission_b" ) / 255.0f;

			}
			else if ( vl->GetComputer ()->iTSR & 1 )
				denied = true;

		else
				r = g = b = 1.0f;

		}

	}
	else
		r = g = b = 0.4f;

	if ( denied ) SetColour ( "DenialActive" );
	else glColor4f ( r, g, b, 1.0f );

	GciDrawText ( button->x, button->y + 10, caption );

	char type [24];
	int index;
	sscanf ( button->name, "bounce_%23s %d", type, &index );
	index += thisInt->linkoffset;

	int selected = strstr ( type, "link" ) ? thisInt->selectedlink : thisInt->selectedconnection;

	if ( highlighted || clicked || index == selected ) {
		SetColour ( "PanelHighlightBorder" );
		border_draw ( button );
	}

}

void ConnectionInterface::FilterHighlight ( EclButton *button )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	button_highlight ( button );
	thisInt->filterlength = (int) strlen ( button->caption );
	thisInt->filtertarget = strcmp ( button->name, "bounce_filtertext" ) == 0;

}

void ConnectionInterface::UndoClick ( EclButton *button )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();

	if ( thisInt->connection->Connected () ) {
		tooltip_update ( "You cannot alter a connection while connected. Please disconnect first." );
		return;
	}

	int length = (int) strlen ( ip );
	if ( length == 0 ) return;

	ip [length - 1] = '\0';
	EclGetButton ( "dialler_number" )->SetCaption ( ip );

}

void ConnectionInterface::DirectClick ( EclButton *button )
{

	game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();

	if ( OwnGateway ( ip ) ) {

		ShowOwnGateway ();
		ResetIP ();
		return;

	}

	game->GetWorld ()->GetPlayer ()->GetConnection ()->Disconnect ();

	if ( game->GetWorld ()->GetVLocation ( ip ) ) {

		game->GetWorld ()->GetPlayer ()->GetConnection ()->AddVLocation ( ip );
		Routes::Open ();

	}
	else if ( strchr ( ip, '-' ) )
		game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 11 );

	else
		game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 15 );

		ResetIP ();

}

void ConnectionInterface::BounceClick ( EclButton *button )
{

	game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();

	if ( OwnGateway ( ip ) ) {

		ShowOwnGateway ();
		ResetIP ();
		return;

	}

	if ( game->GetWorld ()->GetVLocation ( ip ) ) {

		// Through the saved connection

		game->GetWorld ()->GetPlayer ()->GetConnection ()->Disconnect ();

		WorldMapInterface *wmi = &(game->GetInterface ()->GetLocalInterface ()->GetHUD ()->wmi);
		UplinkAssert (wmi);
		wmi->LoadConnection ();

		Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
		connection->RemoveVLocation ( ip );
		connection->AddVLocation ( ip );

		Routes::Open ();

	}
	else {

		game->GetWorld ()->GetPlayer ()->GetConnection ()->Disconnect ();
		game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

		if ( strchr ( ip, '-' ) )
			game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 11 );
		else
			game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 15 );

	}

		ResetIP ();

}

// === Connection manager =====================================================

static inline bool MatchesFilter ( VLocation *vl, char const *link, char const *filter )
{

	if ( !filter ) return true;

	char *name = LowerCaseString ( vl->computer );
	bool result = strstr ( name, filter ) || strstr ( link, filter );
	delete [] name;

	return result;

}

static inline bool canBounceThrough ( Connection *connection )
{

	VLocation *target = game->GetWorld ()->GetVLocation ( connection->GetTarget () );
	UplinkAssert (target);
	Computer *comp = target->GetComputer ();
	UplinkAssert (comp);

	return !( comp->TYPE == COMPUTER_TYPE_VOICEPHONESYSTEM ||
			  ( comp->TYPE == COMPUTER_TYPE_LAN && target->GetOBJECTID () == OID_VLOCATIONSPECIAL ) );

}

void ConnectionInterface::linkFilterClick ( EclButton *button )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	char *filter = EclGetButton ( "bounce_link_filtertext" )->caption;
	thisInt->ApplyLinkFilter ( filter [0] == '\0' ? NULL : filter );

}

void ConnectionInterface::connectionFilterClick ( EclButton *button )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	char *filter = EclGetButton ( "bounce_filtertext" )->caption;
	thisInt->ApplyConnectionFilter ( filter [0] == '\0' ? NULL : filter );

}

void ConnectionInterface::LinkClick ( EclButton *button )
{

	UplinkAssert (button);

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	int index;
	sscanf ( button->name, "%*s %d", &index );
	index += thisInt->linkoffset;

	// The second click moves it over

	if ( index == thisInt->selectedlink ) LinkAddClick ( button );
	else thisInt->selectedlink = index;

}

void ConnectionInterface::ConnectionClick ( EclButton *button )
{

	UplinkAssert (button);

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	int index;
	sscanf ( button->name, "%*s %d", &index );
	index += thisInt->connectionoffset;

	// The second click moves it over

	if ( index == thisInt->selectedconnection ) ConnectionRemoveClick ( button );
	else thisInt->selectedconnection = index;

}

void ConnectionInterface::LinkAddClick ( EclButton *button )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	if ( thisInt->connection->Connected () ) {
		tooltip_update ( "You cannot alter a connection while connected. Please disconnect first." );
		return;
	}

	if ( thisInt->selectedlink >= 0 && thisInt->links.valid ( thisInt->selectedlink ) ) {

		char *link = thisInt->links.get ( thisInt->selectedlink );

		if ( link ) {

			if ( !canBounceThrough ( thisInt->connection ) ) {
				tooltip_update ( "You cannot bounce through a phone or a modem." );
		return;
			}

			VLocation *vl = game->GetWorld ()->GetVLocation ( link );

			if ( !vl ) {
				tooltip_update ( "You cannot bounce through this system." );
		return;
			}

			thisInt->connection->AddVLocation ( link );

			if ( MatchesFilter ( vl, link, thisInt->connectionfilter ) ) thisInt->connectionlinks.insert_front ( link );
			else delete [] link;

		}

		thisInt->links.remove ( thisInt->selectedlink );
		DirtyLinkList ( thisInt );
		DirtyConnectionList ( thisInt );

	}

	thisInt->selectedlink = -1;

}

void ConnectionInterface::LinkAddAllClick ( EclButton *button )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	if ( thisInt->connection->Connected () ) {
		tooltip_update ( "You cannot alter a connection while connected. Please disconnect first." );
		return;
	}

	if ( !canBounceThrough ( thisInt->connection ) ) {
		tooltip_update ( "You cannot bounce through a phone or a modem." );
		return;
	}

	for ( size_t i = 0; i < thisInt->links.size (); ++i ) {

		char *link = thisInt->links.get (i);
		VLocation *vl = game->GetWorld ()->GetVLocation ( link );

		if ( vl->canBounceThrough () ) {

			if ( vl ) {

				thisInt->connection->AddVLocation ( link );

				if ( MatchesFilter ( vl, link, thisInt->connectionfilter ) ) thisInt->connectionlinks.insert_front ( link );
				else delete [] link;

			}
			else delete [] link;

			thisInt->links.remove (i);
			--i;

		}

	}

	DirtyLinkList ( thisInt );
	DirtyConnectionList ( thisInt );
	thisInt->linkoffset = 0;
	thisInt->selectedlink = -1;

}

void ConnectionInterface::ConnectionRemoveClick ( EclButton *button )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	if ( thisInt->connection->Connected () ) {
		tooltip_update ( "You cannot alter a connection while connected. Please disconnect first." );
		return;
	}

	if ( thisInt->selectedconnection >= 0 && thisInt->connectionlinks.valid ( thisInt->selectedconnection ) ) {

		char *link = thisInt->connectionlinks.get ( thisInt->selectedconnection );
		if ( link ) thisInt->connection->RemoveVLocation ( link );
		thisInt->connectionlinks.remove ( thisInt->selectedconnection );

		char *filter = EclGetButton ( "bounce_link_filtertext" )->caption;
		thisInt->ApplyLinkFilter ( filter [0] == '\0' ? NULL : filter );
		DirtyConnectionList ( thisInt );

	}

	thisInt->selectedconnection = -1;

}

void ConnectionInterface::ConnectionRemoveAllClick ( EclButton *button )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	if ( thisInt->connection->Connected () ) {
		tooltip_update ( "You cannot alter a connection while connected. Please disconnect first." );
		return;
	}

	if ( thisInt->connectionfilter ) {

		// Only what the filter shows

		while ( thisInt->connectionlinks.size () > 0 ) {

			char *link = thisInt->connectionlinks.get (0);

			thisInt->connection->RemoveVLocation ( link );
			delete [] link;
			thisInt->connectionlinks.remove (0);

		}

	}
	else {

		thisInt->connection->Reset ();
		thisInt->connectionlinks.empty ();

	}

	char *filter = EclGetButton ( "bounce_link_filtertext" )->caption;
	thisInt->ApplyLinkFilter ( filter [0] == '\0' ? NULL : filter );
	DirtyConnectionList ( thisInt );
	thisInt->connectionoffset = 0;
	thisInt->selectedconnection = -1;

}

void ConnectionInterface::BounceSaveClick ( EclButton *button )
{

	game->GetWorld ()->GetPlayer ()->SaveConnection ();

}

void ConnectionInterface::BounceLoadClick ( EclButton *button )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	if ( thisInt->connection->Connected () ) {
		tooltip_update ( "You cannot alter a connection while connected. Please disconnect first." );
		return;
	}

	game->GetWorld ()->GetPlayer ()->LoadConnection ();
	thisInt->ApplyConnectionFilter ( NULL );
	thisInt->ApplyLinkFilter ( thisInt->linkfilter );

}

static float Distance ( VLocation *a, VLocation *b )
{

	float x = (float) ( b->x - a->x );
	float y = (float) ( b->y - a->y );
	return sqrtf ( x * x + y * y );

}

void ConnectionInterface::RandomRoute ( Connection *connection, LList <char *> const &links )
{

	// Everything that a connection can go through

	LList <char const *> left;
	char const *internic = NULL;

	for ( int i = (int) links.size () - 1; i >= 0; --i ) {

		char const *link = links.get (i);

		if ( connection->LocationIncluded ( link ) ) continue;

		VLocation *vl = game->GetWorld ()->GetVLocation ( link );

		if ( vl && vl->canBounceThrough () ) {
			if ( strcmp ( vl->computer, "InterNIC" ) != 0 ) left.insert_back ( link );
			else internic = link;
		}

	}

	// InterNIC comes first and the others behind it, but the target stays the last one

	size_t place = 1;

	for ( size_t i = 1; i < (size_t) connection->GetSize (); ++i )
		if ( strcmp ( connection->vlocations.get (i), IP_INTERNIC ) == 0 ) {
			place = i + 1 < (size_t) connection->GetSize () ? i + 1 : i;
			break;
		}

	if ( internic ) connection->AddVLocation ( internic, place++ );

	// Always go on to the nearest of those that are left

	VLocation *from = game->GetWorld ()->GetVLocation ( IP_INTERNIC );

	for ( size_t numleft = left.size (); numleft > 0; --numleft ) {

		size_t best = 0;
		VLocation *nearest = game->GetWorld ()->GetVLocation ( left.get (0) );
		int shortest = (int) Distance ( from, nearest );

		for ( size_t i = 1; i < numleft; ++i ) {

			VLocation *vl = game->GetWorld ()->GetVLocation ( left.get (i) );
			int distance = (int) Distance ( from, vl );

			if ( distance < shortest ) {
				shortest = distance;
				nearest = vl;
				best = i;
			}

		}

		connection->AddVLocation ( nearest->ip, place );
		place++;
		left.remove ( best );
		from = nearest;

	}

}

void ConnectionInterface::BounceRandomClick ( EclButton *button )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	if ( thisInt->connection->Connected () ) {
		tooltip_update ( "You cannot alter a connection while connected. Please disconnect first." );
		return;
	}

	if ( !game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->SYSActive ( SYSUPGRADE_CHAOSLIB ) ) return;

	RandomRoute ( thisInt->connection, *thisInt->fulllist );
	thisInt->ApplyLinkFilter ( NULL );
	thisInt->ApplyConnectionFilter ( NULL );

}

void ConnectionInterface::BounceCloseClick ( EclButton *button )
{

	game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE );

}

void ConnectionInterface::BounceConnectionClick ( EclButton *button )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	if ( game->GetWorld ()->GetPlayer ()->IsConnected () ) {

		thisInt->connection->Disconnect ();
			BounceCloseClick ( NULL );
		game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
		game->GetInterface ()->GetRemoteInterface ()->RunScreen ( SCREEN_MESSAGESCREEN );

	}
	else if ( thisInt->connection->vlocations.size () < 2 )
		tooltip_update ( "No connection has been set. Please add some links before trying to connect." );

	else {

		ResetIP ();
		thisInt->nextscene = 96;
		thisInt->lastupdate = 0;
		thisInt->curnumber = 0;
		strncpy ( ip, thisInt->connection->GetTarget (), sizeof ( ip ) );

	}

}

void ConnectionInterface::BounceClearClick ( EclButton *button )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	if ( thisInt->connection->Connected () ) {
		tooltip_update ( "You cannot alter a connection while connected. Please disconnect first." );
		return;
	}

	ConnectionRemoveAllClick ( button );
	thisInt->ApplyLinkFilter ( thisInt->linkfilter );
	thisInt->ApplyConnectionFilter ( thisInt->connectionfilter );

}

void ConnectionInterface::ScrollChange ( char const *scrollname, int newValue )
{

	ConnectionInterface *thisInt = (ConnectionInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisInt);

	if ( strcmp ( scrollname, "bounce_link_scroll" ) == 0 ) {

		thisInt->linkoffset = newValue;

		for ( size_t i = 0; i < (size_t) thisInt->numrows; ++i ) {

			char bname [128];
			UplinkSnprintf ( bname, sizeof ( bname ), "bounce_link %d", i );
			char *link = thisInt->links.get ( thisInt->linkoffset + i );
			EclButton *row = EclGetButton ( bname );
			if ( row ) row->SetCaption ( link ? link : "" );

		}

	}
	else {

		thisInt->connectionoffset = newValue;

		for ( size_t i = 0; i < (size_t) thisInt->numrows; ++i ) {

			char bname [128];
			UplinkSnprintf ( bname, sizeof ( bname ), "bounce_connection %d", i );
			char *link = thisInt->connectionlinks.get ( thisInt->connectionoffset + i );
			EclButton *row = EclGetButton ( bname );
			if ( row ) row->SetCaption ( link ? link : "" );

		}

	}

}

void ConnectionInterface::DirtyLinkList ( ConnectionInterface *screen )
{

	for ( size_t i = 0; i < (size_t) screen->numrows; ++i ) {

		char bname [128];
		UplinkSnprintf ( bname, sizeof ( bname ), "bounce_link %lu", i );
		char *link = screen->links.get ( screen->linkoffset + i );

		EclButton *button = EclGetButton ( bname );
		if ( button ) button->SetCaption ( link ? link : "" );

	}

	ScrollBox *scroll = ScrollBox::GetScrollBox ( "bounce_link_scroll" );
	if ( scroll ) scroll->SetNumItems ( (int) screen->links.size () );

}

void ConnectionInterface::DirtyConnectionList ( ConnectionInterface *screen )
{

	for ( size_t i = 0; i < (size_t) screen->numrows; ++i ) {

		char bname [128];
		UplinkSnprintf ( bname, sizeof ( bname ), "bounce_connection %lu", i );
		char *link = screen->connectionlinks.get ( screen->connectionoffset + i );

		EclButton *button = EclGetButton ( bname );
		if ( button ) button->SetCaption ( link ? link : "" );

	}

	ScrollBox *scroll = ScrollBox::GetScrollBox ( "bounce_connection_scroll" );
	if ( scroll ) scroll->SetNumItems ( (int) screen->connectionlinks.size () );

}

void ConnectionInterface::ApplyLinkFilter ( char const *filter )
{

	DeleteLListData ( &links );

	if ( linkfilter != filter ) {
	delete [] linkfilter;
		linkfilter = LowerCaseString ( filter );
	}

	for ( int i = fulllist->size () - 1; i >= 0; --i ) {

		char *link = fulllist->get (i);

		if ( connection->LocationIncluded ( link ) ) continue;

		VLocation *vl = game->GetWorld ()->GetVLocation ( link );

		if ( vl && MatchesFilter ( vl, link, linkfilter ) )
			links.insert_back ( cc_newstr ( link ) );

	}

	linkoffset = 0;
	DirtyLinkList ( this );

}

void ConnectionInterface::ApplyConnectionFilter ( char const *filter )
{

	DeleteLListData ( &connectionlinks );

	if ( connectionfilter != filter ) {
	delete [] connectionfilter;
		connectionfilter = LowerCaseString ( filter );
	}

	for ( int i = connection->GetSize () - 1; i > 0; --i ) {

		char *link = connection->vlocations.get (i);

		VLocation *vl = game->GetWorld ()->GetVLocation ( link );

		if ( vl && MatchesFilter ( vl, link, connectionfilter ) )
			connectionlinks.insert_back ( cc_newstr ( link ) );

	}

	connectionoffset = 0;
	DirtyConnectionList ( this );

}

void ConnectionInterface::SetFullList ( LList <char *> *newfulllist )
{

	UplinkAssert (newfulllist);

	fulllist = newfulllist;
	ApplyLinkFilter ( NULL );

}

void ConnectionInterface::SetConnection ( Connection *newconnection )
{

	UplinkAssert (newconnection);

	connection = newconnection;
	ApplyConnectionFilter ( NULL );

}

void ConnectionInterface::CreateConnectionManager ()
{

	int width = SX(440);
	int height = SY(390);
	int half = width / 2;
	int right = half + 9;

	RegisterButton ( 5, 30, width, height, "", "", "bounce_background" );
	EclRegisterButtonCallbacks ( "bounce_background", BackgroundDraw, NULL, NULL, NULL );

	int titlewidth = GciTextWidth ( "Connection Manager" );
	RegisterButton ( half + 10 - titlewidth / 2, 30, titlewidth, 15, "Connection Manager", "", "bounce_title" );
	EclRegisterButtonCallbacks ( "bounce_title", TitleDraw, NULL, NULL, NULL );
	RegisterButton ( 5, 30, width, 15, "", "", "bounce_title_separator" );
	EclRegisterButtonCallbacks ( "bounce_title_separator", BorderDraw, NULL, NULL, NULL );

	// Filters

	RegisterButton ( 10, 50, 50, 15, "Filter", "Click here to apply the filter", "bounce_link_filter" );
	EclRegisterButtonCallback ( "bounce_link_filter", linkFilterClick );
	RegisterButton ( 65, 50, half - 74, 15, "", "Enter filter pattern here", "bounce_link_filtertext" );
	EclRegisterButtonCallbacks ( "bounce_link_filtertext", FilterDraw, button_click, NULL, FilterHighlight );
	EclMakeButtonEditable ( "bounce_link_filtertext" );

	RegisterButton ( right, 50, 50, 15, "Filter", "Click here to apply the filter", "bounce_filter" );
	EclRegisterButtonCallback ( "bounce_filter", connectionFilterClick );
	RegisterButton ( half + 64, 50, half - 64, 15, "", "Enter filter pattern here", "bounce_filtertext" );
	EclRegisterButtonCallbacks ( "bounce_filtertext", FilterDraw, button_click, NULL, FilterHighlight );
	EclMakeButtonEditable ( "bounce_filtertext" );

	int listheight = height - 65;

	RegisterButton ( 5, 70, half - 14, listheight, "", "", "bounce_separator_1" );
	EclRegisterButtonCallbacks ( "bounce_separator_1", BorderDraw, NULL, NULL, NULL );
	RegisterButton ( right, 70, half - 9, listheight, "", "", "bounce_separator_2" );
	EclRegisterButtonCallbacks ( "bounce_separator_2", BorderDraw, NULL, NULL, NULL );

	// Links of the player

	LList <char *> *playerlinks = &(game->GetWorld ()->GetPlayer ()->links);
	numrows = listheight / 15;

	for ( int i = 0; i < numrows; ++i ) {

		char bname [128];
		UplinkSnprintf ( bname, sizeof ( bname ), "bounce_link %d", i );
		RegisterButton ( 10, 71 + i * 15, half - 34, 15, "", "Select this link", bname );
		EclRegisterButtonCallbacks ( bname, LinkDraw, LinkClick, button_click, button_highlight );

	}

	ScrollBox::CreateScrollBox ( "bounce_link_scroll", half - 24, 70, 15, listheight, (int) playerlinks->size (), numrows, 0, ScrollChange );

	// Move them to the other side and back

	int middle = listheight / 2;

	RegisterButton ( half - 7, middle - 50, 15, 35, ">", "transfer the selected link", "link_to_bounce" );
	EclRegisterButtonCallback ( "link_to_bounce", LinkAddClick );
	RegisterButton ( half - 7, middle - 10, 15, 35, ">>", "transfer all visible links", "link_to_bounce_all" );
	EclRegisterButtonCallback ( "link_to_bounce_all", LinkAddAllClick );
	RegisterButton ( half - 7, middle + 45, 15, 35, "<<", "transfer all connection links", "bounce_to_link_all" );
	EclRegisterButtonCallback ( "bounce_to_link_all", ConnectionRemoveAllClick );
	RegisterButton ( half - 7, middle + 85, 15, 35, "<", "transfer selected connection link", "bounce_to_link" );
	EclRegisterButtonCallback ( "bounce_to_link", ConnectionRemoveClick );

	// Links of the connection

	Connection *playerconnection = game->GetWorld ()->GetPlayer ()->GetConnection ();

	for ( int i = 0; i < numrows; ++i ) {

		char bname [128];
		UplinkSnprintf ( bname, sizeof ( bname ), "bounce_connection %d", i );
		RegisterButton ( half + 14, 71 + i * 15, half - 34, 14, "", "Select this connection link", bname );
		EclRegisterButtonCallbacks ( bname, LinkDraw, ConnectionClick, button_click, button_highlight );

	}

	ScrollBox::CreateScrollBox ( "bounce_connection_scroll", width - 10, 70, 15, listheight, playerconnection->GetSize (), numrows, 0, ScrollChange );

	SetConnection ( playerconnection );
	SetFullList ( playerlinks );

	// Buttons at the bottom

	int y = height + 10;

	RegisterButton ( 10, y, 70, 15, "Save", "save current connection", "bounce_save" );
	EclRegisterButtonCallback ( "bounce_save", BounceSaveClick );
	RegisterButton ( 85, y, 70, 15, "Load", "load saved connection", "bounce_load" );
	EclRegisterButtonCallback ( "bounce_load", BounceLoadClick );

	if ( game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->SYSActive ( SYSUPGRADE_CHAOSLIB ) ) {
		RegisterButton ( half - 80, y, 70, 15, "Random", "generate a satisfying random connection", "bounce_random" );
		EclRegisterButtonCallback ( "bounce_random", BounceRandomClick );
		RegisterButton ( half + 10, y, 70, 15, "Reset", "reset current connection", "bounce_reset" );
		EclRegisterButtonCallback ( "bounce_reset", BounceClearClick );
	}
	else {
		RegisterButton ( half - 35, y, 70, 15, "Reset", "reset current connection", "bounce_reset" );
		EclRegisterButtonCallback ( "bounce_reset", BounceClearClick );
	}

	RegisterButton ( width - 145, y, 70, 15, playerconnection->Connected () ? "Disconnect" : "Connect", "Use current connection setup", "bounce_connect" );
	EclRegisterButtonCallback ( "bounce_connect", BounceConnectionClick );
	RegisterButton ( width - 70, y, 70, 15, "Close", "close this window", "bounce_close" );
	EclRegisterButtonCallback ( "bounce_close", BounceCloseClick );

}

void ConnectionInterface::Update ()
{

	EclButton *button = EclGetButton ( "bounce_connect" );

	if ( button->caption [0] == 'D' ) {
		if ( !connection->Connected () ) button->SetCaption ( "Connect" );
	}
	else {
		if ( connection->Connected () ) button->SetCaption ( "Disconnect" );
	}

	if ( filtertarget != 0 ) {

		button = EclGetButton ( "bounce_filtertext" );
		int length = strlen ( button->caption );
		if ( filterlength != length ) {
			filterlength = length;
			connectionFilterClick ( button );
		}

	}
	else {

		button = EclGetButton ( "bounce_link_filtertext" );
		int length = strlen ( button->caption );
		if ( filterlength != length ) {
			filterlength = length;
			linkFilterClick ( button );
		}

	}

	if ( curnumber >= 0 ) {

		if ( (int) ( EclGetAccurateTime () - lastupdate ) >= 110 )
			UpdateDisplay ();

		if ( curnumber == -1 )
			BounceCloseClick ( NULL );

	}

}

void ConnectionInterface::Create ()
{

	if ( !IsVisible () ) {

		CreatePhoneDialler ( screenw - panelwidth / 2 - 63, paneltop, false );
		CreateConnectionManager ();

	}

}

void ConnectionInterface::Remove ()
{

	if ( IsVisible () ) {

		LocalInterfaceScreen::Remove ();
		ScrollBox::RemoveScrollBox ( "bounce_link_scroll" );
		ScrollBox::RemoveScrollBox ( "bounce_connection_scroll" );

	}

}
