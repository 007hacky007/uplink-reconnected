/*

  Comfort check

	What a test build tells about the repairs and shortcuts of version 1.5.
	Builds for players leave it out

  */

#ifndef MOD_PORT

#include <unistd.h>
#include <sstream>

#include <GL/gl.h>

#include "stdafx.h"

#include "eclipse.h"

#include "app/opengl_interface.h"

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
	for ( int still = 0, i = 0; still < 15 && i < 400; ++i ) {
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


void ComfortCheck ( char const *what, char const *step );

void ComfortCheck ( char const *what, char const *step )
{

	std::string const name = what, all = step;
	std::string const first = all.substr ( 0, all.find ( ':' ) ), second = all.find ( ':' ) == std::string::npos ? "" : all.substr ( all.find ( ':' ) + 1 );
	if ( name == "ready" )			printf ( "Driver: check comfort ready\n" );
	else if ( name == "pay" )		Pay ( first, second );
	else if ( name == "note" )		Notes ( first );
	else							printf ( "Driver: check comfort %s is unknown\n", what );
	fflush ( stdout );

}

#endif
