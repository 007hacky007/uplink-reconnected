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

#include "interface/scrollbox.h"

#define protected public
#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/lan_interface.h"
#include "interface/localinterface/worldmap/worldmap_layout.h"
#include "world/computer/lanmonitor.h"
#include "world/darwinia.h"
#include "world/scheduler/eventscheduler.h"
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
#include "interface/remoteinterface/dishcities.h"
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
	if ( state == "never" ) backup->databank.Forget ();						// Nobody has looked at them yet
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
	else if ( name == "banks" )		Banks ();
	else if ( name == "answers" )	Answers ( first, atoi ( second.c_str () ) );
	else if ( name == "backup" )	Backup ( first, second == "job" );
	else if ( name == "oldbackup" )	OldBackup ( first );
	else if ( name == "route" )		RandomRoutes ( first );
	else							printf ( "Driver: check comfort %s is unknown\n", what );
	fflush ( stdout );

}

#endif
