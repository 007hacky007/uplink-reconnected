#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <string.h>

#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"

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
#include "interface/localinterface/pcsecure_interface.h"

#include "mmgr.h"


static int const LINE = 17;
static char const *const PARTS [] = { "who", "step", "cut", "firewall", "traceback", "vault" };
static int const NUMPARTS = sizeof ( PARTS ) / sizeof ( PARTS [0] );


static BreakIn &TheBreakIn ()
{

	return game->GetWorld ()->plotgenerator.breakin;

}

PcSecureInterface::PcSecureInterface ()
	: RowsInterface ( "pcsecure", "PC SECURE",
					  "There is nothing in your\nmemory.",
					  "Put this into the vault, or take it out again" )
{
}

int PcSecureInterface::Above () const
{

	return NUMPARTS * LINE + 5;

}

DataBank &PcSecureInterface::Memory ()
{

	return game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_FILES )->databank;

}

void PcSecureInterface::CutClick ( EclButton *button )
{

	if ( !TheBreakIn ().CutLine () ) SgPlaySound ( "sounds/failure.wav", true );

}

void PcSecureInterface::FirewallClick ( EclButton *button )
{

	TheBreakIn ().Switch ( true );

}

void PcSecureInterface::TraceBackClick ( EclButton *button )
{

	TheBreakIn ().Switch ( false );

}

void PcSecureInterface::Read ()
{

	files.clear ();
	DataBank const &memory = Memory ();
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Data const *file = memory.GetDataFile (i);
		if ( !file ) continue;
		Row row;
		row.title = file->title;
		char details [64];
		if ( file->TYPE == DATATYPE_PROGRAM ) { UplinkSnprintf ( details, sizeof ( details ), "%s, v%.1f", BreakIn::InVault ( file ) ? "In the vault" : "Program", file->version ); }
		else								  { UplinkSnprintf ( details, sizeof ( details ), "%s, %d GB", BreakIn::InVault ( file ) ? "In the vault" : "File", file->size ); }
		row.details = details;
		rows.push_back ( row );
		files.push_back ( i );
	}

}

void PcSecureInterface::Click ( int index, char const *buttonname )
{

	Data *file = Memory ().GetDataFile ( files [index] );
	if ( !file ) return;
	if ( BreakIn::VaultSize () == 0 )
		create_msgbox ( "PC Secure", "You need PC_Vault in your storage for this." );
	else if ( !BreakIn::Protect ( file ) )
		create_msgbox ( "PC Secure", "The vault is full. Take something out of it first." );
	SetRows ();
	ShowParts ();

}

void PcSecureInterface::AddPart ( char const *part, int y, char const *tooltip, void (*click) ( EclButton *button ) )
{

	std::string const name = Name ( part );
	EclRegisterButton ( screenw - panelwidth, y, panelwidth - 7, LINE - 2, " ", tooltip, name.c_str () );
	if ( click )	EclRegisterButtonCallback ( name.c_str (), click );
	else			EclRegisterButtonCallbacks ( name.c_str (), text_draw, NULL, NULL, NULL );

}

void PcSecureInterface::SetText ( char const *part, std::string const &text )
{

	std::string const name = Name ( part );
	EclButton *button = EclGetButton ( name.c_str () );
	if ( !button || text == button->caption ) return;
	button->SetCaption ( text.c_str () );
	EclDirtyButton ( name.c_str () );

}

void PcSecureInterface::ShowParts ()
{

	static char const *const steps [] = { " ", "They are getting in", "They are looking around", "They are taking something" };
	BreakIn const &breakin = TheBreakIn ();
	char text [96];

	SetText ( "who", !breakin.Running () ? "Nobody is connected" : breakin.Name ().empty () ? "Somebody is connected" : breakin.Name () + " is connected" );
	if ( breakin.Running () ) { UplinkSnprintf ( text, sizeof ( text ), "%s, %d%%", steps [breakin.Step ()], (int) ( breakin.Done () * 100.0f ) ); }
	else					  { UplinkSnprintf ( text, sizeof ( text ), "Visits in 30 days: %d", (int) breakin.Visits ().size () ); }
	SetText ( "step", text );
	SetText ( "cut", breakin.Running () ? "Cut the line" : "The lock is closed" );

	int const wall = BreakIn::Version ( "PC_Firewall" ), trace = BreakIn::Version ( "PC_TraceBack" );
	if ( wall == 0 ) { UplinkSnprintf ( text, sizeof ( text ), "%s", "No PC_Firewall" ); }
	else			 { UplinkSnprintf ( text, sizeof ( text ), "Firewall v%d: %s", wall, breakin.IsOn ( true ) ? "on" : "off" ); }
	SetText ( "firewall", text );

	float const done = breakin.TraceDone ();
	if ( trace == 0 )						{ UplinkSnprintf ( text, sizeof ( text ), "%s", "No PC_TraceBack" ); }
	else if ( done >= 0.0f && done < 1.0f )	{ UplinkSnprintf ( text, sizeof ( text ), "Trace Back v%d: %d%%", trace, (int) ( done * 100.0f ) ); }
	else									{ UplinkSnprintf ( text, sizeof ( text ), "Trace Back v%d: %s", trace, breakin.Traced () ? "done" : breakin.IsOn ( false ) ? "on" : "off" ); }
	SetText ( "traceback", text );

	if ( BreakIn::VaultSize () == 0 ) { UplinkSnprintf ( text, sizeof ( text ), "%s", "No PC_Vault" ); }
	else							  { UplinkSnprintf ( text, sizeof ( text ), "Vault v%d: %d of %d used", BreakIn::Version ( "PC_Vault" ), BreakIn::Vaulted (), BreakIn::VaultSize () ); }
	SetText ( "vault", text );

}

void PcSecureInterface::Create ()
{

	if ( IsVisible () ) return;

	RowsInterface::Create ();

	int y = paneltop + 25;
	AddPart ( "who", y, "", NULL );
	AddPart ( "step", y += LINE, "", NULL );
	AddPart ( "cut", y += LINE, BreakIn::CutIsFree () ? "Throw out whoever is connected. Your next gateway takes over the line" : "Throw out whoever is connected. You cannot connect anywhere for 12 hours", CutClick );
	AddPart ( "firewall", y += LINE, "Switch PC_Firewall on or off", FirewallClick );
	AddPart ( "traceback", y += LINE, "Switch PC_TraceBack on or off. It starts by itself when somebody comes", TraceBackClick );
	AddPart ( "vault", y += LINE, "", NULL );
	ShowParts ();

}

void PcSecureInterface::Remove ()
{

	if ( !IsVisible () ) return;

	RowsInterface::Remove ();
	for ( int i = 0; i < NUMPARTS; ++i ) EclRemoveButton ( Name ( PARTS [i] ).c_str () );

}

void PcSecureInterface::Update ()
{

	if ( time ( NULL ) <= lastupdate || !IsVisible () ) return;
	RowsInterface::Update ();
	ShowParts ();

}

int PcSecureInterface::ScreenID () const
{

	return SCREEN_PCSECURE;

}
