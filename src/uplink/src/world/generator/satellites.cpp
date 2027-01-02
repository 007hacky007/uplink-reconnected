#include "stdafx.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <sstream>

#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "options/options.h"

#include "game/diary.h"
#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/message.h"
#include "world/company/mission.h"
#include "world/generator/missiongenerator.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/company/companyuplink.h"
#include "world/company/news.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/logscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/computer/computerscreen/useridscreen.h"
#include "world/generator/computergenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/pictures.h"
#include "world/generator/recordgenerator.h"
#include "world/generator/relations.h"
#include "world/generator/routes.h"
#include "world/generator/satellites.h"
#include "world/generator/satellitejobs.h"
#include "world/generator/satellitetexts.h"
#include "world/generator/secrets.h"
#include "world/generator/worldgenerator.h"

#include "interface/interface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/remoteinterface/keyanimation.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/taskmanager/linkbooster.h"

#include "mmgr.h"

static long const TWOMONTHS = 60 * 86400L;


Satellites &TheSatellites ()
{

	return game->GetWorld ()->plotgenerator.satellites;

}

static Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

}

static long Now ()
{

	return Orbits::Seconds ( &(game->GetWorld ()->date) );

}

static Computer *At ( std::string const &ip )
{

	VLocation *vl = ip.empty () ? NULL : game->GetWorld ()->GetVLocation ( ip.c_str () );
	return vl ? vl->GetComputer () : NULL;

}

template <class T> static void Shuffle ( std::vector <T> &list )
{

	for ( size_t i = list.size (); i > 1; --i ) std::swap ( list [i - 1], list [NumberGenerator::RandomNumber ( (int) i )] );

}

// ============================================================================
// What is what


void Satellites::Dirty ()
{

	game->GetWorld ()->plotgenerator.Dirty ();

}

int Satellites::Kind ( int slot )
{

	return slot < 4 ? RELAY : slot < 6 ? WEATHER : slot - 4;

}

bool Satellites::Listed ( int slot )
{

	return Kind ( slot ) <= COMMUNICATION;

}

int Satellites::Controls ( int slot )
{

	static int const CONTROLS [] = {
		TRANSPONDER | ORBIT | POWER | MEMORY | LOG,
		CAMERA | ORBIT | POWER | MEMORY | LOG,
		TRANSPONDER | CAMERA | ORBIT | POWER | MEMORY | LOG,
		CAMERA | ORBIT | MEMORY | LOG,
		MEMORY | LOG,
		0
	};
	return CONTROLS [Kind ( slot )];

}

int Satellites::SlotOf ( char const *ip ) const
{

	for ( size_t i = 0; ip && *ip && i < satellites.size (); ++i ) if ( satellites [i].ip == ip ) return (int) i;
	return -1;

}

int Satellites::StationOf ( char const *ip ) const
{

	for ( size_t i = 0; ip && i < stations.size (); ++i ) if ( stations [i] == ip ) return (int) i;
	return -1;

}

int Satellites::PlaceOf ( char const *ip ) const
{

	for ( size_t i = 0; ip && i < places.size (); ++i ) if ( places [i].ip == ip ) return (int) i;
	return -1;

}

bool Satellites::Any ( char const *ip ) const
{

	return SlotOf ( ip ) != -1 || StationOf ( ip ) != -1 || PlaceOf ( ip ) != -1;

}

bool Satellites::Secret ( char const *ip ) const
{

	int const slot = SlotOf ( ip ), place = PlaceOf ( ip );
	return ( slot != -1 && !Listed ( slot ) ) || ( place != -1 && !places [place].known );

}

Computer *Satellites::Comp ( int slot ) const
{

	return slot >= 0 && slot < (int) satellites.size () ? At ( satellites [slot].ip ) : NULL;

}

std::string Satellites::Name ( int slot ) const
{

	Computer const *comp = Comp ( slot );
	return comp ? comp->name : "";

}

std::string Satellites::PlaceName ( int place ) const
{

	Computer const *comp = At ( places [place].ip );
	return places [place].known && comp ? comp->name : "signal without a name";

}

// ============================================================================
// Where and when


Orbits::Spot Satellites::SpotOf ( char const *ip )
{

	VLocation const *vl = game->GetWorld ()->GetVLocation ( ip );
	return vl ? Orbits::Spot ( (float) vl->x, (float) vl->y ) : Orbits::Spot ();

}

Orbits::Spot Satellites::Position ( int slot, long seconds ) const
{

	return Orbits::Position ( satellites [slot].orbit, seconds );

}

Orbits::Spot Satellites::PlaceSpot ( int place, long seconds ) const
{

	Place const &where = places [place];
	Orbits::Spot spot ( where.x, where.y );
	if ( where.kind != SHIP ) return spot;

	// A ship goes around its home in nine days or so, a little each day

	double const angle = seconds / 86400 * 0.7 + place;
	spot.x += (float) ( SHIP_WAY * cos ( angle ) );
	spot.y += (float) ( SHIP_WAY * sin ( angle ) );
	return spot;

}

std::vector <Orbits::Pass> Satellites::Passes ( int slot, Orbits::Spot const &a, Orbits::Spot const &b, float radius, int least, long from, long until ) const
{

	std::vector <Orbits::Pass> passes;
	Orbits::Pass pass;
	for ( long start = from; Orbits::NextPass ( satellites [slot].orbit, a, b, radius, least, start, until, pass ); start = pass.end ) passes.push_back ( pass );
	return passes;

}

float Satellites::HoldOf ( int version )
{

	return SATELLITE_RADIUS * SATELLITE_HOLD [std::max ( 1, std::min ( 3, version ) ) - 1] / 100.0f;

}

double Satellites::LongestWait ( std::vector <Orbits::Pass> const &passes, long from, long until )
{

	std::vector <long> starts;
	for ( size_t i = 0; i < passes.size (); ++i ) starts.push_back ( passes [i].start );
	starts.push_back ( until );
	std::sort ( starts.begin (), starts.end () );
	long longest = 0, last = from;
	for ( size_t i = 0; i < starts.size (); ++i ) {
		longest = std::max ( longest, starts [i] - last );
		last = std::max ( last, starts [i] );
	}
	return longest / 3600.0;

}

// ============================================================================
// Who can hear them


Satellites::Satellites ()
{

	lockslot = lockreceiver = -1;
	lockversion = 1;
	warned = opening = shooting = false;
	budget = 0;
	lastsecond = nextcheck = dishready = 0;
	explained = 0;
	keyslot = -1;
	keynumber = 0;
	keyline = 0;

}

static bool FirstMap ()								// Every map has its own places
{

	Option const *map = app->GetOptions ()->GetOption ( "graphics_worldmap" );
	return !map || map->value == 0;

}

static PhysicalGatewayLocation const &City ( int city )
{

	return ( FirstMap () ? PHYSICALGATEWAYLOCATIONS : PHYSICALGATEWAYLOCATIONS_DEFCON ) [city];

}

int Satellites::NumCities ()
{

	return FirstMap () ? NUM_PHYSICALGATEWAYLOCATIONS : NUM_PHYSICALGATEWAYLOCATIONS_DEFCON;

}

std::string Satellites::CityName ( int city )
{

	return City ( city ).city;

}

Orbits::Spot Satellites::CitySpot ( int city )
{

	return Orbits::Spot ( (float) City ( city ).x, (float) City ( city ).y );

}

std::vector <int> Satellites::CityReaches ( int city ) const
{

	std::vector <int> reached;
	long const now = Now ();
	for ( int i = 0; i < (int) places.size (); ++i ) {
		bool found = false;
		Orbits::Pass pass;
		for ( int slot = 0; slot < (int) satellites.size () && places [i].known && !found; ++slot )
			found = Comp ( slot ) && Controls ( slot ) & TRANSPONDER && Orbits::NextPass ( satellites [slot].orbit, CitySpot ( city ), PlaceSpot ( i, now ), BestHold (), SATELLITE_LEAST_PASS, now, now + 86400L, pass );
		if ( found ) reached.push_back ( i );
	}
	return reached;

}

void Satellites::PlaceDish ( int city, long ready )
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		dish = CitySpot ( city );
		dishcity = CityName ( city );
		dishready = ready;
	}
	Dirty ();
	Diary::Write ( "satellite", "dish for " + CityName ( city ) );

}

bool Satellites::MoveDish ( int city )
{

	if ( !DishLevel () || dishcity == CityName ( city ) || !Me ()->CanPay ( DISH_MOVE_PRICE ) ) return false;
	Me ()->ChangeBalance ( -DISH_MOVE_PRICE, ( "Move of your dish to " + CityName ( city ) ).c_str () );
	PlaceDish ( city, Now () + DISH_MOVE_SECONDS );
	return true;

}

static int Installed ()
{

	Gateway const *gateway = Me ()->GetGateway ( GATEWAYSTATUS_PURCHASES );
	return gateway->IsHWInstalled ( PHASED_ARRAY ) ? 2 : gateway->IsHWInstalled ( TRACKING_DISH ) ? 1 : 0;

}

bool Satellites::HasDish () const
{

	return !dishcity.empty () && Installed () > 0;

}

int Satellites::DishLevel () const
{

	return dishcity.empty () || Now () < dishready ? 0 : Installed ();

}

Orbits::Spot Satellites::ReceiverSpot ( int receiver ) const
{

	return receiver == NUM_STATIONS ? dish : SpotOf ( stations [receiver].c_str () );

}

std::string Satellites::ReceiverName ( int receiver ) const
{

	if ( receiver == NUM_STATIONS ) return dishcity;
	Computer const *comp = At ( stations [receiver] );
	char const *const first = "Ground station ";
	return !comp ? "" : strncmp ( comp->name, first, strlen ( first ) ) == 0 ? comp->name + strlen ( first ) : comp->name;

}

std::vector <int> Satellites::Receivers () const
{

	std::vector <int> receivers;
	long const now = Now ();
	for ( int i = 0; i < (int) stations.size (); ++i )
		for ( size_t j = 0; j < rents.size (); ++j )
			if ( rents [j].receiver == i && rents [j].paid && now >= rents [j].start - RENT_EARLY && now < rents [j].end ) {
				receivers.push_back ( i );
				break;
			}
	if ( DishLevel () ) receivers.push_back ( NUM_STATIONS );
	return receivers;

}

int Satellites::TunerVersion ()
{

	int best = 0;
	DataBank const &memory = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Data const *file = memory.GetDataFile (i);
		if ( file && file->TYPE == DATATYPE_PROGRAM && strcmp ( file->title, "SDR_Tuner" ) == 0 ) best = std::max ( best, (int) file->version );
	}
	return best;

}

float Satellites::BestHold ()
{

	return HoldOf ( TunerVersion () );

}

// ============================================================================
// Passes that were rented or marked


static bool Earlier ( Orbits::Pass const &a, Orbits::Pass const &b )
{

	return a.start < b.start;

}

std::vector <Orbits::Pass> Satellites::Timetable ( int receiver, size_t most ) const
{

	Orbits::Spot const spot = ReceiverSpot ( receiver );
	long const now = Now ();
	std::vector <Orbits::Pass> passes;
	for ( long until = now; passes.size () < most && until < now + 5 * 86400L; ) {
		until += 6 * 3600;
		passes.clear ();
		for ( int slot = 0; slot < (int) satellites.size (); ++slot ) {
			if ( !Listed ( slot ) || !Comp ( slot ) ) continue;
			std::vector <Orbits::Pass> const some = Passes ( slot, spot, spot, BestHold (), TIMETABLE_LEAST, now, until );
			passes.insert ( passes.end (), some.begin (), some.end () );
		}
	}
	std::sort ( passes.begin (), passes.end (), Earlier );
	if ( passes.size () > most ) passes.resize ( most );
	return passes;

}

std::vector <int> Satellites::Reaches ( int receiver, Orbits::Pass const &pass ) const
{

	std::vector <int> reached;
	Orbits::Pass common;
	for ( int i = 0; i < (int) places.size (); ++i )
		if ( places [i].known && Orbits::NextPass ( satellites [pass.slot].orbit, ReceiverSpot ( receiver ), PlaceSpot ( i, pass.start ), BestHold (), TIMETABLE_LEAST, pass.start, pass.end, common ) )
			reached.push_back ( i );
	return reached;

}

Satellites::Rent const *Satellites::FindRent ( int receiver, int slot, long when ) const
{

	for ( size_t i = 0; i < rents.size (); ++i )
		if ( rents [i].receiver == receiver && rents [i].slot == slot && when >= rents [i].start && when < rents [i].end ) return &rents [i];
	return NULL;

}

bool Satellites::AddRent ( int receiver, int slot, long when, bool paid )
{

	// It counts for the whole circle, so a better tuner can use more of it.  The clock stops for what the one of today can use

	Orbits::Spot const spot = ReceiverSpot ( receiver );
	Orbits::Pass whole, held;
	if ( !Orbits::NextPass ( satellites [slot].orbit, spot, spot, SATELLITE_RADIUS, 0, when, when + 1, whole ) ) return false;
	if ( !Orbits::NextPass ( satellites [slot].orbit, spot, spot, BestHold (), 0, when, whole.end, held ) ) held = whole;

	Rent rent;
	rent.slot = slot;
	rent.receiver = receiver;
	rent.start = whole.start;
	rent.end = whole.end;
	rent.alarm = ( paid ? held.start : when ) - PASS_WARNING;
	rent.paid = paid;
	rent.rung = rent.alarm <= Now ();
	{
		CrissCross::System::MutexHolder lock ( &m );
		Rent *found = const_cast <Rent *> ( FindRent ( receiver, slot, when ) );
		if ( found ) {
			rent.paid = rent.paid || found->paid;
			if ( paid ) { rent.alarm = found->alarm; rent.rung = found->rung; }			// Marked before, so the player knows when they want to begin
			*found = rent;
		}
		else {
			for ( size_t i = 0; paid && i < rents.size () && rents.size () >= RENT_MOST; ++i )
				if ( !rents [i].paid ) {											// What is paid goes before what is only marked
					rents.erase ( rents.begin () + i );
					break;
				}
			if ( rents.size () >= RENT_MOST ) return false;
			rents.push_back ( rent );
		}
	}
	Dirty ();
	return true;

}

bool Satellites::RentPass ( int station, int slot, long when )
{

	if ( station < 0 || station >= (int) stations.size () || slot < 0 || slot >= (int) satellites.size () || !Listed ( slot ) || !Comp ( slot ) ) return false;
	Rent const *found = FindRent ( station, slot, when );
	if ( ( found && found->paid ) || !Me ()->CanPay ( RENT_PRICE ) || !AddRent ( station, slot, when, true ) ) return false;

	Me ()->ChangeBalance ( -RENT_PRICE, ( "Rent of ground station " + ReceiverName ( station ) ).c_str () );
	Diary::Write ( "satellite", "rented " + Name ( slot ) + " at " + ReceiverName ( station ) );
	return true;

}

bool Satellites::Mark ( int receiver, int slot, long when )
{

	return AddRent ( receiver, slot, when, false );

}

bool Satellites::Rented ( int receiver, int slot ) const
{

	if ( receiver == NUM_STATIONS ) return DishLevel () > 0;
	long const now = Now ();
	for ( size_t i = 0; i < rents.size (); ++i )
		if ( rents [i].receiver == receiver && rents [i].slot == slot && rents [i].paid && now >= rents [i].start - RENT_EARLY && now < rents [i].end ) return true;
	return false;

}

bool Satellites::PassNow () const
{

	long const now = Now ();
	for ( size_t i = 0; i < rents.size (); ++i ) if ( now >= rents [i].alarm && now < rents [i].end ) return true;
	return LineSlot () != -1;

}

long Satellites::NextStop () const
{

	long const now = Now ();
	long stop = 0;
	for ( size_t i = 0; i < rents.size (); ++i )
		if ( !rents [i].rung && rents [i].alarm > now && ( !stop || rents [i].alarm < stop ) ) stop = rents [i].alarm;

	// With a signal the fast clock takes small steps, or it would jump over most of the pass

	if ( LineSlot () != -1 || lockslot != -1 ) {
		long const end = now + std::max ( 1, LineSlot () != -1 ? std::min ( PASS_STEP, SecondsLeft () ) : PASS_STEP );
		if ( !stop || end < stop ) stop = end;
	}
	long const job = SatelliteJobs::NextStop ();
	if ( job && ( !stop || job < stop ) ) stop = job;
	return stop;

}

void Satellites::UpdateRents ()
{

	long const now = Now ();
	for ( size_t i = rents.size (); i-- > 0; ) {
		if ( !rents [i].rung && now >= rents [i].alarm ) {
			{
				CrissCross::System::MutexHolder lock ( &m );
				rents [i].rung = true;
			}
			Dirty ();
			HUDInterface::NormalSpeed ();
			SgPlaySound ( "sounds/tracebleep.wav", false );
		}
		if ( now >= rents [i].end ) {
			{
				CrissCross::System::MutexHolder lock ( &m );
				rents.erase ( rents.begin () + i );
			}
			Dirty ();
		}
	}

}

// ============================================================================
// The signal


bool Satellites::InReach ( int slot, Orbits::Spot const &spot, float radius ) const
{

	return Orbits::Distance ( Position ( slot, Now () ), spot ) <= radius;

}

float Satellites::Hold () const
{

	return HoldOf ( lockversion );

}

bool Satellites::Lock ( int receiver, int slot, int version )
{

	if ( slot < 0 || slot >= (int) satellites.size () || !Comp ( slot ) || !InReach ( slot, ReceiverSpot ( receiver ), HoldOf ( version ) ) ) return false;
	lockslot = slot;
	lockreceiver = receiver;
	lockversion = version;
	if ( !Listed ( slot ) && !satellites [slot].found ) {
		{
			CrissCross::System::MutexHolder lock ( &m );
			satellites [slot].found = true;
		}
		Dirty ();
		Diary::Write ( "satellite", "found " + Name ( slot ) );
	}
	return true;

}

float Satellites::Speed () const
{

	int const slot = LineSlot () != -1 ? LineSlot () : lockslot;
	if ( slot == -1 || lockreceiver == -1 ) return 0;

	Orbits::Spot const here = ReceiverSpot ( lockreceiver ), there = LinePlace () == -1 ? here : PlaceSpot ( LinePlace (), Now () );
	float const power = Power ( slot ) == POWER_LINK ? POWER_MORE : Power ( slot ) == POWER_CAMERA ? POWER_LESS : 1;
	return power * LinkBooster::Factor () * SpeedFor ( here, there, Position ( slot, Now () ), Hold (), lockreceiver == NUM_STATIONS ? DishLevel () : 0 );

}

float Satellites::SpeedFor ( Orbits::Spot const &a, Orbits::Spot const &b, Orbits::Spot const &satellite, float hold, int level )
{

	// Best over the middle between both ends, a third at the edge

	float const least = std::min ( 0.99f, Orbits::Distance ( a, b ) / 2 / hold );
	float const away = ( std::max ( Orbits::Distance ( a, satellite ), Orbits::Distance ( b, satellite ) ) / hold - least ) / ( 1 - least );
	return LINK_SPEED [level] * ( 1 - 2 / 3.0f * std::max ( 0.0f, std::min ( 1.0f, away ) ) );

}

void Satellites::Unlock ()
{

	lockslot = lockreceiver = -1;

}

// ============================================================================
// The line


static std::string const NO_CABLE = "No cable. Reached by satellite.";
static std::string const LAST_PLACE = "A satellite is the last place of a route.";


std::string Satellites::Refuses ( Connection const *connection ) const
{

	int const last = (int) connection->vlocations.size () - 1;
	int slot = -1;
	for ( int i = 1; i <= last; ++i ) {
		char const *ip = connection->vlocations.get (i);
		if ( PlaceOf ( ip ) != -1 && !( opening && i == last ) ) return NO_CABLE;
		if ( SlotOf ( ip ) == -1 ) continue;
		if ( i != last && !( opening && i == last - 1 ) ) return LAST_PLACE;
		slot = SlotOf ( ip );
	}
	if ( slot == -1 ) return "";

	int const before = last - ( opening ? 2 : 1 );
	int receiver = NUM_STATIONS;
	if ( before > 0 ) {
		receiver = StationOf ( connection->vlocations.get ( before ) );
		if ( receiver == -1 ) return DishLevel () ? "The dish talks to the satellite directly. Take out the places between." : "No receiver. Rent a pass at a ground station, or use your own dish.";
	}
	else if ( !DishLevel () ) return "No receiver. Rent a pass at a ground station, or use your own dish.";

	if ( !Rented ( receiver, slot ) ) return "You have not rented this pass.";
	if ( lockslot != slot || lockreceiver != receiver || !InReach ( slot, ReceiverSpot ( receiver ), Hold () ) ) return "No signal. Lock it with the SDR_Tuner.";
	return "";

}

std::string Satellites::RefusesOnMap ( Connection const *connection, char const *ip ) const
{

	if ( PlaceOf ( ip ) != -1 ) return NO_CABLE;
	bool const behind = connection->GetTarget () && SlotOf ( connection->GetTarget () ) != -1;
	return behind && SlotOf ( ip ) == -1 ? LAST_PLACE : "";							// Another satellite takes its place

}

int Satellites::LineSlot () const
{

	Player *player = Me ();
	if ( !player->IsConnected () ) return -1;
	LList <char *> const &way = player->GetConnection ()->vlocations;
	for ( size_t i = way.size (); i-- > 1; ) if ( SlotOf ( way.get (i) ) != -1 ) return SlotOf ( way.get (i) );
	return -1;

}

int Satellites::LinePlace () const
{

	return LineSlot () == -1 ? -1 : PlaceOf ( Me ()->GetConnection ()->GetTarget () );

}

bool Satellites::Direct () const
{

	return LineSlot () != -1 && SlotOf ( Me ()->GetConnection ()->vlocations.get ( 1 ) ) != -1;

}

int Satellites::TraceTime () const
{

	return LinePlace () == -1 ? TRACE_TO_SATELLITE : TRACE_TO_PLACE;

}

int Satellites::TraceStep () const
{

	return TraceTime () / std::max ( 1, (int) Me ()->GetConnection ()->GetSize () - 1 );

}

int Satellites::SecondsLeft () const
{

	int const slot = LineSlot () != -1 ? LineSlot () : lockslot;
	if ( slot == -1 || lockreceiver == -1 ) return -1;
	long const now = Now ();
	Orbits::Spot const here = ReceiverSpot ( lockreceiver );
	Orbits::Pass pass;
	if ( !Orbits::NextPass ( satellites [slot].orbit, here, LinePlace () == -1 ? here : PlaceSpot ( LinePlace (), now ), Hold (), 0, now, now + 1, pass ) ) return 0;
	return (int) ( pass.end - now );

}

static std::vector <std::string> Way ()
{

	std::vector <std::string> way;
	LList <char *> const &ips = Me ()->GetConnection ()->vlocations;
	for ( size_t i = 1; i < ips.size (); ++i ) way.push_back ( ips.get (i) );
	return way;

}

bool Satellites::OpenLink ( char const *ip )
{

	int const slot = LineSlot (), place = PlaceOf ( ip );
	if ( slot == -1 || LinePlace () != -1 || place == -1 || !( Controls ( slot ) & TRANSPONDER ) || !InReach ( slot, PlaceSpot ( place, Now () ), Hold () ) ) return false;

	// A new line over the same way, so the logs are those of every other server

	std::vector <std::string> const way = Way ();
	Connection *connection = Me ()->GetConnection ();
	connection->Disconnect ();
	for ( size_t i = 0; i < way.size (); ++i ) connection->AddVLocation ( way [i].c_str () );
	connection->AddVLocation ( ip );
	opening = true;
	bool const open = Routes::Open ();
	opening = false;
	if ( open ) {
		SetKnown ( place );
		Diary::Write ( "satellite", "link from " + Name ( slot ) + " to " + At ( ip )->name );
	}
	return open;

}

bool Satellites::CanHopTo ( int slot ) const
{

	int const place = LinePlace ();
	if ( place == -1 || slot == LineSlot () || lockreceiver == -1 || !Comp ( slot ) || !( Controls ( slot ) & TRANSPONDER ) ) return false;
	if ( lockreceiver == NUM_STATIONS ? DishLevel () < 2 : !Rented ( lockreceiver, slot ) ) return false;
	return Me ()->HasAccount ( satellites [slot].ip.c_str () ) != -1 && InReach ( slot, ReceiverSpot ( lockreceiver ), Hold () ) && InReach ( slot, PlaceSpot ( place, Now () ), Hold () );

}

bool Satellites::HopTo ( int slot )
{

	if ( !CanHopTo ( slot ) ) return false;

	Connection *connection = Me ()->GetConnection ();
	size_t const position = connection->vlocations.size () - 2;
	connection->ReplaceVLocation ( position, satellites [slot].ip.c_str () );
	lockslot = slot;
	warned = false;

	char number [16];
	UplinkSnprintf ( number, sizeof ( number ), "%lu", connection->bounceid );
	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), connection->SeenFrom ( position ), connection->owner->name, LOG_NOTSUSPICIOUS, LOG_TYPE_BOUNCE );
	log->SetData1 ( connection->GetTarget () );
	log->SetData2 ( number );
	Comp ( slot )->logbank.AddLog ( log );
	Diary::Write ( "satellite", "hopped to " + Name ( slot ) );
	return true;

}

void Satellites::Cut ( char const *reason )
{

	Diary::Write ( "satellite", "line cut, " + Name ( LineSlot () ) + ": " + reason );
	Me ()->GetConnection ()->Disconnect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
	Routes::ShowLost ( reason );

}

void Satellites::UpdateLine ()
{

	int const slot = LineSlot ();
	bool const holds = lockslot != -1 && Comp ( lockslot ) && ( lockreceiver != NUM_STATIONS || DishLevel () ) && InReach ( lockslot, ReceiverSpot ( lockreceiver ), Hold () );
	if ( slot != -1 ) {
		if ( lockslot != slot )																Cut ( "The receiver has lost the signal." );
		else if ( lockreceiver == NUM_STATIONS && !DishLevel () )								Cut ( "Your dish is not there any more." );
		else if ( !holds )																	Cut ( "The satellite has set." );
		else if ( LinePlace () != -1 && !InReach ( slot, PlaceSpot ( LinePlace (), Now () ), Hold () ) )	Cut ( "The satellite has set at the other end." );
		else if ( SecondsLeft () <= PASS_WARNING && !warned ) {
			warned = true;
			SgPlaySound ( "sounds/tracebleep.wav", false );
		}
	}
	else warned = false;
	if ( !holds ) Unlock ();

}

// ============================================================================
// Inside a satellite


std::string Satellites::PictureTitle ( std::string const &name, long when )
{

	Date date;
	Orbits::SetDate ( date, when );
	char text [SIZE_DATA_TITLE];
	UplinkSnprintf ( text, sizeof ( text ), "picture_%s_%02d%02d-%02d%02d%02d", name.c_str (), date.GetMonth (), date.GetDay (), date.GetHour (), date.GetMinute (), date.GetSecond () );
	return text;

}

static std::string const NO_CONTROL = "There is no such control here.";

static std::string KeyTitle ( std::string const &name )
{

	return "command_" + name + ".key";

}

static std::string KeyContents ( std::string const &ip, int key )
{

	std::ostringstream text;
	text << "COMMANDKEY;" << ip << ";" << key;
	return text.str ();

}

Computer *Satellites::KeyPlace ( int slot ) const
{

	// On the internal server of the operator.  The government has none, its satellite keeps the key in its own memory

	Computer *comp = At ( satellites [slot].keyplace );
	return comp && comp->isrunning ? comp : Comp ( slot );

}

void Satellites::RemoveKeys ( int slot )
{

	Computer *comp = At ( satellites [slot].keyplace );
	std::string const first = "COMMANDKEY;" + satellites [slot].ip + ";";
	if ( !comp ) return;
	for ( size_t i = comp->databank.GetDataSize (); i-- > 0; ) {
		Data const *file = comp->databank.GetDataFile (i);
		if ( file && file->contents && strncmp ( file->contents, first.c_str (), first.size () ) == 0 ) comp->databank.RemoveDataFile (i);
	}

}

void Satellites::NewKey ( int slot )
{

	Satellite &satellite = satellites [slot];
	Computer *own = Comp ( slot );
	if ( !own || !( Controls ( slot ) & ( CAMERA | ORBIT | POWER ) ) ) return;
	RemoveKeys ( slot );

	Computer *home = At ( satellite.keyplace );
	if ( !home || !home->isrunning || home == own ) {
		home = own;
		DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i ) {
			Computer *comp = all->valid (i) ? all->get (i) : NULL;
			if ( comp && comp->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE && comp->isrunning && strcmp ( comp->companyname, own->companyname ) == 0 ) home = comp;
		}
		delete all;
	}
	if ( home->databank.generate && home != own ) generateRandomData ( home );

	{
		CrissCross::System::MutexHolder lock ( &m );
		satellite.keyplace = home->ip;
		satellite.key = satellite.key % 30000 + 1 + NumberGenerator::RandomNumber ( 1000 );
		satellite.keyuntil = Now () + COMMANDKEY_DAYS * 86400L;
	}
	Company const *owner = game->GetWorld ()->GetCompany ( own->companyname );
	Data *file = new Data ();
	file->SetTitle ( KeyTitle ( own->name ).c_str () );
	file->SetDetails ( DATATYPE_DATA, 1, owner && owner->size <= 35 ? 3 : 5 );
	file->SetContents ( KeyContents ( satellite.ip, satellite.key ).c_str () );
	if ( home->databank.FindValidPlacement ( file ) == (size_t) -1 ) home->databank.setSize ( home->databank.GetSize () + 2 );
	if ( !home->databank.insert ( file ) ) file->Deleteme ( true );
	Dirty ();

}

void Satellites::CheckKeys ()
{

	long const now = Now ();
	for ( int slot = 0; slot < (int) satellites.size (); ++slot ) {
		if ( !Comp ( slot ) || !satellites [slot].key ) continue;
		Computer *home = KeyPlace ( slot );
		std::string const contents = KeyContents ( satellites [slot].ip, satellites [slot].key );
		bool there = false;
		for ( size_t i = 0; i < home->databank.GetDataSize () && !there; ++i ) {
			Data const *file = home->databank.GetDataFile (i);
			there = file && file->contents && contents == file->contents;
		}
		if ( now >= satellites [slot].keyuntil ) Secrets::NewPictures ( slot );
		if ( now >= satellites [slot].keyuntil || !there ) NewKey ( slot );
	}

}

int Satellites::CheckKey ( int slot, Data const *file ) const
{

	// The first thing that stands in the way, so nobody decrypts a key that is too old anyway

	static std::string const KIND = "COMMANDKEY;";
	std::string const contents = file && file->contents ? file->contents : "";
	if ( contents.compare ( 0, KIND.size (), KIND ) != 0 )										return KeyAnimation::NOKEY;
	if ( contents.compare ( KIND.size (), satellites [slot].ip.size () + 1, satellites [slot].ip + ";" ) != 0 )	return KeyAnimation::FOREIGN;
	if ( contents != KeyContents ( satellites [slot].ip, satellites [slot].key ) )				return KeyAnimation::OLD;
	if ( file->corrupt )		return KeyAnimation::DAMAGED;
	if ( file->encrypted )		return KeyAnimation::ENCRYPTED;
	if ( file->compressed )		return KeyAnimation::COMPRESSED;
	return KeyAnimation::ACCEPTED;

}

std::string Satellites::OldKey ( int slot ) const
{

	return "This command key is no longer valid. " + ( KeyPlace ( slot ) == Comp ( slot ) ? std::string ( "The new one is kept in the storage of this satellite." ) :
		   std::string ( Comp ( slot )->companyname ) + " keeps the new one on their internal server. It changes every 14 days, and when they notice a visit." );

}

std::string Satellites::UseKey ( int slot, Data const *file )
{

	if ( !InControl ( slot ) || !( Controls ( slot ) & ( CAMERA | ORBIT | POWER ) ) ) return NO_CONTROL;

	std::string answer;
	switch ( CheckKey ( slot, file ) ) {
		case KeyAnimation::NOKEY:		answer = "This is not a command key. Look for " + KeyTitle ( Name ( slot ) ) + "."; break;
		case KeyAnimation::FOREIGN:		answer = "This command key belongs to another satellite."; break;
		case KeyAnimation::OLD:			answer = OldKey ( slot ); break;
		case KeyAnimation::DAMAGED:		answer = "The command key is damaged. Copy it again."; break;
		case KeyAnimation::ENCRYPTED:	answer = "The command key is still encrypted. Use the Decrypter on it."; break;
		case KeyAnimation::COMPRESSED:	answer = "The command key is still compressed. Use the Decompressor on it."; break;
		default:
			keyslot = slot;
			keynumber = satellites [slot].key;
			keyline = Me ()->GetConnection ()->bounceid;
	}
	Diary::Write ( "satellite", "key for " + Name ( slot ) + ": " + ( answer.empty () ? "accepted" : answer ) );
	return answer;

}

std::string Satellites::KeyOpens ( int slot )
{

	std::vector <std::string> names;
	if ( Controls ( slot ) & CAMERA )	names.push_back ( "camera" );
	if ( Controls ( slot ) & ORBIT )	names.push_back ( "orbit" );
	if ( Controls ( slot ) & POWER )	names.push_back ( "power" );
	std::string text;
	for ( size_t i = 0; i < names.size (); ++i ) text += ( i == 0 ? "" : i + 1 == names.size () ? " and " : ", " ) + names [i];
	if ( !text.empty () ) text [0] = (char) toupper ( text [0] );
	return text;

}

bool Satellites::KeyAccepted ( int slot ) const
{

	return slot != -1 && keyslot == slot && keyline == Me ()->GetConnection ()->bounceid && InControl ( slot ) && keynumber == satellites [slot].key;

}

std::string Satellites::NeedsKey ( int slot ) const
{

	if ( KeyAccepted ( slot ) ) return "";
	if ( keyslot == slot && keyline == Me ()->GetConnection ()->bounceid && InControl ( slot ) ) return OldKey ( slot );		// It was changed in the meantime
	return "Command key needed. Select it under Key. " + ( KeyPlace ( slot ) == Comp ( slot ) ? "It is kept in the storage of this satellite." : std::string ( Comp ( slot )->companyname ) + " keeps it on their internal server." );

}

bool Satellites::InControl ( int slot ) const
{

	return slot != -1 && LineSlot () == slot && LinePlace () == -1;

}

void Satellites::AddLog ( int slot, std::string const &action )
{

	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), Me ()->GetConnection ()->GetGhost (), "PLAYER", LOG_NOTSUSPICIOUS, LOG_TYPE_TEXT );
	log->SetData1 ( action.c_str () );
	Comp ( slot )->logbank.AddLog ( log );

}


// ----------------------------------------------------------------------------
// Camera

std::string Satellites::Aim ( int slot, float x, float y )
{

	if ( !InControl ( slot ) || !( Controls ( slot ) & CAMERA ) ) return NO_CONTROL;
	if ( !KeyAccepted ( slot ) ) return NeedsKey ( slot );
	if ( !InReach ( slot, Orbits::Spot ( x, y ), SATELLITE_RADIUS ) ) return "The place is out of sight.";

	Satellite &satellite = satellites [slot];
	long const now = Now ();
	{
		CrissCross::System::MutexHolder lock ( &m );
		if ( now >= satellite.shotuntil ) satellite.shot = 0;
		if ( satellite.shot > 0 && Orbits::Distance ( satellite.shotat, Orbits::Spot ( x, y ) ) <= 3 ) {			// The same place again, so the picture can go on
			x = satellite.shotat.x;
			y = satellite.shotat.y;
		}
		satellite.aim = Orbits::Spot ( x, y );
		satellite.aimuntil = now + CAMERA_HOURS * 3600L;
	}
	shooting = false;
	camerasays = "";
	AddLog ( slot, "Camera turned" );
	Dirty ();
	return "";

}

std::string Satellites::PictureOf ( int slot, Orbits::Spot const &spot ) const
{

	for ( size_t i = 0; i < places.size (); ++i ) {
		Orbits::Spot const place = PlaceSpot ( (int) i, Now () );
		float const aside = Orbits::Distance ( Orbits::Spot ( place.x, 0 ), Orbits::Spot ( spot.x, 0 ) );
		if ( aside <= PICTURE_WIDTH / 2 && fabsf ( place.y - spot.y ) <= PICTURE_HEIGHT / 2 )
			return Pictures::Contents ( spot.x, spot.y, Kind ( slot ) == SPY ? 2 : 1, places [i].kind + 1, place.x, place.y );
	}
	return Pictures::Contents ( spot.x, spot.y, Kind ( slot ) == SPY ? 2 : 1, Pictures::NOTHING );

}

int Satellites::PictureLines ( int slot ) const
{

	return Now () >= satellites [slot].shotuntil ? 0 : (int) ( Pictures::LINES * std::min ( 1.0f, satellites [slot].shot / ( PICTURE_SIZE * 1000.0f ) ) );

}

std::string Satellites::TakePicture ( int slot )
{

	if ( !InControl ( slot ) || !( Controls ( slot ) & CAMERA ) ) return NO_CONTROL;
	if ( !KeyAccepted ( slot ) ) return NeedsKey ( slot );
	Satellite &satellite = satellites [slot];
	long const now = Now ();
	if ( now >= satellite.aimuntil ) return "Choose a place on the map first.";
	if ( Power ( slot ) == POWER_LINK ) return "The camera has no power.";
	if ( !InReach ( slot, satellite.aim, SATELLITE_RADIUS ) ) return "The place is out of sight.";
	{
		CrissCross::System::MutexHolder lock ( &m );
		if ( now >= satellite.shotuntil || Orbits::Distance ( satellite.shotat, satellite.aim ) > 0.1f ) satellite.shot = 0;
		satellite.shotat = satellite.aim;
		satellite.shotuntil = now + PICTURE_KEPT_DAYS * 86400L;
	}
	shooting = true;
	camerasays = "";
	AddLog ( slot, "Picture taken" );
	Dirty ();
	return "";

}

void Satellites::UpdateCamera ()
{

	int const slot = LineSlot ();
	if ( !shooting ) return;
	if ( !InControl ( slot ) ) {
		shooting = false;
		return;
	}
	Satellite &satellite = satellites [slot];
	if ( Now () >= satellite.aimuntil || !InReach ( slot, satellite.aim, SATELLITE_RADIUS ) || Power ( slot ) == POWER_LINK ) {
		shooting = false;
		camerasays = Power ( slot ) == POWER_LINK ? "The camera has no power." : "The place is out of sight. The picture can go on later.";
		return;
	}

	float const all = PICTURE_SIZE * 1000.0f;
	float const more = Take ( true );
	{
		CrissCross::System::MutexHolder lock ( &m );
		satellite.shot = std::min ( all, satellite.shot + more );
	}
	Dirty ();
	if ( satellite.shot < all ) return;

	shooting = false;
	Data *file = new Data ();
	file->SetTitle ( PictureTitle ( Name ( slot ), Now () ).c_str () );
	file->SetDetails ( DATATYPE_DATA, PICTURE_SIZE );
	std::ostringstream contents;
	contents << PictureOf ( slot, satellite.shotat ) << ";@" << Now ();
	file->SetContents ( contents.str ().c_str () );
	if ( !Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank.insert ( file ) ) {
		file->Deleteme ( true );
		camerasays = "Your storage is full. The picture waits here.";
		return;
	}
	camerasays = std::string ( "Saved as " ) + file->title;
	Diary::Write ( "satellite", "picture from " + Name ( slot ) );
	SgPlaySound ( "sounds/done.wav", false );
	CrissCross::System::MutexHolder lock ( &m );
	satellite.shot = 0;
	satellite.shotuntil = 0;

}

float Satellites::Take ( bool camera )
{

	float const arrived = budget;
	budget = 0;
	return camera && Power ( LineSlot () ) == POWER_CAMERA ? arrived * 2 / POWER_LESS : arrived;

}

// ----------------------------------------------------------------------------
// Orbit

void Satellites::SetOrbit ( int slot, Orbits::Orbit const &orbit )
{

	Orbits::Orbit const old = satellites [slot].orbit;
	{
		CrissCross::System::MutexHolder lock ( &m );
		satellites [slot].orbit = orbit;
		for ( size_t i = 0; i < rents.size (); ++i ) {
			if ( rents [i].slot != slot ) continue;

			// The same way over the map, at another time

			long const middle = ( rents [i].start + rents [i].end ) / 2;
			double const when = middle - Orbits::Delay ( old, middle );
			double then = when;
			for ( int j = 0; j < 30; ++j ) then = when + Orbits::Delay ( orbit, (long) then );
			Orbits::Spot const spot = ReceiverSpot ( rents [i].receiver );
			Orbits::Pass pass;
			if ( !Orbits::NextPass ( orbit, spot, spot, SATELLITE_RADIUS, 0, (long) then, (long) then + 1, pass ) ) continue;
			rents [i].alarm += pass.start - rents [i].start;
			rents [i].start = pass.start;
			rents [i].end = pass.end;
			if ( rents [i].alarm > Now () ) rents [i].rung = false;
		}
	}
	Dirty ();

}

std::string Satellites::ChangeOrbit ( int slot, int minutes )
{

	if ( !InControl ( slot ) || !( Controls ( slot ) & ORBIT ) || !minutes || abs ( minutes ) > ORBIT_MOST_MINUTES ) return NO_CONTROL;
	if ( !KeyAccepted ( slot ) ) return NeedsKey ( slot );
	if ( satellites [slot].orbit.minutes ) return "The orbit has been changed already. First the operator has to correct it.";

	Orbits::Orbit orbit = satellites [slot].orbit;
	orbit.changed = Now ();
	orbit.minutes = minutes;
	SetOrbit ( slot, orbit );
	AddLog ( slot, "Orbit changed" );
	Diary::Write ( "satellite", "changed the orbit of " + Name ( slot ) );
	return "";

}

bool Satellites::CanBurn ( int slot ) const
{

	return Comp ( slot ) && ( Controls ( slot ) & ORBIT );

}

// The police look for a hacker in its logs.  They are gone, and so are all jobs about them

static void RemoveTraces ( std::string const &ip, std::string const &name )
{

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	for ( size_t i = uplink->missions.size (); i-- > 0; ) {
		Mission const *mission = uplink->missions.valid (i) ? uplink->missions.get (i) : NULL;
		if ( mission && mission->TYPE == MISSION_TRACEUSER && ip == mission->completionA ) uplink->DeleteMission ( (int) i );
	}

	DArray <Person *> *people = game->GetWorld ()->people.ConvertToDArray ();
	for ( size_t i = 0; i < people->size (); ++i ) {
		Person *person = people->valid (i) ? people->get (i) : NULL;
		if ( !person || ( person->GetOBJECTID () != OID_AGENT && person->GetOBJECTID () != OID_PLAYER ) ) continue;
		Agent *agent = (Agent *) person;
		for ( size_t j = agent->missions.size (); j-- > 0; ) {
			Mission const *mission = agent->missions.get (j);
			if ( !mission || mission->TYPE != MISSION_TRACEUSER || ip != mission->completionA ) continue;
			if ( agent == Me () ) {
				Message *message = new Message ();
				message->SetFrom ( mission->contact );
				message->SetTo ( "PLAYER" );
				message->SetSubject ( "Nothing left to trace" );
				message->SetBody ( ( name + " has burned up, and its logs with it. Nobody can find out any more who was in there.\n\nYou do not have to go on with this job, and nobody blames you." ).c_str () );
				message->Send ();
			}
			agent->RemoveMission ( j );
		}
	}
	delete people;

}

bool Satellites::BringDown ( int slot )
{

	if ( !CanBurn ( slot ) ) return false;
	if ( LineSlot () == slot ) Cut ( "The satellite is burning up." );
	if ( lockslot == slot ) Unlock ();

	Computer *comp = Comp ( slot );
	std::string const name = comp->name, owner = comp->companyname, ip = comp->ip;
	Company *company = game->GetWorld ()->GetCompany ( owner.c_str () );
	if ( company && strcmp ( owner.c_str (), "Government" ) != 0 ) company->Fall ( BURN_SHARE );

	News *news = new News ();
	news->SetHeadline ( SatelliteTexts::BurnHeadline ( name ).c_str () );
	news->SetDetails ( SatelliteTexts::BurnNews ( name, owner, Kind ( slot ) ).c_str () );
	( (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" ) )->CreateNews ( news );

	RemoveKeys ( slot );
	{
		CrissCross::System::MutexHolder lock ( &m );
		for ( size_t i = rents.size (); i-- > 0; ) if ( rents [i].slot == slot ) rents.erase ( rents.begin () + i );
		Satellite gone;
		gone.orbit = Orbits::Orbit ( slot );
		gone.keyplace = owner + "/" + name;											// Until the next one: who will send it, and the name it will not have
		satellites [slot] = gone;
	}
	game->GetWorld ()->RemoveComputer ( comp );

	int relays = 0, cameras = 0;
	for ( int i = 0; i < (int) satellites.size (); ++i ) {
		if ( !Comp ( i ) ) continue;
		if ( Kind ( i ) == RELAY ) ++relays;
		if ( Listed ( i ) && Controls ( i ) & CAMERA ) ++cameras;
	}
	bool const soon = relays < LEAST_RELAYS || cameras < LEAST_CAMERAS;
	{
		CrissCross::System::MutexHolder lock ( &m );
		satellites [slot].launch = Now () + ( soon ? NEXT_SATELLITE_SOON : NEXT_SATELLITE_DAYS ) * 86400L;
	}
	Dirty ();
	Diary::Write ( "satellite", name + " has burned up" );
	SatelliteJobs::Gone ( ip );
	RemoveTraces ( ip, name );
	return true;

}

// ----------------------------------------------------------------------------
// Power, and the operator

int Satellites::Power ( int slot ) const
{

	return slot != -1 && Now () < satellites [slot].poweruntil ? satellites [slot].power : POWER_NORMAL;

}

std::string Satellites::SetPower ( int slot, int power )
{

	if ( !InControl ( slot ) || !( Controls ( slot ) & POWER ) || ( power == POWER_CAMERA && !( Controls ( slot ) & CAMERA ) ) ) return NO_CONTROL;
	if ( !KeyAccepted ( slot ) ) return NeedsKey ( slot );
	satellites [slot].power = power;
	satellites [slot].poweruntil = Now () + std::max ( 1, SecondsLeft () );
	AddLog ( slot, "Power changed" );
	return "";

}

void Satellites::Noticed ( char const *ip )
{

	int const slot = SlotOf ( ip );
	if ( slot == -1 ) return;

	NewKey ( slot );
	Orbits::Orbit orbit = satellites [slot].orbit;
	if ( orbit.minutes ) {

		// Back from where it is, within an hour

		long const now = Now (), since = now - orbit.changed, back = ORBIT_DAYS * 86400L;
		if ( since < ORBIT_MOVE_SECONDS ) orbit.changed = now - ( back + ORBIT_MOVE_SECONDS - since );
		else if ( since < back ) orbit.changed = now - back;
		SetOrbit ( slot, orbit );
	}
	shooting = false;
	{
		CrissCross::System::MutexHolder lock ( &m );
		satellites [slot].aimuntil = 0;
		satellites [slot].power = POWER_NORMAL;
		satellites [slot].poweruntil = 0;
	}
	Dirty ();
	SatelliteJobs::Noticed ( satellites [slot].ip );
	Diary::Write ( "satellite", "the operator of " + Name ( slot ) + " has noticed it" );

}

// ----------------------------------------------------------------------------
// Files

int Satellites::PartOf ( Data const *file, bool up ) const
{

	char const *const ip = Me ()->GetConnection ()->GetTarget ();
	for ( size_t i = 0; ip && i < parts.size (); ++i )
		if ( parts [i].ip == ip && parts [i].title == file->title && parts [i].size == (int) file->size && parts [i].up == up ) return (int) i;
	return -1;

}

bool Satellites::Complete ( Data const *file, bool up ) const
{

	int const index = PartOf ( file, up );
	return index != -1 && parts [index].mq >= file->size * 1000.0f;

}

bool Satellites::Receive ( Data const *file, bool up, float &done )
{

	float const all = file->size * 1000.0f;
	long const now = Now ();
	int index = PartOf ( file, up );
	float const more = index != -1 && parts [index].mq >= all ? 0 : Take ( false );
	if ( index == -1 || more > 0 ) {
		{
			CrissCross::System::MutexHolder lock ( &m );
			if ( index == -1 ) {
				if ( parts.size () >= PART_MOST ) parts.erase ( parts.begin () );		// The oldest one
				Part part;
				part.ip = Me ()->GetConnection ()->GetTarget ();
				part.title = file->title;
				part.size = (int) file->size;
				part.up = up;
				part.mq = 0;
				parts.push_back ( part );
				index = (int) parts.size () - 1;
			}
			parts [index].mq = std::min ( all, parts [index].mq + more );
			parts [index].until = now + PART_DAYS * 86400L;
		}
		Dirty ();
	}
	done = all > 0 ? parts [index].mq / all : 1;
	return parts [index].mq >= all;

}

void Satellites::Received ( Data const *file, bool up )
{

	int const index = PartOf ( file, up );
	if ( index == -1 ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		parts.erase ( parts.begin () + index );
	}
	Dirty ();

}

bool Satellites::Explain ( int kind )
{

	if ( explained & 1 << kind ) return false;
	{
		CrissCross::System::MutexHolder lock ( &m );
		explained |= 1 << kind;
	}
	Dirty ();
	return true;

}

bool Satellites::Over ( int slot, int place, long when ) const
{

	return Orbits::Distance ( Position ( slot, when ), PlaceSpot ( place, when ) ) <= SATELLITE_RADIUS;

}

// Its camera looks straight down, until somebody turns it

bool Satellites::Sees ( int slot, int place, long when ) const
{

	if ( !Over ( slot, place, when ) ) return false;
	Orbits::Spot const spot = PlaceSpot ( place, when );
	Satellite const &satellite = satellites [slot];
	bool const turned = when < satellite.aimuntil && when >= satellite.aimuntil - CAMERA_HOURS * 3600L;
	return !turned || Orbits::Distance ( satellite.aim, spot ) <= PICTURE_WIDTH;

}

void Satellites::SetKnown ( int place )
{

	if ( places [place].known ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		places [place].known = true;
	}
	game->GetWorld ()->GetVLocation ( places [place].ip.c_str () )->SetDisplayed ( true );
	Me ()->GiveLink ( places [place].ip.c_str () );
	Dirty ();
	Diary::Write ( "satellite", std::string ( "found " ) + At ( places [place].ip )->name );

}

// ============================================================================
// Making them


static Computer *MakeComputer ( std::string const &name, char const *company, int TYPE, Orbits::Spot const &spot, int tracespeed )
{

	World *world = game->GetWorld ();
	VLocation *vl = WorldGenerator::GenerateLocation ();
	vl->SetPLocation ( (int) ( spot.x + 0.5f ), (int) ( spot.y + 0.5f ) );

	Company const *owner = world->GetCompany ( company );
	Computer *comp = new Computer ();
	comp->SetTYPE ( TYPE );
	comp->SetName ( name.c_str () );
	comp->SetCompanyName ( company );
	comp->SetIP ( vl->ip );
	comp->SetMAC ( NameGenerator::GenerateMACAddress () );
	comp->SetTraceSpeed ( tracespeed );
	comp->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT | ( owner->size < MAXCOMPANYSIZE_WARNINGMAIL ? COMPUTER_TRACEACTION_WARNINGMAIL :
															   owner->size < MAXCOMPANYSIZE_FINE ? COMPUTER_TRACEACTION_FINE : COMPUTER_TRACEACTION_LEGAL ) );
	comp->SetIsTargetable ( false );
	world->CreateComputer ( comp );

	LogInRecord *admin = new LogInRecord ();
	admin->setName ( RECORDBANK_ADMIN );
	admin->setPassword ( NameGenerator::GeneratePassword () );
	admin->setSecurity ( 1 );
	comp->recordbank.AddRecord ( admin );

	// They have no ordinary files and no ordinary visitors

	comp->databank.setGenerate ( false );
	comp->logbank.setGenerate ( false );
	return comp;

}

// Ordinary companies of a size, in any order

static std::vector <std::string> Owners ( int smallest, int largest, std::vector <std::string> const &taken )
{

	std::vector <std::string> owners;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( int wider = 0; owners.empty () && wider < 50; wider += 5 ) {							// In a strange world there is none of that size
		for ( size_t i = 0; i < all->size (); ++i ) {
			Company const *company = all->valid (i) ? all->get (i) : NULL;
			if ( company && company->size >= smallest - wider && company->size <= largest + wider && Relations::Ordinary ( company ) &&
				 std::find ( taken.begin (), taken.end (), company->name ) == taken.end () ) owners.push_back ( company->name );
		}
	}
	delete all;
	Shuffle ( owners );
	return owners;

}

void Satellites::MakeStations ()
{

	World *world = game->GetWorld ();
	if ( !world->GetCompany ( STATION_COMPANY ) ) {
		Company *company = new Company ();
		company->SetName ( STATION_COMPANY );
		company->setSize ( 30 );
		company->SetTYPE ( COMPANYTYPE_UNKNOWN );									// So that nothing picks it
		company->SetGrowth ( 0 );
		company->SetAlignment ( 0 );
		world->CreateCompany ( company );
		company->SetBoss ( WorldGenerator::GetRandomPerson ()->name );
		company->SetAdmin ( WorldGenerator::GetRandomPerson ()->name );
		world->LoadMailAddress ( NameGenerator::GenerateEmailAddress ( STATION_COMPANY, "timetable" ), NULL );
	}

	StationDef const *cities = FirstMap () ? SATELLITE_STATIONS : SATELLITE_STATIONS_DEFCON;
	for ( int i = 0; i < NUM_STATIONS; ++i ) {
		Computer *comp = MakeComputer ( std::string ( "Ground station " ) + cities [i].city, STATION_COMPANY, COMPUTER_TYPE_GROUNDSTATION,
										Orbits::Spot ( (float) cities [i].x, (float) cities [i].y ), -1 );
		comp->security.AddSystem ( SECURITY_TYPE_PROXY, 1 );
		GenerateStationScreens ( comp );
		stations.push_back ( comp->ip );
	}

}

void Satellites::MakeSatellites ()
{

	std::vector <std::string> taken;
	for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {

		static int const SIZES [] [2] = { { 20, 40 }, { 28, 50 }, { 51, 64 } };
		int const kind = Kind ( slot );
		std::string owner = kind == SPY || kind == NUMBERS ? "Government" : "Uplink";
		if ( Listed ( slot ) ) {
			std::vector <std::string> const owners = Owners ( SIZES [kind] [0], SIZES [kind] [1], taken );
			if ( !owners.empty () ) owner = owners [0];
			taken.push_back ( owner );
		}

		satellites.push_back ( Satellite () );
		satellites.back ().orbit = Orbits::Orbit ( slot );
		MakeSatellite ( slot, owner );

	}

}

void Satellites::MakeSatellite ( int slot, std::string const &owner, std::string const &before )
{

	int const kind = Kind ( slot );
	Computer *comp = MakeComputer ( SatelliteTexts::SatelliteName ( kind, before ), owner.c_str (), COMPUTER_TYPE_SATELLITE, Position ( slot, Now () ),
									kind <= SPY ? TRACESPEED_SATELLITE : -1 );
	{
		CrissCross::System::MutexHolder lock ( &m );
		satellites [slot].ip = comp->ip;
	}
	VLocation *vl = game->GetWorld ()->GetVLocation ( comp->ip );
	vl->SetListed ( false );
	vl->SetDisplayed ( false );													// It has dots of its own
	if ( kind == COMMUNICATION || kind == SPY ) {
		comp->security.AddSystem ( SECURITY_TYPE_PROXY, kind == SPY ? 4 : 2 );
		comp->security.AddSystem ( SECURITY_TYPE_MONITOR, kind == SPY ? 4 : 2 );
	}
	comp->databank.setSize ( SATELLITE_MEMORY );
	if ( kind > SPY ) comp->SetTraceAction ( COMPUTER_TRACEACTION_NONE );
	GenerateSatelliteScreens ( comp );

	// Messages and pictures of others

	for ( int i = 0; i < 2 && kind <= SPY; ++i ) {
		Data *file = new Data ();
		file->SetTitle ( NameGenerator::GenerateDataName ( owner.c_str (), DATATYPE_DATA ) );
		file->SetDetails ( DATATYPE_DATA, 1 + NumberGenerator::RandomNumber ( 2 ) );
		if ( !comp->databank.insert ( file ) ) file->Deleteme ( true );
	}
	if ( !places.empty () ) Secrets::NewPictures ( slot );							// Else the places come first
	if ( kind <= SPY ) {
		NewKey ( slot );
		CrissCross::System::MutexHolder lock ( &m );
		satellites [slot].keyuntil = Now () + ( 1 + NumberGenerator::RandomNumber ( COMMANDKEY_DAYS ) ) * 86400L;		// Not all on the same day
	}

}

// ----------------------------------------------------------------------------

static bool Fits ( int kind, Orbits::Spot const &spot )
{

	if ( spot.x < 6 || spot.x > VIRTUAL_WIDTH - 7 || spot.y < 8 || spot.y > VIRTUAL_HEIGHT - 9 ) return false;
	if ( kind == Satellites::POLAR ) return spot.y <= 45 || spot.y >= 252;
	if ( kind == Satellites::BUNKER ) return WorldGenerator::IsLand ( (int) spot.x, (int) spot.y );

	// A ship needs water all around

	int const way = kind == Satellites::SHIP ? SHIP_WAY : 1;
	for ( int x = -way; x <= way; x += way )
		for ( int y = -way; y <= way; y += way )
			if ( WorldGenerator::IsLand ( (int) spot.x + x, (int) spot.y + y ) ) return false;
	return true;

}

static void AddByLevel ( Computer *comp, int TYPE, int size, int smallest )		// As an internal services machine has them
{

	if ( size > smallest ) comp->security.AddSystem ( TYPE, std::max ( 1, std::min ( 5, ( size - smallest ) / 10 ) ) );

}

void Satellites::MakePlaces ()
{

	static int const KINDS [NUM_PLACES] = { POLAR, POLAR, BUNKER, PLATFORM, PLATFORM, SHIP, SHIP };
	long const now = Now ();

	// Each station has one, and one of them two

	std::vector <int> free;
	for ( int i = 0; i < NUM_STATIONS; ++i ) free.push_back ( i );
	Shuffle ( free );
	free.push_back ( free [0] );
	std::vector <std::string> taken;

	for ( int i = 0; i < NUM_PLACES; ++i ) {

		Place place;
		place.kind = KINDS [i];
		place.known = i != 2 && i != 3;												// The bunker and one platform are secrets
		bool found = false;
		for ( int tries = 0; tries < 4000 && !found; ++tries ) {

			// A station where nothing of this kind is possible leaves it to the next one

			size_t const index = tries / 40 % free.size ();
			Orbits::Spot const station = SpotOf ( stations [free [index]].c_str () );
			float const angle = NumberGenerator::RandomNumber ( 628 ) / 100.0f, middle = ( PLACE_NEAREST + PLACE_FARTHEST ) / 2.0f;
			float const way = place.kind == SHIP ? middle : PLACE_NEAREST + NumberGenerator::RandomNumber ( ( PLACE_FARTHEST - PLACE_NEAREST ) * 10 + 1 ) / 10.0f;
			Orbits::Spot spot ( station.x + way * cosf ( angle ), station.y + way * sinf ( angle ) );
			spot.x = floorf ( spot.x );
			spot.y = floorf ( spot.y );
			float const distance = Orbits::Distance ( station, spot );
			if ( distance < PLACE_NEAREST || distance > PLACE_FARTHEST || !Fits ( place.kind, spot ) ) continue;

			bool apart = true;
			for ( size_t j = 0; j < places.size (); ++j )
				apart = apart && Orbits::Distance ( spot, Orbits::Spot ( places [j].x, places [j].y ) ) >= PLACE_APART + ( place.kind == SHIP || places [j].kind == SHIP ? 2 * SHIP_WAY : 0 );
			if ( !apart ) continue;

			std::vector <Orbits::Pass> passes, cameras;
			for ( int slot = 0; Listed ( slot ); ++slot ) {
				std::vector <Orbits::Pass> const some = Passes ( slot, station, spot, HoldOf ( 1 ), SATELLITE_LEAST_PASS, now, now + TWOMONTHS );
				passes.insert ( passes.end (), some.begin (), some.end () );
				if ( Controls ( slot ) & CAMERA ) cameras.insert ( cameras.end (), some.begin (), some.end () );
			}
			if ( LongestWait ( passes, now, now + TWOMONTHS ) > SATELLITE_WAIT_HOURS || LongestWait ( cameras, now, now + TWOMONTHS ) > SATELLITE_WAIT_HOURS ) continue;

			place.x = spot.x;
			place.y = spot.y;
			found = true;
			free.erase ( free.begin () + index );

		}
		if ( !found ) {
			g_console->WriteLine ( "WARNING : no room for a place without a cable" );
			continue;
		}

		std::vector <std::string> const owners = place.kind == BUNKER ? Owners ( 50, 64, taken ) : Owners ( 20, 50, taken );
		std::string const owner = owners.empty () ? "Government" : owners [0];
		taken.push_back ( owner );
		int const size = game->GetWorld ()->GetCompany ( owner.c_str () )->size;
		Computer *comp = MakeComputer ( SatelliteTexts::PlaceName ( place.kind, owner.c_str () ), owner.c_str (), COMPUTER_TYPE_SATELLITEPLACE, Orbits::Spot ( place.x, place.y ),
										place.kind == BUNKER ? TRACESPEED_BUNKER : TRACESPEED_PLACE );
		place.ip = comp->ip;
		places.push_back ( place );
		if ( !place.known ) {
			game->GetWorld ()->GetVLocation ( comp->ip )->SetListed ( false );
			game->GetWorld ()->GetVLocation ( comp->ip )->SetDisplayed ( false );
		}

		if ( place.kind == BUNKER ) {
			comp->security.AddSystem ( SECURITY_TYPE_PROXY, BUNKER_LEVEL );
			comp->security.AddSystem ( SECURITY_TYPE_FIREWALL, BUNKER_LEVEL );
			comp->security.AddSystem ( SECURITY_TYPE_MONITOR, BUNKER_LEVEL );
			comp->security.AddSystem ( SECURITY_TYPE_SENTRY, BUNKER_LEVEL );
		}
		else {
			AddByLevel ( comp, SECURITY_TYPE_PROXY, size, MINCOMPANYSIZE_PROXY );
			AddByLevel ( comp, SECURITY_TYPE_FIREWALL, size, MINCOMPANYSIZE_FIREWALL );
			AddByLevel ( comp, SECURITY_TYPE_MONITOR, size, MINCOMPANYSIZE_MONITOR );
			AddByLevel ( comp, SECURITY_TYPE_SENTRY, size, MINCOMPANYSIZE_SENTRY );
		}

		comp->databank.setSize ( PLACE_MEMORY );
		for ( int j = 0; j < 5; ++j ) {
			Data *file = new Data ();
			file->SetTitle ( SatelliteTexts::FileName ( place.kind ).c_str () );
			file->SetDetails ( DATATYPE_DATA, 2 + NumberGenerator::RandomNumber ( 4 ) );
			if ( !comp->databank.insert ( file ) ) file->Deleteme ( true );
		}
		GeneratePlaceScreens ( comp );

	}

}

void Satellites::Ensure ()
{

	if ( !satellites.empty () ) return;

	MakeStations ();
	MakeSatellites ();
	MakePlaces ();
	for ( int slot = 0; slot < (int) satellites.size (); ++slot ) Secrets::NewPictures ( slot );
	Dirty ();

}

// ============================================================================
// Pages


static UserIDScreen *Login ( std::string const &title, int nextpage, int difficulty )
{

	UserIDScreen *login = new UserIDScreen ();
	login->SetMainTitle ( title.c_str () );
	login->SetSubTitle ( "Log in" );
	login->SetDifficulty ( difficulty );
	login->SetNextPage ( nextpage );
	return login;

}

static GenericScreen *Page ( std::string const &title, char const *subtitle, int TYPE, int nextpage )
{

	GenericScreen *page = new GenericScreen ();
	page->SetMainTitle ( title.c_str () );
	page->SetSubTitle ( subtitle );
	page->SetScreenType ( TYPE );
	page->SetNextPage ( nextpage );
	return page;

}

static LogScreen *Logs ( std::string const &title, int nextpage )
{

	LogScreen *logs = new LogScreen ();
	logs->SetTarget ( LOGSCREEN_TARGET_ACCESSLOGS );
	logs->SetMainTitle ( title.c_str () );
	logs->SetSubTitle ( "Access Logs" );
	logs->SetNextPage ( nextpage );
	return logs;

}

void GenerateSatelliteScreens ( Computer *comp )
{

	int const slot = TheSatellites ().SlotOf ( comp->ip ), kind = slot == -1 ? Satellites::RELAY : Satellites::Kind ( slot );		// Not yet in the list when it is made
	std::string const title = comp->name;

	if ( title == SatelliteTexts::SatelliteName ( Satellites::NUMBERS ) ) {
		MessageScreen *nobody = new MessageScreen ();
		nobody->SetMainTitle ( title.c_str () );
		nobody->SetSubTitle ( "No answer" );
		nobody->SetTextMessage ( "A carrier, and a voice that reads digits.\n\nNothing up there listens." );
		nobody->SetButtonMessage ( "Disconnect" );
		nobody->SetNextPage ( -1 );
		comp->AddComputerScreen ( nobody, 0 );
		return;
	}

	comp->AddComputerScreen ( Login ( title, 1, kind == Satellites::SPY ? 90 : 50 ), 0 );
	comp->AddComputerScreen ( Page ( title, "Satellite control", SCREEN_SATELLITESCREEN, -1 ), 1 );
	comp->AddComputerScreen ( Page ( title, "Storage", SCREEN_FILESERVERSCREEN, 1 ), 2 );
	comp->AddComputerScreen ( Logs ( title, 1 ), 3 );

}

void GenerateStationScreens ( Computer *comp )
{

	std::string const title = comp->name;

	MessageScreen *welcome = new MessageScreen ();
	welcome->SetMainTitle ( title.c_str () );
	welcome->SetSubTitle ( STATION_COMPANY );
	welcome->SetTextMessage ( "Our dishes follow every satellite on the public list.\n\n"
							  "Rent one for a single pass, lock the signal with your own receiver,\n"
							  "and connect to the satellite through this station.\n\n"
							  "500 credits for each pass.  No contract, no questions." );
	welcome->SetButtonMessage ( "Continue" );
	welcome->SetNextPage ( 1 );
	comp->AddComputerScreen ( welcome, 0 );

	MenuScreen *menu = new MenuScreen ();
	menu->SetMainTitle ( title.c_str () );
	menu->SetSubTitle ( "Main Menu" );
	menu->AddOption ( "Timetable", "See what passes this station, and rent a pass", 2, 10 );
	menu->AddOption ( "Log in", "For the staff of the station", 3, 10 );
	menu->AddOption ( "View Logs", "View the access logs on this system", 4, 1 );
	comp->AddComputerScreen ( menu, 1 );

	comp->AddComputerScreen ( Page ( title, "Timetable", SCREEN_STATIONSCREEN, 1 ), 2 );
	comp->AddComputerScreen ( Login ( title, 1, 40 ), 3 );
	comp->AddComputerScreen ( Logs ( title, 1 ), 4 );

}

void GeneratePlaceScreens ( Computer *comp )
{

	std::string const title = comp->name;
	comp->AddComputerScreen ( Login ( title, 1, 50 ), 0 );

	MenuScreen *menu = new MenuScreen ();
	menu->SetMainTitle ( title.c_str () );
	menu->SetSubTitle ( comp->companyname );
	menu->AddOption ( "File Server", "Access the file server", 2 );
	menu->AddOption ( "View Logs", "View the access logs on this system", 3, 1 );
	menu->AddOption ( "Security", "View the security systems", 4, 1 );
	comp->AddComputerScreen ( menu, 1 );

	comp->AddComputerScreen ( Page ( title, "File server", SCREEN_FILESERVERSCREEN, 1 ), 2 );
	comp->AddComputerScreen ( Logs ( title, 1 ), 3 );
	comp->AddComputerScreen ( Page ( title, "Security", SCREEN_SECURITYSCREEN, 1 ), 4 );

}

// ============================================================================
// Time


void Satellites::MoveAll ()
{

	// Nothing of this is saved, it follows from the date

	long const now = Now ();
	for ( size_t i = 0; i < satellites.size (); ++i ) {
		VLocation *vl = game->GetWorld ()->GetVLocation ( satellites [i].ip.c_str () );
		if ( !vl ) continue;
		Orbits::Spot const spot = Position ( (int) i, now );
		vl->x = std::min ( VIRTUAL_WIDTH - 1, (int) spot.x );
		vl->y = (int) spot.y;
	}
	for ( size_t i = 0; i < places.size (); ++i ) {
		VLocation *vl = places [i].kind == SHIP ? game->GetWorld ()->GetVLocation ( places [i].ip.c_str () ) : NULL;
		if ( !vl ) continue;
		Orbits::Spot const spot = PlaceSpot ( (int) i, now );
		vl->x = (int) spot.x;
		vl->y = (int) spot.y;
	}

}

void Satellites::Update ()
{

	if ( satellites.empty () ) return;

	long const now = Now ();
	for ( int slot = 0; slot < (int) satellites.size (); ++slot ) {
		if ( satellites [slot].launch && now >= satellites [slot].launch ) {
			std::string owner = satellites [slot].keyplace, before;
			size_t const end = owner.rfind ( '/' );
			if ( end != std::string::npos ) {
				before = owner.substr ( end + 1 );
				owner.erase ( end );
			}
			if ( !game->GetWorld ()->GetCompany ( owner.c_str () ) ) owner = "Uplink";
			{
				CrissCross::System::MutexHolder lock ( &m );
				satellites [slot].launch = 0;
				satellites [slot].keyplace = "";
			}
			MakeSatellite ( slot, owner, before );
			Dirty ();
		}
		Orbits::Orbit const &orbit = satellites [slot].orbit;
		if ( orbit.minutes && now >= orbit.changed + ORBIT_DAYS * 86400L + ORBIT_MOVE_SECONDS ) SetOrbit ( slot, Orbits::Orbit ( slot ) );
	}
	if ( now >= nextcheck ) {
		nextcheck = now + 6 * 3600;
		CheckKeys ();
		SatelliteJobs::Daily ();
		TheSecrets ().Daily ();
		CrissCross::System::MutexHolder lock ( &m );
		for ( size_t i = parts.size (); i-- > 0; ) if ( now >= parts [i].until ) parts.erase ( parts.begin () + i );
	}

	MoveAll ();
	UpdateLine ();
	UpdateRents ();

	if ( now != lastsecond ) {
		SatelliteJobs::Update ();
		TheSecrets ().Update ();
		budget = LineSlot () == -1 ? 0 : Speed () * std::max ( 0L, std::min ( 60L, now - lastsecond ) );
		lastsecond = now;
		UpdateCamera ();
	}

}

// ============================================================================
// Lines: station;ip and satellite;ip;changed;minutes;found;keyplace;key;keyuntil;aimx;aimy;aimuntil;shotx;shoty;shot;shotuntil;launch and place;kind;ip;x;y;known and rent;slot;receiver;start;end;alarm;paid;rung and part;ip;size;up;mq;until;title and dish;x;y;ready;city and told;explained


static std::vector <std::string> Fields ( std::string const &line )
{

	std::vector <std::string> fields;
	std::istringstream text ( line );
	std::string field;
	while ( std::getline ( text, field, ';' ) ) fields.push_back ( field );
	return fields;

}

void Satellites::Load ( DataFormat *data )
{

	char const *text = data->getData ( "satellites" );
	std::istringstream lines ( text ? text : "" );
	std::string line;
	while ( std::getline ( lines, line ) ) {
		std::vector <std::string> const fields = Fields ( line );
		if ( fields.size () == 2 && fields [0] == "station" ) stations.push_back ( fields [1] );
		else if ( fields.size () == 16 && fields [0] == "satellite" ) {
			Satellite satellite;
			satellite.ip = fields [1];
			satellite.orbit = Orbits::Orbit ( (int) satellites.size () );
			satellite.orbit.changed = atol ( fields [2].c_str () );
			satellite.orbit.minutes = atoi ( fields [3].c_str () );
			satellite.found = fields [4] == "1";
			satellite.keyplace = fields [5];
			satellite.key = atoi ( fields [6].c_str () );
			satellite.keyuntil = atol ( fields [7].c_str () );
			satellite.aim = Orbits::Spot ( (float) atof ( fields [8].c_str () ), (float) atof ( fields [9].c_str () ) );
			satellite.aimuntil = atol ( fields [10].c_str () );
			satellite.shotat = Orbits::Spot ( (float) atof ( fields [11].c_str () ), (float) atof ( fields [12].c_str () ) );
			satellite.shot = (float) atof ( fields [13].c_str () );
			satellite.shotuntil = atol ( fields [14].c_str () );
			satellite.launch = atol ( fields [15].c_str () );
			satellites.push_back ( satellite );
		}
		else if ( fields.size () == 6 && fields [0] == "place" ) {
			Place place;
			place.kind = std::max ( 0, std::min ( (int) BUNKER, atoi ( fields [1].c_str () ) ) );
			place.ip = fields [2];
			place.x = (float) atof ( fields [3].c_str () );
			place.y = (float) atof ( fields [4].c_str () );
			place.known = fields [5] == "1";
			places.push_back ( place );
		}
		else if ( fields.size () == 7 && fields [0] == "part" ) {
			Part part;
			part.ip = fields [1];
			part.size = atoi ( fields [2].c_str () );
			part.up = fields [3] == "1";
			part.mq = (float) atof ( fields [4].c_str () );
			part.until = atol ( fields [5].c_str () );
			part.title = fields [6];
			if ( parts.size () < PART_MOST ) parts.push_back ( part );
		}
		else if ( fields.size () == 2 && fields [0] == "told" ) explained = atoi ( fields [1].c_str () );
		else if ( fields.size () == 5 && fields [0] == "dish" ) {
			dish = Orbits::Spot ( (float) atof ( fields [1].c_str () ), (float) atof ( fields [2].c_str () ) );
			dishready = atol ( fields [3].c_str () );
			dishcity = fields [4];
		}
		else if ( fields.size () == 8 && fields [0] == "rent" ) {
			Rent rent;
			rent.slot = atoi ( fields [1].c_str () );
			rent.receiver = atoi ( fields [2].c_str () );
			rent.start = atol ( fields [3].c_str () );
			rent.end = atol ( fields [4].c_str () );
			rent.alarm = atol ( fields [5].c_str () );
			rent.paid = fields [6] == "1";
			rent.rung = fields [7] == "1";
			if ( rent.slot >= 0 && rent.slot < NUM_SATELLITES && rent.receiver >= 0 && rent.receiver <= NUM_STATIONS ) rents.push_back ( rent );
		}
	}
	if ( satellites.size () != NUM_SATELLITES || stations.size () != NUM_STATIONS ) {		// An older world.  It gets them anew
		satellites.clear ();
		stations.clear ();
		places.clear ();
		rents.clear ();
		parts.clear ();
	}

}

void Satellites::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::ostringstream text;
	for ( size_t i = 0; i < stations.size (); ++i ) text << "station;" << stations [i] << "\n";
	for ( size_t i = 0; i < satellites.size (); ++i ) {
		Satellite const &one = satellites [i];
		text << "satellite;" << one.ip << ";" << one.orbit.changed << ";" << one.orbit.minutes << ";" << one.found << ";" << one.keyplace << ";" << one.key << ";" << one.keyuntil << ";" << one.aim.x << ";" << one.aim.y << ";"
			 << one.aimuntil << ";" << one.shotat.x << ";" << one.shotat.y << ";" << one.shot << ";" << one.shotuntil << ";" << one.launch << "\n";
	}
	for ( size_t i = 0; i < places.size (); ++i ) text << "place;" << places [i].kind << ";" << places [i].ip << ";" << places [i].x << ";" << places [i].y << ";" << ( places [i].known ? 1 : 0 ) << "\n";
	for ( size_t i = 0; i < rents.size (); ++i )
		text << "rent;" << rents [i].slot << ";" << rents [i].receiver << ";" << rents [i].start << ";" << rents [i].end << ";" << rents [i].alarm << ";" << rents [i].paid << ";" << rents [i].rung << "\n";
	for ( size_t i = 0; i < parts.size (); ++i )
		if ( parts [i].title.find_first_of ( ";\n" ) == std::string::npos ) text << "part;" << parts [i].ip << ";" << parts [i].size << ";" << parts [i].up << ";" << parts [i].mq << ";" << parts [i].until << ";" << parts [i].title << "\n";
	if ( explained ) text << "told;" << explained << "\n";
	if ( !dishcity.empty () ) text << "dish;" << dish.x << ";" << dish.y << ";" << dishready << ";" << dishcity << "\n";
	data->insert ( "satellites", text.str ().c_str (), DataFormat::TYPE_STRING );

}
