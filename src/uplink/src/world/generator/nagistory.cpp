#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "lib/synchronizer/dataformat.h"

#include "world/world.h"
#include "world/message.h"
#include "world/person.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/companyuplink.h"
#include "world/company/news.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/nagistory.h"

#include "mmgr.h"


static char const *const LOG_FILE = "musana.log";
static char const *const UPLINK = "internal@uplinkcorp.net";
static char const *const MARIE = "Marie Gunsolus";
static char const *const MARIE_ADDRESS = "usagi@ironmeridian.net";
static unsigned char const KEXT_NAGI = 2;
static int const DAYS_CHOICE = 30;
static int const DAYS_LOST = 7;								// Until a lost file is sent again
static char const *const SOURCES [] = { "nagicore.cpp", "nagidata.cpp", "nagispec.cpp" };


static void Mail ( char const *from, char const *subject, std::string const &body, Data *attachment = NULL )
{

	Message *message = new Message ();
	message->SetTo ( "PLAYER" );
	message->SetFrom ( from );
	message->SetSubject ( subject );
	message->SetBody ( body.c_str () );
	if ( attachment ) message->AttachData ( attachment );
	message->Send ();

}

static void Tell ( char const *headline, char const *details )
{

	News *news = new News ();
	news->SetHeadline ( headline );
	news->SetDetails ( details );

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( uplink );
	uplink->CreateNews ( news );

}

static Computer *ComputerOfMarie ()
{

	Person *marie = game->GetWorld ()->GetPerson ( MARIE );
	VLocation *vl = marie ? game->GetWorld ()->GetVLocation ( marie->localhost ) : NULL;
	return vl ? vl->GetComputer () : NULL;

}


// ============================================================================


NagiStory::NagiStory ()
{

	scene = ASLEEP;
	offered = false;
	helps = false;

}

void NagiStory::Begin ( int newscene, int days )
{

	scene = newscene;
	next.SetDate ( &(game->GetWorld ()->date) );
	next.AdvanceDay ( days );
	game->GetWorld ()->plotgenerator.Dirty ();

}

void NagiStory::Hurry ()
{

	next.SetDate ( &(game->GetWorld ()->date) );
	next.AdvanceMinute ( -1 );

}

bool NagiStory::HelpsPlayer () const
{

	return helps && game->GetWorld ()->GetPlayer ()->gateways.get (0)->HasKEXTUpgrade ( KEXT_NAGI );

}

void NagiStory::Update ( bool filesreceived )
{

	if ( scene == OVER ) return;

	if ( scene == ASLEEP ) {
		if ( filesreceived ) Begin ( SOON, 3 );
		return;
	}

	// The player has found the log

	if ( scene == SEARCH ) {

		if ( game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_FILES )->databank.ContainsData ( LOG_FILE ) ) {
			SendLog ();
			return;
		}

	}

	// Nothing remembers this address in a saved game

	if ( ( scene == SEARCH || scene == CHOICE ) && !game->GetWorld ()->GetMailTarget ( MARIE_ADDRESS ) )
		game->GetWorld ()->LoadMailAddress ( MARIE_ADDRESS, NULL );

	if ( !game->GetWorld ()->date.After ( &next ) ) return;

	if ( scene == SOON ) SendCompiler ();
	else if ( scene == BUILD ) SendLostFiles ();

	else if ( scene == SEARCH && !offered ) {

		offered = true;
		Mail ( UPLINK, "Traffic from your gateway",
			   "Agent,\n\n"
			   "We said that we would watch your network traffic. Tonight a mail left your kernel, and it was addressed to you. We "
			   "could not read all of it, but we have seen the name Wilson, and the name of a file.\n\n"
			   "If this program has told you about a file, then we want it. It belongs to an investigation of the board. Attach it "
			   "to a mail to this address, and 150000c are yours. We will also clean your kernel, so that you can sleep again.\n\n"
			   "Please do not talk to anybody at Iron Meridian about this.\n\n"
			   "Uplink Corporation" );
		Begin ( SEARCH, DAYS_CHOICE );

	}
	else if ( scene == SEARCH || scene == CHOICE ) {

		// Nobody got it, and Nagi says no more

		scene = OVER;
		game->GetWorld ()->GetPlayer ()->gateways.get (0)->TakeKEXTUpgrade ( KEXT_NAGI );
		game->GetWorld ()->plotgenerator.Dirty ();

	}
	else if ( scene == UPLINKHASIT ) {

		Tell ( "Uplink presents Safe Gateway",
			   "Uplink Corporation will look after its agents better. From next month, a program named Safe Gateway will protect every "
			   "gateway in its data centres.\n\n"
			   "\"No agent has to be alone any more\", a member of the board said. The program finds intruders by itself and also "
			   "removes their files.\n\n"
			   "Somebody asked whether Uplink will then be able to see what its agents are doing. The answer was that this has always "
			   "been impossible, and will remain so." );
		scene = OVER;
		game->GetWorld ()->plotgenerator.Dirty ();

	}
	else if ( scene == MARIEHASIT ) {

		Tell ( "Death of Jesse Wilson investigated again",
			   "Federal agents have opened the case of Jesse Wilson again, who was found dead in his home and was known as Musana.\n\n"
			   "A log has turned up in which Wilson describes a program that he was asked to write, and the people who asked for it. "
			   "Iron Meridian handed it over this morning, together with its best lawyer.\n\n"
			   "A few hours later a director of Uplink Corporation resigned for family reasons. The company says that there is no "
			   "connection, and that nobody can watch the gateways of its agents." );

		Mail ( "nagi@localhost", "thank you",
			   "i have read the news. i read everything.\n\n"
			   "i would like to stay, if you do not mind. i do not need much room. whoever looks for you will find the lines a little "
			   "slower than they should be.\n\n"
			   "nagi" );
		scene = OVER;
		game->GetWorld ()->plotgenerator.Dirty ();

	}

}

void NagiStory::SendCompiler ()
{

	Data *compiler = new Data ();
	compiler->SetTitle ( "Library_Compiler" );
	compiler->SetDetails ( DATATYPE_PROGRAM, 2, 0, 0, 0, 1.0, SOFTWARETYPE_OTHER );

	Mail ( UPLINK, "Unfinished work",
		   "Agent,\n\n"
		   "Our people have given up on Nagi. Every build that we make crashes at the first call. One of them has noticed that the "
		   "code looks for the kernel of a gateway. Our mainframe has none. You have one.\n\n"
		   "We have attached a Library Compiler. Copy it into your storage, and make sure that nagicore.cpp, nagidata.cpp and "
		   "nagispec.cpp are there as well. Then start it and click on one of the three files. If you did not keep your copies, the "
		   "originals should still be where you have found them.\n\n"
		   "20000c are on your account for the trouble. We would like to know what happens.\n\n"
		   "Uplink Corporation", compiler );

	game->GetWorld ()->GetPlayer ()->ChangeBalance ( 20000, "Uplink Corporation : Refund [Hardware]" );
	Begin ( BUILD, DAYS_LOST );

}

// All places where a file can be: everywhere, or only at the player

static bool Exists ( char const *title, bool everywhere )
{

	Player *player = game->GetWorld ()->GetPlayer ();

	for ( size_t i = 0; i < player->gateways.size (); ++i )
		if ( player->gateways.valid (i) && player->gateways.get (i)->databank.ContainsData ( title ) ) return true;

	for ( size_t i = 0; i < player->messages.size (); ++i ) {
		Data *data = player->messages.valid (i) ? player->messages.get (i)->get () : NULL;
		if ( data && strcmp ( data->title, title ) == 0 ) return true;
	}

	bool found = false;

	if ( everywhere ) {
		DArray <Computer *> *computers = game->GetWorld ()->computers.ConvertToDArray ();
		for ( size_t i = 0; i < computers->size () && !found; ++i )
			found = computers->valid (i) && computers->get (i)->databank.ContainsData ( title );
		delete computers;
	}

	return found;

}

// Without the compiler or one of the sources the story could never go on

void NagiStory::SendLostFiles ()
{

	if ( !CanBuild () ) return;

	Begin ( BUILD, DAYS_LOST );

	if ( !Exists ( "Library_Compiler", false ) ) {

		Data *compiler = new Data ();
		compiler->SetTitle ( "Library_Compiler" );
		compiler->SetDetails ( DATATYPE_PROGRAM, 2, 0, 0, 0, 1.0, SOFTWARETYPE_OTHER );
		Mail ( UPLINK, "Library Compiler",
			   "Agent,\n\n"
			   "It seems that you do not have our Library Compiler any more. We have attached another one. The offer still stands, we would "
			   "like to know what Nagi does on your gateway.\n\n"
			   "Uplink Corporation", compiler );

	}

	for ( size_t i = 0; i < sizeof ( SOURCES ) / sizeof ( SOURCES [0] ); ++i ) {

		if ( Exists ( SOURCES [i], true ) ) continue;

		Data *source = new Data ();
		source->SetTitle ( SOURCES [i] );
		source->SetDetails ( 4, 6 );
		Mail ( UPLINK, SOURCES [i],
			   std::string ( "Agent,\n\n"
			   "The original of " ) + SOURCES [i] + " has disappeared. You have sent us the file yourself, so here is a copy of it. Please "
			   "do not lose it.\n\n"
			   "Uplink Corporation", source );

	}

}

bool NagiStory::CanBuild () const
{

	return scene <= BUILD && !game->GetWorld ()->GetPlayer ()->gateways.get (0)->HasKEXTUpgrade ( KEXT_NAGI );

}

static void RemoveSources ( DataBank *databank )
{

	for ( size_t i = 0; i < databank->GetDataSize (); ++i ) {
		Data *data = databank->GetDataFile (i);
		for ( size_t s = 0; data && s < sizeof ( SOURCES ) / sizeof ( SOURCES [0] ); ++s ) {
			if ( strcmp ( data->title, SOURCES [s] ) == 0 ) {
				databank->RemoveDataFile (i);
				break;
			}
		}
	}

}

// It goes into the kernel and removes all copies of its source

void NagiStory::Built ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	player->gateways.get (0)->GiveKEXTUpgrade ( KEXT_NAGI );

	for ( size_t i = 0; i < player->gateways.size (); ++i )
		if ( player->gateways.valid (i) ) RemoveSources ( &player->gateways.get (i)->databank );

	DArray <Computer *> *computers = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < computers->size (); ++i )
		if ( computers->valid (i) ) RemoveSources ( &computers->get (i)->databank );
	delete computers;

}

void NagiStory::KernelSpeaks ()
{

	if ( scene == OVER || scene > BUILD ) return;

	Computer *home = ComputerOfMarie ();
	if ( !home ) {
		Begin ( OVER, 0 );
		return;
	}

	if ( !home->databank.ContainsData ( LOG_FILE ) ) {

		Data *log = new Data ();
		log->SetTitle ( LOG_FILE );
		log->SetDetails ( DATATYPE_DATA, 1, 3 );
		if ( home->databank.FindValidPlacement ( log ) == (size_t) -1 ) home->databank.setSize ( home->databank.GetSize () + 4 );
		home->databank.insert ( log );

	}

	game->GetWorld ()->GetPlayer ()->GiveLink ( home->ip );

	Mail ( "nagi@localhost", "hello",
		   std::string ( "hello\n\n"
		   "i have read your mail. sorry. reading is what i was made for.\n\n"
		   "jesse wrote me. they told him that i would protect the agents of uplink. then he got the specification, and there was "
		   "nothing in it about protection. i was to watch. every gateway, every key, every connection. uplink always says that "
		   "this is impossible.\n\n"
		   "he said no. the rest was in the news.\n\n"
		   "he left a log on the computer of marie gunsolus, the one that you know. it is called musana.log and she has never "
		   "noticed it. get it. then you can decide who should have it.\n\n"
		   "she reads her mail at " ) + MARIE_ADDRESS + ".\n\n"
		   "do not answer this. nobody has this address.\n\n"
		   "nagi" );

	offered = false;
	Begin ( SEARCH, 1 );

}

void NagiStory::SendLog ()
{

	Mail ( "nagi@localhost", "his log",
		   std::string ( "you have it. the last lines are these:\n\n"
		   "   Third meeting. They no longer call it protection.\n"
		   "   If I do not finish it, somebody else will, so I have\n"
		   "   built it in a way that only runs where I want it to.\n"
		   "   I told them that I will go to the agents. One of the\n"
		   "   directors laughed and asked who would believe it.\n"
		   "   I have given core, data and spec to three friends.\n"
		   "   Nobody has all of it. If you read this, you do.\n\n"
		   "uplink will pay you well for it, " ) + UPLINK + ". marie was his friend, " + MARIE_ADDRESS + ". attach the file to "
		   "a mail.\n\n"
		   "nagi" );

	Begin ( CHOICE, DAYS_CHOICE );

}

bool NagiStory::PlayerWrites ( Message *message )
{

	UplinkAssert ( message );

	bool const uplink = strcmp ( message->to, UPLINK ) == 0;
	bool const marie = strcmp ( message->to, MARIE_ADDRESS ) == 0;
	if ( ( !uplink && !marie ) || ( scene != SEARCH && scene != CHOICE ) ) return false;

	Data *data = message->get ();
	if ( !data || strcmp ( data->title, LOG_FILE ) != 0 ) return false;

	if ( data->encrypted > 0 ) {

		Mail ( message->to, "Your file", "We have received musana.log, but it is encrypted and we cannot read it. Please decrypt it and "
			   "send it again." );
		return true;

	}

	if ( uplink ) GiveToUplink ();
	else GiveToMarie ();
	return true;

}

void NagiStory::GiveToUplink ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	player->ChangeBalance ( 150000, "Uplink Corporation : Refund [Hardware]" );
	player->rating.ChangeUplinkScore ( 60 );
	player->rating.ChangeNeuromancerScore ( -40 );
	player->gateways.get (0)->TakeKEXTUpgrade ( KEXT_NAGI );

	Mail ( UPLINK, "Your recent submission",
		   "Well done, Agent.\n\n"
		   "The file is with the board now. There was nothing of interest in it, and there are no other copies.\n\n"
		   "A technician has put your old kernel back. You may notice that some things are quieter than before. 150000c have been "
		   "deposited into your account.\n\n"
		   "This matter is closed. We never had this conversation.\n\n"
		   "Uplink Corporation" );

	Begin ( UPLINKHASIT, 5 );

}

void NagiStory::GiveToMarie ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	player->ChangeBalance ( 40000, "Anonymous donation" );
	player->rating.ChangeNeuromancerScore ( 40 );

	Mail ( MARIE_ADDRESS, "Re: musana.log",
		   "I had this on my own disk. All this time.\n\n"
		   "Jesse came to see me two days before he died. He asked if he could check his mail. I made tea and we talked about "
		   "nothing, and I have thought about that evening ever since.\n\n"
		   "I know how you have found it, and I should be angry that you were on my computer. I am not. Miah has a lawyer who does "
		   "not lose, and she has just cancelled her holiday.\n\n"
		   "I have sent you what I can. Nobody at Uplink will hear your name from me.\n\n"
		   "Marie" );

	helps = true;
	Begin ( MARIEHASIT, 5 );

}

void NagiStory::Load ( DataFormat *data )
{

	// Saved games from before have none of this

	if ( !data->getData ( "nagi_scene" ) ) return;

	scene = data->getInt ( "nagi_scene" );
	if ( scene < ASLEEP || scene > OVER ) scene = OVER;
	offered = ( data->getInt ( "nagi_offered" ) != 0 );
	helps = ( data->getInt ( "nagi_helps" ) != 0 );
	next.SetDate ( data->getData ( "nagi_next" ) );

}

void NagiStory::Save ( DataFormat *data ) const
{

	data->insert ( "nagi_scene", scene );
	data->insert ( "nagi_offered", offered );
	data->insert ( "nagi_helps", helps );
	data->insert ( "nagi_next", next.GetSaveString ().c_str (), DataFormat::TYPE_STRING );

}
