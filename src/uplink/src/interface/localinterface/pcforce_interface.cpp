#include <time.h>
#include <stdio.h>
#include <string.h>

#include <GL/gl.h>

#include "eclipse.h"
#include "gucci.h"
#include "hasher.h"
#include "soundgarden.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "interface/interface.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/generator/outside.h"

#include "interface/taskmanager/taskmanager.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/pcforce_interface.h"

#include "mmgr.h"

// ============================================================================

// What the computer that the player looks at keeps running

#define TSR_LOCKDOWN		0x4
#define TSR_INJECTLOGIN		0x10				// The screen can be opened
#define TSR_INJECTMAIN		0x20
#define TSR_INJECTADMIN		0x40
#define TSR_INJECTCONSOLE	0x80
#define TSR_READ			0x100				// The password is known
#define TSR_WRITE			0x200
#define TSR_ADMIN			0x400
#define TSR_ROOT			0x800

char PcForceInterface::remotehost [SIZE_VLOCATION_IP];

char md2hash [36];
char md4hash [36];
char md5hash [36];
char sha1hash [36];
char md2 [36];									// The passwords themselves
char md4 [36];
char md5 [36];
char sha1 [36];
char pcbank [36];
char pcaccount [36];
char serverip [SIZE_VLOCATION_IP];
char presense [36];

static int page = 1;
static bool firstload;

// ============================================================================

void PcForceInterface::TitleClick ( EclButton *button )
{

	game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE );

}

void PcForceInterface::MiniTitleDraw ( EclButton *button, bool highlighted, bool clicked )
{

	SetColour ( "TitleText" );
	GciDrawText ( button->x + 10, button->y + 10, button->caption, HELVETICA_18 );

}

void PcForceInterface::DrawHashTitle ( EclButton *button, bool highlighted, bool clicked )
{

	UplinkAssert ( button );

	int index;
	sscanf ( button->name, "%*s %d", &index );

	glBegin ( GL_QUADS );
		glColor4f ( 0.6f, 0.6f, 0.6f, 0.85f );
		glVertex2i ( button->x, button->y );
		glColor4f ( 0.4f, 0.4f, 0.4f, 0.85f );
		glVertex2i ( button->x + button->width, button->y );
		glColor4f ( 0.6f, 0.6f, 0.6f, 0.85f );
		glVertex2i ( button->x + button->width, button->y + button->height );
		glColor4f ( 0.4f, 0.4f, 0.4f, 0.85f );
		glVertex2i ( button->x, button->y + button->height );
	glEnd ();

	text_draw ( button, highlighted, clicked );

	if ( highlighted || clicked ) {

		glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );
		border_draw ( button );

	}

}

void PcForceInterface::NextPageClick ( EclButton *button )
{

	++page;
	game->GetInterface ()->GetLocalInterface ()->Update ();

}

void PcForceInterface::PreviousPageClick ( EclButton *button )
{

	--page;
	game->GetInterface ()->GetLocalInterface ()->Update ();

}

void PcForceInterface::ClickHashButton ( EclButton *button )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	UplinkAssert ( button );

	int type = 0;

	if ( strcmp ( button->name, "pcforce_readhash" ) == 0 )		type = 1;
	if ( strcmp ( button->name, "pcforce_writehash" ) == 0 )	type = 2;
	if ( strcmp ( button->name, "pcforce_adminhash" ) == 0 )	type = 3;
	if ( strcmp ( button->name, "pcforce_roothash" ) == 0 )		type = 4;

	if ( type )
		game->GetInterface ()->GetTaskManager ()->SetProgramTarget ( &comp->recordbank, button->name, type );

}

bool PcForceInterface::Has ( char const *program )
{

	return game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank.ContainsData ( program );

}

bool PcForceInterface::Needs ( char const *program )
{

	if ( Has ( program ) ) return false;

	char message [128];
	UplinkSnprintf ( message, sizeof ( message ), "You do not have %s in your storage.", program );
	create_msgbox ( "Error", message );
	return true;

}

void PcForceInterface::InjectLogin ( EclButton *button )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	if ( comp->iTSR & TSR_LOCKDOWN ) return;

	if ( comp->TYPE & ( COMPUTER_TYPE_PERSONALCOMPUTER | COMPUTER_TYPE_GATEWAY | COMPUTER_TYPE_LIFTER | COMPUTER_TYPE_ACCESSCONTROL ) ) {

		if ( comp->iTSR & TSR_READ )
		{

			comp->RunTSR ( TSR_INJECTLOGIN );
			comp->LoadTSR ();

		}

		else
			create_msgbox ( "Error", "You need Read Access to locate this menu." );

	}
	else {

		if ( comp->iTSR & TSR_READ )
			create_msgbox ( "Error", "Not Connected to a Personal Computer" );

		else
			create_msgbox ( "Error", "You need Read Access to locate this menu." );

	}

}

void PcForceInterface::AccessLogin ( EclButton *button )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	if ( comp->iTSR & TSR_LOCKDOWN ) return;

	if ( comp->iTSR & TSR_INJECTLOGIN ) {

		if ( comp->TYPE & ( COMPUTER_TYPE_PERSONALCOMPUTER | COMPUTER_TYPE_GATEWAY | COMPUTER_TYPE_LIFTER | COMPUTER_TYPE_ACCESSCONTROL ) )
			game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 1 );

		else
			create_msgbox ( "Error", "Unable to access Login Screen.\nNot connected to a personal computer." );

	}
	else
		create_msgbox ( "Error", "Unable to access Login Screen.\nComputer has not been injected." );

}

void PcForceInterface::InjectMain ( EclButton *button )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	if ( comp->iTSR & TSR_LOCKDOWN ) return;

	if ( ( comp->TYPE & COMPUTER_TYPE_PERSONALCOMPUTER ) && ( comp->iTSR & TSR_WRITE ) )
	{

		if ( Needs ( "PC_MainMenuInject" ) ) return;
		comp->RunTSR ( TSR_INJECTMAIN );
		comp->LoadTSR ();

	}

	else if ( !( comp->iTSR & TSR_WRITE ) )
		create_msgbox ( "Error", "You need Write Access to inject this menu." );

	else if ( comp->TYPE & ( COMPUTER_TYPE_LIFTER | COMPUTER_TYPE_ACCESSCONTROL ) )
		create_msgbox ( "Error", "Unable to inject main menu.\nUnable to locate access hook" );

	else if ( comp->TYPE & COMPUTER_TYPE_GATEWAY )
		create_msgbox ( "Error", "Unable to inject main menu.\nHost is running an unknown system" );

	else
		create_msgbox ( "Error", "Not Connected to a Personal Computer" );

}

void PcForceInterface::AccessMain ( EclButton *button )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	if ( comp->iTSR & TSR_LOCKDOWN ) return;

	if ( ( comp->iTSR & TSR_INJECTMAIN ) || ( comp->TYPE & COMPUTER_TYPE_GATEWAY ) ) {

		if ( ( comp->TYPE & ( COMPUTER_TYPE_PERSONALCOMPUTER | COMPUTER_TYPE_GATEWAY ) ) && game->GetInterface ()->GetRemoteInterface ()->currentscreenindex > 11 )
			game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 12 );

		else if ( comp->TYPE & COMPUTER_TYPE_PERSONALCOMPUTER )
			create_msgbox ( "Error", "Unable to access main menu.\nYou must log in first." );

		else if ( comp->TYPE & ( COMPUTER_TYPE_GATEWAY | COMPUTER_TYPE_LIFTER | COMPUTER_TYPE_ACCESSCONTROL ) )
			create_msgbox ( "Error", "Unable to access main menu.\nHost is running an unknown system" );

		else
			create_msgbox ( "Error", "Unable to access main menu.\nNot connected to a personal computer" );

	}
	else
		create_msgbox ( "Error", "Unable to access main menu.\nComputer has not been injected." );

}

void PcForceInterface::InjectAdmin ( EclButton *button )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	if ( comp->iTSR & TSR_LOCKDOWN ) return;

	if ( ( comp->TYPE & ( COMPUTER_TYPE_PERSONALCOMPUTER | COMPUTER_TYPE_LIFTER | COMPUTER_TYPE_ACCESSCONTROL ) ) &&
		 ( comp->iTSR & TSR_ADMIN ) )
	{

		if ( Needs ( "PC_AdminMenuInject" ) ) return;
		comp->RunTSR ( TSR_INJECTADMIN );
		comp->LoadTSR ();

	}

	else if ( !( comp->iTSR & TSR_WRITE ) || !( comp->iTSR & TSR_ADMIN ) )
		create_msgbox ( "Error", "You need Write and Admin Access to inject this menu." );

	else if ( comp->TYPE & COMPUTER_TYPE_GATEWAY )
		create_msgbox ( "Error", "Unable to inject admin menu.\nHost is running an unknown system" );

	else
		create_msgbox ( "Error", "Not Connected to a Personal Computer" );

}

void PcForceInterface::AccessAdmin ( EclButton *button )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	if ( comp->iTSR & TSR_LOCKDOWN ) return;

	if ( ( comp->iTSR & TSR_INJECTADMIN ) || ( comp->TYPE & COMPUTER_TYPE_GATEWAY ) ) {

		if ( ( comp->TYPE & ( COMPUTER_TYPE_PERSONALCOMPUTER | COMPUTER_TYPE_GATEWAY | COMPUTER_TYPE_LIFTER | COMPUTER_TYPE_ACCESSCONTROL ) ) &&
			 game->GetInterface ()->GetRemoteInterface ()->currentscreenindex > 11 )
			game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 17 );

		else if ( comp->TYPE & COMPUTER_TYPE_GATEWAY )
			create_msgbox ( "Error", "Unable to access admin menu.\nYou must log in first." );

		else if ( comp->TYPE & ( COMPUTER_TYPE_PERSONALCOMPUTER | COMPUTER_TYPE_LIFTER | COMPUTER_TYPE_ACCESSCONTROL ) )
			create_msgbox ( "Error", "Unable to access admin menu.\nYou must log in first." );

		else
			create_msgbox ( "Error", "Unable to access admin menu.\nNot connected to a personal computer" );

	}
	else
		create_msgbox ( "Error", "Unable to access admin menu.\nComputer has not been injected." );

}

void PcForceInterface::InjectConsole ( EclButton *button )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	if ( comp->iTSR & TSR_LOCKDOWN ) return;

	if ( ( comp->TYPE & COMPUTER_TYPE_PERSONALCOMPUTER ) && ( comp->iTSR & TSR_ROOT ) )
	{

		if ( Needs ( "PC_ConsoleEnable" ) ) return;
		comp->RunTSR ( TSR_INJECTCONSOLE );
		comp->LoadTSR ();

	}

	else if ( !( comp->iTSR & TSR_ROOT ) )
		create_msgbox ( "Error", "You need Root Access to inject this menu." );

	else if ( comp->TYPE & ( COMPUTER_TYPE_LIFTER | COMPUTER_TYPE_ACCESSCONTROL ) )
		create_msgbox ( "Error", "Unable to inject console.\nUnable to locate access hook" );

	else if ( comp->TYPE & COMPUTER_TYPE_GATEWAY )
		create_msgbox ( "Error", "Unable to inject console.\nHost is running an unknown system" );

	else
		create_msgbox ( "Error", "Not Connected to a Personal Computer" );

}

void PcForceInterface::AccessConsole ( EclButton *button )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	if ( comp->iTSR & TSR_LOCKDOWN ) return;

	if ( ( comp->iTSR & TSR_INJECTCONSOLE ) || ( comp->TYPE & COMPUTER_TYPE_GATEWAY ) ) {

		if ( ( comp->TYPE & COMPUTER_TYPE_PERSONALCOMPUTER ) && game->GetInterface ()->GetRemoteInterface ()->currentscreenindex > 11 )
			game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 25 );

		else if ( ( comp->TYPE & COMPUTER_TYPE_GATEWAY ) && game->GetInterface ()->GetRemoteInterface ()->currentscreenindex > 17 )
			game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 25 );

		else if ( comp->TYPE & COMPUTER_TYPE_GATEWAY )
			create_msgbox ( "Error", "Unable to access console.\nYou must access the admin panel first." );

		else if ( comp->TYPE & COMPUTER_TYPE_PERSONALCOMPUTER )
			create_msgbox ( "Error", "Unable to access console.\nYou must login first" );

		else
			create_msgbox ( "Error", "Unable to access console.\nNot connected to a personal computer" );

	}
	else
		create_msgbox ( "Error", "Unable to access console.\nComputer has not been injected." );

}

// ============================================================================

PcForceInterface::PcForceInterface ()
{

	page = 1;
	lastupdate = 0;

}

PcForceInterface::~PcForceInterface () {}

void PcForceInterface::Create ()
{

	if ( IsVisible () ) return;

	LocalInterfaceScreen::Create ();

	firstload = true;

	EclRegisterButton ( screenw - panelwidth, paneltop + 3, panelwidth - 7, 15, "PC FORCE", "Remove the PC Force screen", "pcforce_title" );
	EclRegisterButtonCallback ( "pcforce_title", TitleClick );

	VLocation *vl = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	LogInRecord *read = (LogInRecord *) comp->recordbank.GetRecordFromName ( "read" );
	LogInRecord *write = (LogInRecord *) comp->recordbank.GetRecordFromName ( "write" );
	LogInRecord *admin = (LogInRecord *) comp->recordbank.GetRecordFromName ( "system" );
	LogInRecord *root = (LogInRecord *) comp->recordbank.GetRecordFromName ( "root" );

	if ( read ) {

		char const *passwd = read->getPassword ();
		UplinkAssert ( passwd );
		UplinkSnprintf ( md2hash, sizeof ( md2hash ), "%s", getMd2Hash ( passwd ) );
		UplinkSnprintf ( md2, sizeof ( md2 ), "%s", passwd );

	}

	if ( write ) {

		char const *passwd = write->getPassword ();
		UplinkAssert ( passwd );
		UplinkSnprintf ( md4hash, sizeof ( md4hash ), "%s", getMd4Hash ( passwd ) );
		UplinkSnprintf ( md4, sizeof ( md4 ), "%s", passwd );

	}

	if ( admin ) {

		char const *passwd = admin->getPassword ();
		UplinkAssert ( passwd );
		UplinkSnprintf ( md5hash, sizeof ( md5hash ), "%s", getMd5Hash ( passwd ) );
		UplinkSnprintf ( md5, sizeof ( md5 ), "%s", passwd );

	}

	if ( root ) {

		char const *passwd = root->getPassword ();
		UplinkAssert ( passwd );
		UplinkSnprintf ( sha1hash, sizeof ( sha1hash ), "%s", getShaHash ( passwd ) );
		UplinkSnprintf ( sha1, sizeof ( sha1 ), "%s", passwd );

	}

	DisplayConstants ();

	if ( page == 1 ) {

		DisplayPageOne ();
		UpdatePageOne ( false );

	}
	else
		DisplayPageTwo ();

	if ( strcmp ( comp->companyname, "Player" ) != 0 &&
		 ( comp->TYPE & ( COMPUTER_TYPE_PERSONALCOMPUTER | COMPUTER_TYPE_GATEWAY ) ) ) {

		Person *person = game->GetWorld ()->GetPerson ( comp->companyname );

		if ( person ) {

			char bank [SIZE_VLOCATION_IP];
			char account [12];
			sscanf ( person->accounts.get ( person->currentaccount ), "%23s %11s", bank, account );

			UplinkSnprintf ( pcbank, sizeof ( pcbank ), "%s", bank );
			UplinkSnprintf ( pcaccount, sizeof ( pcaccount ), "%s", account );

		}
		else {

			UplinkSnprintf ( serverip, sizeof ( serverip ), "%s", comp->serverip );
			UplinkSafeStrcpy ( pcbank, "No Account Stored" );
			UplinkSafeStrcpy ( pcaccount, "No Account Stored" );

		}

	}
	else {

		UplinkSafeStrcpy ( pcbank, " " );
		UplinkSafeStrcpy ( pcaccount, " " );

	}

}

void PcForceInterface::Remove ()
{

	if ( IsVisible () ) {

		LocalInterfaceScreen::Remove ();

		RemoveConstants ();
		RemovePageOne ();
		RemovePageTwo ();

	}

}

void PcForceInterface::Update ()
{

	if ( time ( NULL ) > lastupdate + 5 && IsVisible () )
		lastupdate = time ( NULL );

	if ( !EclGetButton ( "pcforce_passtitle" ) && page == 1 ) {

		RemovePageTwo ();
		DisplayPageOne ();
		UpdatePageOne ( true );

	}

	if ( !EclGetButton ( "pcforce_menutitle" ) && page == 2 ) {

		RemovePageOne ();
		DisplayPageTwo ();

	}

	if ( page == 1 )	UpdatePageOne ( false );
	else				UpdatePageTwo ( false );

	Player *player = game->GetWorld ()->GetPlayer ();
	VLocation *vl = game->GetWorld ()->GetVLocation ( player->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	// The player is connected to something else now

	if ( strcmp ( remotehost, player->remotehost ) != 0 ) {

		UplinkStrncpy ( remotehost, player->remotehost, sizeof ( remotehost ) );

		EclRegisterCaptionChange ( "pcforce_ownertitle2", !player->IsConnected () ? player->handle : comp->companyname );
		EclRegisterCaptionChange ( "pcforce_iptitle2", Outside::Shown ( comp->ip ).c_str () );
		EclRegisterCaptionChange ( "pcforce_mactitle2", comp->mac );

		if ( page == 1 )	UpdatePageOne ( true );
		else				UpdatePageTwo ( true );

	}

	if ( comp->iTSR & TSR_WRITE ) {

		if ( EclGetButton ( "pcforce_info_gate" )->caption [0] == 'U' ) {

			if ( comp->gatewayip [0] )	EclRegisterCaptionChange ( "pcforce_info_gate", comp->gatewayip );
			else						EclRegisterCaptionChange ( "pcforce_info_gate", "None Found" );

			if ( comp->serverip [0] )	EclRegisterCaptionChange ( "pcforce_info_serv", Outside::Shown ( comp->serverip ).c_str () );
			else						EclRegisterCaptionChange ( "pcforce_info_serv", "None Found" );

		}

	}

	if ( comp->iTSR & TSR_ADMIN ) {

		if ( EclGetButton ( "pcforce_info_bank" )->caption [0] == 'U' ) {

			if ( strcmp ( comp->companyname, "Player" ) != 0 &&
				 ( comp->TYPE & ( COMPUTER_TYPE_PERSONALCOMPUTER | COMPUTER_TYPE_GATEWAY ) ) ) {

				Person *person = game->GetWorld ()->GetPerson ( comp->companyname );

				if ( person ) {

					char bank [SIZE_VLOCATION_IP];
					char account [12];
					sscanf ( person->accounts.get ( person->currentaccount ), "%23s %11s", bank, account );

					UplinkSnprintf ( pcbank, sizeof ( pcbank ), "%s", bank );
					UplinkSnprintf ( pcaccount, sizeof ( pcaccount ), "%s", account );

				}
				else {

					UplinkSnprintf ( serverip, sizeof ( serverip ), "%s", comp->serverip );
					UplinkSafeStrcpy ( pcbank, "No Account Stored" );
					UplinkSafeStrcpy ( pcaccount, "No Account Stored" );

				}

				EclRegisterCaptionChange ( "pcforce_info_bank", pcbank );
				EclRegisterCaptionChange ( "pcforce_info_account", pcaccount );

			}

		}

	}

}

bool PcForceInterface::IsVisible () const
{

	return EclGetButton ( "pcforce_title" ) != NULL;

}

int PcForceInterface::ScreenID () const
{

	return SCREEN_PCFORCE;

}

void PcForceInterface::DisplayConstants ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	Computer *comp = game->GetWorld ()->GetVLocation ( player->remotehost )->GetComputer ();
	char const *owner = player->IsConnected () ? comp->companyname : player->handle;

	EclRegisterButton ( screenw - panelwidth, paneltop + 25, 80, 20, "Common Data", "", "pcforce_minititle" );
	EclRegisterButtonCallbacks ( "pcforce_minititle", MiniTitleDraw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 45, panelwidth - 7, 15, "Name:", "", "pcforce_nametitle" );
	EclRegisterButtonCallbacks ( "pcforce_nametitle", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth + 100, paneltop + 45, panelwidth - 7, 15, "Not Set", "", "pcforce_nametitle2" );
	EclRegisterButtonCallbacks ( "pcforce_nametitle2", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 55, panelwidth - 7, 15, "Owner:", "", "pcforce_ownertitle" );
	EclRegisterButtonCallbacks ( "pcforce_ownertitle", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth + 100, paneltop + 55, panelwidth - 7, 15, owner, "", "pcforce_ownertitle2" );
	EclRegisterButtonCallbacks ( "pcforce_ownertitle2", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 65, panelwidth - 7, 15, "IP Address:", "", "pcforce_iptitle" );
	EclRegisterButtonCallbacks ( "pcforce_iptitle", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth + 100, paneltop + 65, panelwidth - 7, 15, Outside::Shown ( comp->ip ).c_str (), "", "pcforce_iptitle2" );
	EclRegisterButtonCallbacks ( "pcforce_iptitle2", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 75, panelwidth - 7, 15, "MAC Address:", "", "pcforce_mactitle" );
	EclRegisterButtonCallbacks ( "pcforce_mactitle", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth + 100, paneltop + 75, panelwidth - 7, 15, comp->mac, "", "pcforce_mactitle2" );
	EclRegisterButtonCallbacks ( "pcforce_mactitle2", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 225, 80, 20, "Lookup Info", "", "pcforce_lookuptitle" );
	EclRegisterButtonCallbacks ( "pcforce_lookuptitle", MiniTitleDraw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 250, panelwidth - 7, 15, "Gateway IP:", "", "pcforce_info_gateway" );
	EclRegisterButtonCallbacks ( "pcforce_info_gateway", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth + 100, paneltop + 250, panelwidth - 7, 15, "Unknown", "", "pcforce_info_gate" );
	EclRegisterButtonCallbacks ( "pcforce_info_gate", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 265, panelwidth - 7, 15, "Server IP:", "", "pcforce_info_server" );
	EclRegisterButtonCallbacks ( "pcforce_info_server", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth + 100, paneltop + 265, panelwidth - 7, 15, "Unknown", "", "pcforce_info_serv" );
	EclRegisterButtonCallbacks ( "pcforce_info_serv", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 280, panelwidth - 7, 15, "Bank IP:", "", "pcforce_info_bankname" );
	EclRegisterButtonCallbacks ( "pcforce_info_bankname", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth + 100, paneltop + 280, panelwidth - 7, 15, "Unknown", "", "pcforce_info_bank" );
	EclRegisterButtonCallbacks ( "pcforce_info_bank", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 295, panelwidth - 7, 15, "Account #:", "", "pcforce_info_accountname" );
	EclRegisterButtonCallbacks ( "pcforce_info_accountname", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth + 100, paneltop + 295, panelwidth - 7, 15, "Unknown", "", "pcforce_info_account" );
	EclRegisterButtonCallbacks ( "pcforce_info_account", text_draw, NULL, NULL, NULL );

}

void PcForceInterface::DisplayPageOne ()
{

	Computer *comp = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost )->GetComputer ();

	UplinkSafeStrcpy ( presense, "Unable to retrieve hash." );

	if ( !( comp->TYPE & ( COMPUTER_TYPE_PERSONALCOMPUTER | COMPUTER_TYPE_GATEWAY | COMPUTER_TYPE_LIFTER | COMPUTER_TYPE_ACCESSCONTROL ) ) )
		UplinkSafeStrcpy ( presense, "Hash not found." );

	EclRegisterButton ( screenw - panelwidth, paneltop + 95, 80, 20, "Passwords", "", "pcforce_passtitle" );
	EclRegisterButtonCallbacks ( "pcforce_passtitle", MiniTitleDraw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 121, panelwidth - 7, 15, "Read:", "", "pcforce_readtitle" );
	EclRegisterButtonCallbacks ( "pcforce_readtitle", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 146, panelwidth - 7, 15, "Write:", "", "pcforce_writetitle" );
	EclRegisterButtonCallbacks ( "pcforce_writetitle", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 171, panelwidth - 7, 15, "Admin:", "", "pcforce_admintitle" );
	EclRegisterButtonCallbacks ( "pcforce_admintitle", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 196, panelwidth - 7, 15, "Root:", "", "pcforce_roottitle" );
	EclRegisterButtonCallbacks ( "pcforce_roottitle", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth + 55, paneltop + 121, panelwidth - 87, 15, presense, "", "pcforce_readhash" );
	EclRegisterButtonCallbacks ( "pcforce_readhash", DrawHashTitle, ClickHashButton, button_click, NULL );

	EclRegisterButton ( screenw - panelwidth + 55, paneltop + 146, panelwidth - 87, 15, presense, "", "pcforce_writehash" );
	EclRegisterButtonCallbacks ( "pcforce_writehash", DrawHashTitle, ClickHashButton, button_click, NULL );

	EclRegisterButton ( screenw - panelwidth + 55, paneltop + 171, panelwidth - 87, 15, presense, "", "pcforce_adminhash" );
	EclRegisterButtonCallbacks ( "pcforce_adminhash", DrawHashTitle, ClickHashButton, button_click, NULL );

	EclRegisterButton ( screenw - panelwidth + 55, paneltop + 196, panelwidth - 87, 15, presense, "", "pcforce_roothash" );
	EclRegisterButtonCallbacks ( "pcforce_roothash", DrawHashTitle, ClickHashButton, button_click, NULL );

	EclRegisterButton ( screenw - 25, paneltop + 123, 20, 20, "", "", "pcforce_readpass" );
	button_assignbitmap ( "pcforce_readpass", "software/greylight.png" );

	EclRegisterButton ( screenw - 25, paneltop + 148, 20, 20, "", "", "pcforce_writepass" );
	button_assignbitmap ( "pcforce_writepass", "software/greylight.png" );

	EclRegisterButton ( screenw - 25, paneltop + 173, 20, 20, "", "", "pcforce_adminpass" );
	button_assignbitmap ( "pcforce_adminpass", "software/greylight.png" );

	EclRegisterButton ( screenw - 25, paneltop + 198, 20, 20, "", "", "pcforce_rootpass" );
	button_assignbitmap ( "pcforce_rootpass", "software/greylight.png" );

	EclRegisterButton ( screenw - panelwidth, paneltop + SY ( 300 ) - 20, panelwidth - 7, 15, "Next Page", "Goto the next page", "pcforce_nextpage" );
	EclRegisterButtonCallback ( "pcforce_nextpage", NextPageClick );

	SvbShowAllTasks ();

}

void PcForceInterface::DisplayPageTwo ()
{

	EclRegisterButton ( screenw - panelwidth, paneltop + 95, 80, 20, "Screens", "", "pcforce_menutitle" );
	EclRegisterButtonCallbacks ( "pcforce_menutitle", MiniTitleDraw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 121, panelwidth - 7, 15, "Login:", "", "pcforce_inject_login_title" );
	EclRegisterButtonCallbacks ( "pcforce_inject_login_title", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 146, panelwidth - 7, 15, "Main:", "", "pcforce_inject_main_title" );
	EclRegisterButtonCallbacks ( "pcforce_inject_main_title", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 171, panelwidth - 7, 15, "Admin:", "", "pcforce_inject_admin_title" );
	EclRegisterButtonCallbacks ( "pcforce_inject_admin_title", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth, paneltop + 196, panelwidth - 7, 15, "Console:", "", "pcforce_inject_console_title" );
	EclRegisterButtonCallbacks ( "pcforce_inject_console_title", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth + 52, paneltop + 120, panelwidth / 2 - 20, 20, "Inject", "Inject a login screen", "pcforce_inject_login" );
	EclRegisterButtonCallback ( "pcforce_inject_login", InjectLogin );

	EclRegisterButton ( screenw - panelwidth + panelwidth / 2 + 45, paneltop + 120, panelwidth / 2 - 53, 20, "Access", "Access the Login screen", "pcforce_access_login" );
	EclRegisterButtonCallback ( "pcforce_access_login", AccessLogin );

	EclRegisterButton ( screenw - panelwidth + 52, paneltop + 145, panelwidth / 2 - 20, 20, "Inject", "Inject a main menu", "pcforce_inject_main" );
	EclRegisterButtonCallback ( "pcforce_inject_main", InjectMain );

	EclRegisterButton ( screenw - panelwidth + panelwidth / 2 + 45, paneltop + 145, panelwidth / 2 - 53, 20, "Access", "Access the main menu", "pcforce_access_main" );
	EclRegisterButtonCallback ( "pcforce_access_main", AccessMain );

	EclRegisterButton ( screenw - panelwidth + 52, paneltop + 170, panelwidth / 2 - 20, 20, "Inject", "Inject a admin menu", "pcforce_inject_admin" );
	EclRegisterButtonCallback ( "pcforce_inject_admin", InjectAdmin );

	EclRegisterButton ( screenw - panelwidth + panelwidth / 2 + 45, paneltop + 170, panelwidth / 2 - 53, 20, "Access", "Access the admin menu", "pcforce_access_admin" );
	EclRegisterButtonCallback ( "pcforce_access_admin", AccessAdmin );

	EclRegisterButton ( screenw - panelwidth + 52, paneltop + 195, panelwidth / 2 - 20, 20, "Inject", "Inject a console", "pcforce_inject_console" );
	EclRegisterButtonCallback ( "pcforce_inject_console", InjectConsole );

	EclRegisterButton ( screenw - panelwidth + panelwidth / 2 + 45, paneltop + 195, panelwidth / 2 - 53, 20, "Access", "Access the console", "pcforce_access_console" );
	EclRegisterButtonCallback ( "pcforce_access_console", AccessConsole );

	EclRegisterButton ( screenw - panelwidth, paneltop + SY ( 300 ) - 20, panelwidth - 7, 15, "Previous Page", "Go back a page", "pcforce_lastpage" );
	EclRegisterButtonCallback ( "pcforce_lastpage", PreviousPageClick );

}

void PcForceInterface::RemoveConstants ()
{

	EclRemoveButton ( "pcforce_title" );
	EclRemoveButton ( "pcforce_minititle" );
	EclRemoveButton ( "pcforce_nametitle" );
	EclRemoveButton ( "pcforce_nametitle2" );
	EclRemoveButton ( "pcforce_ownertitle" );
	EclRemoveButton ( "pcforce_ownertitle2" );
	EclRemoveButton ( "pcforce_iptitle" );
	EclRemoveButton ( "pcforce_iptitle2" );
	EclRemoveButton ( "pcforce_mactitle" );
	EclRemoveButton ( "pcforce_mactitle2" );
	EclRemoveButton ( "pcforce_lookuptitle" );
	EclRemoveButton ( "pcforce_info_gateway" );
	EclRemoveButton ( "pcforce_info_server" );
	EclRemoveButton ( "pcforce_info_gate" );
	EclRemoveButton ( "pcforce_info_serv" );
	EclRemoveButton ( "pcforce_info_bankname" );
	EclRemoveButton ( "pcforce_info_bank" );
	EclRemoveButton ( "pcforce_info_accountname" );
	EclRemoveButton ( "pcforce_info_account" );

}

void PcForceInterface::RemovePageOne ()
{

	EclRemoveButton ( "pcforce_passtitle" );
	EclRemoveButton ( "pcforce_readtitle" );
	EclRemoveButton ( "pcforce_writetitle" );
	EclRemoveButton ( "pcforce_admintitle" );
	EclRemoveButton ( "pcforce_roottitle" );
	EclRemoveButton ( "pcforce_readhash" );
	EclRemoveButton ( "pcforce_writehash" );
	EclRemoveButton ( "pcforce_adminhash" );
	EclRemoveButton ( "pcforce_roothash" );
	EclRemoveButton ( "pcforce_readpass" );
	EclRemoveButton ( "pcforce_writepass" );
	EclRemoveButton ( "pcforce_adminpass" );
	EclRemoveButton ( "pcforce_rootpass" );
	EclRemoveButton ( "pcforce_nextpage" );

}

void PcForceInterface::RemovePageTwo ()
{

	EclRemoveButton ( "pcforce_menutitle" );
	EclRemoveButton ( "pcforce_inject_login_title" );
	EclRemoveButton ( "pcforce_inject_main_title" );
	EclRemoveButton ( "pcforce_inject_admin_title" );
	EclRemoveButton ( "pcforce_inject_console_title" );
	EclRemoveButton ( "pcforce_inject_login" );
	EclRemoveButton ( "pcforce_access_login" );
	EclRemoveButton ( "pcforce_inject_main" );
	EclRemoveButton ( "pcforce_access_main" );
	EclRemoveButton ( "pcforce_inject_admin" );
	EclRemoveButton ( "pcforce_access_admin" );
	EclRemoveButton ( "pcforce_inject_console" );
	EclRemoveButton ( "pcforce_access_console" );
	EclRemoveButton ( "pcforce_lastpage" );

}

void PcForceInterface::UpdatePageOne ( bool force )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	if ( force ) {

		firstload = true;

		LogInRecord *read = (LogInRecord *) comp->recordbank.GetRecordFromName ( "read" );
		LogInRecord *write = (LogInRecord *) comp->recordbank.GetRecordFromName ( "write" );
		LogInRecord *admin = (LogInRecord *) comp->recordbank.GetRecordFromName ( "system" );
		LogInRecord *root = (LogInRecord *) comp->recordbank.GetRecordFromName ( "root" );

		if ( read ) {

			char const *passwd = read->getPassword ();
			UplinkAssert ( passwd );
			UplinkSnprintf ( md2hash, sizeof ( md2hash ), "%s", getMd2Hash ( passwd ) );
			UplinkSnprintf ( md2, sizeof ( md2 ), "%s", passwd );

		}
		else {

			md2hash [0] = 0;
			md2 [0] = 0;

		}

		if ( write ) {

			char const *passwd = write->getPassword ();
			UplinkAssert ( passwd );
			UplinkSnprintf ( md4hash, sizeof ( md4hash ), "%s", getMd4Hash ( passwd ) );
			UplinkSnprintf ( md4, sizeof ( md4 ), "%s", passwd );

		}
		else {

			md4hash [0] = 0;
			md4 [0] = 0;

		}

		if ( admin ) {

			char const *passwd = admin->getPassword ();
			UplinkAssert ( passwd );
			UplinkSnprintf ( md5hash, sizeof ( md5hash ), "%s", getMd5Hash ( passwd ) );
			UplinkSnprintf ( md5, sizeof ( md5 ), "%s", passwd );

		}
		else {

			md5hash [0] = 0;
			md5 [0] = 0;

		}

		if ( root ) {

			char const *passwd = root->getPassword ();
			UplinkAssert ( passwd );
			UplinkSnprintf ( sha1hash, sizeof ( sha1hash ), "%s", getShaHash ( passwd ) );
			UplinkSnprintf ( sha1, sizeof ( sha1 ), "%s", passwd );

		}
		else {

			sha1hash [0] = 0;
			sha1 [0] = 0;

		}

	}

	EclButton *readhash = EclGetButton ( "pcforce_readhash" );
	EclButton *writehash = EclGetButton ( "pcforce_writehash" );
	EclButton *adminhash = EclGetButton ( "pcforce_adminhash" );
	EclButton *roothash = EclGetButton ( "pcforce_roothash" );

	if ( firstload ) {

		EclRegisterCaptionChange ( "pcforce_readhash", "Unable to retrieve hash." );
		EclRegisterCaptionChange ( "pcforce_writehash", "Unable to retrieve hash." );
		EclRegisterCaptionChange ( "pcforce_adminhash", "Unable to retrieve hash." );
		EclRegisterCaptionChange ( "pcforce_roothash", "Unable to retrieve hash." );
		button_assignbitmap ( "pcforce_readpass", "software/greylight.png" );
		button_assignbitmap ( "pcforce_writepass", "software/greylight.png" );
		button_assignbitmap ( "pcforce_adminpass", "software/greylight.png" );
		button_assignbitmap ( "pcforce_rootpass", "software/greylight.png" );

	}

	if ( readhash->caption [0] == 'U' && comp->recordbank.GetRecordFromName ( "read" ) && !( comp->iTSR & TSR_READ ) ) {

		EclRegisterCaptionChange ( "pcforce_readhash", md2hash );
		button_assignbitmap ( "pcforce_readpass", "software/redlight.png" );

	}

	if ( strcmp ( readhash->caption, "Logging in..." ) == 0 && !( comp->iTSR & TSR_LOCKDOWN ) ) {

		comp->RunTSR ( TSR_READ );
		comp->LoadTSR ();

	}

	if ( strcmp ( writehash->caption, "Logging in..." ) == 0 && !( comp->iTSR & TSR_LOCKDOWN ) ) {

		comp->RunTSR ( TSR_WRITE );
		comp->LoadTSR ();

	}

	if ( strcmp ( adminhash->caption, "Logging in..." ) == 0 && !( comp->iTSR & TSR_LOCKDOWN ) ) {

		comp->RunTSR ( TSR_ADMIN );
		comp->LoadTSR ();

	}

	if ( strcmp ( roothash->caption, "Logging in..." ) == 0 && !( comp->iTSR & TSR_LOCKDOWN ) ) {

		comp->RunTSR ( TSR_ROOT );
		comp->LoadTSR ();

	}

	if ( ( comp->iTSR & TSR_READ ) && ( firstload || strcmp ( readhash->caption, "Logging in..." ) == 0 ) ) {

		EclRegisterCaptionChange ( "pcforce_readhash", md2 );

		if ( md4 [0] ) {
			EclRegisterCaptionChange ( "pcforce_writehash", md4hash );
			button_assignbitmap ( "pcforce_writepass", "software/redlight.png" );
		}
		else {
			EclRegisterCaptionChange ( "pcforce_writehash", "Unable to retrieve hash." );
			button_assignbitmap ( "pcforce_writepass", "software/greylight.png" );
		}

		if ( md5 [0] ) {
			EclRegisterCaptionChange ( "pcforce_adminhash", md5hash );
			button_assignbitmap ( "pcforce_adminpass", "software/redlight.png" );
		}
		else {
			EclRegisterCaptionChange ( "pcforce_adminhash", "Unable to retrieve hash." );
			button_assignbitmap ( "pcforce_adminpass", "software/greylight.png" );

			if ( !sha1 [0] ) {
				EclRegisterCaptionChange ( "pcforce_roothash", "Unable to retrieve hash." );
				button_assignbitmap ( "pcforce_rootpass", "software/greylight.png" );
			}

		}

		button_assignbitmap ( "pcforce_readpass", "software/greenlight.png" );

	}

	if ( ( comp->iTSR & TSR_WRITE ) && ( firstload || strcmp ( writehash->caption, "Logging in..." ) == 0 ) ) {

		EclRegisterCaptionChange ( "pcforce_writehash", md4 );
		button_assignbitmap ( "pcforce_writepass", "software/greenlight.png" );

	}

	if ( ( comp->iTSR & TSR_ADMIN ) && ( firstload || strcmp ( adminhash->caption, "Logging in..." ) == 0 ) ) {

		if ( sha1 [0] ) {
			EclRegisterCaptionChange ( "pcforce_roothash", sha1hash );
			button_assignbitmap ( "pcforce_rootpass", "software/redlight.png" );
		}
		else {
			EclRegisterCaptionChange ( "pcforce_roothash", "Unable to retrieve hash." );
			button_assignbitmap ( "pcforce_rootpass", "software/greylight.png" );
		}

		EclRegisterCaptionChange ( "pcforce_adminhash", md5 );
		button_assignbitmap ( "pcforce_adminpass", "software/greenlight.png" );

	}

	if ( ( comp->iTSR & TSR_ROOT ) && ( firstload || strcmp ( roothash->caption, "Logging in..." ) == 0 ) ) {

		EclRegisterCaptionChange ( "pcforce_roothash", sha1 );
		button_assignbitmap ( "pcforce_rootpass", "software/greenlight.png" );

	}

	firstload = false;

}

void PcForceInterface::UpdatePageTwo ( bool force )
{

	if ( force ) {

		EclRegisterCaptionChange ( "pcforce_inject_login", "Inject" );
		EclRegisterCaptionChange ( "pcforce_inject_main", "Inject" );
		EclRegisterCaptionChange ( "pcforce_inject_admin", "Inject" );
		EclRegisterCaptionChange ( "pcforce_inject_console", "Inject" );

	}

	VLocation *vl = game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	if ( strcmp ( EclGetButton ( "pcforce_inject_login" )->caption, "Inject" ) == 0 && ( comp->iTSR & TSR_INJECTLOGIN ) )
		EclRegisterCaptionChange ( "pcforce_inject_login", "INJECTED" );

	if ( strcmp ( EclGetButton ( "pcforce_inject_main" )->caption, "Inject" ) == 0 && ( comp->iTSR & TSR_INJECTMAIN ) )
		EclRegisterCaptionChange ( "pcforce_inject_main", "INJECTED" );

	if ( strcmp ( EclGetButton ( "pcforce_inject_admin" )->caption, "Inject" ) == 0 && ( comp->iTSR & TSR_INJECTADMIN ) )
		EclRegisterCaptionChange ( "pcforce_inject_admin", "INJECTED" );

	if ( strcmp ( EclGetButton ( "pcforce_inject_console" )->caption, "Inject" ) == 0 && ( comp->iTSR & TSR_INJECTCONSOLE ) )
		EclRegisterCaptionChange ( "pcforce_inject_console", "INJECTED" );

	// A gateway has screens of its own, and the others lack the place for some

	if ( comp->TYPE & COMPUTER_TYPE_GATEWAY ) {

		if ( ( comp->iTSR & TSR_INJECTLOGIN ) && strcmp ( EclGetButton ( "pcforce_inject_main" )->caption, "Inject" ) == 0 ) {

			EclRegisterCaptionChange ( "pcforce_inject_main", "Already Present" );
			EclRegisterCaptionChange ( "pcforce_inject_admin", "Already Present" );
			EclRegisterCaptionChange ( "pcforce_inject_console", "Already Present" );

		}

	}

	if ( comp->TYPE & ( COMPUTER_TYPE_LIFTER | COMPUTER_TYPE_ACCESSCONTROL ) )
		if ( ( comp->iTSR & TSR_INJECTLOGIN ) && strcmp ( EclGetButton ( "pcforce_inject_main" )->caption, "Inject" ) == 0 )
			EclRegisterCaptionChange ( "pcforce_inject_main", "Hook Not Found" );

	if ( comp->TYPE & ( COMPUTER_TYPE_LIFTER | COMPUTER_TYPE_ACCESSCONTROL ) )
		if ( ( comp->iTSR & TSR_INJECTADMIN ) && strcmp ( EclGetButton ( "pcforce_inject_console" )->caption, "Inject" ) == 0 )
			EclRegisterCaptionChange ( "pcforce_inject_console", "Hook Not Found" );

}
