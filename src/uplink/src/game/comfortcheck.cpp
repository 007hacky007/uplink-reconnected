/*

  Comfort check

	What a test build tells about the repairs and shortcuts of version 1.5.
	Builds for players leave it out

  */

#ifndef MOD_PORT

#include <unistd.h>
#include <math.h>
#include <algorithm>
#include <sstream>

#include <GL/gl.h>

#include "stdafx.h"

#include "eclipse.h"

#include "app/opengl_interface.h"

#include "interface/localinterface/localinterfacescreen.h"
#include "interface/localinterface/worldmap/rectangle.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl.h"

#include "interface/contextmenu.h"
#include "interface/scrollbox.h"

#define protected public
#include "world/computer/gateway.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/lan_interface.h"
#include "interface/localinterface/worldmap/worldmap_layout.h"
#include "world/computer/lanmonitor.h"
#include "world/darwinia.h"
#include "world/scheduler/eventscheduler.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/plotgenerator.h"
#include "interface/localinterface/connection_interface.h"
#include "interface/localinterface/worldmap/worldmap_interface.h"
#include "world/connection.h"
#include "world/generator/missiongenerator.h"
#undef protected

#include "game/checktools.h"
#include "game/data/satellitedata.h"

#include "world/company/sale.h"
#include "world/computer/computerhardware.h"

#define protected public
#include "interface/remoteinterface/contactscreen_interface.h"
#include "interface/remoteinterface/dishcities.h"
#include "interface/taskmanager/voiceanalyser.h"
#include "game/activetime.h"
#include "interface/remoteinterface/gatewayselectscreen_interface.h"
#include "interface/remoteinterface/hwsalesscreen_interface.h"
#include "interface/remoteinterface/sharesviewscreen_interface.h"
#include "interface/remoteinterface/stationscreen_interface.h"
#include "interface/remoteinterface/swsalesscreen_interface.h"
#include "world/generator/satellites.h"
#undef protected
#include "world/generator/newsgenerator.h"
#include "world/generator/consequencegenerator.h"
#include "world/scheduler/eventscheduler.h"
#include "world/darwinia.h"
#include "mainmenu/disavowed_interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/taskmanager/uplinktask.h"
#include "world/computer/computerscreen/bbsscreen.h"
#include "world/computer/computerscreen/logscreen.h"


// ============================================================================
// What all steps have in common


static RemoteInterface *Remote ()
{

	return game->GetInterface ()->GetRemoteInterface ();

}

static Satellites &Sats ()
{

	return game->GetWorld ()->plotgenerator.satellites;

}

static void Press ( char const *name )
{

	EclButton *button = EclGetButton ( name );
	if ( button ) button->MouseUp ();
	else printf ( "Driver: check comfort no button %s\n", name );

}

// Texts are typed letter by letter

static std::string Typed ( char const *name )
{

	std::string text;
	for ( int still = 0, i = 0; still < 15 && i < 1500; ++i ) {
		usleep ( 20000 );
		EclUpdateAllAnimations ();
		EclButton *button = EclGetButton ( name );
		std::string const now = button ? button->caption : "";
		still = now == text ? still + 1 : 0;
		text = now;
	}
	return OneLine ( text );

}

// The first screen of this kind

static bool ShowScreen ( Computer *comp, int type, int security )
{

	if ( !comp ) return false;
	Go ( comp->ip );
	Remote ()->SetSecurity ( "neo", security );
	for ( size_t i = 0; i < comp->screens.size (); ++i ) {
		ComputerScreen *screen = comp->screens.valid (i) ? comp->screens.get (i) : NULL;
		if ( !screen || screen->GetOBJECTID () != OID_GENERICSCREEN || ( (GenericScreen *) screen )->SCREEN_TYPE != type ) continue;
		Remote ()->RunScreen ( (int) i, comp );
		return true;
	}
	return false;

}

// ============================================================================
// Which account pays


static BankAccount *AccountOf ( size_t index )
{

	char ip [SIZE_VLOCATION_IP], number [16];
	sscanf ( Me ()->accounts.get ( index ), "%23s %15s", ip, number );
	return BankAccount::GetAccount ( ip, number );

}

static BankComputer *OtherBank ()
{

	BankComputer *found = NULL;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size () && !found; ++i )
		if ( all->valid (i) && all->get (i)->GetOBJECTID () == OID_BANKCOMPUTER && strcmp ( all->get (i)->companyname, "Uplink" ) != 0 ) found = (BankComputer *) all->get (i);
	delete all;
	return found;

}

static void Accounts ( std::vector <int> const &balances )				// The first one is the current one
{

	while ( Me ()->accounts.size () > balances.size () ) Me ()->RemoveAccount ( Me ()->accounts.size () - 1 );
	while ( Me ()->accounts.size () < balances.size () ) Me ()->CreateNewAccount ( OtherBank (), Me ()->name, "test", 0, 0 );
	for ( size_t i = 0; i < balances.size (); ++i ) AccountOf ( i )->SetBalance ( balances [i], 0 );
	Me ()->SetCurrentAccount ( 0 );

}

static int Fines ()
{

	int count = 0;
	for ( size_t i = 0; i < Me ()->missions.size (); ++i ) count += Me ()->missions.get (i)->TYPE == MISSION_PAYFINE;
	return count;

}

// Tries to buy this thing by its own button, and returns what the game says

static std::string TryToBuy ( std::string const &what, std::string const &money )
{

	std::string answer;
	Computer *services = game->GetWorld ()->GetComputer ( NAME_UPLINKINTERNALSERVICES );
	if ( what == "software" ) {
		ShowScreen ( services, SCREEN_SWSALESSCREEN, 1 );
		CompanyUplink *shop = Uplink ();
		for ( int i = 0; shop->GetSWUpgrade (i); ++i ) if ( strcmp ( shop->GetSWUpgrade (i)->title, "Trace_Tracker" ) == 0 ) SWSalesScreenInterface::currentselect = i;
		SWSalesScreenInterface::currentversion = 2;
		SWSalesScreenInterface::AcceptClick ( NULL );
		answer = Typed ( "swsales_details" );
	}
	else if ( what == "hardware" ) {
		Me ()->GetGateway ( GATEWAYSTATUS_PURCHASES )->curgatewaydef->SetMaxUpgrades ( 3 );
		ShowScreen ( services, SCREEN_HWSALESSCREEN, 1 );
		HWSalesScreenInterface *shop = (HWSalesScreenInterface *) Remote ()->GetInterfaceScreen ();
		shop->RemoveMenu ();
		shop->SetHWType ( GATEWAYUPGRADETYPE_UPGRADE );
		shop->CreateSalesMenu ( shop->GetComputerScreen () );
		for ( size_t i = 0; i < shop->items.size (); ++i ) if ( strcmp ( shop->items.get (i)->title, "Microwave Receiver" ) == 0 ) HWSalesScreenInterface::currentselect = (int) i;
		HWSalesScreenInterface::AcceptClick ( NULL );
		answer = Typed ( "hwsales_details" );
	}
	else if ( what == "gateway" || what == "refund" ) {
		ShowScreen ( services, what == "refund" ? SCREEN_CHANGEGATEWAY : SCREEN_GATEWAYSELECT, 1 );
		GatewaySelectScreenInterface *shop = (GatewaySelectScreenInterface *) Remote ()->GetInterfaceScreen ();
		if ( what == "refund" ) Me ()->GetGateway ( GATEWAYSTATUS_PURCHASES )->curgatewaydef = game->GetWorld ()->GetGatewayDef ( (int) game->GetWorld ()->gatewaydefs.size () - 1 );
		shop->ShowGateway ( what == "refund" ? 0 : 1 );
		GatewaySelectScreenInterface::BuyClick ( EclGetButton ( "changegateway_buy" ) );
		if ( what == "refund" && !EclGetButton ( "msgbox_text" ) ) GatewaySelectScreenInterface::BuyConfirmClick ( NULL );
	}
	else if ( what == "exchange" ) {
		ShowScreen ( services, SCREEN_CHANGEGATEWAY, 1 );
		GatewaySelectScreenInterface *shop = (GatewaySelectScreenInterface *) Remote ()->GetInterfaceScreen ();
		shop->ShowGateway ( 1 );
		GatewaySelectScreenInterface::BuyClick ( EclGetButton ( "changegateway_buy" ) );
		if ( money == "late" ) Me ()->SetCurrentAccount ( 1 );
		if ( !EclGetButton ( "msgbox_text" ) ) GatewaySelectScreenInterface::BuyConfirmClick ( NULL );
	}
	else if ( what == "newdish" ) {
		Me ()->GetGateway ( GATEWAYSTATUS_PURCHASES )->curgatewaydef->SetMaxUpgrades ( 3 );
		ShowScreen ( services, SCREEN_HWSALESSCREEN, 1 );
		HWSalesScreenInterface *shop = (HWSalesScreenInterface *) Remote ()->GetInterfaceScreen ();
		shop->RemoveMenu ();
		shop->SetHWType ( GATEWAYUPGRADETYPE_UPGRADE );
		shop->CreateSalesMenu ( shop->GetComputerScreen () );
		for ( size_t i = 0; i < shop->items.size (); ++i ) if ( strcmp ( shop->items.get (i)->title, TRACKING_DISH ) == 0 ) HWSalesScreenInterface::currentselect = (int) i;
		HWSalesScreenInterface::AcceptClick ( NULL );
		if ( money == "late" ) Me ()->SetCurrentAccount ( 1 );
		if ( EclGetButton ( "dish_city 3" ) ) DishCities::RowClick ( EclGetButton ( "dish_city 3" ) );
		else answer = "no list of cities";
	}
	else if ( what == "station" ) {
		ShowScreen ( At ( Sats ().stations [0].c_str () ), SCREEN_STATIONSCREEN, 1 );
		StationScreenInterface *page = (StationScreenInterface *) Remote ()->GetInterfaceScreen ();
		int row = 0;
		while ( row + 1 < (int) page->passes.size () && Sats ().FindRent ( 0, page->passes [row].slot, ( page->passes [row].start + page->passes [row].end ) / 2 ) ) ++row;
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "station_rent %d", row );
		StationScreenInterface::RentClick ( EclGetButton ( name ) );
		if ( money == "enough" ) remove_msgbox ();							// Says when the pass begins
	}
	else if ( what == "dish" ) {
		Gateway *box = Me ()->GetGateway ( GATEWAYSTATUS_PURCHASES );
		box->curgatewaydef->SetMaxUpgrades ( 3 );
		if ( !box->IsHWInstalled ( TRACKING_DISH ) ) box->GiveHardware ( TRACKING_DISH );
		Sats ().PlaceDish ( 1 );
		Sats ().dishready = 0;
		ShowScreen ( services, SCREEN_HWSALESSCREEN, 1 );
		HWSalesScreenInterface *shop = (HWSalesScreenInterface *) Remote ()->GetInterfaceScreen ();
		shop->RemoveMenu ();
		shop->SetHWType ( GATEWAYUPGRADETYPE_UPGRADE );
		shop->CreateSalesMenu ( shop->GetComputerScreen () );
		DishCities::Show ( NULL );
		DishCities::RowClick ( EclGetButton ( "dish_city 3" ) );
		if ( money == "enough" ) remove_msgbox ();							// Says where it will stand
	}
	else {
		ShowScreen ( At ( IP_STOCKMARKETSYSTEM ), SCREEN_SHARESVIEWSCREEN, 3 );
		SharesViewScreenInterface *page = (SharesViewScreenInterface *) Remote ()->GetInterfaceScreen ();
		page->SetCompanyName ( Companies () [0]->name );
		Press ( "sharesviewscreen_buy" );
	}
	if ( EclGetButton ( "msgbox_text" ) ) {
		answer = Typed ( "msgbox_text" );
		remove_msgbox ();
	}
	Leave ();
	return answer;

}

static void Pay ( std::string const &what, std::string const &money )
{

	std::vector <int> balances;
	if ( money == "split" ) { balances.push_back ( 100 ); balances.push_back ( 50000 ); }
	else if ( money == "parts" ) { balances.push_back ( 250 ); balances.push_back ( 250 ); balances.push_back ( 250 ); }
	else if ( money == "enough" ) { balances.push_back ( 60000 ); balances.push_back ( 70 ); }
	else if ( money == "debt" ) balances.push_back ( -500 );
	else if ( money == "late" ) { balances.push_back ( 60000 ); balances.push_back ( 70 ); }		// The second one becomes the current one on the way
	Accounts ( balances );
	if ( what == "refund" ) AccountOf ( 0 )->SetBalance ( 0, 0 );
	int const fines = Fines ();
	std::string const answer = TryToBuy ( what, money );
	printf ( "Driver: check comfort pay %s %s: [", what.c_str (), money.c_str () );
	for ( size_t i = 0; i < balances.size (); ++i ) printf ( i ? " %d" : "%d", AccountOf ( i )->balance - ( what == "refund" ? 0 : balances [i] ) );
	printf ( "], fines %d, says %s\n", Fines () - fines, answer.c_str () );
	if ( balances.empty () ) Accounts ( std::vector <int> ( 1, 3000 ) );

}

static void Notes ( std::string const &step )
{

	if ( step == "draft" ) {								// The notepad throws it away when it closes, so it must not wait for the other thread
		SaveNow ();
		Note *note = new Note ();
		note->SetTitle ( "Draft" );
		note->SetBody ( "text" );
		note->SetDate ( &(game->GetWorld ()->date) );
		bool const waits = !app->sync.isReady ( app->savegameid );
		SaveNow ();
		delete note;
		printf ( "Driver: check comfort note draft %s\n", waits ? "waits to be saved" : "belongs to nobody" );
		return;
	}
	if ( step == "write" ) {
		Note *note = new Note ();
		note->SetTitle ( "Shopping" );
		note->SetBody ( "old" );
		Me ()->GiveNote ( note );
		SaveNow ();
		note->SetBody ( "new" );
		SaveNow ();
	}
	printf ( "Driver: check comfort note %s %s\n", step.c_str (), Me ()->notes.size () ? Me ()->notes.get ( Me ()->notes.size () - 1 )->GetBody () : "none" );

}

// ============================================================================
// Jobs, news and routes


static void Banks ()
{

	int made = 0, same = 0;
	for ( int i = 0; i < 4000 && made < 200; ++i ) {
		Mission *mission = MissionGenerator::GenerateMission ( MISSION_CHANGEACCOUNT );
		if ( !mission ) continue;
		char from [SIZE_VLOCATION_IP], to [SIZE_VLOCATION_IP];
		sscanf ( mission->completionA, "%23s", from );
		sscanf ( mission->completionB, "%23s", to );
		++made;
		same += strcmp ( from, to ) == 0;
		Uplink ()->RemoveMission ( Uplink ()->missions.find ( mission ) );
		mission->Deleteme ( true );
	}
	printf ( "Driver: check comfort banks %d jobs, %d with the same bank\n", made, same );

}

// Which of these answers does the client of a job about an account accept?

static void Answers ( std::string const &field, int actual )
{

	char number [16], longer [32], unit [32], sentence [64], after [32];
	UplinkSnprintf ( number, sizeof ( number ), "%d", actual );
	UplinkSnprintf ( longer, sizeof ( longer ), "I found 1%dc", actual );
	UplinkSnprintf ( after, sizeof ( after ), "I found %d5c", actual );
	UplinkSnprintf ( unit, sizeof ( unit ), "%dc", actual );
	UplinkSnprintf ( sentence, sizeof ( sentence ), "I looked at 7 of them, 3%d is wrong. It is %dc.", actual, actual );
	char const *const bodies [] = { "I found 10500c", longer, after, "nothing", number, unit, sentence };
	Accounts ( std::vector <int> ( 1, 3000 ) );
	AccountOf ( 0 )->SetBalance ( field == "Balance" ? actual : 77, field == "Loan" ? actual : 77 );
	char ip [SIZE_VLOCATION_IP], account [16];
	sscanf ( Me ()->accounts.get (0), "%23s %15s", ip, account );

	printf ( "Driver: check comfort answers %s %d:", field.c_str (), actual );
	for ( int i = 0; i < 7; ++i ) {
		Mission *mission = TestMission ( Companies () [0], MISSION_FINDDATA );
		mission->SetCompletion ( ip, account, field.c_str (), NULL, NULL );
		mission->SetPayment ( 0, 0 );
		Message *mail = new Message ();
		mail->SetTo ( mission->contact );
		mail->SetFrom ( "PLAYER" );
		mail->SetSubject ( "Test" );
		mail->SetBody ( bodies [i] );
		printf ( " %s", MissionGenerator::IsMissionComplete_FindFinancial ( mission, Me (), mail ) ? "yes" : "no" );
		mail->Deleteme ( true );
		mission->Deleteme ( true );
	}
	printf ( "\n" );

}

static Computer *WithBackup ()
{

	std::vector <Computer *> const servers = Servers ();
	for ( size_t i = 0; i < servers.size (); ++i ) if ( At ( servers [i]->gatewayip ) && servers [i]->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE ) return servers [i];
	return NULL;

}

static void Upload ( Computer *comp, char const *title )					// As the File Copier does
{

	Data *file = new Data ();
	file->SetTitle ( title );
	file->SetDetails ( DATATYPE_DATA, 1 );
	Go ( comp->ip );
	FileCopier::Store ( file, &comp->databank, (int) comp->databank.FindValidPlacement ( file ) );
	Leave ();

}

// The server is destroyed, its files are gone.  What do the news and the client say?

static void Backup ( std::string const &state, bool job )
{

	Computer *comp = WithBackup (), *backup = At ( comp->gatewayip );
	comp->security.RemoveAllSystems ();
	backup->security.RemoveAllSystems ();
	while ( Uplink ()->news.size () ) Uplink ()->DeleteNews ( 0 );

	generateRandomData ( comp );
	if ( state == "emptied" || state == "mine" || state == "shrunk" || state == "both" ) backup->databank.Format ();
	if ( state == "never" || state == "unseen" ) backup->databank.Forget ();	// Nobody has looked at them yet
	if ( state == "unseen" ) backup->databank.Format ();						// Wiped over the console of PC Force
	if ( state == "mine" || state == "shrunk" || state == "both" ) Upload ( backup, "mine.dat" );
	if ( state == "both" ) backup->databank.insert ( NewFile ( comp ) );
	if ( state == "shrunk" ) {
		TaskManager *tasks = game->GetInterface ()->GetTaskManager ();
		Data *file = backup->databank.get ( "mine.dat" );
		file->SetSize ( 4 );
		Go ( backup->ip );
		tasks->RunSoftware ( "Compressor", 1.0f );
		UplinkTask *task = Task ( "Compressor" );
		task->SetTarget ( &backup->databank, "hud_mainmenu", (int) backup->databank.GetMemoryIndex ( 0 ) );
		for ( int i = 0; i < 400 && Task ( "Compressor" ); ++i ) task->Tick ( 5 );
		SvbRemoveTask ( SvbLookupPID ( task ) );
		Leave ();
	}
	comp->databank.Format ();

	Mission *mission = NULL;
	if ( job ) {
		mission = TestMission ( Companies () [0], MISSION_DESTROYFILE );
		mission->SetCompletion ( comp->ip, "ALL", NULL, NULL, NULL );
		Me ()->GiveMission ( mission );
	}
	comp->SetIsRunning ( false );
	comp->CheckForSecurityBreaches ();
	News *news = Uplink ()->news.size () ? Uplink ()->news.get ( 0 ) : NULL;			// The newest comes first
	std::string answer;
	if ( job ) {
		Message *mail = new Message ();
		mail->SetTo ( mission->contact );
		mail->SetFrom ( "PLAYER" );
		mail->SetSubject ( "Done" );
		mail->SetBody ( "Done" );
		answer = MissionGenerator::IsMissionComplete_DestroyFile ( mission, Me (), mail ) ? ", client pays" : ", client refuses";
		mail->Deleteme ( true );
	}
	printf ( "Driver: check comfort backup %s%s: type %d, %s%s, %s\n", state.c_str (), job ? " job" : "", news ? news->NEWSTYPE : -1,
			 news && strstr ( news->GetDetails (), ( std::string ( "from its backup, " ) + backup->name + "," ).c_str () ) ? "names it" : "no name", answer.c_str (), news && strstr ( news->GetDetails (), "via a backup systems" ) ? "old text" : "new text" );

}

static void OldBackup ( std::string const &step )
{

	Computer *comp = WithBackup (), *backup = At ( comp->gatewayip );
	if ( step == "write" ) {
		generateRandomData ( comp );
		backup->databank.Format ();
		Upload ( backup, "mine.dat" );
		SaveNow ();
	}
	int marked = 0;
	for ( size_t i = 0; i < backup->databank.GetDataSize (); ++i ) marked += backup->databank.GetDataFile (i) && backup->databank.GetDataFile (i)->byplayer;
	printf ( "Driver: check comfort oldbackup %s: %d files, %d marked, %s\n", step.c_str (), (int) backup->databank.NumDataFiles (), marked, backup->databank.HasOwnFiles () ? "counts" : "does not count" );

}

static std::string Shown ( Connection const &connection )
{

	std::string text;
	for ( size_t i = 0; i < connection.vlocations.size (); ++i ) text += std::string ( i ? " " : "" ) + connection.vlocations.get (i);
	return text;

}

static void RandomRoutes ( std::string const &target )						// By both buttons, with the same links
{

	Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->GiveSYSUpgrade ( SYSUPGRADE_CHAOSLIB );
	std::vector <Computer *> const servers = Servers ();
	for ( int i = 0; i < 8; ++i ) Me ()->GiveLink ( servers [i]->ip );
	Me ()->GiveLink ( IP_INTERNIC );
	DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) if ( all->valid (i) && strchr ( all->get (i)->ip, '-' ) && all->get (i)->GetComputer () ) { Me ()->GiveLink ( all->get (i)->ip ); break; }
	delete all;
	for ( int i = 0; i < (int) Sats ().satellites.size (); ++i ) if ( Sats ().Comp ( i ) ) { Me ()->GiveLink ( Sats ().satellites [i].ip.c_str () ); break; }
	servers [3]->SetIsRunning ( false );
	LocalInterface *screens = game->GetInterface ()->GetLocalInterface ();
	Connection *connection = Me ()->GetConnection ();

	for ( int way = 0; way < 2; ++way ) {
		connection->Reset ();
		if ( target == "server" ) connection->AddVLocation ( servers [5]->ip );
		if ( target == "internic" ) connection->AddVLocation ( IP_INTERNIC );
		if ( way == 0 ) {
			screens->RunScreen ( SCREEN_CONNECTION );
			ConnectionInterface::BounceRandomClick ( NULL );
			screens->RunScreen ( SCREEN_NONE );
		}
		else {
			WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_LARGE );
			WorldMapInterface::RandomClick ( NULL );
			WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_SMALL );
		}
		printf ( "Driver: check comfort route %s %s: %s\n", target.c_str (), way ? "map" : "manager", Shown ( *connection ).c_str () );
	}
	printf ( "Driver: check comfort route %s known: down %s, target %s, links %d\n", target.c_str (), servers [3]->ip, servers [5]->ip, (int) Me ()->links.size () );
	servers [3]->SetIsRunning ( true );
	connection->Reset ();

}

// ============================================================================
// What ends a career.  SPOILERS


static void NoPolice ()
{

	LList <UplinkEvent *> &events = game->GetWorld ()->scheduler.events;
	for ( size_t i = events.size (); i-- > 0; ) if ( events.valid (i) && events.get (i)->GetOBJECTID () == OID_SEIZEGATEWAYEVENT ) events.remove (i);
	for ( size_t i = Me ()->missions.size (); i-- > 0; ) if ( Me ()->missions.get (i)->TYPE == MISSION_PAYFINE ) Me ()->RemoveMission ( (int) i );

}

static bool Police ()
{

	LList <UplinkEvent *> &events = game->GetWorld ()->scheduler.events;
	for ( size_t i = 0; i < events.size (); ++i ) if ( events.valid (i) && events.get (i)->GetOBJECTID () == OID_SEIZEGATEWAYEVENT ) return true;
	return false;

}

static std::string Ending ()												// Until the police have been there, at most two days
{

	size_t const mails = Me ()->messages.size ();
	for ( int i = 0; i < 2880 && Police (); ++i ) {
		game->GetWorld ()->date.AdvanceMinute ( 1 );
		game->GetWorld ()->scheduler.Update ();
	}
	bool const over = game->GameSpeed () == GAMESPEED_GAMEOVER;
	game->SetGameSpeed ( GAMESPEED_NORMAL );
	std::string subjects;
	for ( size_t i = mails; i < Me ()->messages.size (); ++i )
		if ( strstr ( Me ()->messages.get (i)->GetSubject (), "seizure" ) ) subjects += std::string ( ", mail " ) + Me ()->messages.get (i)->GetSubject ();
	return ( over ? "game over" : "goes on" ) + subjects;

}

static void Unpaid ()
{

	Date due;
	due.SetDate ( &(game->GetWorld ()->date) );
	Mission *fine = MissionGenerator::Generate_PayFine ( Me (), Companies () [0], 1000, &due, "Test" );
	Me ()->GiveMission ( fine );
	ConsequenceGenerator::DidntPayFine ( Me (), fine );

}

static Computer *HomeOf ( char const *name )
{

	Computer *found = NULL;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size () && !found; ++i ) if ( all->valid (i) && strstr ( all->get (i)->companyname, name ) ) found = all->get (i);
	delete all;
	return found;

}

// Seconds until the text is there, and from then until the button

static void Page ( std::string const &kind )
{

	PlotGenerator &plot = game->GetWorld ()->plotgenerator;
	bool const miah = plot.miahalerted, deleted = plot.darwinia->deleted;
	plot.miahalerted = kind == "trap3";
	plot.darwinia->deleted = kind == "trap4";
	NoPolice ();
	if ( kind == "fine" ) {
		Unpaid ();
		Ending ();
	}
	else game->GameOver ( "Disavowed by Uplink Corporation at 10:00\nFor hacking into the Test.\n" );
	game->SetGameSpeed ( GAMESPEED_NORMAL );

	DisavowedInterface page;
	page.Create ();
	double text = -1, button = -1;
	std::string words;
	for ( int i = 0; i < 1500 && button < 0; ++i ) {
		usleep ( 10000 );
		page.Update ();
		EclUpdateAllAnimations ();
		double const now = EclGetAccurateTime () / 1000.0;
		if ( text < 0 && strlen ( EclGetButton ( "disavowed" )->caption ) > 1 ) text = now;
		if ( EclGetButton ( "disavowed_mainmenu" ) ) button = now;
	}
	words = Typed ( "disavowed" );
	page.Remove ();
	plot.miahalerted = miah;
	plot.darwinia->deleted = deleted;
	printf ( "Driver: check comfort ending page %s: button after %.1f, %s\n", kind.c_str (), text < 0 || button < 0 ? -1.0 : button - text, words.c_str () );

}

static void Endings ( std::string const &what, std::string const &how )
{

	PlotGenerator &plot = game->GetWorld ()->plotgenerator;
	if ( what == "page" ) {
		Page ( how );
		return;
	}

	std::string result;
	if ( what == "trap2" ) {
		if ( how != "loaded" ) NoPolice ();
		if ( how == "router" ) Me ()->gateways.get (0)->GiveHardware ( "Wireless Router" );
		if ( how != "loaded" ) Unpaid ();
		if ( how == "out" || how == "loaded" ) Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->Nuke ( false );
		if ( how == "save" ) {
			SaveNow ();
			result = Police () ? "they are coming" : "nobody comes";
		}
		else result = Ending ();
		if ( how == "router" ) Me ()->gateways.get (0)->RemoveHardware ( "Wireless Router" );
	}
	else if ( what == "trap3" && how == "mail" ) {
		size_t const before = Me ()->messages.size ();
		plot.Run_Aside1Act1Scene1 ();
		plot.Run_Aside1Act1Scene2 ();
		for ( size_t i = before; i < Me ()->messages.size (); ++i ) result += OneLine ( Me ()->messages.get (i)->GetBody () ) + " ";
	}
	else if ( what == "trap3" ) {
		NoPolice ();
		plot.asideonestarted = true;
		plot.asideonemiahfinished = plot.miahalerted = false;
		plot.asideoneaccepted = how == "accepted";
		Computer *comp = HomeOf ( "Miah" );
		comp->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT );
		Go ( comp->ip );
		Me ()->GetConnection ()->BeginTrace ();
		result = Ending ();
		Leave ();
	}
	else {
		NoPolice ();
		for ( int i = 0; i < 2; ++i ) {											// Before and after
			Computer *comp = OpenServer ();
			comp->SetTraceAction ( COMPUTER_TRACEACTION_WARNINGMAIL );
			ConsequenceGenerator::CaughtHacking ( Me (), comp );
			result += Ending () + ( i ? "; " : ", " );
			if ( i == 0 ) plot.darwinia->DestroyDarwinia ();
		}
		result += OneLine ( Uplink ()->news.get (0)->GetDetails () );
	}
	printf ( "Driver: check comfort ending %s %s: %s\n", what.c_str (), how.c_str (), result.c_str () );

}

// ============================================================================
// Maps that are dragged, and the wheel


static WorldMapInterface &BigMap ()
{

	return game->GetInterface ()->GetLocalInterface ()->GetHUD ()->wmi;

}

// Where a place of the world is under the pointer, and how far that place is away from it now

static float markx = 0, marky = 0;

static void Mark ( bool set )
{

	MapRectangle const map = WorldMapInterface::GetLargeMapRect ();
	WorldMapInterface &wmi = BigMap ();
	float const px = (float) ( get_mouseX () - map.x1 ) / map.width, py = (float) ( get_mouseY () - map.y1 ) / map.height;
	if ( set ) {
		markx = wmi.scrollX + px / wmi.zoom;
		marky = wmi.scrollY + py / wmi.zoom;
		printf ( "Driver: check comfort map marked\n" );
	}
	else printf ( "Driver: check comfort map off %.1f %.1f\n", ( markx - wmi.scrollX - px / wmi.zoom ) * map.width * wmi.zoom, ( marky - wmi.scrollY - py / wmi.zoom ) * map.height * wmi.zoom );

}

static void ShowMap ( std::string const &what, std::string const &value )
{

	WorldMapInterface &wmi = BigMap ();
	Connection *route = Me ()->GetConnection ();
	if ( what == "open" ) {

		// InterNIC stands in the Atlantic, where nothing else is in the way

		VLocation *internic = game->GetWorld ()->GetVLocation ( IP_INTERNIC );
		internic->SetPLocation ( 230, 190 );
		WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_LARGE );
		printf ( "Driver: check comfort map open\n" );
	}
	else if ( what == "zoom" )		wmi.SetZoom ( (float) atof ( value.c_str () ) );
	else if ( what == "mark" )		Mark ( true );
	else if ( what == "off" )		Mark ( false );
	else if ( what == "where" )		printf ( "Driver: check comfort map where %.2f %.3f %.3f\n", wmi.zoom, wmi.scrollX, wmi.scrollY );
	else if ( what == "route" )		printf ( "Driver: check comfort map route %d %s\n", (int) route->GetSize (), route->Connected () ? "connected" : "open" );
	else if ( what == "small" )		WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_SMALL );
	else if ( what == "laid" ) {
		wmi.layout->FullLayoutLabels ();
		printf ( "Driver: check comfort map laid %s\n", wmi.layout->IsLayoutComplete () ? "out" : "halfway" );
	}
	else if ( what == "fresh" )		glDeleteLists ( 1, 1 );			// The names are drawn anew
	else if ( what == "labels" ) {

		// How far the names are from their dots. They stand beside them, whatever the zoom is

		DArray <WorldMapInterfaceLabel *> &labels = wmi.layout->GetLabels ();
		MapRectangle const map = WorldMapInterface::GetLargeMapRect ();
		float most = 0;
		int count = 0;
		for ( size_t i = 0; i < labels.size (); ++i ) {
			if ( !labels.valid (i) ) continue;
			WorldMapInterfaceLocation *place = labels.get (i)->featurePoint;
			VLocation *vl = game->GetWorld ()->GetVLocation ( place->GetIP () );
			float const x = ( place->baseX - map.x1 - wmi.scrollX * map.width ) * wmi.zoom - WorldMapInterface::GetScaledX ( vl->x, WORLDMAP_LARGE );
			float const y = ( place->baseY - map.y1 - wmi.scrollY * map.height ) * wmi.zoom - WorldMapInterface::GetScaledY ( vl->y, WORLDMAP_LARGE );
			most = std::max ( most, std::max ( fabsf ( x ), fabsf ( y ) ) );
			++count;
		}
		printf ( "Driver: check comfort map labels %d %.0f\n", count, most );
	}
	else if ( what == "list" ) {

		// A list above the map, and one behind it

		ScrollBox::CreateScrollBox ( "comfort_above", 300, 5, 15, 40, 200, 10, 50, NULL );
		ScrollBox::CreateScrollBox ( "comfort_behind", 600, 60, 15, 200, 200, 10, 50, NULL );
	}
	else if ( what == "listed" )
		printf ( "Driver: check comfort map listed %d %d\n", ScrollBox::GetScrollBox ( "comfort_above" )->currentIndex, ScrollBox::GetScrollBox ( "comfort_behind" )->currentIndex );

}

static LanComputer *TheLan ()
{

	return (LanComputer *) game->GetWorld ()->GetVLocation ( Me ()->remotehost )->GetComputer ();

}

static int LanInView ()
{

	LanComputer *lan = TheLan ();
	EclButton const *view = EclGetButton ( "lan_background" );
	int count = 0;
	for ( size_t i = 0; i < lan->systems.size (); ++i ) {
		if ( !lan->systems.valid (i) || lan->systems.get (i)->visible == LANSYSTEMVISIBLE_NONE ) continue;
		char name [64];
		UplinkSnprintf ( name, sizeof ( name ), "lansystem %d", (int) i );
		EclButton const *system = EclGetButton ( name );
		if ( system->x >= view->x && system->y >= view->y && system->x + system->width <= view->x + view->width && system->y + system->height <= view->y + view->height ) ++count;
	}
	return count;

}

static void ShowLan ( std::string const &what, std::string const &value )
{

	LanInterface *view = (LanInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	if ( what == "where" ) printf ( "Driver: check comfort lan where %d %d, selected %d, in view %d\n", LanInterface::offsetX, LanInterface::offsetY, LanMonitor::currentSelected, LanInView () );
	else if ( what == "other" ) {

		// Another system than the selected one comes to the middle

		LanComputer *lan = TheLan ();
		EclButton const *back = EclGetButton ( "lan_background" );
		for ( size_t i = 0; i < lan->systems.size (); ++i ) {
			if ( !lan->systems.valid (i) || (int) i == LanMonitor::currentSelected || lan->systems.get (i)->visible < LANSYSTEMVISIBLE_TYPE ) continue;
			LanInterface::offsetX = back->width / 2 - lan->systems.get (i)->x - 10;
			LanInterface::offsetY = back->height / 2 - lan->systems.get (i)->y - 10;
			view->PositionLayout ();
			printf ( "Driver: check comfort lan other %d\n", (int) i );
			return;
		}
	}
	else if ( what == "far" ) {
		int const x = value == "left" ? -310 : value == "right" ? 310 : 0, y = value == "up" ? -290 : value == "down" ? 290 : 0;
		int least = 1000;
		for ( int i = 0; i < 50; ++i ) {
			view->Scroll ( x, y );
			least = std::min ( least, LanInView () );
		}
		printf ( "Driver: check comfort lan far %s %d\n", value.c_str (), least );
	}

}

// ============================================================================
// The menu of files and logs


static TaskManager *Tasks ()
{

	return game->GetInterface ()->GetTaskManager ();

}

static Gateway *Mine ()
{

	return Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );

}

static int FreeRAM ()
{

	Mine ()->AdjustRAM ();
	return (int) Mine ()->freeram;

}

static Data *NewFile ( char const *title, int type, int size, int encrypted, int compressed, float version, int kind )
{

	Data *data = new Data ();
	data->SetTitle ( title );
	data->SetDetails ( type, size, encrypted, compressed, 0, version, kind );
	return data;

}

static void Own ( char const *title, float version )
{

	Mine ()->databank.insert ( NewFile ( title, DATATYPE_PROGRAM, 2, 0, 0, version, SOFTWARETYPE_FILEUTIL ) );

}

// A server of a company with files and logs, whose watchmen sleep

static Computer *Server ()
{

	static Computer *found = NULL;
	if ( found ) return found;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size () && !found; ++i ) {
		Computer *comp = all->valid (i) ? all->get (i) : NULL;
		if ( comp && comp->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE && ShowScreen ( comp, SCREEN_FILESERVERSCREEN, 1 ) ) found = comp;
	}
	delete all;
	return found;

}

static void Empty ( DataBank &bank )
{

	bank.setGenerate ( false );
	for ( size_t i = 0; i < bank.GetSize (); ++i ) if ( bank.get (i) ) bank.remove (i);

}

static void Guard ( int type, bool on )
{

	for ( int i = 0; i < Server ()->security.NumSystems (); ++i ) {
		SecuritySystem *system = Server ()->security.GetSystem (i);
		if ( system ) system->Disable ();
	}
	if ( !on ) return;
	if ( !Server ()->security.GetSystemType ( type ) ) Server ()->security.AddSystem ( type, 1.0f );
	Server ()->security.GetSystemType ( type )->Enable ();
	Server ()->security.GetSystemType ( type )->EndBypass ();

}

static char const *const PROGRAMS [] = { "File_Copier", "File_Deleter", "Decrypter", "Encrypter", "Compressor", "Decompressor", "File_Viewer", "Log_Deleter", "Log_UnDeleter", "Log_Modifier" };
static int const NUM_PROGRAMS = sizeof ( PROGRAMS ) / sizeof ( PROGRAMS [0] );

// In the order of the menu. Where, encrypted, compressed, what the menu says, and the program

struct MenuCase { char const *where; int encrypted, compressed; char const *caption; char const *program; float version; };

static MenuCase const CASES [] = {
	{ "server", 0, 0, "Copy", "File_Copier", 3 },
	{ "server", 0, 0, "Delete", "File_Deleter", 1 },
	{ "server", 2, 0, "Decrypt", "Decrypter", 3 },
	{ "server", 0, 0, "Encrypt", "Encrypter", 2 },
	{ "server", 0, 2, "Decompress", "Decompressor", 3 },
	{ "server", 0, 0, "Compress", "Compressor", 2 },
	{ "memory", 0, 0, "View", "File_Viewer", 1 },
	{ "memory", 0, 0, "Delete", "File_Deleter", 1 },
	{ "memory", 2, 0, "Decrypt", "Decrypter", 3 },
	{ "memory", 0, 0, "Encrypt", "Encrypter", 2 },
	{ "memory", 0, 2, "Decompress", "Decompressor", 3 },
	{ "memory", 0, 0, "Compress", "Compressor", 2 },
	{ "log", 0, 0, "Delete", "Log_Deleter", 4 },
	{ "log", 0, 0, "Undelete", "Log_UnDeleter", 1 },
	{ "log", 0, 0, "Modify", "Log_Modifier", 2 } };
static int const NUM_CASES = sizeof ( CASES ) / sizeof ( CASES [0] );

static AccessLog *NewLog ( char const *text )
{

	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), IP_INTERNIC, "PLAYER", LOG_NOTSUSPICIOUS, LOG_TYPE_TEXT );
	log->SetData1 ( text );
	return log;

}

static void CloseTasks ()
{

	for ( int i = 0; i < NUM_PROGRAMS; ++i )
		while ( SvbGetTask ( PROGRAMS [i] ) ) SvbRemoveTask ( SvbGetTask ( PROGRAMS [i] ) );
	Tasks ()->SetTargetProgram ( -1 );
	if ( EclGetButton ( "msgbox_title" ) ) EclGetButton ( "msgbox_title" )->MouseUp ();

}

// The screen with three files or three logs, always the same. Returns the row of the middle one

static EclButton *Scene ( MenuCase const &which, bool programs = true )
{

	CloseTasks ();
	LocalInterface *panel = game->GetInterface ()->GetLocalInterface ();
	panel->RunScreen ( SCREEN_NONE );
	Guard ( 0, false );
	DataBank &own = Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank;
	if ( own.GetSize () < 120 ) Me ()->GetGateway ( GATEWAYSTATUS_FILES )->ChangeMemorySize ( 120 );
	Empty ( own );
	Empty ( Server ()->databank );
	bool const memory = strcmp ( which.where, "memory" ) == 0, log = strcmp ( which.where, "log" ) == 0;
	DataBank &bank = memory ? own : Server ()->databank;
	if ( bank.GetSize () < 60 ) bank.setSize ( 60 );
	bank.insert ( NewFile ( "First", DATATYPE_DATA, 2, 0, 0, 1, 0 ), 0 );
	bank.insert ( NewFile ( "Middle", DATATYPE_DATA, 4, which.encrypted, which.compressed, 1, 0 ), 4 );
	bank.insert ( NewFile ( "Last", DATATYPE_DATA, 2, 0, 0, 1, 0 ), 12 );
	if ( programs )
		for ( int i = 0; i < NUM_PROGRAMS; ++i ) {
			Own ( PROGRAMS [i], 1 );
			for ( int c = 0; c < NUM_CASES; ++c ) if ( strcmp ( CASES [c].program, PROGRAMS [i] ) == 0 && CASES [c].version > 1 ) {
				Own ( PROGRAMS [i], CASES [c].version );
				break;
			}
		}

	Go ( Server ()->ip );
	Remote ()->SetSecurity ( "neo", 1 );
	Server ()->logbank.setGenerate ( false );
	Server ()->logbank.empty ();
	Server ()->logbank.AddLog ( NewLog ( "One" ), 0 );
	Server ()->logbank.AddLog ( NewLog ( "Two" ), 1 );
	Server ()->logbank.AddLog ( NewLog ( "Three" ), 2 );
	if ( strcmp ( which.caption, "Undelete" ) == 0 ) Server ()->logbank.AddLog ( NewLog ( "Changed" ), 1 );

	if ( log ) {
		for ( size_t i = 0; i < Server ()->screens.size (); ++i )
			if ( Server ()->screens.valid (i) && Server ()->screens.get (i)->GetOBJECTID () == OID_LOGSCREEN ) Remote ()->RunScreen ( (int) i, Server () );
		return EclGetButton ( "logscreen_log 1" );
	}
	if ( memory ) {
		Leave ();
		panel->RunScreen ( SCREEN_MEMORY );
		return EclGetButton ( "memory_block 5" );
	}
	for ( size_t i = 0; i < Server ()->screens.size (); ++i )
		if ( Server ()->screens.valid (i) && Server ()->screens.get (i)->GetOBJECTID () == OID_GENERICSCREEN && ( (GenericScreen *) Server ()->screens.get (i) )->SCREEN_TYPE == SCREEN_FILESERVERSCREEN )
			Remote ()->RunScreen ( (int) i, Server () );
	return EclGetButton ( "fileserverscreen_file 2" );			// First, free space, Middle

}

static std::string Offered ( EclButton *row )
{

	std::string all;
	if ( !ContextMenu::Open ( row->x + 40, row->y + 5 ) ) return "nothing";
	for ( int i = 0; ; ++i ) {
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "contextmenu_entry %d", i );
		if ( !EclGetButton ( name ) ) return all;
		all += ( i ? ", " : "" ) + std::string ( EclGetButton ( name )->caption );
	}

}

static int EntryOf ( char const *caption )
{

	for ( int i = 0; ; ++i ) {
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "contextmenu_entry %d", i );
		if ( !EclGetButton ( name ) ) return -1;
		if ( strcmp ( EclGetButton ( name )->caption, caption ) == 0 ) return i;
	}

}

static std::string Everything ()								// That can be different afterwards
{

	std::ostringstream all;
	std::vector <std::string> files;
	DataBank *banks [] = { &(Server ()->databank), &(Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank) };
	for ( int b = 0; b < 2; ++b )
		for ( size_t i = 0; i < banks [b]->GetDataSize (); ++i ) {
			Data *data = banks [b]->GetDataFile (i);
			if ( data && data->TYPE == DATATYPE_DATA ) {
				std::ostringstream file;
				file << ( b ? "own " : "server " ) << data->title << " " << data->size << "/" << data->encrypted << "/" << data->compressed << "; ";
				files.push_back ( file.str () );
			}
		}
	std::sort ( files.begin (), files.end () );
	for ( size_t i = 0; i < files.size (); ++i ) all << files [i];
	LogBank &logs = Server ()->logbank;
	for ( size_t i = 0; i < logs.logs.size (); ++i ) {
		if ( !logs.logs.valid (i) ) { all << "gap; "; continue; }
		char *text = logs.logs.get (i)->GetDescription ();
		all << OneLine ( text ) << "; ";
		delete [] text;
	}
	return all.str ();

}

static void Play ( MenuCase const &which, bool menu )
{

	EclButton *row = Scene ( which );
	int const before = FreeRAM (), logs = (int) Server ()->logbank.logs.size ();
	int opened = 0;
	if ( menu ) {
		ContextMenu::Open ( row->x + 40, row->y + 5 );
		opened = (int) Server ()->logbank.logs.size () - logs;
		ContextMenu::Choose ( EntryOf ( which.caption ) );
	}
	else {
		Tasks ()->RunSoftware ( which.program, which.version );
		row->MouseUp ();
	}
	int const used = before - FreeRAM (), chosen = (int) Server ()->logbank.logs.size () - logs;
	UplinkTask *task = (UplinkTask *) SvbGetTask ( which.program );
	float const version = task ? task->version : 0;
	bool const modify = strcmp ( which.caption, "Modify" ) == 0, view = strcmp ( which.caption, "View" ) == 0;
	std::string shown;
	if ( modify && task ) {
		char name [64];
		UplinkSnprintf ( name, sizeof ( name ), "logmodifier_data1 %d", SvbLookupPID ( task ) );
		if ( EclGetButton ( name ) ) EclGetButton ( name )->SetCaption ( "Nothing" );
		UplinkSnprintf ( name, sizeof ( name ), "logmodifier_fromip %d", SvbLookupPID ( task ) );
		if ( EclGetButton ( name ) ) EclGetButton ( name )->SetCaption ( IP_INTERNIC );		// It is typed at first
		UplinkSnprintf ( name, sizeof ( name ), "logmodifier_commit %d", SvbLookupPID ( task ) );
		Press ( name );
	}
	int ticks = 0;
	while ( task && ticks < ( view ? 5 : 20000 ) ) {
		++ticks;
		SvbCycle ( 5 );
		Tasks ()->CloseFinished ();
		task = (UplinkTask *) SvbGetTask ( which.program );
		if ( !menu && task && task->IsIdle () ) break;
	}
	if ( view && task ) {
		char name [64];
		UplinkSnprintf ( name, sizeof ( name ), "fileviewer_file %d 0", SvbLookupPID ( task ) );
		shown = EclGetButton ( name ) ? EclGetButton ( name )->caption : "";
	}
	// By hand it is in the hand again. The closed one leaves nothing there
	printf ( "Driver: check comfort same %s/%s %s: v%.0f, %d ticks, %d ram, %d logs, %s%s\n", which.where, which.caption, menu ? "menu" : "hand", version, ticks, used, chosen, shown.c_str (), Everything ().c_str () );
	printf ( "Driver: check comfort after %s/%s %s: opening %d logs, %s, %s, %d ram\n", which.where, which.caption, menu ? "menu" : "hand", opened, task ? "open" : "closed", Tasks ()->GetTargetProgram () ? "in the hand" : "hand empty", before - FreeRAM () );

}

static std::string BoxText ()
{

	return EclGetButton ( "msgbox_text" ) ? Typed ( "msgbox_text" ) : "no box";

}

static void Menus ( std::string const &what, std::string const &value )
{

	MenuCase const *file = CASES + 1, *log = CASES + 12;		// Delete
	if ( what == "same" )
		for ( int i = 0; i < NUM_CASES; ++i ) {
			Play ( CASES [i], false );
			Play ( CASES [i], true );
		}
	else if ( what == "entries" ) {
		for ( int i = 0; i < NUM_CASES; ++i ) printf ( "Driver: check comfort entries %s %d %d: %s\n", CASES [i].where, CASES [i].encrypted, CASES [i].compressed, Offered ( Scene ( CASES [i] ) ).c_str () );
		printf ( "Driver: check comfort entries free space: %s\n", ( Scene ( *file ), Offered ( EclGetButton ( "fileserverscreen_file 1" ) ).c_str () ) );
		printf ( "Driver: check comfort entries no row: %s\n", ContextMenu::Open ( 400, 90 ) ? "a menu" : "nothing" );
		Empty ( Mine ()->databank );
		printf ( "Driver: check comfort entries without programs: %s, %s\n", Offered ( Scene ( *file, false ) ).c_str (), Offered ( Scene ( *log, false ) ).c_str () );
		Scene ( *file, false );
		Own ( "File_Deleter", 1 );
		Own ( "Encrypter", 2 );
		Mine ()->databank.get ( "Encrypter" )->SetEncryption ( 1 );
		printf ( "Driver: check comfort entries with one: %s\n", Offered ( EclGetButton ( "fileserverscreen_file 2" ) ).c_str () );
		printf ( "Driver: check comfort entries versions: %.0f %.0f %.0f\n", TaskManager::BestVersion ( "File_Deleter" ), TaskManager::BestVersion ( "Encrypter" ), TaskManager::BestVersion ( "Decrypter" ) );
	}
	else if ( what == "refused" ) {
		MenuCase const &which = value == "proxy" ? *log : *file;
		EclButton *row = Scene ( which );
		int const before = FreeRAM ();
		if ( value == "firewall" ) Guard ( SECURITY_TYPE_FIREWALL, true );
		else if ( value == "proxy" ) Guard ( SECURITY_TYPE_PROXY, true );
		else if ( value == "encryption" ) Guard ( SECURITY_TYPE_ENCRYPTION, true );
		else if ( value == "sentry" ) Guard ( SECURITY_TYPE_SENTRY, true );
		if ( value == "encryption" || value == "sentry" ) row = EclGetButton ( "fileserverscreen_file 2" );
		ContextMenu::Open ( row->x + 40, row->y + 5 );
		if ( value == "memory" ) Mine ()->AllocateRAM ( before );
		ContextMenu::Choose ( EntryOf ( "Delete" ) );
		if ( value == "line" ) {
			for ( int i = 0; i < 3; ++i ) SvbCycle ( 5 );
			Leave ();
		}
		std::string const said = BoxText ();
		for ( int i = 0; i < 3000 && SvbGetTask ( which.program ); ++i ) {
			SvbCycle ( 5 );
			Tasks ()->CloseFinished ();
		}
		if ( value == "memory" ) Mine ()->AllocateRAM ( -before );
		bool const there = Server ()->databank.get ( "Middle" ) != NULL;
		printf ( "Driver: check comfort refused %s: %s, %s, %d ram, %s, %s\n", value.c_str (), said.c_str (), SvbGetTask ( which.program ) ? "open" : "closed", before - FreeRAM (), Tasks ()->GetTargetProgram () ? "in the hand" : "hand empty", there ? "file there" : "file gone" );
		CloseTasks ();
	}
	else if ( what == "change" ) {
		MenuCase const &which = value == "log" ? *log : *file;
		EclButton *row = Scene ( which );
		ContextMenu::Open ( row->x + 40, row->y + 5 );
		int const entry = EntryOf ( "Delete" );
		if ( value == "log" ) {
			Server ()->logbank.AddLog ( NewLog ( "Four" ) );
			game->GetInterface ()->GetRemoteInterface ()->Update ();
		}
		else if ( value == "gone" )		Server ()->databank.remove ( 4 );
		else if ( value == "screen" )	Remote ()->RunScreen ( 0, Server () );
		else if ( value == "line" )		Leave ();
		ContextMenu::Update ();
		bool const open = ContextMenu::IsOpen ();
		ContextMenu::Choose ( entry );
		bool const runs = SvbGetTask ( which.program ) != NULL;
		for ( int i = 0; i < 3000 && SvbGetTask ( which.program ); ++i ) {
			SvbCycle ( 5 );
			Tasks ()->CloseFinished ();
		}
		printf ( "Driver: check comfort change %s: %s, %s, %s\n", value.c_str (), open ? "open" : "closed", runs ? "runs" : "nothing", value == "log" ? Everything ().c_str () : "" );
		CloseTasks ();
	}
	else if ( what == "copier" ) {
		Scene ( *file, false );
		Empty ( Mine ()->databank );
		Own ( "File_Copier", 1 );
		EclButton *row = EclGetButton ( "fileserverscreen_file 2" );
		ContextMenu::Open ( row->x + 40, row->y + 5 );
		ContextMenu::Choose ( 0 );
		FileCopier *copier = NULL;
		for ( int i = 0; i < 5000; ++i ) {
			SvbCycle ( 5 );
			Tasks ()->CloseFinished ();
			copier = (FileCopier *) SvbGetTask ( "File_Copier" );
			if ( !copier || copier->status == FILECOPIER_WAITINGFORTARGET ) break;
		}
		bool const asks = copier != NULL;
		if ( copier ) copier->SetTarget ( &(Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank), "", 20 );
		for ( int i = 0; i < 20; ++i ) {
			SvbCycle ( 5 );
			Tasks ()->CloseFinished ();
		}
		printf ( "Driver: check comfort copier %s, %s, %s\n", asks ? "asks" : "does not ask", SvbGetTask ( "File_Copier" ) ? "open" : "closed", Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank.get ( "Middle" ) ? "copied" : "not copied" );
		CloseTasks ();
	}
	else if ( what == "show" ) {
		for ( int i = 0; i < NUM_CASES; ++i ) if ( value == CASES [i].where ) { Scene ( CASES [i] ); break; }
		printf ( "Driver: check comfort show %s\n", value.c_str () );
	}
	else if ( what == "state" )
		printf ( "Driver: check comfort state %s, %s, panel %s, files %s\n", ContextMenu::IsOpen () ? "menu" : "no menu", Tasks ()->GetTargetProgram () ? Tasks ()->GetTargetProgramName () : "hand empty",
				 game->GetInterface ()->GetLocalInterface ()->currentscreencode == SCREEN_NONE ? "closed" : "open", Server ()->databank.get ( "Middle" ) ? "all" : "one less" );

}

// ============================================================================
// Clicks in the Connection Analyser


struct Kind { int type; char const *title; };
static Kind const KINDS [] = {
	{ SECURITY_TYPE_PROXY, "Proxy" }, { SECURITY_TYPE_FIREWALL, "Firewall" }, { SECURITY_TYPE_ENCRYPTION, "Encryption" },
	{ SECURITY_TYPE_SENTRY, "Sentry" }, { SECURITY_TYPE_BANDWIDTHMONITOR, "B.Monitor" }, { SECURITY_TYPE_MONITOR, "Monitor" } };
static int const NUM_KINDS = sizeof ( KINDS ) / sizeof ( KINDS [0] );

static char const *const TOOLS [] = { "Bypass", "Disable", "Killer" };

static void CloseSecurityTasks ()
{

	for ( int k = 0; k < NUM_KINDS; ++k )
		for ( int t = 0; t < 3; ++t ) {
			std::string const title = std::string ( KINDS [k].title ) + "_" + TOOLS [t];
			while ( SvbGetTask ( title.c_str () ) ) SvbRemoveTask ( SvbGetTask ( title.c_str () ) );
		}
	CloseTasks ();

}

// A server with these systems and the analyser beside it. Returns the button of the first system

static EclButton *Analyse ( int type, float level, int systems = 1 )
{

	CloseSecurityTasks ();
	Empty ( Mine ()->databank );
	Server ()->security.RemoveAllSystems ();
	Server ()->security.AddSystem ( type, level );
	for ( int i = 1; i < systems; ++i ) {
		Server ()->security.AddSystem ( SECURITY_TYPE_AUDIT, 1.0f );
		Server ()->security.GetSystem (i)->Disable ();
	}
	Server ()->security.GetSystem (0)->Enable ();
	Go ( Server ()->ip );
	LocalInterface *panel = game->GetInterface ()->GetLocalInterface ();
	panel->RunScreen ( SCREEN_NONE );
	panel->RunScreen ( SCREEN_ANALYSER );
	panel->GetInterfaceScreen ()->Update ();
	Mine ()->GiveHUDUpgrade ( HUDUPGRADE_CONNECTIONANALYSIS );
	Mine ()->GiveSYSUpgrade ( SYSUPGRADE_ANALYSERLINK );
	Mine ()->SYSActivate ( SYSUPGRADE_ANALYSERLINK );
	return EclGetButton ( "analyser_system 0" );

}

static std::string Running ()								// All of them, and what they do
{

	std::ostringstream all;
	EclUpdateAllAnimations ();
	for ( int k = 0; k < NUM_KINDS; ++k )
		for ( int t = 0; t < 3; ++t ) {
			std::string const title = std::string ( KINDS [k].title ) + "_" + TOOLS [t];
			UplinkTask *task = (UplinkTask *) SvbGetTask ( title.c_str () );
			if ( task ) all << title << " v" << task->version << ", ";
		}
	if ( all.str ().empty () ) all << "nothing, ";
	SecuritySystem *first = Server ()->security.GetSystem (0);
	all << ( first->bypassed ? "bypassed" : first->enabled ? "on" : "off" ) << ", " << ( Tasks ()->GetTargetProgram () ? "in the hand" : "hand empty" ) << ", "
		<< ( Me ()->GetConnection ()->TraceInProgress () ? "trace" : "no trace" ) << ", " << BoxText ();
	return all.str ();

}

static void OwnTools ( char const *kind, char const *tool, int first, int step, int last )
{

	for ( int v = first; v <= last; v += step ) Own ( ( std::string ( kind ) + "_" + tool ).c_str (), (float) v );

}

static void Link ( std::string const &what, std::string const &value )
{

	if ( what == "bypass" )
		for ( int k = 0; k < NUM_KINDS; ++k ) {
			EclButton *button = Analyse ( KINDS [k].type, 5 );
			OwnTools ( KINDS [k].title, "Bypass", 1, 2, 5 );
			OwnTools ( KINDS [k].title, "Disable", 5, 1, 5 );
			OwnTools ( KINDS [k].title, "Killer", 1, 1, 1 );
			button->MouseUp ();
			printf ( "Driver: check comfort link bypass %s\n", Running ().c_str () );
		}
	else if ( what == "low" ) {
		EclButton *button = Analyse ( SECURITY_TYPE_PROXY, 3 );
		OwnTools ( "Proxy", "Bypass", 1, 1, 1 );
		button->MouseUp ();
		printf ( "Driver: check comfort link low %s\n", Running ().c_str () );
	}
	else if ( what == "disable" )
		for ( int k = 0; k < NUM_KINDS - 1; ++k ) {
			EclButton *button = Analyse ( KINDS [k].type, 3 );
			OwnTools ( KINDS [k].title, "Disable", 2, 2, 4 );
			OwnTools ( KINDS [k].title, "Killer", 1, 1, 1 );
			button->MouseUp ();
			printf ( "Driver: check comfort link disable %s\n", Running ().c_str () );
			for ( int i = 0; i < 20; ++i ) SvbCycle ( 5 );
			usleep ( 1100000 );
			EclUpdateAllAnimations ();
			UplinkTask *task = (UplinkTask *) SvbGetTask ( ( std::string ( KINDS [k].title ) + "_Disable" ).c_str () );
			if ( !task ) {
				printf ( "Driver: check comfort link waits no window\n" );
				continue;
			}
			char name [64];
			UplinkSnprintf ( name, sizeof ( name ), "securitydisable_title %d", SvbLookupPID ( task ) );
			EclButton *title = EclGetButton ( name );
			printf ( "Driver: check comfort link waits %.0f, %d %d from the system, ", task->progress, title->x - button->x, title->y - button->y - button->height );
			title->MouseUp ();
			int ticks = 0;
			while ( ticks < 2000 && SvbGetTask ( ( std::string ( KINDS [k].title ) + "_Disable" ).c_str () ) && task->progress < 3 ) { ++ticks; SvbCycle ( 2 ); }
			printf ( "then %s\n", Server ()->security.GetSystem (0)->enabled ? "on" : "off" );
		}
	else if ( what == "none" ) {
		EclButton *button = Analyse ( SECURITY_TYPE_PROXY, 1 );
		OwnTools ( "Proxy", "Killer", 1, 1, 1 );
		OwnTools ( "Firewall", "Bypass", 5, 1, 5 );
		button->MouseUp ();
		printf ( "Driver: check comfort link none %s\n", Running ().c_str () );
	}
	else if ( what == "nothing" ) {
		EclButton *button = Analyse ( SECURITY_TYPE_PROXY, 1 );
		OwnTools ( "Proxy", "Bypass", 5, 1, 5 );
		if ( value == "without" )		{ Mine ()->sysupgrades = 0; Mine ()->sysactive = 0; }
		else if ( value == "off" )		Mine ()->SYSDeactivate ( SYSUPGRADE_ANALYSERLINK );
		else if ( value == "bypassed" )	Server ()->security.GetSystem (0)->Bypass ();
		else if ( value == "disabled" )	Server ()->security.GetSystem (0)->Disable ();
		button->MouseUp ();
		printf ( "Driver: check comfort link nothing %s: %s\n", value.c_str (), Running ().c_str () );
	}
	else if ( what == "hand" ) {
		EclButton *button = Analyse ( SECURITY_TYPE_PROXY, 1 );
		OwnTools ( "Proxy", "Bypass", 1, 4, 5 );
		Tasks ()->RunSoftware ( "Proxy_Bypass", 1.0f );
		button->MouseUp ();
		printf ( "Driver: check comfort link hand %s, %d running\n", Running ().c_str (), SvbNumTasks () );
	}
	else if ( what == "ram" ) {
		EclButton *button = Analyse ( SECURITY_TYPE_PROXY, 1 );
		OwnTools ( "Proxy", "Bypass", 5, 1, 5 );
		int const free = FreeRAM ();
		Mine ()->AllocateRAM ( free );
		button->MouseUp ();
		printf ( "Driver: check comfort link ram %s\n", Running ().c_str () );
		Mine ()->AllocateRAM ( -free );
		CloseSecurityTasks ();
	}
	else if ( what == "shop" ) {

		// Bought, in the panel, switched off and on, and not offered again

		CloseSecurityTasks ();
		Mine ()->sysupgrades = Mine ()->sysactive = 0;
		std::string told;
		for ( int again = 0; again < 2; ++again ) {
			Accounts ( std::vector <int> ( 1, 50000 ) );
			ShowScreen ( At ( IP_UPLINKINTERNALSERVICES ), SCREEN_SWSALESSCREEN, 1 );
			CompanyUplink *shop = Uplink ();
			int found = -1;
			for ( int i = 0; shop->GetSWUpgrade (i); ++i ) if ( strcmp ( shop->GetSWUpgrade (i)->title, "SYS_AnalyserLink" ) == 0 ) found = i;
			told += found == -1 ? "not offered" : "offered";
			if ( found != -1 ) {
				SWSalesScreenInterface::currentselect = found;
				SWSalesScreenInterface::currentversion = 1;
				SWSalesScreenInterface::AcceptClick ( NULL );
				std::ostringstream paid;
				paid << " for " << 50000 - AccountOf ( 0 )->balance << ", ";
				told += paid.str ();
			}
		}
		LocalInterface *panel = game->GetInterface ()->GetLocalInterface ();
		panel->RunScreen ( SCREEN_ADMIN );
		Press ( "admin_systembutton" );
		std::string row = "no row";
		for ( int i = 0; i < 8; ++i ) {
			char name [64];
			UplinkSnprintf ( name, sizeof ( name ), "admin_disableitems %d", i + 1 );
			if ( EclGetButton ( name ) && strcmp ( EclGetButton ( name )->caption, "Analyser Link" ) == 0 ) row = "a row";
		}
		bool const on = Mine ()->SYSActive ( SYSUPGRADE_ANALYSERLINK );
		if ( !on ) Press ( "admin_sysactivelight 4" );
		bool const first = Mine ()->SYSActive ( SYSUPGRADE_ANALYSERLINK );
		int const with = FreeRAM ();
		Press ( "admin_sysactivelight 4" );
		bool const second = Mine ()->SYSActive ( SYSUPGRADE_ANALYSERLINK );
		int const without = FreeRAM ();
		Press ( "admin_sysactivelight 4" );
		printf ( "Driver: check comfort link shop %s, %s, %s %s %s, %d ram\n", told.c_str (), row.c_str (), first ? "on" : "off", second ? "on" : "off", Mine ()->SYSActive ( SYSUPGRADE_ANALYSERLINK ) ? "on" : "off", without - with );
		panel->RunScreen ( SCREEN_NONE );
	}
	else if ( what == "owned" )
		printf ( "Driver: check comfort link owned %s, %s\n", Mine ()->HasSYSUpgrade ( SYSUPGRADE_ANALYSERLINK ) ? "yes" : "no", Mine ()->SYSActive ( SYSUPGRADE_ANALYSERLINK ) ? "on" : "off" );
	else if ( what == "killer" )
		for ( int k = 0; k < NUM_KINDS - 1; ++k )
			for ( int systems = 1; systems <= 8; systems = systems == 1 ? 4 : systems * 2 ) {
				Analyse ( KINDS [k].type, 9, systems );
				std::string const title = std::string ( KINDS [k].title ) + "_Killer";
				Own ( title.c_str (), 1 );
				Tasks ()->RunSoftware ( title.c_str (), 1 );
				UplinkTask *task = (UplinkTask *) SvbGetTask ( title.c_str () );
				char name [64];
				UplinkSnprintf ( name, sizeof ( name ), "securitykiller_title %d", SvbLookupPID ( task ) );
				Press ( name );
				int ticks [2] = { 0, 0 };
				while ( task->progress == 1 && ticks [0] < 9000 ) { ++ticks [0]; task->Tick (1); }
				while ( task->progress == 2 && ticks [1] < 9000 ) { ++ticks [1]; task->Tick (1); }
				printf ( "Driver: check comfort link killer %s %d: %d %d %s\n", KINDS [k].title, systems, ticks [0], ticks [1], Server ()->security.GetSystem (0)->enabled ? "on" : "off" );
			}

}

// ============================================================================
// What players have reported, tried as they would do it


static AccessLog *Bounced ( Computer *from, Computer *to, char const *name, char const *route )
{

	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), from->ip, name, LOG_SUSPICIOUS, LOG_TYPE_BOUNCE );
	log->SetData1 ( to->ip );
	log->SetData2 ( route );
	return log;

}

static Mission *TraceJob ( char const *who )
{

	Person *hacker = strcmp ( who, "me" ) == 0 ? (Person *) Me () : game->GetWorld ()->GetPerson ( who );
	Mission *mission = MissionGenerator::Generate_TraceHacker ( Server (), hacker, &(game->GetWorld ()->date), 1 );
	if ( mission ) mission->SetAcceptRating ( 0 );
	return mission;

}

static std::string Caption ( char const *title, char const *pattern )
{

	char name [64];
	UplinkSnprintf ( name, sizeof ( name ), pattern, SvbLookupPID ( SvbGetTask ( title ) ) );
	return EclGetButton ( name ) ? OneLine ( EclGetButton ( name )->caption ) : "no button";

}

static void Reports ( std::string const &what, std::string const &value )
{

	static int balance = 0;
	static size_t mails = 0;

	if ( what == "visitors" ) {									// Those who stand in invented logs
		int own = 0;
		for ( int i = 0; i < 4000; ++i ) {
			Computer const *comp = WorldGenerator::GetRandomLocation ()->GetComputer ();
			if ( comp && comp->TYPE == COMPUTER_TYPE_LOCALMACHINE ) ++own;
		}
		printf ( "Driver: check comfort report visitors %s\n", own ? "the player too" : "others only" );
	}
	else if ( what == "logs" ) {

		// Two computers of two companies, each says that the hacker came from the other one. Also each by itself

		std::vector <Company *> const &all = Companies ();
		std::vector <Computer *> two;
		for ( size_t i = 0; i < all.size () && two.size () < 2; ++i ) {
			Computer *comp = game->GetWorld ()->GetComputer ( NameGenerator::GeneratePublicAccessServerName ( all [i]->name ) );
			if ( comp ) two.push_back ( comp );
		}
		for ( int i = 0; i < 2; ++i ) {
			two [i]->logbank.AddLog ( Bounced ( two [1 - i], two [1 - i], "PLAYER", "77" ) );
			two [i]->logbank.AddLog ( Bounced ( two [i], two [i], "PLAYER", "78" ) );
		}
		int const begun = (int) EclGetAccurateTime ();
		int const ratings [] = { 1, 5, 7, 10, 16 };
		int found = 0;
		for ( int r = 0; r < 5; ++r )
			for ( int i = 0; i < 2; ++i ) {
				LList <Computer *> *traced = two [i]->logbank.TraceLog ( two [i]->ip, NULL, ratings [r], NULL, NULL, false );
				found += (int) traced->size ();
				delete traced;
				int size = 0;
				bool lan = false;
				delete two [i]->logbank.TraceLog ( two [i]->ip, NULL, ratings [r], &size, &lan );
				two [i]->logbank.LeadsToPlayer ( two [i]->ip, &(game->GetWorld ()->date) );
			}
		for ( int day = 0; day < 30; ++day ) Day ();
		printf ( "Driver: check comfort report logs answered, %d found, %s\n", found, (int) EclGetAccurateTime () - begun < 120000 ? "in time" : "slowly" );

	}
	else if ( what == "trail" ) {

		// Over one other computer to the player. Every suspicious log is a trail of its own, as it was before 1.5

		std::vector <Company *> const &all = Companies ();
		std::vector <Computer *> two;
		for ( size_t i = 0; i < all.size () && two.size () < 2; ++i ) {
			Computer *comp = game->GetWorld ()->GetComputer ( NameGenerator::GeneratePublicAccessServerName ( all [i]->name ) );
			if ( comp ) two.push_back ( comp );
		}
		two [1]->logbank.AddLog ( Bounced ( Me ()->GetLocalHost ()->GetComputer (), two [0], "PLAYER", "79" ) );
		printf ( "Driver: check comfort report trail" );
		for ( int logs = 1; logs <= 3; ++logs ) {
			two [0]->logbank.AddLog ( Bounced ( two [1], two [0], "PLAYER", "79" ) );
			LList <Computer *> *traced = two [0]->logbank.TraceLog ( two [0]->ip, NULL, 10, NULL, NULL, false );
			printf ( " %d", (int) traced->size () );
			delete traced;
		}
		printf ( "\n" );

	}
	else if ( what == "clock" ) {									// Of Trace Tracker, Voice Analyser and the key
		static int began = 0;
		if ( value == "pause" )			game->SetGameSpeed ( GAMESPEED_PAUSED );
		else if ( value == "begin" )	began = ActiveTime::Now ();
		else printf ( "Driver: check comfort report clock %s\n", ActiveTime::Now () - began > 300 ? "goes" : "stands" );
	}
	else if ( what == "fast" ) {									// The clock itself
		if ( value == "on" ) game->SetGameSpeed ( GAMESPEED_MEGAFAST );
		else game->SetGameSpeed ( GAMESPEED_NORMAL );
		printf ( "Driver: check comfort report fast %s\n", value.c_str () );
	}
	else if ( what == "mail" && value == "write" ) {

		while ( Me ()->missions.size () ) Me ()->RemoveMission ( 0 );
		char const *const name = game->GetWorld ()->GetPerson ( "Internal Services" ) ? "Internal Services" : WorldGenerator::GetRandomPerson ()->name;
		Mission *mission = TraceJob ( name );
		Uplink ()->RemoveMission ( Uplink ()->missions.find ( mission ) );
		Me ()->GiveMission ( mission );
		balance = AccountOf ( 0 )->balance;
		mails = Me ()->messages.size ();
		game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_SENDMAIL );
		EclGetButton ( "sendmail_to" )->SetCaption ( mission->contact );
		EclGetButton ( "sendmail_subject" )->SetCaption ( "The name" );
		EclGetButton ( "sendmail_body box" )->SetCaption ( ( std::string ( name ) + "\n\n" + mission->description ).c_str () );		// As the Reply button quotes it
		printf ( "Driver: check comfort report mail written, %d job for %d\n", (int) Me ()->missions.size (), mission->payment );

	}
	else if ( what == "mail" ) {

		for ( int i = 0; i < 3; ++i ) Day ();
		int answers = 0;
		for ( size_t i = mails; i < Me ()->messages.size (); ++i ) printf ( "Driver: check comfort report got %s: %s\n", Me ()->messages.get (i)->from, Me ()->messages.get (i)->GetSubject () );
		for ( size_t i = mails; i < Me ()->messages.size (); ++i ) answers += strstr ( Me ()->messages.get (i)->GetSubject (), "ompleted" ) != NULL;
		printf ( "Driver: check comfort report mail paid %d, %d answers, %d jobs\n", AccountOf ( 0 )->balance - balance, answers, (int) Me ()->missions.size () );

	}
	else if ( what == "myself" ) {

		while ( Me ()->missions.size () ) Me ()->RemoveMission ( 0 );
		Mission *mission = TraceJob ( "me" );
		Computer *comp = game->GetWorld ()->GetComputer ( NAME_UPLINKINTERNALSERVICES );
		Go ( comp->ip );
		for ( size_t i = 0; i < comp->screens.size (); ++i )
			if ( comp->screens.valid (i) && comp->screens.get (i)->GetOBJECTID () == OID_BBSSCREEN ) Remote ()->RunScreen ( ( (BBSScreen *) comp->screens.get (i) )->contactpage, comp );
		ContactScreenInterface *contact = (ContactScreenInterface *) Remote ()->GetInterfaceScreen ();
		contact->SetTYPE ( CONTACT_TYPE_MISSION );
		contact->SetMission ( mission );
		ContactScreenInterface::AskQuestion ( 6 );
		std::string const said = contact->messagequeue.size () ? contact->messagequeue.get ( contact->messagequeue.size () - 1 ) : "nothing";
		printf ( "Driver: check comfort report myself %s, still offered %s, %s\n", Me ()->missions.size () ? "accepted" : "refused", Uplink ()->missions.find ( mission ) == -1 ? "no" : "yes", OneLine ( said ).c_str () );
		Leave ();

	}
	else if ( what == "tracker" ) {

		if ( value == "begin" ) {
			Own ( "Trace_Tracker", 4 );
			Route ( Server (), 8 );
			Me ()->GetConnection ()->BeginTrace ();
			Tasks ()->RunSoftware ( "Trace_Tracker", 4 );
			Tasks ()->SetTargetProgram ( -1 );
		}
		printf ( "Driver: check comfort report tracker %s: step %d, %s\n", value.c_str (), Me ()->GetConnection ()->traceprogress, Caption ( "Trace_Tracker", "tracetracker_display %d" ).c_str () );

	}
	else if ( what == "voice" ) {

		if ( value == "begin" ) {
			Own ( "Voice_Analyser", 1 );
			Tasks ()->RunSoftware ( "Voice_Analyser", 1 );
			Tasks ()->SetTargetProgram ( -1 );
			VoiceAnalyser *task = (VoiceAnalyser *) SvbGetTask ( "Voice_Analyser" );
			task->status = VOICEANALYSER_STATUS_ANALYSING;
			task->timesync = ActiveTime::Now () + 5000;
		}
		VoiceAnalyser *task = (VoiceAnalyser *) SvbGetTask ( "Voice_Analyser" );
		printf ( "Driver: check comfort report voice %s: %s\n", value.c_str (), task->status == VOICEANALYSER_STATUS_ANALYSING ? "busy" : "ready" );

	}
	else if ( what == "sentry" ) {

		// The file is deleted while the Sentry runs, or after it. Then the Sentry is switched off before the player leaves, or not

		Guard ( SECURITY_TYPE_SENTRY, true );
		DataBank &bank = Server ()->databank;
		Empty ( bank );
		bank.insert ( NewFile ( "Wanted", DATATYPE_DATA, 2, 0, 0, 1, 0 ) );
		Route ( Server (), 2 );
		bank.remove ( 0, Server ()->security.IsRunning_Sentry () );					// As the File Deleter
		int left = 0;
		for ( size_t i = 0; i < bank.GetSize (); ++i ) left += bank.get (i) != NULL;
		bool const hidden = left == 0 && bank.ContainsData ( "Wanted" );
		if ( value == "off" ) Server ()->security.GetSystemType ( SECURITY_TYPE_SENTRY )->Disable ();
		Leave ();
		int shown = 0;
		for ( size_t i = 0; i < bank.GetSize (); ++i ) shown += bank.get (i) != NULL;
		printf ( "Driver: check comfort report sentry %s: %s, then %s, %s for the client\n", value.c_str (), hidden ? "hidden" : "gone", shown ? "can be seen" : "cannot be seen", bank.ContainsData ( "Wanted" ) ? "still there" : "gone" );

	}

}

// ============================================================================


void ComfortCheck ( char const *what, char const *step );

void ComfortCheck ( char const *what, char const *step )
{

	std::string const name = what, all = step;
	std::string const first = all.substr ( 0, all.find ( ':' ) ), second = all.find ( ':' ) == std::string::npos ? "" : all.substr ( all.find ( ':' ) + 1 );
	if ( name == "ready" )			printf ( "Driver: check comfort ready\n" );
	else if ( name == "pay" )		Pay ( first, second );
	else if ( name == "note" )		Notes ( first );
	else if ( name == "ending" )	Endings ( first, second );
	else if ( name == "map" )		ShowMap ( first, second );
	else if ( name == "lan" )		ShowLan ( first, second );
	else if ( name == "same" || name == "entries" || name == "refused" || name == "change" || name == "copier" || name == "show" || name == "state" )
									Menus ( name, first );
	else if ( name == "link" )		Link ( first, second );
	else if ( name == "report" )	Reports ( first, second );
	else if ( name == "banks" )		Banks ();
	else if ( name == "answers" )	Answers ( first, atoi ( second.c_str () ) );
	else if ( name == "backup" )	Backup ( first, second == "job" );
	else if ( name == "oldbackup" )	OldBackup ( first );
	else if ( name == "route" )		RandomRoutes ( first );
	else							printf ( "Driver: check comfort %s is unknown\n", what );
	fflush ( stdout );

}

#endif
