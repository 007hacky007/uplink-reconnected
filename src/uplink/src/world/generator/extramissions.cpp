
/*

  Missions of the improved version: medical records and planted files

  */

#include "stdafx.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <sstream>
#include <string>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/message.h"
#include "world/person.h"
#include "world/player.h"
#include "world/rating.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/recordbank.h"
#include "world/generator/filetexts.h"
#include "world/generator/medical.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"

#include "mmgr.h"


MissionTerms MissionGenerator::MakeTerms ( Company *employer, int mindifficulty, int pay )
{

	MissionTerms terms;

	terms.difficulty = std::max ( mindifficulty, (int) NumberGenerator::RandomNormalNumber ( (float) mindifficulty, DIFFICULTY_MISSION_VARIANCE ) );

	float const average = (float) terms.difficulty * pay;
	terms.payment = (int) NumberGenerator::RandomNormalNumber ( average, average * PAYMENT_MISSION_VARIANCE );
	terms.payment = terms.payment / 100 * 100;

	terms.minrating = std::min ( terms.difficulty, 15 );
	terms.acceptrating = std::min ( terms.difficulty + NumberGenerator::RandomNumber ( 2 ), 16 );

	UplinkSnprintf ( terms.contact, sizeof ( terms.contact ), "internal@%s.net", NameGenerator::GenerateEmailDomain ( employer->name ) );

	std::ostringstream details;
	details << "Payment for this job is " << terms.payment << " credits." << std::endl
			<< "This job has been assigned an Uplink difficulty of " << terms.difficulty << "." << std::endl
			<< "An UplinkRating of " << Rating::GetUplinkRatingString ( terms.acceptrating )
			<< " or above will be sufficient for automatic acceptance." << std::endl << std::endl;
	terms.details = details.str ();

	return terms;

}

void MissionGenerator::Publish ( Mission *mission, Company *employer, MissionTerms const &terms )
{

	mission->SetEmployer     ( employer->name );
	mission->SetContact      ( terms.contact );
	mission->SetPayment      ( terms.payment, (int) ( terms.payment * 1.1 ) );
	mission->SetDifficulty   ( terms.difficulty );
	mission->SetMinRating    ( terms.minrating );
	mission->SetAcceptRating ( terms.acceptrating );
	mission->SetDetails		 ( terms.details.c_str () );

	if ( !game->IsRunning () ) {
		Date postdate;
		postdate.SetDate ( &(game->GetWorld ()->date) );
		postdate.AdvanceHour ( NumberGenerator::RandomNumber ( 96 ) * -1 );
		postdate.AdvanceMinute ( NumberGenerator::RandomNumber ( 60 ) * -1 );
		mission->SetCreateDate ( &postdate );
	}

	CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( cu );
	cu->CreateMission ( mission );

}


Mission *MissionGenerator::Generate_ChangeData_MedicalRecord ( Company *employer )
{

	UplinkAssert ( employer );

	// Worlds from before have no such computer

	Computer *target = game->GetWorld ()->GetComputer ( COMPUTERNAME_MEDICALDATABASE );
	if ( !target ) return NULL;

	enum { HEALTHY, SANE, ILL, PRESCRIPTION, NUM_KINDS };
	int const kind = NumberGenerator::RandomNumber ( NUM_KINDS );

	char const *field = kind == SANE ? "Psychology" : kind == PRESCRIPTION ? "Medications" : "Medical";

	// Somebody with something to hide, or without

	char query [64];
	UplinkSnprintf ( query, sizeof ( query ), "%s %s None", field, kind == HEALTHY || kind == SANE ? "!" : "=" );

	Record *record = target->recordbank.GetRandomRecord ( query );
	if ( !record || record->GetOBJECTID () != OID_MEDICALRECORD ) return NULL;

	Person *person = game->GetWorld ()->GetPerson ( record->getName () );
	if ( !person || strcmp ( record->getName (), game->GetWorld ()->GetPlayer ()->GetRealName () ) == 0 ) return NULL;

	// The new text of the field

	std::string wanted = "None";

	if ( kind == ILL || kind == PRESCRIPTION ) {
		wanted = NameGenerator::GenerateCondition ( kind == ILL ? 2 : 4 );
		if ( wanted.empty () || wanted.size () >= SIZE_MISSION_COMPLETION ) return NULL;
	}

	char const *description = NULL, *reason = NULL;
	std::ostringstream task;

	switch ( kind ) {

		case HEALTHY :
			description = "Give somebody a clean bill of health";
			reason = "Our insurance department would pay far more.";
			task << "The {man woman} below is about to take out life insurance, and an old illness stands in {his her} way." << std::endl
				 << "Clear the list of conditions, so that it reads \'None\'." << std::endl;
			break;

		case SANE :
			description = "Remove a diagnosis from a medical record";
			reason = "The position in question is an important one.";
			task << "The {man woman} below is our candidate for a position of trust. {His Her} record must not mention any "
					"psychological problem." << std::endl
				 << "Clear the field \'Psychology\', so that it reads \'None\'." << std::endl;
			break;

		case ILL :
			description = "Falsify a medical record";
			reason = "This person is costing us more.";
			task << "We would like to see the {man woman} below retire early, for reasons of health." << std::endl
				 << "Add this to {his her} list of conditions: " << wanted << std::endl;
			break;

		default :
			description = "Add a prescription to a medical record";
			reason = "Discretion is part of the price.";
			task << "The {man woman} below needs a medicine that no doctor will prescribe." << std::endl
				 << "Add this to {his her} medication: " << wanted << std::endl;
			break;

	}

	MissionTerms const terms = MakeTerms ( employer, MINDIFFICULTY_MISSION_CHANGEDATA_MEDICAL, PAYMENT_MISSION_CHANGEDATA_MEDICAL );

	std::ostringstream fulldetails;
	fulldetails << "Break into the " << target->name << ":" << std::endl
				<< "TARGET COMPUTER DATA :" << std::endl
				<< "   LOCATION: " << target->name << std::endl
				<< "   IP      : " << target->ip << std::endl
				<< std::endl
				<< task.str ()
				<< std::endl
				<< "TARGET INDIVIDUAL :" << std::endl
				<< "   NAME    : " << person->name << std::endl
				<< std::endl
				<< "Send a notice of completion to" << std::endl
				<< terms.contact << std::endl
				<< std::endl
				<< "END";

	Mission *mission = new Mission ();
	mission->SetTYPE			( MISSION_CHANGEDATA );
	mission->SetCompletion		( target->ip, person->name, field, wanted.c_str (), wanted.c_str () );
	mission->SetDescription		( description );
	mission->SetFullDetails		( fulldetails.str ().c_str (), person->female );
	mission->SetWhySoMuchMoney	( reason );
	mission->SetHowSecure		( "Expect a proxy, a monitor and an elliptic-curve cypher." );
	mission->SetWhoIsTheTarget	( "A patient. You don't need to know more." );
	mission->GiveLink			( target->ip );
	Publish ( mission, employer, terms );

	return mission;

}


Mission *MissionGenerator::Generate_PlantFile ( Company *employer, Computer *target, int mindifficulty )
{

	UplinkAssert ( employer );
	UplinkAssert ( target );

	if ( strcmp ( employer->name, target->companyname ) == 0 ) return NULL;

	MissionTerms const terms = MakeTerms ( employer, mindifficulty, PAYMENT_MISSION_PLANTFILE );

	int const size = NumberGenerator::RandomNumber ( 3 ) + 1;

	char title [SIZE_DATA_TITLE];
	UplinkStrncpy ( title, NameGenerator::GenerateDataName ( target->companyname, DATATYPE_DATA ), sizeof ( title ) );
	if ( target->databank.ContainsData ( title ) ) return NULL;

	// There has to be room for it

	if ( target->databank.FindValidPlacement ( size ) == (size_t) -1 )
		target->databank.setSize ( target->databank.GetSize () + size + 2 );

	char const *description = NULL, *task = NULL, *reason = NULL;

	int const story = NumberGenerator::RandomNumber ( FileTexts::NUM_STORIES );
	char storytext [4];
	UplinkSnprintf ( storytext, sizeof ( storytext ), "%d", story );

	switch ( story ) {

		case FileTexts::FALSEDOCUMENT :
			description = "Plant a document on a rival's file server";
			task = "Our lawyers intend to find this document on the computer below. It is not there yet.";
			reason = "Nobody may ever learn that it came from us.";
			break;

		case FileTexts::FALSERESEARCH :
			description = "Upload falsified research to a rival system";
			task = "The research in this file is wrong from the first page to the last. Our rival should have it for free.";
			reason = "It will cost them years.";
			break;

		default :
			description = "Leave a file on a remote system";
			task = "Somebody will collect this file from the computer below. It must look as if it had always been there.";
			reason = "The less you know the better.";
			break;

	}

	char sizetext [16];
	UplinkSnprintf ( sizetext, sizeof ( sizetext ), "%d", size );

	std::ostringstream fulldetails;
	fulldetails << "Thank you for working for " << employer->name << "." << std::endl
				<< std::endl
				<< task << std::endl
				<< std::endl
				<< "TARGET COMPUTER DATA :" << std::endl
				<< "   LOCATION: " << target->name << std::endl
				<< "   IP      : " << target->ip << std::endl
				<< "   FILENAME: " << title << std::endl
				<< "   FILESIZE: " << size << " GB" << std::endl
				<< std::endl
				<< "You receive the file with a mail of its own. Copy it to the file server of the target." << std::endl
				<< std::endl
				<< "Send a notice of completion to" << std::endl
				<< terms.contact << std::endl
				<< std::endl
				<< "END";

	Mission *mission = new Mission ();
	mission->SetTYPE			( MISSION_PLANTFILE );
	mission->SetCompletion		( target->ip, title, sizetext, storytext, NULL );
	mission->SetDescription		( description );
	mission->SetFullDetails		( fulldetails.str ().c_str () );
	mission->SetWhySoMuchMoney	( reason );
	mission->SetHowSecure		( "You will need to disable the Proxy server to write to their file server." );
	mission->SetWhoIsTheTarget	( target->companyname );
	mission->GiveLink			( target->ip );
	Publish ( mission, employer, terms );

	return mission;

}

void MissionGenerator::SendFileToPlant ( Mission *mission, Person *person )
{

	UplinkAssert ( mission );
	UplinkAssert ( person );

	Data *data = new Data ();
	data->SetTitle ( mission->completionB );
	data->SetDetails ( DATATYPE_DATA, atoi ( mission->completionC ) );
	int const story = *mission->completionD ? atoi ( mission->completionD ) : FileTexts::DEADDROP;
	VLocation *vl = game->GetWorld ()->GetVLocation ( mission->completionA );
	FileTexts::MarkPlant ( data, story, vl && vl->GetComputer () ? vl->GetComputer ()->companyname : "" );

	std::ostringstream body;
	body << "This is the file for the job you accepted:" << std::endl
		 << mission->description << std::endl
		 << std::endl
		 << FileTexts::PlantMail ( story ) << std::endl
		 << std::endl
		 << "Keep it in the storage of your gateway until you have reached the target. A firewall lets nobody write there, "
			"so if they have one, disable or bypass it first." << std::endl;

	Message *message = new Message ();
	message->SetFrom ( mission->contact );
	message->SetTo ( person->name );
	message->SetSubject ( "The file for your job" );
	message->SetBody ( body.str ().c_str () );
	message->AttachData ( data );
	message->Send ();

}

bool MissionGenerator::IsMissionComplete_PlantFile ( Mission *mission, Person *person, Message *message )
{

	UplinkAssert ( mission );

	VLocation *vl = game->GetWorld ()->GetVLocation ( mission->completionA );
	UplinkAssert ( vl );
	Computer *comp = vl->GetComputer ();
	UplinkAssert ( comp );

	DataBank *databank = &(comp->databank);

	for ( size_t i = 0; i < databank->GetDataSize (); ++i ) {

		Data *data = databank->GetDataFile (i);
		if ( !data || strcmp ( data->title, mission->completionB ) != 0 ) continue;

		if ( data->corrupt > 0 ) {
			MissionNotCompleted ( mission, person, message, "The file on the target computer is corrupt." );
			return false;
		}

		MissionCompleted ( mission, person, message );
		return true;

	}

	// Who has lost the file gets it again

	Player *player = game->GetWorld ()->GetPlayer ();
	bool lost = !player->GetGateway ( GATEWAYSTATUS_FILES )->databank.ContainsData ( mission->completionB );
	for ( size_t i = 0; i < player->messages.size () && lost; ++i ) {
		Data *data = player->messages.get (i)->get ();
		if ( data && strcmp ( data->title, mission->completionB ) == 0 ) lost = false;
	}

	if ( lost ) SendFileToPlant ( mission, player );

	MissionNotCompleted ( mission, person, message, lost ? "We cannot find the file on the target computer. You receive it once more."
														 : "We cannot find the file on the target computer." );
	return false;

}
