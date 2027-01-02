#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <sstream>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/diary.h"
#include "game/game.h"
#include "game/data/data.h"
#include "game/data/satellitedata.h"

#include "world/world.h"
#include "world/message.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/alerts.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/pictures.h"
#include "world/generator/relations.h"
#include "world/generator/satellitejobs.h"
#include "world/generator/satellites.h"
#include "world/generator/satellitetexts.h"

#include "mmgr.h"


static long const DAY = 86400;


static Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

}

static LList <Mission *> &List ()
{

	return ( (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" ) )->missions;

}

static long Now ()
{

	return Orbits::Seconds ( &(game->GetWorld ()->date) );

}

static Computer *At ( char const *ip )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( ip );
	return vl ? vl->GetComputer () : NULL;

}

static std::string Number ( long number )
{

	std::ostringstream text;
	text << number;
	return text.str ();

}

static void Set ( Mission *mission, char *field, std::string const &text )
{

	UplinkStrncpy ( field, text.c_str (), SIZE_MISSION_COMPLETION );
	mission->Dirty ();

}

static std::string Time ( long seconds )
{

	Date date;
	Orbits::SetDate ( date, seconds );
	return date.GetShortString ();

}

int SatelliteJobs::Kind ( Mission const *mission )
{

	return mission && mission->TYPE == MISSION_SATELLITE ? atoi ( mission->completionC ) : -1;

}

// ============================================================================
// Which ones are possible


bool SatelliteJobs::Open ( int kind, char const *ip )
{

	LList <Mission *> *const lists [] = { &List (), &(Me ()->missions) };
	for ( int i = 0; i < 2; ++i )
		for ( size_t j = 0; j < lists [i]->size (); ++j )
			if ( lists [i]->valid (j) && Kind ( lists [i]->get (j) ) == kind && ( !ip || strcmp ( lists [i]->get (j)->completionA, ip ) == 0 ) ) return true;
	return false;

}

bool SatelliteJobs::Needs ( Mission const *mission, int slot )
{

	int const kind = Kind ( mission );
	return ( kind == LISTEN || kind == LOOKAWAY || kind == BURN ) && TheSatellites ().SlotOf ( mission->completionA ) == slot;

}

int SatelliteJobs::MostPasses ( int kind, int slot, int place, int days )
{

	Satellites const &satellites = TheSatellites ();
	long const now = Now ();
	int const needed = kind == PICTURE ? Satellites::CAMERA : Satellites::TRANSPONDER;
	int most = 0;
	for ( int station = 0; station < NUM_STATIONS; ++station ) {
		Orbits::Spot const here = satellites.ReceiverSpot ( station ), there = place == -1 ? here : satellites.PlaceSpot ( place, now );
		if ( Orbits::Distance ( here, there ) >= 2 * Satellites::HoldOf ( 1 ) ) continue;
		int count = 0;
		for ( int i = 0; Satellites::Listed ( i ); ++i ) {
			if ( !satellites.Comp ( i ) || ( slot == -1 ? !( Satellites::Controls ( i ) & needed ) : i != slot ) ) continue;
			count += (int) satellites.Passes ( i, here, there, Satellites::HoldOf ( 1 ), SATELLITE_LEAST_PASS, now, now + days * DAY ).size ();
		}
		most = std::max ( most, count );
	}
	return most;

}

bool SatelliteJobs::Spare ( int slot )
{

	Satellites const &satellites = TheSatellites ();
	int relays = 0, cameras = 0;
	for ( int i = 0; Satellites::Listed ( i ); ++i ) {
		if ( i == slot || !satellites.Comp ( i ) ) continue;
		if ( Satellites::Kind ( i ) == Satellites::RELAY ) ++relays;
		if ( Satellites::Controls ( i ) & Satellites::CAMERA ) ++cameras;
	}
	return relays >= LEAST_RELAYS && cameras >= LEAST_CAMERAS;

}

std::vector <int> SatelliteJobs::Targets ( Company const *employer, int kind )
{

	Satellites const &satellites = TheSatellites ();
	std::vector <int> targets;

	if ( kind == PICTURE || kind == FETCH || kind == FALSIFY ) {
		for ( int i = 0; i < (int) satellites.NumPlaces (); ++i ) {
			Computer const *comp = At ( satellites.GetPlace ( i ).ip.c_str () );
			if ( comp && comp->isrunning && satellites.GetPlace ( i ).known && strcmp ( comp->companyname, employer->name ) != 0 &&
				 !Open ( kind, comp->ip ) && MostPasses ( kind, -1, i, SATELLITE_JOB_LEAST_DAYS ) >= SATELLITE_JOB_PASSES ) targets.push_back ( i );
		}
		return targets;
	}

	if ( kind == BURN && Open ( BURN, NULL ) ) return targets;
	for ( int i = 0; Satellites::Listed ( i ); ++i ) {
		Computer const *comp = satellites.Comp ( i );
		if ( !comp || !comp->isrunning || strcmp ( comp->companyname, employer->name ) == 0 || Open ( BURN, comp->ip ) ||
			 Open ( kind, comp->ip ) ) continue;
		if ( kind == LOOKAWAY && !( Satellites::Controls ( i ) & Satellites::CAMERA ) ) continue;
		if ( kind == BURN && ( !Spare ( i ) || Open ( LISTEN, comp->ip ) || Open ( LOOKAWAY, comp->ip ) ) ) continue;
		if ( MostPasses ( kind, i, -1, kind == LOOKAWAY ? SATELLITE_PASS_FROM / 24 : SATELLITE_JOB_LEAST_DAYS ) >= SATELLITE_JOB_PASSES ) targets.push_back ( i );
	}
	return targets;

}

int SatelliteJobs::Draw ( int rating )
{

	std::vector <int> own, above;
	int next = 100;
	for ( int i = 0; i < NUM_KINDS; ++i ) {
		if ( SATELLITE_JOBS [i].rating <= rating )	own.push_back ( i );
		else										next = std::min ( next, SATELLITE_JOBS [i].rating );
	}
	for ( int i = 0; i < NUM_KINDS; ++i ) if ( SATELLITE_JOBS [i].rating == next ) above.push_back ( i );
	if ( own.empty () ) return -1;
	std::vector <int> const &from = !above.empty () && NumberGenerator::RandomNumber ( 4 ) == 0 ? above : own;
	return from [NumberGenerator::RandomNumber ( (int) from.size () )];

}

int SatelliteJobs::Offered ()
{

	int count = 0;
	for ( size_t i = 0; i < List ().size (); ++i ) if ( List ().valid (i) && Kind ( List ().get (i) ) != -1 ) ++count;
	return count;

}

int SatelliteJobs::Accepted ()
{

	int count = 0;
	for ( size_t i = 0; i < Me ()->missions.size (); ++i ) if ( Me ()->missions.valid (i) && Kind ( Me ()->missions.get (i) ) != -1 ) ++count;
	return count;

}

void SatelliteJobs::MaybeGenerate ()
{

	if ( Offered () < SATELLITE_JOB_MOST && NumberGenerator::RandomNumber ( 100 ) < SATELLITE_JOB_CHANCE ) Offer ();

}

// An evening of play is only an hour or two of the game, too short for the chance above

void SatelliteJobs::KeepOne ()
{

	static long last = 0;													// Of this game or another one, so it can also be later than now
	long const now = Now ();
	if ( Me ()->rating.uplinkrating < SATELLITE_JOBS [LISTEN].rating ) return;
	if ( Offered () > 0 ) {
		last = now;
		return;
	}
	if ( ( now >= last && now < last + SATELLITE_JOB_SOON ) || Accepted () >= SATELLITE_JOB_MOST ) return;
	last = now;
	Offer ();

}

void SatelliteJobs::Offer ()
{

	int kind = Draw ( Me ()->rating.uplinkrating );
	for ( int i = 0; i < 4 && kind != -1; ++i ) {							// Not twice the same, if there is another one
		bool same = false;
		for ( size_t j = 0; j < List ().size (); ++j ) if ( List ().valid (j) && Kind ( List ().get (j) ) == kind ) same = true;
		if ( !same ) break;
		kind = Draw ( Me ()->rating.uplinkrating );
	}
	if ( kind == -1 ) return;

	Company *employer = Relations::Client ();
	Mission *mission = employer ? Generate ( employer, kind ) : NULL;
	if ( !mission ) return;
	Relations::Pay ( mission, std::min ( Relations::Bonus ( employer ), BONUS_MAX ) );
	if ( game->GetWorld ()->plotgenerator.alerts.Target ( mission ) ) Relations::Pay ( mission, BONUS_ALERT );

}

// ============================================================================
// Making them


static std::string NewFile ( Computer *comp, int kind, int size, int encrypted, bool falsify = false )		// In a place, its name is the answer
{

	std::string title;
	do title = SatelliteTexts::FileName ( kind, falsify ); while ( comp->databank.ContainsData ( title.c_str () ) );
	Data *file = new Data ();
	file->SetTitle ( title.c_str () );
	file->SetDetails ( DATATYPE_DATA, size, encrypted );
	while ( comp->databank.FindValidPlacement ( size + 1 ) == (size_t) -1 ) comp->databank.setSize ( comp->databank.GetSize () + size + 2 );		// Also for a false one beside it
	if ( !comp->databank.insert ( file ) ) {
		file->Deleteme ( true );
		return "";
	}
	return title;

}

Mission *SatelliteJobs::Generate ( Company *employer, int kind )
{

	UplinkAssert ( employer );
	std::vector <int> const targets = Targets ( employer, kind );
	if ( targets.empty () ) return NULL;
	Satellites const &satellites = TheSatellites ();
	int const target = targets [NumberGenerator::RandomNumber ( (int) targets.size () )];
	bool const atplace = kind == PICTURE || kind == FETCH || kind == FALSIFY;
	Computer *comp = atplace ? At ( satellites.GetPlace ( target ).ip.c_str () ) : satellites.Comp ( target );

	std::string file, state;
	char const *description = NULL, *reason = NULL, *secure = NULL;
	std::ostringstream task;
	task << "Thank you for working for " << employer->name << "." << std::endl << std::endl;

	switch ( kind ) {

		case LISTEN :
			description = "Record the downlink of a satellite";
			reason = "We would like to know what they talk about.";
			secure = "It sends to everybody below it. You only have to listen.";
			task << "Listen to this satellite with an SDR_Tuner, write it down with a Downlink_Recorder and send us the recording:" << std::endl;
			break;

		case PICTURE :
			description = "Photograph a remote place from above";
			reason = "No plane gets near it.";
			secure = "The operators of satellites keep their command keys on their internal servers.";
			task << "We need a picture of this place. Any satellite with a camera will do, and it must be taken after today:" << std::endl;
			break;

		case FETCH : {
			description = "Copy a file from a place without a cable";
			reason = "Nobody else gets there.";
			secure = "Only a satellite leads there, and it does not stay for long.";
			int const size = 3 + NumberGenerator::RandomNumber ( 4 ), encrypted = NumberGenerator::RandomNumber ( 4 );
			file = NewFile ( comp, satellites.GetPlace ( target ).kind, size, encrypted );
			task << "Copy this file and send it to us:" << std::endl
				 << "   FILENAME: " << file << std::endl
				 << "   FILESIZE: " << size << " GB" << ( encrypted ? ", encrypted" : "" ) << std::endl;
			break;
		}

		case FALSIFY : {
			description = SatelliteTexts::FalsifyJob ( satellites.GetPlace ( target ).kind );
			reason = "Some numbers are worth a lot, when they are the right ones.";
			secure = "Only a satellite leads there, and it does not stay for long.";
			int const size = 2 + NumberGenerator::RandomNumber ( 2 );
			file = NewFile ( comp, satellites.GetPlace ( target ).kind, size, 0, true );
			state = Number ( size + 1 );
			task << "Delete this file, and put ours in its place. It has the same name, and you receive it with a mail of its own:" << std::endl
				 << "   FILENAME: " << file << std::endl
				 << "   FILESIZE: " << size << " GB, ours has " << size + 1 << std::endl;
			break;
		}

		case LOOKAWAY : {
			std::vector <int> places;
			for ( int i = 0; i < (int) satellites.NumPlaces (); ++i )
				if ( satellites.GetPlace ( i ).known && !satellites.Passes ( target, satellites.PlaceSpot ( i, Now () ), satellites.PlaceSpot ( i, Now () ), SATELLITE_RADIUS, SATELLITE_LEAST_PASS,
																			  Now () + SATELLITE_PASS_FROM * 3600L, Now () + SATELLITE_PASS_UNTIL * 3600L ).empty () ) places.push_back ( i );
			if ( places.empty () ) return NULL;
			int const place = places [NumberGenerator::RandomNumber ( (int) places.size () )];
			file = satellites.GetPlace ( place ).ip;
			state = "0 0 0";
			description = "Make a satellite look away";
			reason = "For some minutes nobody may see what happens there.";
			secure = "The operators of satellites keep their command keys on their internal servers.";
			task << "We will be busy at this place, and the satellite below must not see us: " << satellites.PlaceName ( place ) << std::endl
				 << "Turn its camera to another place in the last " << CAMERA_HOURS << " hours before, or change its orbit by 10 minutes or more." << std::endl
				 << "If the operator notices it before the pass is over, everything is turned back. Delete your logs." << std::endl;
			break;
		}

		default :
			description = "Bring a satellite down";
			reason = "They have many customers that could be ours.";
			secure = "The operators of satellites keep their command keys on their internal servers.";
			task << "Change the orbit of this satellite so far that it burns up:" << std::endl;
			break;

	}
	if ( atplace && kind != PICTURE && file.empty () ) return NULL;

	task << std::endl
		 << "TARGET DATA :" << std::endl
		 << "   LOCATION: " << comp->name << std::endl
		 << "   IP      : " << comp->ip << std::endl
		 << "   OWNER   : " << comp->companyname << std::endl;
	if ( kind != LISTEN && kind != FETCH && kind != FALSIFY ) task << std::endl << "You will need the command key of the satellite." << std::endl;
	task << std::endl
		 << "You need a dish of your own, or a pass at one of the " << STATION_COMPANY << ". They take " << RENT_PRICE << " credits for each pass, at your own expense." << std::endl;

	MissionTerms terms;
	terms.difficulty = SATELLITE_JOBS [kind].difficulty;
	float const average = (float) terms.difficulty * SATELLITE_JOBS [kind].payment;
	terms.payment = (int) NumberGenerator::RandomNormalNumber ( average, average * PAYMENT_MISSION_VARIANCE ) / 100 * 100;
	terms.minrating = SATELLITE_JOBS [kind].rating;
	terms.acceptrating = terms.minrating + NumberGenerator::RandomNumber ( 2 );
	UplinkSnprintf ( terms.contact, sizeof ( terms.contact ), "internal@%s.net", NameGenerator::GenerateEmailDomain ( employer->name ) );
	std::ostringstream details;
	details << "Payment for this job is " << terms.payment << " credits." << std::endl
			<< "This job has been assigned an Uplink difficulty of " << terms.difficulty << "." << std::endl
			<< "An UplinkRating of " << Rating::GetUplinkRatingString ( terms.acceptrating )
			<< " or above will be sufficient for automatic acceptance." << std::endl
			<< "You will need an SDR_Tuner, and " << RENT_PRICE << " credits for each pass at a ground station, or a dish of your own." << std::endl << std::endl;
	terms.details = details.str ();

	if ( kind == LOOKAWAY )	task << std::endl << "You do not have to report to us, we will know." << std::endl;
	else					task << std::endl << ( kind == FALSIFY || kind == BURN ? "Send a notice of completion to" : "Send it to" ) << std::endl << terms.contact << std::endl;

	Mission *mission = new Mission ();
	mission->SetTYPE			( MISSION_SATELLITE );
	mission->SetCompletion		( comp->ip, file.c_str (), Number ( kind ).c_str (), state.c_str (), kind == LOOKAWAY ? "1" : NULL );
	mission->SetDescription		( description );
	mission->SetFullDetails		( task.str ().c_str () );
	mission->SetWhySoMuchMoney	( reason );
	mission->SetHowSecure		( secure );
	mission->SetWhoIsTheTarget	( comp->companyname );
	if ( atplace ) mission->GiveLink ( comp->ip );
	MissionGenerator::Publish ( mission, employer, terms );
	return mission;

}

// ============================================================================
// Accepted


void SatelliteJobs::Mail ( Mission const *mission, char const *subject, std::string const &body )
{

	Message *message = new Message ();
	message->SetFrom ( mission->contact );
	message->SetTo ( "PLAYER" );
	message->SetSubject ( subject );
	message->SetBody ( body.c_str () );
	message->Send ();

}

void SatelliteJobs::Explain ( Mission const *mission )
{

	static char const *const TEXTS [NUM_KINDS] = {
		"Rent a pass of this satellite at one of the ground stations, and lock its signal with the SDR_Tuner when it rises. "
		"Then press Record on the Downlink_Recorder and wait for two or four minutes, depending on its version. "
		"Attach the recording to your answer, nobody will ever know that you have listened.",

		"Steal the command key of any satellite with a camera from the internal server of its operator, and decrypt it. "
		"Connect to the satellite while it passes the place, select the key on its Key page, turn its camera there on the map and take the picture. "
		"It comes line by line into your storage, and a picture that was cut goes on at the next pass.",

		"Rent a pass of a relay satellite that reaches the station and the place together, the timetable says which one does. "
		"Connect to the satellite, and its Transponder leads you down to the place, where everything works as on any other server. "
		"Files come slowly over the air, and the part that you have waits for the next pass.",

		"Keep our file in the storage of your gateway, and go to the place over a relay satellite. "
		"Delete the real file there, and copy ours to its storage, for which the Proxy has to be disabled. "
		"The way up is as slow as the way down, so begin early in a pass.",

		"Steal the command key of this satellite from the internal server of its operator, and decrypt it. "
		"Connect to it in the last hours before the pass we have named, select the key on its Key page, turn its camera to another place or change its orbit, and delete your logs there. "
		"We are paid by nobody if it sees us, so there is only one more pass if this one fails.",

		"Steal the command key of this satellite from the internal server of its operator, and decrypt it. "
		"Connect to it, select the key on its Key page, and its Orbit page has a button that is meant for its last day. "
		"Be far away when it happens, because this will be in the news."
	};
	if ( TheSatellites ().Explain ( Kind ( mission ) ) ) Mail ( mission, "How this works", TEXTS [Kind ( mission )] );

}

void SatelliteJobs::Introduce ()
{

	if ( Me ()->rating.uplinkrating < SATELLITE_JOBS [LISTEN].rating || !TheSatellites ().Explain ( NUM_KINDS ) ) return;
	std::ostringstream body;
	body << "Agent," << std::endl
		 << std::endl
		 << "some of our clients look for somebody who can work with satellites. They cross the map the whole day, and some places can only be reached over them." << std::endl
		 << std::endl
		 << "You need an SDR_Tuner from our software shop, and somebody with a dish. " << STATION_COMPANY << " has six of them, and everybody can rent a pass there for " << RENT_PRICE
		 << " credits. Their addresses are at the InterNIC." << std::endl
		 << std::endl
		 << "Look for these jobs in the list. Nobody else here knows how to do them." << std::endl
		 << std::endl
		 << "Uplink Corporation";
	Message *message = new Message ();
	message->SetFrom ( "Uplink Corporation" );
	message->SetTo ( "PLAYER" );
	message->SetSubject ( "Satellites" );
	message->SetBody ( body.str ().c_str () );
	message->Send ();

}

void SatelliteJobs::SendFalseFile ( Mission const *mission )
{

	Data *file = new Data ();
	file->SetTitle ( mission->completionB );
	file->SetDetails ( DATATYPE_DATA, atoi ( mission->completionD ) );
	SatelliteTexts::Falsify ( file );
	Message *message = new Message ();
	message->SetFrom ( mission->contact );
	message->SetTo ( "PLAYER" );
	message->SetSubject ( "The file for your job" );
	message->SetBody ( ( std::string ( "This is the file for the job you accepted:\n" ) + mission->description + "\n\nIt looks like the real one, only the numbers and dates are ours. Delete the real one and put this one in its place." ).c_str () );
	message->AttachData ( file );
	message->Send ();

}

// The next pass over the place that begins after so many hours

void SatelliteJobs::NamePass ( Mission *mission, int hours, int latest )
{

	Satellites const &satellites = TheSatellites ();
	int const slot = satellites.SlotOf ( mission->completionA ), place = satellites.PlaceOf ( mission->completionB );
	long const now = Now ();
	if ( slot == -1 || place == -1 ) return;

	// A ship has moved until then, so only what is still over it in the middle counts.  Nothing there = later

	std::vector <Orbits::Pass> good;
	for ( ; good.empty () && latest <= 24 * 2 * SATELLITE_JOB_DAYS; latest += 12 ) {
		std::vector <Orbits::Pass> const passes = satellites.Passes ( slot, satellites.PlaceSpot ( place, now ), satellites.PlaceSpot ( place, now ), SATELLITE_RADIUS, SATELLITE_LEAST_PASS,
																	  now + hours * 3600L, now + latest * 3600L );
		for ( size_t i = 0; i < passes.size (); ++i )
			if ( passes [i].start >= now + hours * 3600L && satellites.Over ( slot, place, ( passes [i].start + passes [i].end ) / 2 ) ) good.push_back ( passes [i] );
	}
	if ( good.empty () ) return;
	Orbits::Pass const pass = good [NumberGenerator::RandomNumber ( (int) good.size () )];
	char text [SIZE_MISSION_COMPLETION];
	UplinkSnprintf ( text, sizeof ( text ), "%ld %ld %ld", ( pass.start + pass.end ) / 2, pass.start, pass.end );
	Set ( mission, mission->completionD, text );
	if ( pass.end >= Orbits::Seconds ( mission->GetDueDate () ) ) {
		Date duedate;
		duedate.SetDate ( &(game->GetWorld ()->date) );
		duedate.AdvanceSecond ( (int) ( pass.end - now ) );
		duedate.AdvanceDay ( 1 );
		mission->SetDueDate ( &duedate );
	}

}

std::string SatelliteJobs::PassText ( Mission const *mission )
{

	long middle = 0, start = 0, end = 0;
	sscanf ( mission->completionD, "%ld %ld %ld", &middle, &start, &end );
	return "   BEGINS: " + Time ( start ) + "\n   MIDDLE: " + Time ( middle ) + "\n   ENDS  : " + Time ( end ) + "\n";

}

void SatelliteJobs::Accepted ( Mission *mission )
{

	int const kind = Kind ( mission );
	if ( kind == -1 ) return;

	Date duedate;
	duedate.SetDate ( &(game->GetWorld ()->date) );
	duedate.AdvanceDay ( SATELLITE_JOB_DAYS );
	mission->SetDueDate ( &duedate );

	if ( kind == LISTEN || kind == PICTURE ) Set ( mission, mission->completionD, Number ( Now () ) );
	if ( kind == FALSIFY ) SendFalseFile ( mission );
	if ( kind == LOOKAWAY ) {
		NamePass ( mission, SATELLITE_PASS_FROM, SATELLITE_PASS_UNTIL );
		mission->SetFullDetails ( ( std::string ( mission->GetFullDetails () ) + "\nIT MUST BE BLIND IN THE MIDDLE OF THIS PASS :\n" + PassText ( mission ) ).c_str () );
	}
	if ( kind != LOOKAWAY && ( kind == LISTEN || kind == BURN ) && TheSatellites ().SlotOf ( mission->completionA ) == -1 ) Gone ( mission->completionA );
	Explain ( mission );

}

// ============================================================================
// Done


bool SatelliteJobs::IsComplete ( Mission *mission, Person *person, Message *message )
{

	Satellites const &satellites = TheSatellites ();
	Data const *file = message->get ();
	char const *answer = NULL;

	switch ( Kind ( mission ) ) {

		case LISTEN :
			if ( !SatelliteTexts::IsRecording ( file ) )											answer = "You don't appear to have attached the recording.";
			else if ( file->encrypted || file->compressed || file->corrupt )						answer = "We cannot read the recording.";
			else if ( SatelliteTexts::RecordedFrom ( file ) != mission->completionA )				answer = "This recording is from another satellite.";
			else if ( SatelliteTexts::RecordedAt ( file ) < atol ( mission->completionD ) )			answer = "This recording is older than our order.";
			break;

		case PICTURE : {
			int const place = satellites.PlaceOf ( mission->completionA );
			if ( !Pictures::IsPicture ( file ) )													answer = "You don't appear to have attached the picture.";
			else if ( place == -1 || !Pictures::ShowsSubject ( file, satellites.GetPlace ( place ).kind + 1, satellites.GetPlace ( place ).x, satellites.GetPlace ( place ).y,
															   satellites.GetPlace ( place ).kind == Satellites::SHIP ? SHIP_WAY + 2.0f : 1.0f ) ) answer = "This picture does not show the place.";
			else if ( Pictures::TakenAt ( file ) < atol ( mission->completionD ) )					answer = "This picture is older than our order.";
			break;
		}

		case FETCH :
			return MissionGenerator::IsMissionComplete_StealFile ( mission, person, message );

		case FALSIFY : {
			Computer const *comp = At ( mission->completionA );
			int const size = atoi ( mission->completionD );
			bool real = false, ours = false, damaged = false, packed = false;
			for ( size_t i = 0; comp && i < comp->databank.GetDataSize (); ++i ) {
				Data const *other = comp->databank.GetDataFile (i);
				if ( !other || strcmp ( other->title, mission->completionB ) != 0 ) continue;
				if ( other->compressed )				packed = true;
				else if ( other->size != size )			real = true;
				else if ( other->corrupt )				damaged = true;
				else									ours = true;
			}
			if ( real )					answer = "The real file is still there.";
			else if ( ours )			break;
			else if ( packed )			answer = "Our file there is compressed, nobody can read it.";
			else if ( damaged )			answer = "Our file there is corrupt.";
			else {
				answer = "We cannot find our file there.";
				bool lost = !Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank.ContainsData ( mission->completionB );
				for ( size_t i = 0; i < Me ()->messages.size () && lost; ++i ) {
					Data const *other = Me ()->messages.valid (i) ? Me ()->messages.get (i)->get () : NULL;
					if ( other && strcmp ( other->title, mission->completionB ) == 0 ) lost = false;
				}
				if ( lost ) SendFalseFile ( mission );								// Who has lost it gets it again
			}
			break;
		}

		case LOOKAWAY :
			answer = "The pass is not over yet.";									// It is paid without a report
			break;

		case BURN :
			if ( satellites.SlotOf ( mission->completionA ) != -1 ) answer = "The satellite is still up there.";
			break;

		default :
			return false;

	}

	if ( answer ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, answer );
		return false;
	}
	MissionGenerator::MissionCompleted ( mission, person, message );
	return true;

}

void SatelliteJobs::Pay ( Mission *mission )
{

	Message *message = new Message ();
	message->SetFrom ( "PLAYER" );
	message->SetTo ( mission->contact );
	message->SetSubject ( mission->description );
	message->SetBody ( mission->description );
	MissionGenerator::MissionCompleted ( mission, Me (), message );
	message->Deleteme ( true );
	for ( size_t i = 0; i < Me ()->missions.size (); ++i )
		if ( Me ()->missions.get (i) == mission ) {
			Me ()->RemoveMission ( i );
			return;
		}

}

// ============================================================================
// What happens meanwhile


void SatelliteJobs::CheckPasses ()
{

	long const now = Now ();
	for ( size_t i = Me ()->missions.size (); i-- > 0; ) {

		if ( i >= Me ()->missions.size () ) continue;
		Mission *mission = Me ()->missions.get (i);
		if ( Kind ( mission ) != LOOKAWAY ) continue;
		long middle = 0, start = 0, end = 0;
		if ( sscanf ( mission->completionD, "%ld %ld %ld", &middle, &start, &end ) != 3 || !middle || now < middle ) continue;

		Satellites const &satellites = TheSatellites ();
		int const slot = satellites.SlotOf ( mission->completionA ), place = satellites.PlaceOf ( mission->completionB );
		bool const second = mission->completionE [0] == '2';
		bool blind = mission->completionE [1] == 'b';
		if ( mission->completionE [1] == 0 ) {
			blind = slot == -1 || place == -1 || !satellites.Sees ( slot, place, middle );
			Set ( mission, mission->completionE, std::string ( second ? "2" : "1" ) + ( blind ? "b" : "s" ) );
		}
		if ( now < end ) continue;

		if ( blind )		Pay ( mission );
		else if ( second ) {
			MissionGenerator::MissionFailed ( mission, Me (), "The satellite has seen us twice." );
			Me ()->RemoveMission ( i );
		}
		else {
			Set ( mission, mission->completionE, "2" );
			NamePass ( mission, SATELLITE_SECOND_FROM, SATELLITE_SECOND_UNTIL );
			Mail ( mission, "It has seen us", "The satellite was not blind. We have postponed everything once, and we will not do it again:\n\n" + PassText ( mission ) );
			mission->SetFullDetails ( ( std::string ( mission->GetFullDetails () ) + "\nIT HAS SEEN US. THE SECOND AND LAST ONE :\n" + PassText ( mission ) ).c_str () );
		}

	}

}

long SatelliteJobs::NextStop ()
{

	long const now = Now ();
	long stop = 0;
	for ( size_t i = 0; i < Me ()->missions.size (); ++i ) {
		if ( Kind ( Me ()->missions.get (i) ) != LOOKAWAY ) continue;
		long times [3] = { 0, 0, 0 };
		sscanf ( Me ()->missions.get (i)->completionD, "%ld %ld %ld", &times [0], &times [1], &times [2] );
		for ( int j = 0; j < 3; ++j ) if ( times [j] > now && ( !stop || times [j] < stop ) ) stop = times [j];
	}
	return stop;

}

void SatelliteJobs::Noticed ( std::string const &ip )
{

	for ( size_t i = 0; i < Me ()->missions.size (); ++i ) {
		Mission *mission = Me ()->missions.get (i);
		if ( Kind ( mission ) == LOOKAWAY && ip == mission->completionA && mission->completionE [1] == 'b' )
			Set ( mission, mission->completionE, std::string ( 1, mission->completionE [0] ) + "s" );
	}

}

void SatelliteJobs::Gone ( std::string const &ip )
{

	for ( size_t i = List ().size (); i-- > 0; ) {
		Mission *mission = List ().valid (i) ? List ().get (i) : NULL;
		if ( Kind ( mission ) == -1 || ip != mission->completionA ) continue;
		( (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" ) )->RemoveMission ( i );
		mission->Deleteme ( true );
	}

	for ( size_t i = Me ()->missions.size (); i-- > 0; ) {
		if ( i >= Me ()->missions.size () ) continue;
		Mission *mission = Me ()->missions.get (i);
		int const kind = Kind ( mission );
		if ( kind == -1 || ip != mission->completionA ) continue;
		if ( kind == LOOKAWAY ) Pay ( mission );								// It sees nothing any more
		if ( kind != LISTEN ) continue;

		std::vector <int> const others = Targets ( game->GetWorld ()->GetCompany ( mission->employer ), LISTEN );
		if ( others.empty () ) {
			MissionGenerator::MissionFailed ( mission, Me (), "There is nothing to listen to any more.", false );
			Me ()->RemoveMission ( i );
			continue;
		}
		Computer const *comp = TheSatellites ().Comp ( others [NumberGenerator::RandomNumber ( (int) others.size () )] );
		Set ( mission, mission->completionA, comp->ip );
		std::string const text = std::string ( "   LOCATION: " ) + comp->name + "\n   IP      : " + comp->ip + "\n";
		mission->SetFullDetails ( ( std::string ( mission->GetFullDetails () ) + "\nIT HAS BURNED UP. LISTEN TO THIS ONE INSTEAD :\n" + text ).c_str () );
		Mail ( mission, "Another satellite", "The satellite we wanted to hear has burned up. This one will do as well:\n\n" + text );
	}

}

void SatelliteJobs::Tidy ()
{

	Satellites const &satellites = TheSatellites ();
	for ( int i = 0; i < (int) satellites.NumPlaces (); ++i ) {
		Computer *comp = At ( satellites.GetPlace ( i ).ip.c_str () );
		if ( !comp || ( Me ()->IsConnected () && comp->ip == std::string ( Me ()->remotehost ) ) ) continue;
		DataBank &bank = comp->databank;
		for ( size_t j = 0; j < bank.GetDataSize () && bank.NumDataFiles () > PLACE_FILES; ++j ) {
			Data const *file = bank.GetDataFile (j);
			if ( !file || file->TYPE != DATATYPE_DATA || ( file->contents && *file->contents ) ) continue;
			bool needed = false;
			LList <Mission *> *const lists [] = { &List (), &(Me ()->missions) };
			for ( int k = 0; k < 2; ++k )
				for ( size_t n = 0; n < lists [k]->size () && !needed; ++n ) needed = lists [k]->valid (n) && strcmp ( lists [k]->get (n)->completionB, file->title ) == 0;
			if ( !needed ) bank.RemoveDataFile (j);
		}
	}

}

void SatelliteJobs::Daily ()
{

	Tidy ();

}

void SatelliteJobs::Update ()
{

	Introduce ();
	CheckPasses ();
	KeepOne ();

}
