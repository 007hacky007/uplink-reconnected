#include <time.h>

#include <GL/gl.h>

#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "interface/interface.h"

#include "options/options.h"

#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/note.h"
#include "world/computer/gateway.h"
#include "world/generator/breakin.h"
#include "world/generator/framing.h"

#include "interface/scrollbox.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/admin_interface.h"

#include "mmgr.h"

// ============================================================================

char const *AdminInterface::sysUpgrades [8] = {
	"Map Shows Trace",
	"VDPIN View",
	"Chaos Library",
	"Analyser Link",
	"Z+FS I/O Extension",
	"",
	"",
	"Analysis Enhancement"
};

static int page = 1;							// 1 = memory, 2 = gateways
static int subpage = 1;							// 1 = HUD, 2 = system, 3 = counter measures
static int gatewaysdisplayed = 1;


AdminInterface::AdminInterface ()
{

	lastupdate = 0;

}

AdminInterface::~AdminInterface ()
{
}

void AdminInterface::TitleClick ( EclButton *button )
{

	game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE );

}

void AdminInterface::MiniTitleDraw ( EclButton *button, bool highlighted, bool clicked )
{

	SetColour ( "TitleText" );
	GciDrawText ( button->x + 10, button->y + 10, button->caption, HELVETICA_18 );

}

void AdminInterface::HUDClick ( EclButton *button )
{

	subpage = 1;
	game->GetInterface ()->GetLocalInterface ()->Update ();

}

void AdminInterface::SystemClick ( EclButton *button )
{

	subpage = 2;
	game->GetInterface ()->GetLocalInterface ()->Update ();

}

void AdminInterface::CountersClick ( EclButton *button )
{

	subpage = 3;
	game->GetInterface ()->GetLocalInterface ()->Update ();

}

void AdminInterface::RamClick ( EclButton *button )
{

	page = 1;
	game->GetInterface ()->GetLocalInterface ()->Update ();

}

void AdminInterface::GatewayClick ( EclButton *button )
{

	page = 2;
	game->GetInterface ()->GetLocalInterface ()->Update ();

}

void AdminInterface::LogClick ( EclButton *button )
{

	if ( game->GetWorld ()->GetPlayer ()->IsConnected () ) {
		create_msgbox ( "Error", "Logbank access not permitted while network connection is active." );
		return;
	}

	game->GetInterface ()->GetRemoteInterface ()->SetSecurity ( "Admin", 1 );
	game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 17 );

}

void AdminInterface::ConsoleClick ( EclButton *button )
{

	if ( game->GetWorld ()->GetPlayer ()->IsConnected () ) {
		create_msgbox ( "Error", "Console access not permitted while network connection is active." );
		return;
	}

	game->GetInterface ()->GetRemoteInterface ()->SetSecurity ( "Admin", 1 );
	game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 18 );

}

void AdminInterface::ToggleHUD ( EclButton *button )
{

	int index;
	sscanf ( button->name, "%*s %d", &index );

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

	if ( gateway->HUDActive ( 1 << index ) ) {

		gateway->HUDDeactivate ( 1 << index );
		char const *off = HUDInterface::hudUpgrades [index].buttonFilename_d;
		button_assignbitmaps ( HUDInterface::hudUpgrades [index].buttonName, off, off, off );

	}
	else if ( gateway->HasRamFor ( 1, 1 << index ) ) {

		gateway->HUDActivate ( 1 << index );
		button_assignbitmaps ( HUDInterface::hudUpgrades [index].buttonName, HUDInterface::hudUpgrades [index].buttonFilename,
							   HUDInterface::hudUpgrades [index].buttonFilename_h, HUDInterface::hudUpgrades [index].buttonFilename_c );

	}
	else
		create_msgbox ( "Error", "Not enough RAM to enable HUD plugin" );

	gateway->AdjustRAM ();

	size_t total = gateway->GetRAMSize ();
	size_t system = gateway->SystemRAM ();
	size_t hud = gateway->HudRAM ();

	char values [256];
	UplinkSnprintf ( values, sizeof ( values ), "%i GB\n%i GB\n%i GB\n%i GB\n%i GB\n%i GB\n%lu GB",
					 (int) total, (int) ( total - gateway->usedram ) - (int) ( hud + system ), (int) system, (int) hud, 0, 0, gateway->usedram );
	strcpy ( EclGetButton ( "admin_ramvalues" )->caption, values );

	game->GetInterface ()->GetLocalInterface ()->Update ();

}

void AdminInterface::ToggleSYS ( EclButton *button )
{

	int index;
	sscanf ( button->name, "%*s %d", &index );

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

	if ( gateway->SYSActive ( 1 << ( index - 1 ) ) )
		gateway->SYSDeactivate ( 1 << ( index - 1 ) );

	else if ( gateway->HasRamFor ( 2, 1 << ( index - 1 ) ) )
		gateway->SYSActivate ( 1 << ( index - 1 ) );

	else
		create_msgbox ( "Error", "Not enough RAM to enable kernel extension" );

	gateway->AdjustRAM ();

	size_t total = gateway->GetRAMSize ();
	size_t system = gateway->SystemRAM ();
	size_t hud = gateway->HudRAM ();

	char values [256];
	UplinkSnprintf ( values, sizeof ( values ), "%i GB\n%i GB\n%i GB\n%i GB\n%i GB\n%i GB\n%lu GB",
					 (int) total, (int) ( total - gateway->usedram ) - (int) ( hud + system ), (int) system, (int) hud, 0, 0, gateway->usedram );
	strcpy ( EclGetButton ( "admin_ramvalues" )->caption, values );

	game->GetInterface ()->GetLocalInterface ()->Update ();

}

void AdminInterface::ToggleGatewayUse ( EclButton *button )
{

	int index, use;
	sscanf ( button->name, "%*s %d %d", &use, &index );

	if ( use == 5 && game->GetWorld ()->GetPlayer ()->IsConnected () ) {
		create_msgbox ( "Error", "Cannot change staging system while connection is active." );
		return;
	}

	game->GetWorld ()->GetPlayer ()->ChangeGatewayStatus ( use, index );
	game->GetInterface ()->GetLocalInterface ()->Update ();

	// Another gateway can have other upgrades

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

	for ( int i = 1; i < 8; ++i ) {

		if ( !EclGetButton ( HUDInterface::hudUpgrades [i].buttonName ) ) continue;

		if ( gateway->HUDActive ( 1 << i ) )
			button_assignbitmaps ( HUDInterface::hudUpgrades [i].buttonName, HUDInterface::hudUpgrades [i].buttonFilename,
								   HUDInterface::hudUpgrades [i].buttonFilename_h, HUDInterface::hudUpgrades [i].buttonFilename_c );

		else if ( HUDInterface::GetHUD ()->IsUpgradeVisible ( 1 << i ) ) {
			char const *off = HUDInterface::hudUpgrades [i].buttonFilename_d;
			button_assignbitmaps ( HUDInterface::hudUpgrades [i].buttonName, off, off, off );
		}

	}

}

void AdminInterface::DisplayGateways ( size_t first, size_t end )
{

	for ( size_t i = first; i < end; ++i ) {

		char name [32], namename [32];
		char light1 [32], light2 [32], light3 [32], light4 [32], light5 [32], light6 [32];
		char caption1 [32], caption2 [32], caption3 [32], caption4 [32], caption5 [32], caption6 [32];

		UplinkSnprintf ( name, sizeof ( name ), "admin_gateway %lu", i );
		UplinkSnprintf ( namename, sizeof ( namename ), "admin_gateway_n %lu", i );
		UplinkSnprintf ( light1, sizeof ( light1 ), "admin_gateway_light 1 %lu", i );
		UplinkSnprintf ( light2, sizeof ( light2 ), "admin_gateway_light 2 %lu", i );
		UplinkSnprintf ( light3, sizeof ( light3 ), "admin_gateway_light 3 %lu", i );
		UplinkSnprintf ( light4, sizeof ( light4 ), "admin_gateway_light 4 %lu", i );
		UplinkSnprintf ( light5, sizeof ( light5 ), "admin_gateway_light 5 %lu", i );
		UplinkSnprintf ( light6, sizeof ( light6 ), "admin_gateway_light 6 %lu", i );
		UplinkSnprintf ( caption1, sizeof ( caption1 ), "admin_gateway_caption 1 %lu", i );
		UplinkSnprintf ( caption2, sizeof ( caption2 ), "admin_gateway_caption 2 %lu", i );
		UplinkSnprintf ( caption3, sizeof ( caption3 ), "admin_gateway_caption 3 %lu", i );
		UplinkSnprintf ( caption4, sizeof ( caption4 ), "admin_gateway_caption 4 %lu", i );
		UplinkSnprintf ( caption5, sizeof ( caption5 ), "admin_gateway_caption 5 %lu", i );
		UplinkSnprintf ( caption6, sizeof ( caption6 ), "admin_gateway_caption 6 %lu", i );

		Gateway *gateway = game->GetWorld ()->GetPlayer ()->gateways.get (i);

		EclRegisterButton ( screenw - panelwidth + 10, paneltop + 45 + i * 60, panelwidth - 5, 105, gateway->OutsideIP (), "", name );
		EclRegisterButtonCallbacks ( name, text_draw, NULL, NULL, NULL );
		EclRegisterButton ( screenw - panelwidth + 100, paneltop + 45 + i * 60, panelwidth - 5, 105, gateway->name, "", namename );
		EclRegisterButtonCallbacks ( namename, text_draw, NULL, NULL, NULL );

		EclRegisterButton ( screenw - panelwidth + 25, paneltop + 60 + i * 60, 12, 12, "", "", light1 );
		button_assignbitmap ( light1, "software/greylight.png" );
		EclRegisterButtonCallback ( light1, ToggleGatewayUse );
		EclRegisterButton ( screenw - panelwidth + 30, paneltop + 58 + i * 60, 100, 13, "Status Screens", "", caption1 );
		EclRegisterButtonCallbacks ( caption1, text_draw, ToggleGatewayUse, NULL, NULL );

		EclRegisterButton ( screenw - panelwidth + 125, paneltop + 60 + i * 60, 12, 12, "", "", light2 );
		button_assignbitmap ( light2, "software/greylight.png" );
		EclRegisterButtonCallback ( light2, ToggleGatewayUse );
		EclRegisterButton ( screenw - panelwidth + 130, paneltop + 58 + i * 60, 100, 13, "CPU Power", "", caption2 );
		EclRegisterButtonCallbacks ( caption2, text_draw, ToggleGatewayUse, NULL, NULL );

		EclRegisterButton ( screenw - panelwidth + 25, paneltop + 75 + i * 60, 12, 12, "", "", light3 );
		button_assignbitmap ( light3, "software/greylight.png" );
		EclRegisterButtonCallback ( light3, ToggleGatewayUse );
		EclRegisterButton ( screenw - panelwidth + 30, paneltop + 73 + i * 60, 100, 13, "Next Update", "", caption3 );
		EclRegisterButtonCallbacks ( caption3, text_draw, ToggleGatewayUse, NULL, NULL );

		EclRegisterButton ( screenw - panelwidth + 125, paneltop + 75 + i * 60, 12, 12, "", "", light4 );
		button_assignbitmap ( light4, "software/greylight.png" );
		EclRegisterButtonCallback ( light4, ToggleGatewayUse );
		EclRegisterButton ( screenw - panelwidth + 130, paneltop + 73 + i * 60, 100, 13, "Data Bank", "", caption4 );
		EclRegisterButtonCallbacks ( caption4, text_draw, ToggleGatewayUse, NULL, NULL );

		EclRegisterButton ( screenw - panelwidth + 25, paneltop + 90 + i * 60, 12, 12, "", "", light5 );
		button_assignbitmap ( light5, "software/greylight.png" );
		EclRegisterButtonCallback ( light5, ToggleGatewayUse );
		EclRegisterButton ( screenw - panelwidth + 30, paneltop + 88 + i * 60, 100, 13, "Staging", "", caption5 );
		EclRegisterButtonCallbacks ( caption5, text_draw, ToggleGatewayUse, NULL, NULL );

		EclRegisterButton ( screenw - panelwidth + 125, paneltop + 90 + i * 60, 12, 12, "", "", light6 );
		button_assignbitmap ( light6, "software/greylight.png" );
		EclRegisterButtonCallback ( light6, ToggleGatewayUse );
		EclRegisterButton ( screenw - panelwidth + 130, paneltop + 88 + i * 60, 100, 13, "Development", "", caption6 );
		EclRegisterButtonCallbacks ( caption6, text_draw, ToggleGatewayUse, NULL, NULL );

	}

}

void AdminInterface::CreatePageOne ()
{

	EclRegisterButton ( screenw - panelwidth + 5, paneltop + 25, 80, 20, "Memory Usage", "", "admin_memtitle" );
	EclRegisterButtonCallbacks ( "admin_memtitle", MiniTitleDraw, NULL, NULL, NULL );
	EclRegisterButton ( screenw - panelwidth + 10, paneltop + 45, panelwidth - 5, 105,
						"Total RAM:\nAvailable RAM:\nIn use by Core System:\nHUD:\nSecurity:\nCounter Measures:\nRunning Programs:", "", "admin_ramtitles" );
	EclRegisterButtonCallbacks ( "admin_ramtitles", text_draw, NULL, NULL, NULL );

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

	size_t total = gateway->GetRAMSize ();
	size_t system = gateway->SystemRAM ();
	size_t hud = gateway->HudRAM ();

	char values [256];
	UplinkSnprintf ( values, sizeof ( values ), "%i GB\n%i GB\n%i GB\n%i GB\n%i GB\n%i GB\n%lu GB",
					 (int) total, (int) ( total - gateway->usedram ) - (int) ( hud + system ), (int) system, (int) hud, 0, 0, gateway->usedram );
	EclRegisterButton ( screenw - 80, paneltop + 45, panelwidth - 5, 105, values, "", "admin_ramvalues" );
	EclRegisterButtonCallbacks ( "admin_ramvalues", text_draw, NULL, NULL, NULL );

	if ( subpage == 1 ) CreateSubPageOne ();
	if ( subpage == 2 ) CreateSubPageTwo ();
	if ( subpage == 3 ) CreateSubPageThree ();

	EclRegisterButton ( screenw - panelwidth, paneltop + SY(300) - 40, panelwidth - 7, 15, "Gateway Setup", "Manage your gateways", "admin_gateway" );
	EclRegisterButtonCallback ( "admin_gateway", GatewayClick );
	EclRegisterButton ( screenw - panelwidth + 5, paneltop + SY(300) - 20, ( panelwidth - 10 ) / 2, 15, "Logs", "View the logbank", "admin_logs" );
	EclRegisterButtonCallback ( "admin_logs", LogClick );
	EclRegisterButton ( screenw - panelwidth / 2, paneltop + SY(300) - 20, ( panelwidth - 20 ) / 2, 15, "Console", "View the console", "admin_console" );
	EclRegisterButtonCallback ( "admin_console", ConsoleClick );

}

void AdminInterface::CreateSubPageOne ()
{

	EclRegisterButton ( screenw - panelwidth + 5, paneltop + 160, panelwidth - 5, 105, "Heads Up Display:", "", "admin_huddisabletitle" );
	EclRegisterButtonCallbacks ( "admin_huddisabletitle", MiniTitleDraw, NULL, NULL, NULL );

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	int y = 180;

	for ( size_t i = 1; i < 8; ++i ) {

		char name [32], lightname [32];
		UplinkSnprintf ( name, sizeof ( name ), "admin_disableitems %i", (int) i );
		UplinkSnprintf ( lightname, sizeof ( lightname ), "admin_hudactivelight %i", (int) i );

		if ( gateway->HasHUDUpgrade ( 1 << i ) ) {

			EclRegisterButton ( screenw - panelwidth + 10, paneltop + y, panelwidth - 5, 15, HUDInterface::hudUpgrades [i].name, "", name );
			EclRegisterButtonCallbacks ( name, text_draw, NULL, NULL, NULL );
			EclRegisterButton ( screenw - 50, paneltop + y + 2, 20, 20, "", "", lightname );
			EclRegisterButtonCallback ( lightname, ToggleHUD );
			button_assignbitmap ( lightname, "software/greylight.png" );
			y += 15;

		}

	}

	if ( y == 180 ) {

		EclRegisterButton ( screenw - panelwidth + 10, paneltop + 180, panelwidth - 5, 30, "You do not have any HUD extentions capable of being disabled", "", "admin_disableitems 0" );
		EclRegisterButtonCallbacks ( "admin_disableitems 0", text_draw, NULL, NULL, NULL );

	}

	EclRegisterButton ( screenw - panelwidth + 5, paneltop + SY(300) - 60, ( panelwidth - 10 ) / 2, 15, "System", "", "admin_systembutton" );
	EclRegisterButtonCallback ( "admin_systembutton", SystemClick );
	EclRegisterButton ( screenw - panelwidth / 2, paneltop + SY(300) - 60, ( panelwidth - 20 ) / 2, 15, "Counter Measures", "", "admin_counterbutton" );
	EclRegisterButtonCallback ( "admin_counterbutton", CountersClick );

}

void AdminInterface::CreateSubPageTwo ()
{

	EclRegisterButton ( screenw - panelwidth + 5, paneltop + 160, panelwidth - 5, 105, "Kernel Extentions:", "", "admin_sysdisabletitle" );
	EclRegisterButtonCallbacks ( "admin_sysdisabletitle", MiniTitleDraw, NULL, NULL, NULL );

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	int y = 180;

	for ( size_t i = 0; i < 8; ++i ) {

		char name [32], lightname [32];
		UplinkSnprintf ( name, sizeof ( name ), "admin_disableitems %i", (int) i );
		UplinkSnprintf ( lightname, sizeof ( lightname ), "admin_sysactivelight %i", (int) i + 1 );

		if ( gateway->HasSYSUpgrade ( 1 << i ) && sysUpgrades [i][0] != '\0' ) {

			EclRegisterButton ( screenw - panelwidth + 10, paneltop + y, panelwidth - 5, 15, sysUpgrades [i], "", name );
			EclRegisterButtonCallbacks ( name, text_draw, NULL, NULL, NULL );
			EclRegisterButton ( screenw - 50, paneltop + y + 2, 20, 20, "", "", lightname );
			EclRegisterButtonCallback ( lightname, ToggleSYS );
			button_assignbitmap ( lightname, "software/greylight.png" );
			y += 15;

		}

	}

	if ( y == 180 ) {

		EclRegisterButton ( screenw - panelwidth + 10, paneltop + 180, panelwidth - 5, 15, "You do not have any kernel extentions installed", "", "admin_disableitems 0" );
		EclRegisterButtonCallbacks ( "admin_disableitems 0", text_draw, NULL, NULL, NULL );

	}

	EclRegisterButton ( screenw - panelwidth + 5, paneltop + SY(300) - 60, ( panelwidth - 10 ) / 2, 15, "HUD", "", "admin_hudbutton" );
	EclRegisterButtonCallback ( "admin_hudbutton", HUDClick );
	EclRegisterButton ( screenw - panelwidth / 2, paneltop + SY(300) - 60, ( panelwidth - 20 ) / 2, 15, "Counter Measures", "", "admin_counterbutton" );
	EclRegisterButtonCallback ( "admin_counterbutton", CountersClick );

}

void AdminInterface::CreateSubPageThree ()
{

	EclRegisterButton ( screenw - panelwidth + 5, paneltop + 160, panelwidth - 5, 105, "Counter Measures:", "", "admin_counterdisabletitle" );
	EclRegisterButtonCallbacks ( "admin_counterdisabletitle", MiniTitleDraw, NULL, NULL, NULL );

	// What PC Secure and the Record Monitor do at the moment

	BreakIn const &breakin = game->GetWorld ()->plotgenerator.breakin;
	static char const *const KINDS [] = { "Firewall", "Vault", "Trace Back", "Decoy files", "Record Monitor" };
	bool const active [] = {
		BreakIn::Version ( "PC_Firewall" ) > 0 && breakin.IsOn ( true ),
		BreakIn::VaultSize () > 0,
		BreakIn::Version ( "PC_TraceBack" ) > 0 && breakin.IsOn ( false ),
		BreakIn::NumDecoys () > 0,
		game->GetWorld ()->plotgenerator.framing.Watching ()
	};
	std::string text;
	bool any = false;
	for ( int i = 0; i < 5; ++i ) {
		text += std::string ( i ? "\n" : "" ) + KINDS [i] + ": " + ( active [i] ? "active" : "off" );
		any = any || active [i];
	}
	if ( !any ) text = "Nothing protects this gateway.";
	EclRegisterButton ( screenw - panelwidth + 10, paneltop + 180, panelwidth - 5, 80, text.c_str (), "", "admin_counter" );
	EclRegisterButtonCallbacks ( "admin_counter", text_draw, NULL, NULL, NULL );

	EclRegisterButton ( screenw - panelwidth + 5, paneltop + SY(300) - 60, ( panelwidth - 10 ) / 2, 15, "HUD", "", "admin_hudbutton" );
	EclRegisterButtonCallback ( "admin_hudbutton", HUDClick );
	EclRegisterButton ( screenw - panelwidth / 2, paneltop + SY(300) - 60, ( panelwidth - 20 ) / 2, 15, "System", "", "admin_systembutton" );
	EclRegisterButtonCallback ( "admin_systembutton", SystemClick );

}

void AdminInterface::CreatePageTwo ()
{

	EclRegisterButton ( screenw - panelwidth + 5, paneltop + 25, 80, 20, "Gateway Management", "", "admin_gatetitle" );
	EclRegisterButtonCallbacks ( "admin_gatetitle", MiniTitleDraw, NULL, NULL, NULL );

	gatewaysdisplayed = (int) game->GetWorld ()->GetPlayer ()->gateways.size ();
	DisplayGateways ( 0, gatewaysdisplayed );

	EclRegisterButton ( screenw - panelwidth, paneltop + SY(300) - 40, panelwidth - 7, 15, "RAM Management", "Manage your gateways", "admin_ram" );
	EclRegisterButtonCallback ( "admin_ram", RamClick );
	EclRegisterButton ( screenw - panelwidth + 5, paneltop + SY(300) - 20, ( panelwidth - 10 ) / 2, 15, "Logs", "View the logbank", "admin_logs" );
	EclRegisterButtonCallback ( "admin_logs", LogClick );
	EclRegisterButton ( screenw - panelwidth / 2, paneltop + SY(300) - 20, ( panelwidth - 20 ) / 2, 15, "Console", "View the console", "admin_console" );
	EclRegisterButtonCallback ( "admin_console", ConsoleClick );

}

void AdminInterface::RemoveSubPageOne ()
{

	EclRemoveButton ( "admin_huddisabletitle" );

	for ( int i = 1; i < 8; ++i ) {

		char name [32], lightname [32];
		UplinkSnprintf ( name, sizeof ( name ), "admin_disableitems %i", i );
		UplinkSnprintf ( lightname, sizeof ( lightname ), "admin_hudactivelight %i", i );
		EclRemoveButton ( name );
		EclRemoveButton ( lightname );

	}

	EclRemoveButton ( "admin_disableitems 0" );
	EclRemoveButton ( "admin_systembutton" );
	EclRemoveButton ( "admin_counterbutton" );

}

void AdminInterface::RemoveSubPageTwo ()
{

	EclRemoveButton ( "admin_sysdisabletitle" );

	for ( int i = 1; i < 9; ++i ) {

		char name [32], lightname [32];
		UplinkSnprintf ( name, sizeof ( name ), "admin_disableitems %i", i );
		UplinkSnprintf ( lightname, sizeof ( lightname ), "admin_sysactivelight %i", i );
		EclRemoveButton ( name );
		EclRemoveButton ( lightname );

	}

	EclRemoveButton ( "admin_disableitems 0" );
	EclRemoveButton ( "admin_hudbutton" );
	EclRemoveButton ( "admin_counterbutton" );

}

void AdminInterface::RemoveSubPageThree ()
{

	EclRemoveButton ( "admin_counterdisabletitle" );
	EclRemoveButton ( "admin_counter" );
	EclRemoveButton ( "admin_hudbutton" );
	EclRemoveButton ( "admin_systembutton" );

}

void AdminInterface::RemovePageOne ()
{

	EclRemoveButton ( "admin_memtitle" );
	EclRemoveButton ( "admin_ramtitles" );
	EclRemoveButton ( "admin_ramvalues" );

	if ( EclGetButton ( "admin_huddisabletitle" ) ) RemoveSubPageOne ();
	else if ( EclGetButton ( "admin_sysdisabletitle" ) ) RemoveSubPageTwo ();
	else if ( EclGetButton ( "admin_counterdisabletitle" ) ) RemoveSubPageThree ();

	EclRemoveButton ( "admin_gateway" );
	EclRemoveButton ( "admin_logs" );
	EclRemoveButton ( "admin_console" );

}

void AdminInterface::RemovePageTwo ()
{

	EclRemoveButton ( "admin_gatetitle" );

	for ( size_t i = 0; i < (size_t) gatewaysdisplayed; ++i ) {

		char name [32], namename [32], light [32], caption [32];
		UplinkSnprintf ( name, sizeof ( name ), "admin_gateway %lu", i );
		UplinkSnprintf ( namename, sizeof ( namename ), "admin_gateway_n %lu", i );

		for ( int j = 1; j < 7; ++j ) {
			UplinkSnprintf ( light, sizeof ( light ), "admin_gateway_light %i %lu", j, i );
			UplinkSnprintf ( caption, sizeof ( caption ), "admin_gateway_caption %i %lu", j, i );
			EclRemoveButton ( light );
			EclRemoveButton ( caption );
		}

		EclRemoveButton ( name );
		EclRemoveButton ( namename );

	}

	EclRemoveButton ( "admin_ram" );
	EclRemoveButton ( "admin_logs" );
	EclRemoveButton ( "admin_console" );

}

void AdminInterface::UpdateSubPageOne ()
{

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

	for ( int i = 1; i < 8; ++i ) {

		char lightname [32];
		UplinkSnprintf ( lightname, sizeof ( lightname ), "admin_hudactivelight %i", i );

		if ( EclGetButton ( lightname ) && gateway->HasHUDUpgrade ( 1 << i ) )
			button_assignbitmap ( lightname, gateway->HUDActive ( 1 << i ) ? "software/greenlight.png" : "software/redlight.png" );

	}

}

void AdminInterface::UpdateSubPageTwo ()
{

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

	for ( int i = 0; i < 9; ++i ) {

		char lightname [32];
		UplinkSnprintf ( lightname, sizeof ( lightname ), "admin_sysactivelight %i", i );

		if ( EclGetButton ( lightname ) && gateway->HasSYSUpgrade ( 1 << ( i - 1 ) ) )
			button_assignbitmap ( lightname, gateway->SYSActive ( 1 << ( i - 1 ) ) ? "software/greenlight.png" : "software/redlight.png" );

	}

}

void AdminInterface::UpdatePageOne ()
{

	if ( EclGetButton ( "admin_huddisabletitle" ) ) UpdateSubPageOne ();
	else if ( EclGetButton ( "admin_sysdisabletitle" ) ) UpdateSubPageTwo ();

}

void AdminInterface::UpdatePageTwo ()
{

	int numgateways = (int) game->GetWorld ()->GetPlayer ()->gateways.size ();

	if ( numgateways > gatewaysdisplayed )
		DisplayGateways ( gatewaysdisplayed, numgateways );

	else if ( numgateways < gatewaysdisplayed ) {

		int surplus = gatewaysdisplayed - numgateways;

		for ( size_t j = 0; j <= (size_t) surplus; ++j ) {

			size_t i = gatewaysdisplayed - j;
			char name [32], namename [32], light [32], caption [32];
			UplinkSnprintf ( name, sizeof ( name ), "admin_gateway %lu", (size_t) i );
			UplinkSnprintf ( namename, sizeof ( namename ), "admin_gateway_n %lu", (size_t) i );

			for ( int k = 1; k < 7; ++k ) {
				UplinkSnprintf ( light, sizeof ( light ), "admin_gateway_light %i %lu", k, (size_t) i );
				UplinkSnprintf ( caption, sizeof ( caption ), "admin_gateway_caption %i %lu", k, (size_t) i );
				EclRemoveButton ( light );
				EclRemoveButton ( caption );
			}

			EclRemoveButton ( name );
			EclRemoveButton ( namename );

		}

	}

	gatewaysdisplayed = numgateways;

	// The last use only exists with the compiler

	bool compiler = false;

	for ( int i = 0; i < numgateways; ++i )
		if ( game->GetWorld ()->GetPlayer ()->gateways.get (i)->HasHUDUpgrade ( HUDUPGRADE_CPPCLIENT ) ) compiler = true;

	for ( size_t i = 0; i < (size_t) numgateways; ++i ) {

		for ( size_t j = 1; j < 7; ++j ) {

			if ( j == 6 && !compiler ) continue;

			char light [32];
			UplinkSnprintf ( light, sizeof ( light ), "admin_gateway_light %lu %lu", j, i );

			if ( game->GetWorld ()->GetPlayer ()->gateways.get (i)->status & ( 1 << ( j - 1 ) ) )
				button_assignbitmap ( light, "software/greenlight.png" );
			else
				button_assignbitmap ( light, "software/redlight.png" );

		}

	}

}

void AdminInterface::Create ()
{

	if ( !IsVisible () ) {

		LocalInterfaceScreen::Create ();

		EclRegisterButton ( screenw - panelwidth, paneltop + 3, panelwidth - 7, 15, "ADMINISTRATION", "Remove the status screen", "admin_title" );
		EclRegisterButtonCallback ( "admin_title", TitleClick );

		if ( page == 1 ) CreatePageOne ();
		if ( page == 2 ) CreatePageTwo ();

	}

}

void AdminInterface::Remove ()
{

	if ( IsVisible () ) {

		LocalInterfaceScreen::Remove ();
		EclRemoveButton ( "admin_title" );

		if ( page == 1 ) RemovePageOne ();
		if ( page == 2 ) RemovePageTwo ();

	}

}

void AdminInterface::Update ()
{

	if ( time ( NULL ) > lastupdate + 1 ) {

		Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

		size_t total = gateway->GetRAMSize ();
		size_t system = gateway->SystemRAM ();
		size_t hud = gateway->HudRAM ();

		char values [256];
		UplinkSnprintf ( values, sizeof ( values ), "%i GB\n%i GB\n%i GB\n%i GB\n%i GB\n%i GB\n%lu GB",
						 (int) total, (int) ( total - gateway->usedram ) - (int) ( hud + system ), (int) system, (int) hud, 0, 0, gateway->usedram );

		if ( EclGetButton ( "admin_ramvalues" ) )
			strcpy ( EclGetButton ( "admin_ramvalues" )->caption, values );

		lastupdate = time ( NULL );

	}

	if ( !EclGetButton ( "admin_memtitle" ) && page == 1 ) {
		RemovePageTwo ();
		CreatePageOne ();
	}

	if ( !EclGetButton ( "admin_gatetitle" ) && page == 2 ) {
		RemovePageOne ();
		CreatePageTwo ();
	}

	if ( page == 1 ) {

		if ( !EclGetButton ( "admin_huddisabletitle" ) && subpage == 1 ) {
			RemoveSubPageTwo ();
			RemoveSubPageThree ();
			CreateSubPageOne ();
		}
		else if ( !EclGetButton ( "admin_sysdisabletitle" ) && subpage == 2 ) {
			RemoveSubPageOne ();
			RemoveSubPageThree ();
			CreateSubPageTwo ();
		}
		else if ( !EclGetButton ( "admin_counterdisabletitle" ) && subpage == 3 ) {
			RemoveSubPageOne ();
			RemoveSubPageTwo ();
			CreateSubPageThree ();
		}

	}

	if ( EclGetButton ( "admin_memtitle" ) ) UpdatePageOne ();
	if ( EclGetButton ( "admin_gatetitle" ) ) UpdatePageTwo ();

}

bool AdminInterface::IsVisible () const
{

	return ( EclGetButton ( "admin_title" ) != NULL );

}

int AdminInterface::ScreenID () const
{

	return SCREEN_ADMIN;

}
