
#include <stdio.h>
#include <string.h>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "game/game.h"

#include "world/world.h"
#include "world/person.h"
#include "world/player.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/generator/medical.h"
#include "world/generator/retina.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/medicalscreen_interface.h"

#include "mmgr.h"


struct MedicalBox
{
	char const *button;
	char const *field;							// Its name in the record
	char const *title;
	int x, y, width, height;
	bool editable;
};

static MedicalBox const BOXES [] = {
	{ "medical_name",		RECORDBANK_NAME,	"Name",				180, 130, 190, 15, false },
	{ "medical_dob",		"DOB",				"Date of Birth",	180, 170, 190, 15, false },
	{ "medical_blood",		"BloodType",		"Blood Type",		180, 210, 190, 15, false },
	{ "medical_policy",		"Policy",			"Insurance Policy",	180, 250, 190, 15, false },
	{ "medical_conditions",	"Medical",			"Conditions",		390, 130, 190, 55, true },
	{ "medical_medication",	"Medications",		"Medication",		390, 210, 190, 40, true },
	{ "medical_allergies",	"Allergies",		"Allergies",		390, 275, 190, 40, true },
	{ "medical_psychology",	"Psychology",		"Psychology",		180, 290, 190, 25, true }
};

static int const NUM_BOXES = sizeof ( BOXES ) / sizeof ( BOXES [0] );


MedicalScreenInterface::MedicalScreenInterface ()
{

	recordindex = -1;
	lastupdate = 0;

}

void MedicalScreenInterface::ValueDraw ( EclButton *button, bool highlighted, bool clicked )
{

	textbutton_draw ( button, highlighted, true );

}

MedicalRecord *MedicalScreenInterface::GetShown () const
{

	if ( recordindex == -1 ) return NULL;
	return (MedicalRecord *) GetComputerScreen ()->GetComputer ()->recordbank.GetRecord ( recordindex );

}

void MedicalScreenInterface::ShowRecord ()
{

	MedicalRecord *record = GetShown ();

	for ( int i = 0; i < NUM_BOXES; ++i ) {

		char const *value = "";

		if ( record )
			value = strcmp ( BOXES [i].field, "BloodType" ) == 0 ? MedicalGenerator::BloodType ( record->getBloodType () )
																 : record->getFieldValue ( BOXES [i].field );
		else if ( i == 0 )
			value = "Record Not Found";

		EclGetButton ( BOXES [i].button )->SetCaption ( value );

	}

	Person *person = record ? game->GetWorld ()->GetPerson ( record->getName () ) : NULL;
	char photo [64];
	UplinkSnprintf ( photo, sizeof ( photo ), "records/photo%d.png", person ? person->photoindex : 0 );
	button_assignbitmap ( "medical_photo", photo );

}

void MedicalScreenInterface::RetinaClick ( EclButton *button )
{

	MedicalScreenInterface *thisint = (MedicalScreenInterface *) GetInterfaceScreen ( SCREEN_MEDICALSCREEN );
	MedicalRecord *record = thisint->wanted.empty () ? thisint->GetShown () : NULL;
	Person *person = record ? game->GetWorld ()->GetPerson ( record->getName () ) : NULL;
	if ( person ) Retina::DownloadSample ( person );

}

void MedicalScreenInterface::SetSearchName ( char const *newname )
{

	char *lower = LowerCaseString ( newname );
	wanted = lower;
	delete [] lower;

	recordindex = GetComputerScreen ()->GetComputer ()->recordbank.FindNextRecord ( OID_MEDICALRECORD );

}

void MedicalScreenInterface::Update ()
{

	// Like the other databases it turns the pages until it is there

	if ( wanted.empty () || !IsVisible () ) return;
	if ( (int) EclGetAccurateTime () - lastupdate < 25 ) return;
	lastupdate = (int) EclGetAccurateTime ();

	ShowRecord ();

	MedicalRecord *record = GetShown ();
	if ( !record ) {
		wanted = "";
		EclRemoveButton ( "medical_commit" );						// Nothing to change
		return;
	}

	char *name = LowerCaseString ( record->getName () );
	bool const found = ( wanted == name );
	delete [] name;

	if ( found ) {
		wanted = "";
		if ( game->GetWorld ()->GetPerson ( record->getName () ) ) {
			EclRegisterButton ( 30, 300, 128, 15, "Copy retina scan", "Copy the biometric file of this person into your storage, 2 GB", "retina_download" );
			EclRegisterButtonCallback ( "retina_download", RetinaClick );
		}
	}
	else			recordindex = GetComputerScreen ()->GetComputer ()->recordbank.FindNextRecord ( OID_MEDICALRECORD, recordindex );

}

void MedicalScreenInterface::CommitClick ( EclButton *button )
{

	( (MedicalScreenInterface *) GetInterfaceScreen ( SCREEN_MEDICALSCREEN ) )->Commit ();

}

void MedicalScreenInterface::Commit ()
{

	MedicalRecord *record = GetShown ();
	if ( !record || !wanted.empty () ) return;

	Computer *comp = GetComputerScreen ()->GetComputer ();

	if ( comp->security.IsRunning_Proxy () ) {
		create_msgbox ( "Error", "Denied access by Proxy Server" );
		return;
	}

	for ( int i = 0; i < NUM_BOXES; ++i ) {
		if ( !BOXES [i].editable ) continue;
		char const *value = EclGetButton ( BOXES [i].button )->caption;
		record->setFieldValue ( BOXES [i].field, *value ? value : "None" );
	}

	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date),
						 game->GetWorld ()->GetPlayer ()->GetConnection ()->GetGhost (), "PLAYER" );
	log->SetData1 ( "Changed a medical record" );
	comp->logbank.AddLog ( log );

	create_msgbox ( "Success", "Medical Record updated" );
	ShowRecord ();

}

void MedicalScreenInterface::CloseClick ( EclButton *button )
{

	GenericScreen *gs = (GenericScreen *) game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ();
	UplinkAssert (gs);

	game->GetInterface ()->GetRemoteInterface ()->RunScreen ( gs->nextpage, gs->GetComputer () );

}

bool MedicalScreenInterface::EscapeKeyPressed ()
{

	CloseClick ( NULL );
	return true;

}

void MedicalScreenInterface::Create ( ComputerScreen *newcs )
{

	UplinkAssert (newcs);
	cs = newcs;

	if ( IsVisible () ) return;

	bool const change = game->GetInterface ()->GetRemoteInterface ()->security_level <= 2;

	EclRegisterButton ( 80, 60, 350, 25, GetComputerScreen ()->maintitle, "", "medical_maintitle" );
	EclRegisterButtonCallbacks ( "medical_maintitle", DrawMainTitle, NULL, NULL, NULL );
	EclRegisterButton ( 80, 80, 350, 20, GetComputerScreen ()->subtitle, "", "medical_subtitle" );
	EclRegisterButtonCallbacks ( "medical_subtitle", DrawSubTitle, NULL, NULL, NULL );

	EclRegisterButton ( 30, 130, 128, 160, "", "Shows the person's photograph", "medical_photo" );
	button_assignbitmap ( "medical_photo", "records/photo0.png" );

	for ( int i = 0; i < NUM_BOXES; ++i ) {

		MedicalBox const &box = BOXES [i];
		bool const editable = change && box.editable;
		std::string const title = std::string ( box.button ) + "title";

		EclRegisterButton ( box.x, box.y, box.width, 15, box.title, "", title.c_str () );
		EclRegisterButtonCallbacks ( title.c_str (), button_draw, NULL, NULL, NULL );
		EclRegisterButton ( box.x, box.y + 15, box.width, box.height, i ? "" : "logging on...", "", box.button );
		EclRegisterButtonCallbacks ( box.button, ValueDraw, NULL, editable ? button_click : NULL, editable ? button_highlight : NULL );
		if ( editable ) EclMakeButtonEditable ( box.button, EclButton::EDITABLE_LINES );

	}

	if ( change ) {
		EclRegisterButton ( 30, 335, 128, 15, "Commit", "Commit all changes made", "medical_commit" );
		EclRegisterButtonCallback ( "medical_commit", CommitClick );
	}

	EclRegisterButton ( 30, 355, 128, 15, "Done", "Close this screen", "medical_close" );
	EclRegisterButtonCallback ( "medical_close", CloseClick );

}

void MedicalScreenInterface::Remove ()
{

	if ( !IsVisible () ) return;

	char const *names [] = { "medical_maintitle", "medical_subtitle", "medical_photo", "medical_commit", "medical_close", "retina_download" };
	for ( size_t i = 0; i < sizeof ( names ) / sizeof ( names [0] ); ++i ) EclRemoveButton ( names [i] );

	for ( int i = 0; i < NUM_BOXES; ++i ) {
		EclRemoveButton ( BOXES [i].button );
		EclRemoveButton ( ( std::string ( BOXES [i].button ) + "title" ).c_str () );
	}

}

bool MedicalScreenInterface::IsVisible ()
{

	return ( EclGetButton ( "medical_photo" ) != NULL );

}

GenericScreen *MedicalScreenInterface::GetComputerScreen () const
{

	UplinkAssert (cs);
	return (GenericScreen *) cs;

}

int MedicalScreenInterface::ScreenID () const
{

	return SCREEN_MEDICALSCREEN;

}
