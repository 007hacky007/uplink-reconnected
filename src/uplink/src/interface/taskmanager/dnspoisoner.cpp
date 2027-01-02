#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <stdio.h>
#include <string.h>

#include <algorithm>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "options/options.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/generator/falsepages.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"

#include "interface/taskmanager/dnspoisoner.h"

#include "mmgr.h"


static int const WIDTH = 300;
static int const ROW = 15;
static int const BAR = 80;
static int const TAKE = 45;
static float const TICKS = 600.0f;						// Ten seconds


static FalsePages &Pages ()
{

	return game->GetWorld ()->plotgenerator.falsepages;

}


DnsPoisoner::DnsPoisoner () : WindowTask ( "dnspoisoner", "DNS Poisoner", WIDTH )
{

	messageend = 0;
	ticksdone = 0.0f;
	if ( app->GetOptions ()->GetOptionValue ( "graphics_screenheight" ) >= 700 ) top = 480;		// The login screens and records stay free

}

Computer *DnsPoisoner::Place ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	if ( !player->IsConnected () ) return NULL;
	Computer *comp = player->GetRemoteHost ()->GetComputer ();
	UplinkAssert ( comp );
	return FalsePages::Level ( comp ) ? comp : NULL;

}

std::string DnsPoisoner::PlaceName ()
{

	Computer const *comp = Place ();
	if ( !comp ) return "";
	char text [64];
	UplinkSnprintf ( text, sizeof ( text ), "%s;%d", comp->ip, (int) game->GetWorld ()->GetPlayer ()->GetConnection ()->bounceid );
	return text;

}

std::string DnsPoisoner::View () const
{

	Computer const *comp = Place ();
	if ( comp ) return PlaceName () + ( Pages ().Find ( comp->companyname ) ? " +" : " -" );

	std::string text = "list";
	for ( size_t i = 0; i < Pages ().Count (); ++i ) text += " " + Pages ().Get (i)->company;
	return text;

}

void DnsPoisoner::CreateParts ()
{

	view = View ();
	Computer const *comp = Place ();
	if ( !comp ) {
		CreateList ();
		return;
	}

	AddPart ( "border", 0, 0, 13, WIDTH, ROW, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "border" ).c_str (), BorderDraw, NULL, NULL, NULL );
	AddPart ( "progress", 0, 0, 14, 0, ROW - 2, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "progress" ).c_str (), ProgressDraw, NULL, NULL, NULL );

	bool const there = Pages ().Find ( comp->companyname ) != NULL;
	AddPart ( "status", 0, 0, 13 + ROW, there ? WIDTH : WIDTH - 60, ROW, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "status" ).c_str (), PanelDraw, NULL, NULL, NULL );
	if ( there ) return;
	AddPart ( "go", 0, WIDTH - 60, 13 + ROW, 60, ROW, "Poison", "Lead the customers of this company to your own page" );
	EclRegisterButtonCallback ( PartName ( "go" ).c_str (), StartClick );

}

void DnsPoisoner::CreateList ()
{

	int y = 13;

	for ( size_t i = 0; i < Pages ().Count (); ++i ) {
		int const number = (int) i;
		AddPart ( "page", number, 0, y, WIDTH - BAR - TAKE, ROW, "", "Your page and how many logins it has collected" );
		EclRegisterButtonCallbacks ( PartName ( "page", number ).c_str (), PanelDraw, NULL, NULL, NULL );
		AddPart ( "barborder", number, WIDTH - BAR - TAKE, y, BAR, ROW, "", "" );
		EclRegisterButtonCallbacks ( PartName ( "barborder", number ).c_str (), BorderDraw, NULL, NULL, NULL );
		AddPart ( "bar", number, WIDTH - BAR - TAKE, y + 1, 0, ROW - 2, "Suspicion", "When it is full, the page is found" );
		EclRegisterButtonCallbacks ( PartName ( "bar", number ).c_str (), ProgressDraw, NULL, NULL, NULL );
		AddPart ( "fetch", number, WIDTH - TAKE, y, TAKE, ROW, "Take", "Copy the list into your storage and close the page" );
		EclRegisterButtonCallback ( PartName ( "fetch", number ).c_str (), FetchClick );
		y += ROW;
	}

	AddPart ( "status", 0, 0, y, WIDTH, ROW, "", "" );
	EclRegisterButtonCallbacks ( PartName ( "status" ).c_str (), PanelDraw, NULL, NULL, NULL );

}

void DnsPoisoner::Say ( char const *text )
{

	message = text;
	messageend = (int) EclGetAccurateTime () + 4000;
	SetText ( "status", 0, text );

}

void DnsPoisoner::ShowState ()
{

	char text [192];
	Computer const *comp = Place ();

	if ( !comp ) {

		for ( size_t i = 0; i < Pages ().Count (); ++i ) {
			FalsePages::Page const *page = Pages ().Get (i);
			UplinkSnprintf ( text, sizeof ( text ), "%d %s  %s", page->logins, page->logins == 1 ? "login" : "logins", page->company.c_str () );
			if ( strlen ( text ) > 32 ) strcpy ( text + 29, "..." );
			SetText ( "page", (int) i, text );
			SetWidth ( "bar", (int) i, std::min ( BAR, (int) ( BAR * page->suspicion / 100 ) ) );
		}
		UplinkSnprintf ( text, sizeof ( text ), Pages ().Count () ? "%d of %d pages" : "No pages. They are made on a name server", (int) Pages ().Count (), FALSEPAGE_MOST );

	}
	else {

		FalsePages::Page const *page = Pages ().Find ( comp->companyname );
		if ( !place.empty () )	UplinkStrncpy ( text, "Changing the record...", sizeof ( text ) );
		else if ( !page )		UplinkSnprintf ( text, sizeof ( text ), "Detector level %d", FalsePages::Level ( comp ) );
		else					UplinkSnprintf ( text, sizeof ( text ), "%d %s. Take the list from home", page->logins, page->logins == 1 ? "login" : "logins" );
		if ( page ) {
			SetWidth ( "progress", 0, std::min ( WIDTH, (int) ( WIDTH * page->suspicion / 100 ) ) );
			SetText ( "progress", 0, "Suspicion" );
		}

	}

	SetText ( "status", 0, (int) EclGetAccurateTime () < messageend ? message.c_str () : text );

}

void DnsPoisoner::StartClick ( EclButton *button )
{

	DnsPoisoner *task = (DnsPoisoner *) FromButton ( button );
	Computer *comp = Place ();
	if ( !task->place.empty () || !comp ) return;

	if ( game->GetInterface ()->GetRemoteInterface ()->security_level != 1 ) {
		task->Say ( "Error: Not admin" );
		return;
	}
	task->place = PlaceName ();
	task->ticksdone = 0.0f;
	if ( comp->security.IsRunning_Monitor () ) game->GetWorld ()->GetPlayer ()->GetConnection ()->BeginTrace ();
	SgPlaySound ( "sounds/runsoftware.wav", true );

}

void DnsPoisoner::FetchClick ( EclButton *button )
{

	int number = 0;
	DnsPoisoner *task = (DnsPoisoner *) FromButton ( button, &number );
	FalsePages::Page const *page = Pages ().Get ( number );
	if ( !page ) return;
	std::string const company = page->company;
	std::string login;
	char const *problem = Pages ().Fetch ( company, login );
	task->Say ( problem ? problem : login.empty () ? "Copied to storage" : ( "Also works: " + login ).c_str () );

}

void DnsPoisoner::Finish ()
{

	place = "";
	char const *problem = Pages ().Plant ( Place (), (int) version );
	SetWidth ( "progress", 0, 0 );
	Say ( problem ? problem : "Done. The log of it is still there" );

}

void DnsPoisoner::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	if ( !place.empty () ) {
		if ( PlaceName () != place ) place = "";
		else {
			ticksdone += n;
			SetWidth ( "progress", 0, std::min ( WIDTH, (int) ( WIDTH * ticksdone / TICKS ) ) );
			if ( ticksdone >= TICKS ) Finish ();
		}
	}

	// Another place, or a page more or less

	if ( view != View () ) {
		RemoveInterface ();
		CreateInterface ();
	}
	ShowState ();

}
