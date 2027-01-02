#include <stdio.h>
#include <stdlib.h>

#include <crisscross/mutex.h>

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "game/game.h"

#include "world/world.h"
#include "world/darwinia.h"
#include "world/person.h"
#include "world/company/companyuplink.h"
#include "world/company/news.h"
#include "world/computer/computer.h"

#include "mmgr.h"

static CrissCross::System::Mutex m;


Island::Island ()
{

	status = ISLAND_STATUS_NORMAL;
	population [DARWINIAN_GREEN] = 10000;
	population [DARWINIAN_RED] = 0;
	squads = 0;
	engineers = 0;

}

Island::~Island ()
{
}

void Island::SetStatus ( int newstatus )
{

	CrissCross::System::MutexHolder lock ( &m );
	status = newstatus;
	Dirty ();

}

void Island::SetIncubators ( int newincubators )
{

	CrissCross::System::MutexHolder lock ( &m );
	incubators = newincubators;
	Dirty ();

}

void Island::SetSquads ( int newsquads )
{

	CrissCross::System::MutexHolder lock ( &m );
	squads = newsquads;
	Dirty ();

}

void Island::SetEngineers ( int newengineers )
{

	CrissCross::System::MutexHolder lock ( &m );
	engineers = newengineers;
	Dirty ();

}

void Island::SetGreens ( int newgreens )
{

	CrissCross::System::MutexHolder lock ( &m );
	population [DARWINIAN_GREEN] = newgreens;
	Dirty ();

}

void Island::SetReds ( int newreds )
{

	CrissCross::System::MutexHolder lock ( &m );
	population [DARWINIAN_RED] = newreds;
	Dirty ();

}

void Island::Load ( DataFormat *data )
{

	saveid = data->getID ();

	status = data->getInt ( "status" );
	incubators = data->getInt ( "incubators" );
	population [DARWINIAN_GREEN] = data->getInt ( "greens" );
	population [DARWINIAN_RED] = data->getInt ( "reds" );
	squads = data->getInt ( "squads" );
	engineers = data->getInt ( "engineers" );

}

DataFormat *Island::Save ( bool &children, bool &removed )
{

	Clean ();								// First, what changes from now on is saved again

	DataFormat *data = new DataFormat ( "island", saveid );

	CrissCross::System::MutexHolder lock ( &m );

	data->insert ( "status", status );
	data->insert ( "incubators", incubators );
	data->insert ( "greens", population [DARWINIAN_GREEN] );
	data->insert ( "reds", population [DARWINIAN_RED] );
	data->insert ( "squads", squads );
	data->insert ( "engineers", engineers );

	return data;

}


// ============================================================================


Darwinia::Darwinia ()
{

	deleted = false;
	faith = false;
	souls = 0;
	processed = 0;
	infection = 0;

	islands [0].incubators = 0;
	islands [1].incubators = 3;
	islands [2].incubators = 3;
	islands [3].incubators = 2;
	islands [4].incubators = 2;
	islands [5].incubators = 2;
	islands [6].incubators = 2;
	islands [7].incubators = 5;
	islands [8].incubators = 0;
	islands [9].incubators = 3;

	lostsouls = 0;

}

Darwinia::~Darwinia ()
{
}

void Darwinia::SetStatus ( int island, int newstatus )
{

	CrissCross::System::MutexHolder lock ( &m );

	if ( newstatus == ISLAND_STATUS_INFECTED ) {

		islands [island].population [DARWINIAN_RED] += islands [island].population [DARWINIAN_GREEN];
		islands [island].population [DARWINIAN_GREEN] = 0;

	}
	else if ( newstatus == ISLAND_STATUS_DELETED ) {

		lostsouls += islands [island].squads + islands [island].engineers + islands [island].population [DARWINIAN_GREEN] * 2;
		islands [island].population [DARWINIAN_GREEN] = 0;
		islands [island].population [DARWINIAN_RED] = 0;
		islands [island].squads = 0;
		islands [island].engineers = 0;

	}

	islands [island].status = newstatus;
	islands [island].Dirty ();
	Dirty ();

}

int Darwinia::GetGreenPopulation ( int island )
{

	return islands [island].population [DARWINIAN_GREEN];

}

int Darwinia::GetRedPopulation ( int island )
{

	return islands [island].population [DARWINIAN_RED];

}

int Darwinia::GetIncubators ( int island )
{

	return islands [island].incubators;

}

int Darwinia::GetSquads ( int island )
{

	return islands [island].squads;

}

int Darwinia::GetEngineers ( int island )
{

	return islands [island].engineers;

}

int Darwinia::GetSouls ()
{

	return souls;

}

int Darwinia::GetProcessedSouls ()
{

	return processed;

}

int Darwinia::GetStatus ( int island )
{

	return islands [island].status;

}

float Darwinia::GetPatternInfection ()
{

	return infection;

}

void Darwinia::Migrate ( int from, int to, int colour )
{

	if ( islands [to].status == ISLAND_STATUS_DELETED ) return;

	CrissCross::System::MutexHolder lock ( &m );

	islands [to].population [colour] += (int) ( islands [from].population [colour] * 0.1 );
	islands [from].population [colour] = (int) ( islands [from].population [colour] * 0.9 );
	islands [to].Dirty ();
	islands [from].Dirty ();

}

void Darwinia::Migrate ( int island )
{

	if ( islands [island].status == ISLAND_STATUS_DELETED ) return;

	// To every neighbour with fewer of them

	for ( int i = 0; i < 2; ++i ) {

		switch ( island ) {

			case 0 :
				if ( islands [1].population [i] < islands [0].population [i] ) Migrate ( 0, 1, i );
				break;

			case 1 :
				if ( islands [4].population [i] < islands [1].population [i] ) Migrate ( 1, 4, i );
				if ( islands [3].population [i] < islands [1].population [i] ) Migrate ( 1, 3, i );
				if ( islands [2].population [i] < islands [1].population [i] ) Migrate ( 1, 2, i );
				if ( islands [0].population [i] < islands [1].population [i] ) Migrate ( 1, 0, i );
				break;

			case 2 :
				if ( islands [4].population [i] < islands [2].population [i] ) Migrate ( 2, 4, i );
				if ( islands [3].population [i] < islands [2].population [i] ) Migrate ( 2, 3, i );
				if ( islands [1].population [i] < islands [2].population [i] ) Migrate ( 2, 1, i );
				if ( islands [5].population [i] < islands [2].population [i] ) Migrate ( 2, 5, i );
				break;

			case 3 :
				if ( islands [4].population [i] < islands [3].population [i] ) Migrate ( 3, 4, i );
				if ( islands [2].population [i] < islands [3].population [i] ) Migrate ( 3, 2, i );
				if ( islands [1].population [i] < islands [3].population [i] ) Migrate ( 3, 1, i );
				break;

			case 4 :
				if ( islands [2].population [i] < islands [4].population [i] ) Migrate ( 4, 2, i );
				if ( islands [3].population [i] < islands [4].population [i] ) Migrate ( 4, 3, i );
				if ( islands [1].population [i] < islands [4].population [i] ) Migrate ( 4, 1, i );
				if ( islands [6].population [i] < islands [4].population [i] ) Migrate ( 4, 6, i );
				if ( islands [7].population [i] < islands [4].population [i] ) Migrate ( 4, 7, i );
				if ( islands [8].population [i] < islands [4].population [i] ) Migrate ( 4, 8, i );
				break;

			case 5 :
				if ( islands [2].population [i] < islands [5].population [i] ) Migrate ( 5, 2, i );
				break;

			case 6 :
				if ( islands [4].population [i] < islands [6].population [i] ) Migrate ( 6, 4, i );
				if ( islands [7].population [i] < islands [6].population [i] ) Migrate ( 6, 7, i );
				if ( islands [8].population [i] < islands [6].population [i] ) Migrate ( 6, 8, i );
				break;

			case 7 :
				if ( islands [4].population [i] < islands [7].population [i] ) Migrate ( 7, 4, i );
				if ( islands [6].population [i] < islands [7].population [i] ) Migrate ( 7, 6, i );
				if ( islands [8].population [i] < islands [7].population [i] ) Migrate ( 7, 8, i );
				break;

			case 8 :
				if ( islands [9].population [i] < islands [8].population [i] ) Migrate ( 8, 9, i );
				if ( islands [7].population [i] < islands [8].population [i] ) Migrate ( 8, 7, i );
				if ( islands [6].population [i] < islands [8].population [i] ) Migrate ( 8, 6, i );
				if ( islands [4].population [i] < islands [8].population [i] ) Migrate ( 8, 4, i );
				break;

			case 9 :
				if ( islands [8].population [i] < islands [9].population [i] ) Migrate ( 9, 8, i );
				break;

		}

	}

}

void Darwinia::DestroyDarwinia ()
{

	if ( deleted ) return;

	{
		CrissCross::System::MutexHolder lock ( &m );
		deleted = true;
		Dirty ();
	}

	if ( !game->GetWorld ()->plotgenerator.PlayerCompletedSpecialMission ( SPECIALMISSION_DESTROYDARWINIA ) )
		game->GetWorld ()->plotgenerator.specialmissionscompleted |= ( 1 << SPECIALMISSION_DESTROYDARWINIA );

	News *news = new News ();
	news->SetHeadline ( "Digital World Destroyed" );
	news->SetDetails ( "Earlier today it was revealed that a hacker had broken into the Darwin Research "
					   "Associates project server and deleted key files relating to their digital life "
					   "project.\n\n"
					   "The files in question were the core files for the digital world known as Darwinia, and "
					   "the loss has resulted in the destruction of all the accumulated research data, over a "
					   "decades worth of research has been destroyed.\n\n"
					   "The director and project leader of the Darwinia project, Dr. Sepulveda, cannot be "
					   "contacted, and it is feared that the loss of his project may have been too much for him "
					   "to bear.\n\n"
					   "Uplink Corporation has made it clear that if any of its agents were involved in this "
					   "disaster, they would be turned over to the authorities. Until the culprit is found, it will "
					   "look closely at every agent who is caught anywhere, whatever the reason.\n\n"
					   "This is the first time Uplink has ever threatened to reveal the real names of any of its "
					   "agents." );
	news->SetData ( NEWS_TYPE_NONE );

	CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( cu );
	cu->CreateNews ( news );

	Person *person = game->GetWorld ()->GetPerson ( "Dr. Sepulveda" );
	UplinkAssert ( person );
	person->SetStatus ( PERSON_STATUS_DEAD );

}

void Darwinia::TriggerVirus ()
{

	if ( !game->GetWorld ()->plotgenerator.PlayerCompletedSpecialMission ( SPECIALMISSION_INFECTDARWINIA ) )
		game->GetWorld ()->plotgenerator.specialmissionscompleted |= ( 1 << SPECIALMISSION_INFECTDARWINIA );

	// It starts on the last island that is not infected

	for ( int i = DARWINIA_NUMISLANDS - 1; i >= 0; --i ) {
		if ( islands [i].status == ISLAND_STATUS_NORMAL ) {
			SetStatus ( i, ISLAND_STATUS_INFECTED );
			return;
		}
	}

}

void Darwinia::TriggerFaith ()
{

	CrissCross::System::MutexHolder lock ( &m );

	faith = true;

	for ( int i = 0; i < DARWINIA_NUMISLANDS; ++i ) {

		int reds = islands [i].population [DARWINIAN_RED];
		souls += (int) ( reds * 0.25 );
		islands [i].SetReds ( (int) ( reds * 0.75 ) );
		islands [i].Dirty ();

	}

	Dirty ();

}

void Darwinia::InsertSquad ( int island )
{

	CrissCross::System::MutexHolder lock ( &m );

	if ( islands [island].status != ISLAND_STATUS_DELETED ) {

		if ( souls > 0 && islands [island].squads + islands [island].engineers < 10 ) {

			++islands [island].squads;
			--souls;

		}

	}

	islands [island].Dirty ();

}

void Darwinia::InsertEngineer ( int island )
{

	CrissCross::System::MutexHolder lock ( &m );

	if ( islands [island].status != ISLAND_STATUS_DELETED ) {

		if ( souls > 0 && islands [island].squads + islands [island].engineers < 10 ) {

			++islands [island].engineers;
			--souls;

		}

	}

	islands [island].Dirty ();

}

void Darwinia::Deleteme ( bool children )
{

	for ( int i = 0; i < DARWINIA_NUMISLANDS; ++i )
		islands [i].Deleteme ( false );

	UplinkObject::Deleteme ( true );

}

void Darwinia::DirtyIslands ()
{

	for ( int i = 0; i < DARWINIA_NUMISLANDS; ++i ) islands [i].Dirty ();

}

void Darwinia::Load ( DataFormat *data )
{

	saveid = data->getID ();

	for ( int i = 0; i < DARWINIA_NUMISLANDS; ++i ) {

		DataFormat *island = app->sync.loadObject ( app->savegameid, "island", i + 1 );
		if ( !island ) continue;
		islands [i].Load ( island );
		delete island;

	}

	souls = data->getInt ( "souls" );
	processed = data->getInt ( "processed" );
	deleted = ( data->getInt ( "deleted" ) == 1 );
	faith = ( data->getInt ( "faith" ) == 1 );
	infection = (float) data->getReal ( "infection" );
	lostsouls = data->getInt ( "lostsouls" );

}

DataFormat *Darwinia::Save ( bool &children, bool &removed )
{

	Clean ();								// First, what changes from now on is saved again

	DataFormat *data = new DataFormat ( "darwinia", saveid );

	CrissCross::System::MutexHolder lock ( &m );

	data->insert ( "souls", souls );
	data->insert ( "processed", processed );
	data->insert ( "deleted", deleted );
	data->insert ( "faith", faith );
	data->insert ( "infection", infection );
	data->insert ( "lostsouls", lostsouls );

	return data;

}

void Darwinia::Update ()
{

	Computer *comp = game->GetWorld ()->GetComputer ( "Darwin Research Associates Project Server" );
	UplinkAssert ( comp );

	CrissCross::System::MutexHolder lock ( &m );

	//
	// Every island lives as long as its file does
	//

	int active = 0;

	for ( int i = 0; i < DARWINIA_NUMISLANDS; ++i ) {

		char filename [20];
		sprintf ( filename, "DarwiniaData%d", i );

		if ( !comp->databank.get ( filename ) )
			SetStatus ( i, ISLAND_STATUS_DELETED );

		else if ( islands [i].status == ISLAND_STATUS_DELETED )
			SetStatus ( i, ISLAND_STATUS_NORMAL );

		if ( islands [i].status != ISLAND_STATUS_DELETED )
			++active;

		if ( i == DARWINIA_ISLAND_PATTERN ) {

			if ( islands [i].status == ISLAND_STATUS_NORMAL ) {
				if ( infection > 0.0f ) infection -= 0.1f;
			}
			else if ( islands [i].status == ISLAND_STATUS_INFECTED ) {
				if ( infection < 1.0f ) infection += 0.1f;
			}
			else
				infection = 0.0f;

		}

	}

	if ( active == 0 ) DestroyDarwinia ();

	//
	// Processed souls are born again
	//

	if ( islands [DARWINIA_ISLAND_BIOSPHERE].status != ISLAND_STATUS_DELETED &&
		 islands [DARWINIA_ISLAND_PATTERN].status != ISLAND_STATUS_DELETED ) {

		if ( processed <= 10000 ) {
			islands [DARWINIA_ISLAND_BIOSPHERE].population [DARWINIAN_GREEN] += (int) ( processed * ( 1.0f - infection ) );
			islands [DARWINIA_ISLAND_BIOSPHERE].population [DARWINIAN_RED] += (int) ( processed * infection );
			processed = 0;
		}
		else {
			islands [DARWINIA_ISLAND_BIOSPHERE].population [DARWINIAN_GREEN] += (int) ( 10000 * ( 1.0f - infection ) );
			islands [DARWINIA_ISLAND_BIOSPHERE].population [DARWINIAN_RED] += (int) ( 10000 * infection );
			processed -= 10000;
		}

		islands [DARWINIA_ISLAND_BIOSPHERE].Dirty ();

	}

	if ( islands [DARWINIA_ISLAND_RECEIVER].status != ISLAND_STATUS_DELETED ) {

		if ( souls > 10000 ) {
			processed += 10000;
			souls -= 10000;
		}
		else {
			processed += souls;
			souls = 0;
		}

	}

	int total = 0;

	for ( int i = 0; i < DARWINIA_NUMISLANDS; ++i ) {

		//
		// The colours fight
		//

		int *population = islands [i].population;
		int deadreds, deadgreens;

		bool faith = this->faith;

		// Those of the first island are stronger. Faith helps the greens

		int bigsquad, bigred, biggreen, smallsquad, smallred, smallgreen;

		if ( faith ) {
			bigsquad = 5000;
			bigred = 1;
			biggreen = 5;
			smallsquad = 500;
			smallred = 1;
			smallgreen = 3;
		}
		else {
			bigsquad = 2500;
			bigred = 3;
			biggreen = 2;
			smallsquad = 250;
			smallred = 5;
			smallgreen = 1;
		}

		if ( i == 1 ) {

			deadreds = islands [i].squads * bigsquad + population [DARWINIAN_GREEN] * biggreen;
			deadgreens = population [DARWINIAN_RED] * bigred;

			if ( deadreds > population [DARWINIAN_RED] ) deadreds = population [DARWINIAN_RED];
			if ( deadgreens > population [DARWINIAN_GREEN] ) deadgreens = population [DARWINIAN_GREEN];

			population [DARWINIAN_RED] -= deadreds;
			population [DARWINIAN_GREEN] -= deadgreens;
			souls += deadreds + deadgreens;

		}
		else {

			deadreds = islands [i].squads * smallsquad + population [DARWINIAN_GREEN] * smallgreen;
			deadgreens = population [DARWINIAN_RED] * smallred;

			if ( deadreds > population [DARWINIAN_RED] ) deadreds = population [DARWINIAN_RED];
			if ( deadgreens > population [DARWINIAN_GREEN] ) deadgreens = population [DARWINIAN_GREEN];

			population [DARWINIAN_RED] -= deadreds;
			population [DARWINIAN_GREEN] -= deadgreens;

			// Some of the dead greens turn red

			if ( faith ) {
				population [DARWINIAN_RED] += deadgreens / 3;
				souls += deadreds + deadgreens / 3 * 2;
			}
			else {
				population [DARWINIAN_RED] += deadgreens / 2;
				souls += deadreds + deadgreens / 2;
			}

		}

		if ( islands [i].status == ISLAND_STATUS_INFECTED ) {

			souls += islands [i].squads + islands [i].engineers;
			islands [i].squads = 0;
			islands [i].engineers = 0;

		}

		//
		// Some die of old age, some move, others are born
		//

		int greens = population [DARWINIAN_GREEN];
		souls += (int) ( greens * 0.05 );
		islands [i].SetGreens ( (int) ( greens * 0.95 ) );

		if ( islands [i].status != ISLAND_STATUS_DELETED )
			Migrate ( i );

		int births = ( islands [i].incubators + islands [i].engineers ) * 250;

		if ( souls >= births ) {
			souls -= births;
			population [DARWINIAN_GREEN] += births;
		}
		else {
			population [DARWINIAN_GREEN] += souls;
			souls = 0;
		}

		if ( islands [0].population [DARWINIAN_GREEN] < 20 ) {
			islands [0].SetGreens ( 20 );
			souls -= 20;
		}

		if ( islands [i].status == ISLAND_STATUS_NORMAL ) {
			if ( population [DARWINIAN_RED] > population [DARWINIAN_GREEN] ) SetStatus ( i, ISLAND_STATUS_INFECTED );
		}
		else if ( islands [i].status == ISLAND_STATUS_INFECTED ) {
			if ( population [DARWINIAN_GREEN] > population [DARWINIAN_RED] ) SetStatus ( i, ISLAND_STATUS_NORMAL );
		}

		total += population [DARWINIAN_GREEN] + population [DARWINIAN_RED];
		total += islands [i].squads + islands [i].engineers;

	}

	//
	// No soul is ever lost
	//

	total += souls + processed + lostsouls;
	if ( total < 100000 ) souls += 100000 - total;

}
