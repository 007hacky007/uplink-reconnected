#ifdef WIN32
#include <windows.h>
#endif

#include <algorithm>

#include <stdio.h>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/breakin.h"

#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/terminal_interface.h"
#include "interface/scrollbox.h"

#include "mmgr.h"


static int const MOSTGATEWAYS = 5;
static int const LINE = 17;
static int const BLOCK = 58;						// A name and three lines


static BreakIn &TheBreakIn ()
{

	return game->GetWorld ()->plotgenerator.breakin;

}

static LList <Gateway *> &Gateways ()
{

	return game->GetWorld ()->GetPlayer ()->gateways;

}

static int Count ()
{

	return std::min ( (int) Gateways ().size (), MOSTGATEWAYS );

}


TerminalInterface::TerminalInterface ()
	: RowsInterface ( "terminal", "TERMINAL SERVER",
					  "There is nothing in the\nmemory of this gateway.",
					  "Click this, and then the gateway to move it to" )
{

	shown = 0;
	source = 0;
	chosen = -1;

}

int TerminalInterface::Above () const
{

	return shown * BLOCK + LINE + 5;

}

void TerminalInterface::GatewayClick ( EclButton *button )
{

	int number = 0;
	sscanf ( button->name, "%*s %d", &number );
	LocalInterface *panel = game->GetInterface ()->GetLocalInterface ();
	if ( panel->InScreen () == SCREEN_TERMINAL ) ( (TerminalInterface *) panel->GetInterfaceScreen () )->ClickGateway ( number );

}

// Shows its files, or moves the chosen one to it

void TerminalInterface::ClickGateway ( int number )
{

	if ( number >= Count () || source >= Count () ) return;

	if ( chosen != -1 && number != source ) {
		std::string const problem = TheBreakIn ().Move ( Gateways ().get ( source ), chosen, Gateways ().get ( number ) );
		if ( !problem.empty () ) create_msgbox ( "Terminal Server", ( problem + "." ).c_str () );
	}
	else if ( number != source ) {
		source = number;
		offset = 0;
		ScrollBox *scroll = ScrollBox::GetScrollBox ( Name ( "scroll" ).c_str () );
		if ( scroll ) scroll->SetCurrentIndex ( 0 );
	}
	chosen = -1;
	SetRows ();
	ShowGateways ();

}

void TerminalInterface::Read ()
{

	files.clear ();
	if ( source >= Count () ) source = 0;
	DataBank const &memory = Gateways ().get ( source )->databank;
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Data const *file = memory.GetDataFile (i);
		if ( !file ) continue;
		Row row;
		row.title = file->title;
		char details [64];
		UplinkSnprintf ( details, sizeof ( details ), "%s%d GB", chosen == (int) i ? "Click a gateway for it, " : file->TYPE == DATATYPE_PROGRAM ? "Program, " : "File, ", (int) file->size );
		row.details = details;
		rows.push_back ( row );
		files.push_back ( (int) i );
	}

}

void TerminalInterface::Click ( int index, char const *buttonname )
{

	chosen = chosen == files [index] ? -1 : files [index];
	SetRows ();
	ShowGateways ();

}

std::string TerminalInterface::Tasks ( Gateway const *gateway )
{

	static char const *const names [] = { "Screens", "CPU", "Update", "Data", "Staging", "Development" };	// As the Administration Panel calls them
	std::string has, lacks;
	int count = 0, missing = 0;
	for ( int i = 0; i < ( gateway->HasHUDUpgrade ( HUDUPGRADE_CPPCLIENT ) ? 6 : 5 ); ++i ) {
		bool const on = ( gateway->status & ( 1 << i ) ) != 0;
		std::string &text = on ? has : lacks;
		text += ( text.empty () ? "" : ", " ) + std::string ( names [i] );
		++( on ? count : missing );
	}
	if ( count == 0 ) return "No tasks";
	if ( missing == 0 ) return "All tasks";
	return count > 3 ? "All but " + lacks : has;						// The panel is narrow

}

void TerminalInterface::SetText ( std::string const &name, std::string const &text )
{

	EclButton *button = EclGetButton ( name.c_str () );
	if ( !button || text == button->caption ) return;
	button->SetCaption ( text.c_str () );
	EclDirtyButton ( name.c_str () );

}

void TerminalInterface::ShowGateways ()
{

	static char const *const steps [] = { "", "getting in", "looking around", "taking something" };
	BreakIn const &breakin = TheBreakIn ();

	for ( int i = 0; i < std::min ( shown, Count () ); ++i ) {

		Gateway const *gateway = Gateways ().get (i);
		SetText ( Name ( "gateway", i ), std::string ( i == source ? "> " : "" ) + gateway->name );

		int used = 0;
		for ( size_t j = 0; j < gateway->databank.GetDataSize (); ++j ) if ( gateway->databank.GetDataFile (j) ) used += (int) gateway->databank.GetDataFile (j)->size;
		int const size = (int) gateway->databank.GetSize (), visits = breakin.VisitsOf ( gateway );
		char text [160];
		if ( breakin.Visited ( gateway ) ) { UplinkSnprintf ( text, sizeof ( text ), "%s: %d of %d GB\n%s\nSomebody is %s", gateway->OutsideIP (), used, size, Tasks ( gateway ).c_str (), steps [breakin.Step ()] ); }
		else							   { UplinkSnprintf ( text, sizeof ( text ), "%s: %d of %d GB\n%s\nNobody is connected, %d %s", gateway->OutsideIP (), used, size, Tasks ( gateway ).c_str (), visits, visits == 1 ? "visit" : "visits" ); }
		SetText ( Name ( "details", i ), text );

	}

	std::string const state = breakin.State ();
	SetText ( Name ( "state" ), !state.empty () ? state : shown > 1 ? "Click a file, then a gateway" : "Only one gateway" );

}

void TerminalInterface::Create ()
{

	if ( IsVisible () ) return;

	shown = Count ();
	RowsInterface::Create ();

	int const x = screenw - panelwidth, width = panelwidth - 7;
	int y = paneltop + 25;
	for ( int i = 0; i < shown; ++i ) {
		std::string const name = Name ( "gateway", i ), details = Name ( "details", i );
		EclRegisterButton ( x, y, width, LINE - 2, " ", "Show the files of this gateway, or move the chosen file to it", name.c_str () );
		EclRegisterButtonCallback ( name.c_str (), GatewayClick );
		EclRegisterButton ( x, y + LINE - 4, width, BLOCK - LINE, " ", "Storage, tasks, and who was here in the last 30 days", details.c_str () );
		EclRegisterButtonCallbacks ( details.c_str (), text_draw, NULL, NULL, NULL );
		y += BLOCK;
	}
	EclRegisterButton ( x, y, width, LINE - 2, " ", "", Name ( "state" ).c_str () );
	EclRegisterButtonCallbacks ( Name ( "state" ).c_str (), text_draw, NULL, NULL, NULL );
	ShowGateways ();

}

void TerminalInterface::Remove ()
{

	if ( !IsVisible () ) return;

	RowsInterface::Remove ();
	for ( int i = 0; i < shown; ++i ) {
		EclRemoveButton ( Name ( "gateway", i ).c_str () );
		EclRemoveButton ( Name ( "details", i ).c_str () );
	}
	EclRemoveButton ( Name ( "state" ).c_str () );

}

void TerminalInterface::Update ()
{

	if ( time ( NULL ) <= lastupdate || !IsVisible () ) return;
	if ( shown != Count () ) {								// One is new or lost
		Remove ();
		chosen = -1;
		Create ();
	}
	RowsInterface::Update ();
	ShowGateways ();

}

int TerminalInterface::ScreenID () const
{

	return SCREEN_TERMINAL;

}
