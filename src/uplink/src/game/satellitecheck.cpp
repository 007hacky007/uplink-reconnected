/*

  Satellite check

	What a test build tells about satellites.  Builds for players leave it
	out

  */

#ifndef MOD_PORT

#include <math.h>
#include <unistd.h>
#include <sstream>

#include <GL/gl.h>

#include "stdafx.h"

#include "eclipse.h"
#include "interface/localinterface/localinterfacescreen.h"
#include "interface/localinterface/worldmap/rectangle.h"

#define protected public
#include "interface/localinterface/worldmap/worldmap_interface.h"
#undef protected

#include "game/checktools.h"

#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/localinterface.h"

#include "game/data/satellitedata.h"
#define protected public
#include "world/generator/satellites.h"
#include "world/generator/secrets.h"
#include "world/generator/freight.h"
#include "world/generator/prototypes.h"
#include "world/generator/breakin.h"
#include "world/generator/satellitejobs.h"
#include "world/scheduler/notificationevent.h"
#include "world/generator/doubles.h"
#include "interface/taskmanager/traceroute.h"
#include "interface/taskmanager/sdrtuner.h"
#include "interface/taskmanager/fileviewer.h"
#include "interface/taskmanager/filecopier.h"
#include "interface/taskmanager/filecatalogue.h"
#include "interface/taskmanager/magpie.h"
#include "interface/taskmanager/bearingscrambler.h"
#include "interface/taskmanager/tracejammer.h"
#include "interface/taskmanager/downlinkrecorder.h"
#include "interface/taskmanager/orbitplanner.h"
#include "interface/remoteinterface/dishcities.h"
#include "interface/remoteinterface/stationscreen_interface.h"
#include "interface/taskmanager/tracetracker.h"
#include "world/company/companyuplink.h"
#include "world/company/sale.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "app/opengl_interface.h"
#include "interface/remoteinterface/hwsalesscreen_interface.h"
#include "game/activetime.h"
#include "interface/remoteinterface/keyanimation.h"
#include "interface/remoteinterface/satellitescreen_interface.h"
#include "interface/localinterface/worldmap/satellitemap.h"
#include "interface/localinterface/worldmap/worldmap_layout.h"
#undef protected
#include "world/generator/orbits.h"
#include "world/generator/satellitetexts.h"
#include "world/generator/filetexts.h"
#include "world/generator/pictures.h"
#include "world/computer/computerscreen/messagescreen.h"

static long const DAYS60 = 60 * 86400L;
static long const START = 638323200L;					// 2020-03-24, when a game begins


// ============================================================================
// Orbits

static float Nearest ()
{

	return SATELLITE_RADIUS * SATELLITE_HOLD [0] / 100.0f;

}

// All passes of one satellite in 60 days

static std::vector <Orbits::Pass> Passes ( int slot, Orbits::Spot const &a, Orbits::Spot const &b, int least )
{

	std::vector <Orbits::Pass> passes;
	Orbits::Orbit const orbit ( slot );
	Orbits::Pass pass;
	for ( long from = START; Orbits::NextPass ( orbit, a, b, Nearest (), least, from, START + DAYS60, pass ); from = pass.end ) passes.push_back ( pass );
	return passes;

}

// Longest time without one, in hours

static double Wait ( std::vector <Orbits::Pass> const &passes )
{

	std::vector <long> starts;
	for ( size_t i = 0; i < passes.size (); ++i ) starts.push_back ( passes [i].start );
	starts.push_back ( START + DAYS60 );
	std::sort ( starts.begin (), starts.end () );
	long longest = 0, last = START;
	for ( size_t i = 0; i < starts.size (); ++i ) {
		longest = std::max ( longest, starts [i] - last );
		last = std::max ( last, starts [i] );
	}
	return longest / 3600.0;

}

// The same when any one or two of these satellites are gone

static double WaitWithout ( std::vector <std::vector <Orbits::Pass> > const &all, int first, int last, int lost )
{

	double longest = 0;
	for ( int i = first; i <= last; ++i )
		for ( int j = lost == 2 ? i + 1 : i; j <= ( lost == 2 ? last : i ); ++j ) {
			std::vector <Orbits::Pass> left;
			for ( int slot = first; slot <= last; ++slot )
				if ( slot != i && slot != j ) left.insert ( left.end (), all [slot].begin (), all [slot].end () );
			longest = std::max ( longest, Wait ( left ) );
		}
	return longest;

}

static double Mean ( std::vector <Orbits::Pass> const &passes )
{

	double all = 0;
	for ( size_t i = 0; i < passes.size (); ++i ) all += passes [i].Length ();
	return passes.empty () ? 0 : all / passes.size () / 60;

}

static StationDef const *Stations ( int map )
{

	return map ? SATELLITE_STATIONS_DEFCON : SATELLITE_STATIONS;

}

static void CheckStations ( int map )
{

	for ( int i = 0; i < NUM_STATIONS; ++i )
		for ( int slot = 0; slot < 7; ++slot ) {
			Orbits::Spot const spot ( (float) Stations ( map ) [i].x, (float) Stations ( map ) [i].y );
			std::vector <Orbits::Pass> const passes = Passes ( slot, spot, spot, 0 );
			long longest = 0;
			for ( size_t j = 0; j < passes.size (); ++j ) longest = std::max ( longest, passes [j].Length () );
			printf ( "Driver: check satellite station %d %d %d %.1f %.1f %.1f\n", map, i, slot,
					 Wait ( Passes ( slot, spot, spot, SATELLITE_LEAST_PASS ) ), longest / 60.0, Mean ( passes ) );
		}

}

static void CheckPlaces ( int map )
{

	int const POINTS = 300;
	double any = 0, without = 0, cameras = 0, fewcameras = 0;
	std::vector <Orbits::Pass> far;

	srand ( 14 );
	for ( int i = 0; i < POINTS; ++i ) {

		StationDef const &station = Stations ( map ) [i % NUM_STATIONS];
		Orbits::Spot const from ( (float) station.x, (float) station.y );
		Orbits::Spot place;
		do {
			place.x = from.x + rand () % 91 - 45;
			place.y = from.y + rand () % 91 - 45;
		} while ( Orbits::Distance ( from, place ) > 45 || place.y < 5 || place.y > 310 );

		std::vector <std::vector <Orbits::Pass> > all;
		std::vector <Orbits::Pass> together, camera;
		for ( int slot = 0; slot < 7; ++slot ) {
			all.push_back ( Passes ( slot, from, place, SATELLITE_LEAST_PASS ) );
			together.insert ( together.end (), all [slot].begin (), all [slot].end () );
			if ( slot >= 4 ) camera.insert ( camera.end (), all [slot].begin (), all [slot].end () );
		}
		if ( Orbits::Distance ( from, place ) >= 30 ) far.insert ( far.end (), together.begin (), together.end () );
		any = std::max ( any, Wait ( together ) );
		without = std::max ( without, WaitWithout ( all, 0, 6, 2 ) );
		cameras = std::max ( cameras, Wait ( camera ) );
		fewcameras = std::max ( fewcameras, WaitWithout ( all, 4, 6, 1 ) );

	}
	printf ( "Driver: check satellite places %d %d %.1f %.1f %.1f %.1f %.1f\n", map, POINTS, any, without, cameras, fewcameras, Mean ( far ) );

}

static void CheckDates ()
{

	int wrong = 0, count = 0;
	Date date;
	date.SetDate ( 0, 0, 0, 1, 3, 2000 );
	long expected = 60 * 86400L;								// January and February of a leap year
	for ( ; expected < 30 * 365 * 86400L; expected += 12345 * 60L, ++count ) {
		Date back;
		Orbits::SetDate ( back, expected );
		if ( Orbits::Seconds ( &back ) != expected || ( date.GetYear () == back.GetYear () && !date.Equal ( &back ) ) ) ++wrong;
		date.AdvanceMinute ( 12345 );
	}
	printf ( "Driver: check satellite dates %d wrong of %d\n", wrong, count );

}

static void CheckShift ()
{

	float most = 0;
	for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
		Orbits::Orbit orbit ( slot );
		orbit.changed = START + 100;
		orbit.minutes = slot % 2 ? 20 : -20;
		for ( long i = START; i < START + 4 * 86400L; ++i )
			most = std::max ( most, Orbits::Distance ( Orbits::Position ( orbit, i ), Orbits::Position ( orbit, i + 1 ) ) );
	}

	// A pass two days later comes so much later, one after five days at its old time

	StationDef const &station = SATELLITE_STATIONS [0];
	Orbits::Spot const spot ( (float) station.x, (float) station.y );
	Orbits::Orbit const before ( 0 );
	Orbits::Orbit orbit ( 0 );
	orbit.changed = START;
	orbit.minutes = 20;
	Orbits::Pass first, second;
	long moved [2];
	for ( int i = 0; i < 2; ++i ) {
		long const from = START + ( i ? 5 : 2 ) * 86400L;
		Orbits::NextPass ( before, spot, spot, Nearest (), SATELLITE_LEAST_PASS, from, from + 86400L, first );
		Orbits::NextPass ( orbit, spot, spot, Nearest (), SATELLITE_LEAST_PASS, first.start + 1, from + 86400L, second );
		moved [i] = second.start - first.start;
	}
	printf ( "Driver: check satellite shift %.2f %ld %ld\n", most, moved [0], moved [1] );

}

static void OrbitCheck ( std::string const &step )
{

	std::string const name = step.substr ( 0, step.find ( ':' ) );
	long const value = step.find ( ':' ) == std::string::npos ? 0 : atol ( step.substr ( step.find ( ':' ) + 1 ).c_str () );

	if ( name == "position" )
		for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
			Orbits::Spot const spot = Orbits::Position ( Orbits::Orbit ( slot ), value );
			printf ( "Driver: check satellite position %ld %d: %.2f %.2f\n", value, slot, spot.x, spot.y );
		}
	else if ( name == "dates" )		CheckDates ();
	else if ( name == "shift" )		CheckShift ();
	else if ( name == "stations" )	CheckStations ( (int) value );
	else if ( name == "places" )	CheckPlaces ( (int) value );

}

// ============================================================================
// The world

static Computer *Of ( std::string const &ip )
{

	return At ( ip.c_str () );

}

static int SizeOf ( Computer const *comp )
{

	return game->GetWorld ()->GetCompany ( comp->companyname )->size;

}

static bool OnList ( std::string const &ip )
{

	return game->GetWorld ()->GetVLocation ( ip.c_str () )->listed;

}

static std::string Security ( Computer *comp )
{

	static int const TYPES [] = { SECURITY_TYPE_PROXY, SECURITY_TYPE_FIREWALL, SECURITY_TYPE_ENCRYPTION, SECURITY_TYPE_MONITOR, SECURITY_TYPE_SENTRY };
	static char const *const NAMES [] = { "proxy", "firewall", "encryption", "monitor", "sentry" };
	std::string text;
	for ( int i = 0; i < 5; ++i ) {
		SecuritySystem const *system = comp->security.GetSystemType ( TYPES [i] );
		char part [32];
		UplinkSnprintf ( part, sizeof ( part ), "%s%s %d", text.empty () ? "" : " ", NAMES [i], system ? (int) system->level : 0 );
		if ( system ) text += part;
	}
	return text;

}

static void WorldList ()
{

	static char const *const KINDS [] = { "relay", "weather", "communication", "spy", "lantern", "numbers" };
	static char const *const PLACES [] = { "platform", "polar", "ship", "bunker" };
	static char const *const CONTROLS [] = { "transponder", "camera", "orbit", "power", "memory", "log" };
	Satellites const &sats = TheSatellites ();

	for ( int slot = 0; slot < (int) sats.satellites.size (); ++slot ) {
		Computer const *comp = sats.Comp ( slot );
		std::string controls;
		for ( int i = 0; i < 6; ++i ) if ( Satellites::Controls ( slot ) & 1 << i ) controls += std::string ( controls.empty () ? "" : " " ) + CONTROLS [i];
		printf ( "Driver: check satellite satellite %d;%s;%d;%s;%s;%d;%s;%d\n", slot, KINDS [Satellites::Kind ( slot )], Satellites::Listed ( slot ), controls.c_str (),
				 comp->companyname, SizeOf ( comp ), comp->name, OnList ( comp->ip ) );
	}
	for ( size_t i = 0; i < sats.stations.size (); ++i )
		printf ( "Driver: check satellite ground %s;%s;%d\n", Of ( sats.stations [i] )->name + strlen ( "Ground station " ), Of ( sats.stations [i] )->companyname, OnList ( sats.stations [i] ) );

	for ( size_t i = 0; i < sats.places.size (); ++i ) {
		Satellites::Place const &place = sats.places [i];
		Orbits::Spot const spot ( place.x, place.y );
		float station = 1000, other = 1000;
		for ( size_t j = 0; j < sats.stations.size (); ++j ) station = std::min ( station, Orbits::Distance ( spot, Satellites::SpotOf ( sats.stations [j].c_str () ) ) );
		for ( size_t j = 0; j < sats.places.size (); ++j ) if ( j != i ) other = std::min ( other, Orbits::Distance ( sats.PlaceSpot ( (int) i, START ), sats.PlaceSpot ( (int) j, START ) ) );
		if ( OnList ( place.ip ) != place.known ) printf ( "Driver: check satellite place is on the wrong list\n" );
		printf ( "Driver: check satellite place %s;%d;%s;%s;%d;%.1f;%.1f\n", PLACES [place.kind], place.known, WorldGenerator::IsLand ( (int) spot.x, (int) spot.y ) ? "land" : "sea",
				 Security ( Of ( place.ip ) ).c_str (), SizeOf ( Of ( place.ip ) ), station, other );
	}

}

// From the best station, as somebody who has to go there would choose

static void WorldPasses ()
{

	Satellites const &sats = TheSatellites ();
	for ( int i = 0; i < (int) sats.places.size (); ++i ) {
		double best [3] = { 9999, 9999, 9999 };
		for ( size_t j = 0; j < sats.stations.size (); ++j ) {
			Orbits::Spot const station = Satellites::SpotOf ( sats.stations [j].c_str () ), place = sats.PlaceSpot ( i, START );
			std::vector <std::vector <Orbits::Pass> > all;
			std::vector <Orbits::Pass> together, camera;
			for ( int slot = 0; Satellites::Listed ( slot ); ++slot ) {
				all.push_back ( Passes ( slot, station, place, SATELLITE_LEAST_PASS ) );
				together.insert ( together.end (), all [slot].begin (), all [slot].end () );
				if ( Satellites::Controls ( slot ) & Satellites::CAMERA ) camera.insert ( camera.end (), all [slot].begin (), all [slot].end () );
			}
			double const now [3] = { Wait ( together ), WaitWithout ( all, 0, 6, 2 ), Wait ( camera ) };
			if ( now [0] + now [1] + now [2] < best [0] + best [1] + best [2] ) std::copy ( now, now + 3, best );
		}
		printf ( "Driver: check satellite passes %.1f %.1f %.1f\n", best [0], best [1], best [2] );
	}

}

// Nobody fills them: no ordinary files and visitors, however long they wait

static void WorldQuiet ()
{

	Satellites const &sats = TheSatellites ();
	std::vector <std::string> all = sats.stations;
	for ( size_t i = 0; i < sats.satellites.size (); ++i ) all.push_back ( sats.satellites [i].ip );
	for ( size_t i = 0; i < sats.places.size (); ++i ) all.push_back ( sats.places [i].ip );
	int files = 0, logs = 0;
	for ( size_t i = 0; i < all.size (); ++i ) {
		Computer *comp = Of ( all [i] );
		int const before = comp->databank.NumDataFiles (), logsbefore = comp->logbank.logs.used ();
		for ( int j = 0; j < 5000; ++j ) comp->Update ();
		files += comp->databank.NumDataFiles () - before;
		logs += comp->logbank.logs.used () - logsbefore;
	}
	printf ( "Driver: check satellite quiet %d files, %d logs\n", files, logs );

}

static bool NoticedOne ( Computer *comp )
{

	std::string const before = ( (LogInRecord *) comp->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) )->getPassword ();
	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), Me ()->localhost, "PLAYER", LOG_SUSPICIOUS, LOG_TYPE_CONNECTIONOPENED );
	comp->logbank.AddLog ( log );
	comp->CheckForSecurityBreaches ();
	return before != ( (LogInRecord *) comp->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) )->getPassword ();

}

static bool Names ( char const *text )
{

	Satellites const &sats = TheSatellites ();
	if ( !text ) return false;
	for ( size_t i = 0; i < sats.satellites.size (); ++i ) if ( strstr ( text, sats.satellites [i].ip.c_str () ) ) return true;
	for ( size_t i = 0; i < sats.stations.size (); ++i ) if ( strstr ( text, sats.stations [i].c_str () ) ) return true;
	for ( size_t i = 0; i < sats.places.size (); ++i ) if ( strstr ( text, sats.places [i].ip.c_str () ) ) return true;
	return strstr ( text, STATION_COMPANY ) != NULL;

}

static void Drawn ( char const *what, int count, int found )
{

	printf ( "Driver: check satellite draws %s %d %d\n", what, count, found );

}

static void WorldDraws ()
{

	int found = 0;
	for ( int i = 0; i < 3000; ++i ) {
		Me ()->rating.uplinkrating = 1 + i % 14;
		Mission *mission = MissionGenerator::GenerateMission ();
		if ( !mission ) { --i; continue; }
		if ( Names ( mission->completionA ) || Names ( mission->completionB ) || Names ( mission->completionC ) || Names ( mission->completionD ) || Names ( mission->completionE ) ||
			 Names ( mission->employer ) || Names ( mission->description ) || Names ( mission->GetFullDetails () ) ) ++found;
		int const index = Uplink ()->missions.find ( mission );
		if ( index != -1 ) Uplink ()->RemoveMission ( index )->Deleteme ( true );
	}
	Drawn ( "jobs", 3000, found );

	found = 0;
	for ( int i = 0; i < 300; ++i ) {
		Computer const *target = Relations::Target ( COMPUTER_TYPE_CENTRALMAINFRAME, WorldGenerator::GetRandomCompany (), 71 );
		if ( target && ( Names ( target->ip ) || Names ( target->companyname ) ) ) ++found;
	}
	Drawn ( "contracts", 300, found );

	found = 0;
	for ( int i = 0; i < 20000; ++i ) if ( Names ( WorldGenerator::GetRandomLocation ()->ip ) ) ++found;
	Drawn ( "senders", 20000, found );

	found = 0;
	for ( int i = 0; i < 3000; ++i ) if ( Names ( WorldGenerator::GetRandomComputer ( 0xFFFFF )->ip ) ) ++found;
	Drawn ( "computers", 3000, found );

	found = 0;
	for ( int i = 0; i < 100; ++i ) {
		std::vector <std::string> const way = Traceroute::WayTo ( WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE )->ip );
		for ( size_t j = 0; j < way.size (); ++j )
			if ( TheSatellites ().SlotOf ( way [j].c_str () ) != -1 || TheSatellites ().PlaceOf ( way [j].c_str () ) != -1 ) ++found;
	}
	Drawn ( "ways", 100, found );

	found = 0;
	Prototypes const &prototypes = game->GetWorld ()->plotgenerator.prototypes;
	Prototype const &prototype = Prototypes::Get ( 0 );
	for ( int i = 0; i < 300; ++i ) {
		Computer const *home = prototypes.Home ( prototype );
		if ( home && Names ( home->ip ) ) ++found;
	}
	Drawn ( "prototypes", 300, found );

}

static void Pages ( std::string const &ip )
{

	Computer *comp = Of ( ip );
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	Route ( comp, 1 );
	remote->SetSecurity ( "admin", 1 );
	int count = 0, opened = 0;
	for ( size_t i = 0; i < comp->screens.size (); ++i ) {
		if ( !comp->screens.valid (i) ) continue;
		++count;
		remote->RunScreen ( (int) i, comp );
		if ( remote->GetInterfaceScreen () && remote->GetInterfaceScreen ()->IsVisible () && remote->GetComputerScreen () == comp->screens.get (i) ) ++opened;
	}
	Leave ();
	printf ( "Driver: check satellite pages %s;%d;%d\n", comp->name, count, opened );

}

static void WorldSteps ( std::string const &step )
{

	Satellites const &sats = TheSatellites ();
	if ( step == "list" )			WorldList ();
	else if ( step == "passes" )	WorldPasses ();
	else if ( step == "draws" )		WorldDraws ();
	else if ( step == "quiet" )		WorldQuiet ();
	else if ( step == "noticed" )	printf ( "Driver: check satellite noticed satellite %d place %d\n", NoticedOne ( sats.Comp ( 1 ) ), NoticedOne ( Of ( sats.places [0].ip ) ) );
	else if ( step == "pages" ) {
		for ( size_t i = 0; i < sats.satellites.size (); ++i ) Pages ( sats.satellites [i].ip );
		for ( size_t i = 0; i < sats.stations.size (); ++i ) Pages ( sats.stations [i] );
		for ( size_t i = 0; i < sats.places.size (); ++i ) Pages ( sats.places [i].ip );
	}

}

// ============================================================================
// The line

static long Now ()
{

	return Orbits::Seconds ( &(game->GetWorld ()->date) );

}

static void SetClock ( long seconds )
{

	Orbits::SetDate ( game->GetWorld ()->date, seconds );

}

static void GiveLogin ( Computer *comp )
{

	Me ()->GiveOrRemoveCode ( comp->ip, RECORDBANK_ADMIN, ( (LogInRecord *) comp->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) )->getPassword () );

}

static Connection *Line ()
{

	return Me ()->GetConnection ();

}

struct Chosen
{
	int station, slot, place;
	Orbits::Pass pass;
};

// The next pass that fits, station alone or with a place

static Chosen Choose ( bool withplace, int version )
{

	Satellites const &sats = TheSatellites ();
	Chosen best;
	best.station = -1;
	long const from = Now () + 1000;
	for ( int station = 0; station < NUM_STATIONS; ++station )
		for ( int slot = 0; Satellites::Listed ( slot ); ++slot )
			for ( int place = 0; place < ( withplace ? (int) sats.places.size () : 1 ); ++place ) {
				if ( !sats.Comp ( slot ) ) continue;													// Burned up
				if ( withplace && ( !( Satellites::Controls ( slot ) & Satellites::TRANSPONDER ) || !sats.places [place].known ) ) continue;
				Orbits::Spot const here = sats.ReceiverSpot ( station ), there = withplace ? sats.PlaceSpot ( place, from ) : here;
				Orbits::Pass pass;
				if ( !Orbits::NextPass ( sats.satellites [slot].orbit, here, there, Satellites::HoldOf ( version ), SATELLITE_LEAST_PASS, from, from + 86400, pass ) ) continue;
				if ( pass.start < from || ( best.station != -1 && pass.start >= best.pass.start ) ) continue;
				best.station = station;
				best.slot = slot;
				best.place = withplace ? place : -1;
				best.pass = pass;
			}
	return best;

}

static void GiveMoney ()
{

	if ( Me ()->GetBalance () < 20000 ) Me ()->ChangeBalance ( 20000, "Test" );

}

static bool OpenTo ( Chosen const &chosen, bool hop = true )
{

	Satellites const &sats = TheSatellites ();
	if ( Line ()->Connected () ) Line ()->Disconnect ();
	Line ()->Reset ();
	if ( hop ) Line ()->AddVLocation ( IP_INTERNIC );
	Line ()->AddVLocation ( sats.stations [chosen.station].c_str () );
	Line ()->AddVLocation ( sats.satellites [chosen.slot].ip.c_str () );
	Me ()->SaveConnection ();
	return Routes::Open ();

}

// Rented, locked and connected, twenty seconds after the rise

static Chosen Visit ( bool withplace, int version, bool open = true )
{

	GiveMoney ();
	Chosen const chosen = Choose ( withplace, version );
	SetClock ( chosen.pass.start + 20 );
	TheSatellites ().RentPass ( chosen.station, chosen.slot, Now () );
	TheSatellites ().Lock ( chosen.station, chosen.slot, version );
	if ( open ) OpenTo ( chosen );
	return chosen;

}

static std::string Page ( bool title )
{

	MessageScreen const *page = (MessageScreen *) At ( IP_LOCALHOST )->GetComputerScreen ( 23 );
	return !page ? "" : title ? page->maintitle : page->textmessage;

}

static int LogsIn ( std::string const &ip )
{

	return Of ( ip )->logbank.logs.used ();

}

static void LinkRefuse ( std::string const &what )
{

	Satellites &sats = TheSatellites ();
	GiveMoney ();
	Chosen const chosen = Choose ( false, 1 );
	SetClock ( chosen.pass.start + 20 );
	sats.Unlock ();
	if ( what == "nolock" ) sats.RentPass ( chosen.station, chosen.slot, Now () );
	if ( what != "nolock" ) sats.Lock ( chosen.station, chosen.slot, 1 );

	std::string const station = sats.stations [chosen.station], satellite = sats.satellites [chosen.slot].ip, place = sats.places [0].ip;
	std::vector <std::string> way ( 1, IP_INTERNIC );
	if ( what == "place" || what == "saved" ) way.push_back ( place );
	else if ( what == "between" ) way.push_back ( satellite );
	else { way.push_back ( station ); way.push_back ( satellite ); }
	if ( what == "hop" ) way.push_back ( IP_ACADEMICDATABASE );

	int const before = LogsIn ( IP_INTERNIC ) + LogsIn ( station ) + LogsIn ( satellite ) + LogsIn ( place );
	Line ()->Reset ();
	for ( size_t i = 0; i < way.size (); ++i ) Line ()->AddVLocation ( way [i].c_str () );
	if ( what == "saved" ) {
		Me ()->SaveConnection ();
		Line ()->Reset ();
		Me ()->LoadConnection ();
	}
	Routes::Open ();
	int const after = LogsIn ( IP_INTERNIC ) + LogsIn ( station ) + LogsIn ( satellite ) + LogsIn ( place );
	printf ( "Driver: check satellite refused %s: %s;%s;%d new logs;%s\n", what.c_str (), Page ( false ).c_str (), Me ()->IsConnected () ? "open" : "closed", after - before,
			 Line ()->GetSize () == (int) way.size () + 1 ? "route stays" : "route is gone" );
	Line ()->Reset ();

}

static void LinkMap ()
{

	Satellites const &sats = TheSatellites ();
	Line ()->Reset ();
	Line ()->AddOrRemoveVLocation ( sats.places [0].ip.c_str () );
	printf ( "Driver: check satellite map place: %s\n", Line ()->GetSize () == 1 ? sats.RefusesOnMap ( Line (), sats.places [0].ip.c_str () ).c_str () : "added" );
	Line ()->AddOrRemoveVLocation ( sats.satellites [0].ip.c_str () );
	Line ()->AddOrRemoveVLocation ( IP_INTERNIC );
	printf ( "Driver: check satellite map behind: %s\n", Line ()->GetSize () == 2 ? sats.RefusesOnMap ( Line (), IP_INTERNIC ).c_str () : "added" );
	Line ()->Reset ();

}

static void LinkRent ()
{

	Satellites &sats = TheSatellites ();
	GiveMoney ();
	Chosen const chosen = Choose ( false, 1 );
	int const before = Me ()->GetBalance ();
	bool const rented = sats.RentPass ( chosen.station, chosen.slot, chosen.pass.start + 20 ), again = sats.RentPass ( chosen.station, chosen.slot, chosen.pass.start + 20 );
	int const paid = before - Me ()->GetBalance ();
	SetClock ( chosen.pass.start + 20 );
	sats.Lock ( chosen.station, chosen.slot, 1 );
	std::string const station = sats.stations [chosen.station], satellite = sats.satellites [chosen.slot].ip;
	int const logs [3] = { LogsIn ( IP_INTERNIC ), LogsIn ( station ), LogsIn ( satellite ) };
	bool const open = OpenTo ( chosen );
	printf ( "Driver: check satellite rent %d credits;%s;%s;%s;logs: hop %d station %d satellite %d\n", rented ? paid : -1, again ? "twice" : "twice is not possible", open && Me ()->IsConnected () ? "open" : "closed",
			 game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ()->GetOBJECTID () == OID_USERIDSCREEN ? "login page" : "other page",
			 LogsIn ( IP_INTERNIC ) - logs [0], LogsIn ( station ) - logs [1], LogsIn ( satellite ) - logs [2] );
	Leave ();

}

static void LinkCut ( int version )
{

	Satellites &sats = TheSatellites ();
	Chosen const chosen = Visit ( false, version );
	Line ()->traceinprogress = true;
	int warned = -1;
	while ( Me ()->IsConnected () && Now () < chosen.pass.end + 600 ) {
		SetClock ( Now () + 1 );
		int const left = sats.SecondsLeft ();
		sats.Update ();
		if ( sats.warned && warned == -1 ) warned = left;
	}
	printf ( "Driver: check satellite cut %d: warned at %d s;%.2f;%s;%s\n", version, warned, Orbits::Distance ( sats.Position ( chosen.slot, Now () ), sats.ReceiverSpot ( chosen.station ) ),
			 Page ( true ).c_str (), Line ()->TraceInProgress () ? "trace" : "no trace" );

}

static void LinkPlace ()
{

	Satellites &sats = TheSatellites ();
	Chosen const chosen = Visit ( true, 1 );
	std::string const satellite = sats.satellites [chosen.slot].ip, place = sats.places [chosen.place].ip;
	bool const open = sats.OpenLink ( place.c_str () ) && sats.LinePlace () == chosen.place;
	bool const login = game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ()->GetOBJECTID () == OID_USERIDSCREEN;
	bool bounced = false, from = false;
	LogBank const &up = Of ( satellite )->logbank, &down = Of ( place )->logbank;
	for ( size_t i = 0; i < up.logs.size (); ++i ) if ( up.logs.valid (i) && up.logs.get (i)->TYPE == LOG_TYPE_BOUNCE && place == up.logs.get (i)->data1 ) bounced = true;
	for ( size_t i = 0; i < down.logs.size (); ++i ) if ( down.logs.valid (i) && down.logs.get (i)->TYPE == LOG_TYPE_CONNECTIONOPENED && satellite == down.logs.get (i)->fromip ) from = true;
	Leave ();
	Me ()->LoadConnection ();
	printf ( "Driver: check satellite place %s;%s;%s;%s;%s\n", open ? "open" : "closed", login ? "login page" : "other page", from ? "from the satellite" : "from elsewhere", bounced ? "bounce logged" : "no bounce",
			 satellite == Line ()->GetTarget () ? "route ends with the satellite" : "other route" );
	Line ()->Reset ();

}

static void LinkHop ()
{

	// Two with a transponder over the same two places, for a minute at least

	Satellites &sats = TheSatellites ();
	GiveMoney ();
	float const radius = Satellites::HoldOf ( 3 );
	for ( int station = 0; station < NUM_STATIONS; ++station )
		for ( int place = 0; place < (int) sats.places.size (); ++place )
			for ( int one = 0; one < 7; ++one )
				for ( int two = 0; two < 7; ++two ) {
					if ( one == two || one == 4 || one == 5 || two == 4 || two == 5 ) continue;
					Orbits::Spot const here = sats.ReceiverSpot ( station ), there = sats.PlaceSpot ( place, Now () );
					if ( Orbits::Distance ( here, there ) > 50 ) continue;
					Orbits::Pass first, second;
					if ( !Orbits::NextPass ( sats.satellites [one].orbit, here, there, radius, SATELLITE_LEAST_PASS, Now () + 1000, Now () + 86400, first ) ||
						 !Orbits::NextPass ( sats.satellites [two].orbit, here, there, radius, SATELLITE_LEAST_PASS, first.start, first.end, second ) ) continue;
					long const both = std::max ( first.start, second.start );
					if ( std::min ( first.end, second.end ) - both < 60 ) continue;

					SetClock ( both + 10 );
					Chosen chosen;
					chosen.station = station;
					chosen.slot = one;
					chosen.place = place;
					sats.RentPass ( station, one, Now () );
					sats.Lock ( station, one, 3 );
					OpenTo ( chosen );
					sats.OpenLink ( sats.places [place].ip.c_str () );
					Line ()->traceinprogress = true;
					Line ()->traceprogress = 1;

					sats.RentPass ( station, two, Now () );
					printf ( "Driver: check satellite hop without login: %s\n", sats.CanHopTo ( two ) ? "yes" : "no" );
					sats.rents.pop_back ();
					GiveLogin ( sats.Comp ( two ) );
					printf ( "Driver: check satellite hop without rent: %s\n", sats.CanHopTo ( two ) ? "yes" : "no" );
					sats.RentPass ( station, two, Now () );
					int const logs = LogsIn ( sats.satellites [two].ip ), size = Line ()->GetSize ();
					bool const hopped = sats.HopTo ( two );
					sats.Update ();
					printf ( "Driver: check satellite hop with both: %s;%s;%s;%d log up there;%s\n", hopped ? "yes" : "no", sats.LinePlace () == place ? "same place" : "other place",
							 Line ()->TraceInProgress () && Line ()->traceprogress == 1 ? "trace goes on" : "trace is gone", LogsIn ( sats.satellites [two].ip ) - logs,
							 sats.LineSlot () == two && Line ()->GetSize () == size ? "route says the new one" : "route is wrong" );
					Line ()->traceinprogress = false;
					Leave ();
					return;
				}
	printf ( "Driver: check satellite hop nowhere\n" );

}

static void LinkSteps ( std::string const &step )
{

	Satellites &sats = TheSatellites ();
	std::string const name = step.substr ( 0, step.find ( ':' ) ), value = step.find ( ':' ) == std::string::npos ? "" : step.substr ( step.find ( ':' ) + 1 );

	if ( name == "refuse" )			LinkRefuse ( value );
	else if ( name == "map" )		LinkMap ();
	else if ( name == "rent" )		LinkRent ();
	else if ( name == "cut" )		LinkCut ( atoi ( value.c_str () ) );
	else if ( name == "place" )		LinkPlace ();
	else if ( name == "hop" )		LinkHop ();
	else if ( name == "chaos" ) {
		int can = 0;
		for ( size_t i = 0; i < sats.satellites.size (); ++i ) can += game->GetWorld ()->GetVLocation ( sats.satellites [i].ip.c_str () )->canBounceThrough ();
		for ( size_t i = 0; i < sats.places.size (); ++i ) can += game->GetWorld ()->GetVLocation ( sats.places [i].ip.c_str () )->canBounceThrough ();
		printf ( "Driver: check satellite chaos %d of %d can be a hop\n", can, (int) ( sats.satellites.size () + sats.places.size () ) );
	}
	else if ( name == "unlisted" ) {
		GiveMoney ();
		int const before = Me ()->GetBalance ();
		int rented = 0, tried = 0;
		for ( int station = 0; station < NUM_STATIONS; ++station )
			for ( int slot = 7; slot < NUM_SATELLITES; ++slot ) {
				Orbits::Spot const here = sats.ReceiverSpot ( station );
				Orbits::Pass pass;
				if ( !Orbits::NextPass ( sats.satellites [slot].orbit, here, here, 60, 60, Now (), Now () + 3 * 86400, pass ) ) continue;
				++tried;
				if ( sats.RentPass ( station, slot, pass.start + 5 ) ) ++rented;
			}
		printf ( "Driver: check satellite unlisted %d of %d rented, %d credits\n", rented, tried, before - Me ()->GetBalance () );
	}
	else if ( name == "poor" ) {
		Me ()->ChangeBalance ( 499 - Me ()->GetBalance (), "Test" );
		Chosen const chosen = Choose ( false, 1 );
		bool const rented = sats.RentPass ( chosen.station, chosen.slot, chosen.pass.start + 5 );
		printf ( "Driver: check satellite poor %s, %d credits left\n", rented ? "rented" : "not rented", Me ()->GetBalance () );
	}
	else if ( name == "close" ) {
		Visit ( false, 1 );
		sats.Unlock ();
		sats.Update ();
		printf ( "Driver: check satellite close %s\n", Me ()->IsConnected () ? "still open" : Page ( true ).c_str () );
	}
	else if ( name == "affair" ) {
		sats.rents.clear ();
		bool const before = Affairs::MustWait ( 0 );
		Chosen const chosen = Visit ( false, 1, false );
		bool const during = Affairs::MustWait ( 0 );
		SetClock ( chosen.pass.end + 300 );
		sats.Update ();
		printf ( "Driver: check satellite affair without %d, during the pass %d, after it %d\n", before, during, Affairs::MustWait ( 0 ) );
	}
	else if ( name == "without" ) {
		sats.rents.clear ();
		bool const before = sats.NextStop () != 0;
		Chosen const chosen = Choose ( false, 1 );
		sats.RentPass ( chosen.station, chosen.slot, chosen.pass.start + 5 );
		bool const rented = sats.NextStop () != 0;
		SetClock ( chosen.pass.end + 300 );
		sats.Update ();
		printf ( "Driver: check satellite without before %d, rented %d, over %d\n", before, rented, sats.NextStop () != 0 );
	}
	else if ( name == "timetable" ) {
		std::vector <Orbits::Pass> const passes = sats.Timetable ( 0, 10 );
		for ( size_t i = 0; i < passes.size (); ++i ) {
			std::vector <int> const reached = sats.Reaches ( 0, passes [i] );
			std::string places;
			for ( size_t j = 0; j < reached.size (); ++j ) places += Of ( sats.places [reached [j]].ip )->name;
			printf ( "Driver: check satellite timetable %d;%ld;%ld;%s\n", passes [i].slot, passes [i].start, passes [i].end, places.c_str () );
		}
		sats.RentPass ( 0, passes [2].slot, passes [2].start + 5 );
		Route ( Of ( sats.stations [0] ), 2 );
		game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 2 );
	}
	else if ( name == "clock" ) {
		if ( Me ()->IsConnected () ) Leave ();
		sats.rents.clear ();
		GiveMoney ();
		SetClock ( Now () + 3600 );
		Chosen chosen;
		chosen.station = chosen.slot = 0;
		Orbits::Spot const here = sats.ReceiverSpot ( 0 );
		Orbits::NextPass ( sats.satellites [0].orbit, here, here, Satellites::HoldOf ( 1 ), SATELLITE_LEAST_PASS, Now () + 5 * 3600, Now () + 2 * 86400, chosen.pass );
		SetClock ( chosen.pass.start - 3 * 3600 );
		for ( int i = 0; i < 50; ++i ) game->GetWorld ()->Update ();
		sats.RentPass ( chosen.station, chosen.slot, chosen.pass.start + 5 );
		game->SetGameSpeed ( atoi ( value.c_str () ) );
	}
	else if ( name == "time" ) {
		long const left = sats.rents.empty () ? -1 : sats.rents [0].alarm + PASS_WARNING - Now ();
		printf ( "Driver: check satellite time %s: %ld %d\n", value.c_str (), left, game->GameSpeed () );
		game->SetGameSpeed ( 1 );
	}

}

// ============================================================================
// Tuner and map

static void Take ( char const *title, int version )
{

	DataBank &memory = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	for ( int i = 0; i < NUM_STARTINGSOFTWAREUPGRADES; ++i ) {
		ComputerUpgrade const *upgrade = &SOFTWARE_UPGRADES [i];
		if ( strcmp ( upgrade->name, title ) != 0 || upgrade->data != version ) continue;
		Data *data = new Data ();
		data->SetTitle ( title );
		data->SetDetails ( DATATYPE_PROGRAM, upgrade->size, 0, 0, 0, (float) version, upgrade->TYPE );
		if ( !memory.insert ( data ) ) { memory.setSize ( memory.GetSize () + upgrade->size + 2 ); memory.insert ( data ); }
	}

}

static SdrTuner *Tuner ()
{

	return (SdrTuner *) SvbGetTask ( "SDR_Tuner" );

}

static SdrTuner *NewTuner ( int version )
{

	if ( Tuner () ) SvbRemoveTask ( Tuner () );
	game->GetInterface ()->GetTaskManager ()->RunSoftware ( "SDR_Tuner", (float) version );
	Tuner ()->lastdraw = 0;
	Tuner ()->Tick ( 1 );
	return Tuner ();

}

static std::string Says ( char const *part )
{

	EclButton const *button = EclGetButton ( Tuner ()->PartName ( part ).c_str () );
	return button ? button->caption : "";

}

static void Seconds ( int count )
{

	for ( int i = 0; i < count; ++i ) {
		SetClock ( Now () + 1 );
		Tuner ()->lastdraw = 0;
		Tuner ()->Tick ( 1 );
		TheSatellites ().Update ();
	}

}

// A station that is rented now, whatever passes there

static void RentNow ( int receiver, int slot, long seconds )
{

	Satellites::Rent rent;
	rent.slot = slot;
	rent.receiver = receiver;
	rent.start = Now () - 10;
	rent.end = Now () + seconds;
	rent.alarm = rent.start;
	rent.paid = rent.rung = true;
	TheSatellites ().rents.clear ();
	TheSatellites ().rents.push_back ( rent );

}

static void PassOf ( int slot, int receiver, float radius, Orbits::Pass &pass )
{

	Satellites const &sats = TheSatellites ();
	Orbits::Spot const here = sats.ReceiverSpot ( receiver );
	Orbits::NextPass ( sats.satellites [slot].orbit, here, here, radius, SATELLITE_LEAST_PASS, Now () + 1000, Now () + 10 * 86400, pass );

}

static WorldMapInterface &Map ()
{

	return game->GetInterface ()->GetLocalInterface ()->GetHUD ()->wmi;

}

static EclButton *Dot ( int slot )
{

	char name [32];
	UplinkSnprintf ( name, sizeof ( name ), "satellitemap %d", slot );
	return EclGetButton ( name );

}

static int Dots ()
{

	int count = 0;
	for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) if ( Dot ( slot ) ) ++count;
	return count;

}

static int MapTime ()
{

	double const begin = EclGetAccurateTime ();
	for ( int i = 0; i < 200; ++i ) {
		Map ().Update ();
		WorldMapInterface::DrawWorldMapLarge ( EclGetButton ( "worldmap_largemap" ), false, false );
		glFinish ();
	}
	return (int) ( EclGetAccurateTime () - begin );

}

static int dotx [NUM_SATELLITES], doty [NUM_SATELLITES], timebefore = 0;

static void ScreenSteps ( std::string const &step )
{

	Satellites &sats = TheSatellites ();
	std::string const name = step.substr ( 0, step.find ( ':' ) );
	int const value = step.find ( ':' ) == std::string::npos ? 0 : atoi ( step.substr ( step.find ( ':' ) + 1 ).c_str () );

	if ( name == "none" ) {
		sats.rents.clear ();
		NewTuner ( 1 );
		printf ( "Driver: check satellite none %s\n", Says ( "receiver" ).c_str () );
	}
	else if ( name == "tuner" ) {
		Chosen const chosen = Visit ( false, value, false );
		sats.Unlock ();
		SdrTuner *tuner = NewTuner ( value );
		int const slot = tuner->SignalAt ( SdrTuner::Column ( chosen.slot, tuner->receiver, Now () ) );
		tuner->Choose ( slot );
		int seconds = 0;
		for ( ; seconds < 60 && sats.Locked () == -1; ++seconds ) Seconds ( 1 );
		printf ( "Driver: check satellite tuner %d: %d s, %s\n", value, seconds, sats.Locked () == chosen.slot && Says ( "signal" ).find ( sats.Name ( chosen.slot ) + "   locked" ) != std::string::npos ? "right one" : "another one" );
	}
	else if ( name == "faint" ) {
		Orbits::Pass pass;
		PassOf ( 7, 0, 50, pass );
		SetClock ( ( pass.start + pass.end ) / 2 - 30 );
		RentNow ( 0, 0, 600 );
		std::string text;
		for ( int version = 1; version <= 3; ++version ) {
			SdrTuner *tuner = NewTuner ( version );
			bool const seen = tuner->SignalAt ( SdrTuner::Column ( 7, 0, Now () ) ) == 7;
			text += std::string ( version == 1 ? "v1 " : version == 2 ? ", v2 " : ", v3 " ) + ( seen ? tuner->NameOf ( 7 ) : "no" );
		}
		Tuner ()->Choose ( 7 );
		Seconds ( 8 );
		printf ( "Driver: check satellite faint %s, then %s\n", text.c_str (), Tuner ()->NameOf ( 7 ).substr ( 0, 5 ).c_str () );
	}
	else if ( name == "weak" ) {
		Orbits::Pass pass;
		PassOf ( 0, 0, 60, pass );
		SetClock ( pass.end + 20 );
		RentNow ( 0, 0, 600 );
		SdrTuner *tuner = NewTuner ( 1 );
		bool const seen = SdrTuner::Strength ( 0, 0, 1, Now () ) > 0;
		tuner->Choose ( 0 );
		Seconds ( 15 );
		printf ( "Driver: check satellite weak %s, %s\n", seen ? "seen" : "not seen", sats.Locked () != -1 ? "locked" : Says ( "signal" ) == "> The signal is too weak" ? "too weak" : Says ( "signal" ).c_str () );
	}
	else if ( name == "closed" ) {
		Chosen const chosen = Visit ( false, 1, false );
		sats.Unlock ();
		NewTuner ( 1 )->Choose ( chosen.slot );
		Seconds ( 14 );
		bool const locked = sats.Locked () != -1;
		SvbRemoveTask ( Tuner () );
		printf ( "Driver: check satellite closed %s, then %s\n", locked ? "locked" : "nothing", sats.Locked () != -1 ? "locked" : "nothing" );
	}
	else if ( name == "two" ) {
		TaskManager *tasks = game->GetInterface ()->GetTaskManager ();
		int versions [3];
		NewTuner ( 1 );
		versions [0] = (int) Tuner ()->version;
		for ( int i = 1; i < 3; ++i ) {
			tasks->RunSoftware ( "SDR_Tuner", i == 1 ? 3.0f : 1.0f );
			versions [i] = (int) Tuner ()->version;
		}
		int count = 0;
		LList <TaskWrapper *> *all = SvbGetTaskList ();
		for ( size_t i = 0; i < all->size (); ++i ) if ( all->valid (i) && strcmp ( all->get (i)->name, "SDR_Tuner" ) == 0 ) ++count;
		printf ( "Driver: check satellite two v%d, then v%d, then v%d, %d window\n", versions [0], versions [1], versions [2], count );
	}
	else if ( name == "show" ) {
		Chosen const chosen = Visit ( false, 2, false );
		sats.Unlock ();
		SetClock ( ( chosen.pass.start + chosen.pass.end ) / 2 - 60 );
		for ( int i = 0; i < 50; ++i ) game->GetWorld ()->scheduler.Update ();
		Take ( "SDR_Tuner", 2 );
		NewTuner ( 2 )->MoveTo ( 500, 250, 0 );
		Tuner ()->Choose ( chosen.slot );
	}
	else if ( name == "open" ) WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_LARGE );
	else if ( name == "plain" ) {
		WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_LARGE );
		for ( int i = 0; i < 3; ++i ) Map ().Update ();
		timebefore = MapTime ();
		int shown = 1;
		for ( size_t i = 0; i < Me ()->links.size (); ++i ) if ( game->GetWorld ()->GetVLocation ( Me ()->links.get (i) )->displayed ) ++shown;
		printf ( "Driver: check satellite plain %d satellites, %s\n", Dots (), Map ().layout->GetLocations ().used () == (size_t) shown ? "same labels" : "other labels" );
		WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_SMALL );
	}
	else if ( name == "dots" ) {
		int fixed = 0;
		for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
			dotx [slot] = Dot ( slot ) ? Dot ( slot )->x : -1;
			doty [slot] = Dot ( slot ) ? Dot ( slot )->y : -1;
			if ( EclGetButton ( ( "worldmap " + sats.satellites [slot].ip ).c_str () ) ) ++fixed;
		}
		printf ( "Driver: check satellite dots %d satellites, %d of them with a fixed label\n", Dots (), fixed );
	}
	else if ( name == "moved" ) {
		int moved = 0, wrong = 0;
		Map ().Update ();
		for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
			if ( !Dot ( slot ) ) continue;
			if ( Dot ( slot )->x != dotx [slot] || Dot ( slot )->y != doty [slot] ) ++moved;
			float x, y;
			Orbits::Spot const spot = sats.Position ( slot, Now () );
			WorldMapInterface::ToLargeMap ( spot.x, spot.y, x, y );
			if ( fabsf ( Dot ( slot )->x + 4 - x ) > 1.5f || fabsf ( Dot ( slot )->y + 4 - y ) > 1.5f ) ++wrong;
		}
		printf ( "Driver: check satellite moved %d %d\n", moved, wrong );
	}
	else if ( name == "click" ) {
		Line ()->Reset ();
		Line ()->AddVLocation ( IP_INTERNIC );
		Dot ( 0 )->MouseUp ();
		bool const added = Line ()->GetSize () == 3 && sats.satellites [0].ip == Line ()->GetTarget ();
		Dot ( 1 )->MouseUp ();
		bool const replaced = Line ()->GetSize () == 3 && sats.satellites [1].ip == Line ()->GetTarget ();
		Dot ( 1 )->MouseUp ();
		bool const taken = Line ()->GetSize () == 2;
		Dot ( 2 )->MouseUp ();
		Map ().Update ();
		WorldMapInterfaceLocation *first = Map ().layout->GetLocations ().get ( 0 );
		Map ().Update ();
		printf ( "Driver: check satellite click %s, %s, %s, %d labels laid out again\n", added ? "added at the end" : "not added", replaced ? "another one takes its place" : "another one does not", taken ? "again takes it out" : "stays",
				 first == Map ().layout->GetLocations ().get ( 0 ) ? 0 : 1 );
	}
	else if ( name == "zoom" ) {
		Map ().SetZoom ( 2.5f );
		Map ().Update ();
		int outside = 0;
		EclButton const *map = EclGetButton ( "worldmap_largemap" );
		for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
			EclButton const *dot = Dot ( slot );
			if ( dot && ( dot->x < map->x || dot->y < map->y || dot->x + dot->width > map->x + map->width || dot->y + dot->height > map->y + map->height ) ) ++outside;
		}
		printf ( "Driver: check satellite zoom %d %d\n", Dots (), outside );
	}
	else if ( name == "speed" ) {
		Map ().SetZoom ( 1.0f );
		Map ().Update ();
		printf ( "Driver: check satellite speed %d %d\n", timebefore, MapTime () );
	}
	else if ( name == "small" ) {
		Line ()->Reset ();
		WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_SMALL );
	}

}

// ============================================================================
// Inside a satellite

static SatelliteScreenInterface *Inside ()
{

	RemoteInterfaceScreen *screen = game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	return screen && screen->ScreenID () == SCREEN_SATELLITESCREEN ? (SatelliteScreenInterface *) screen : NULL;

}

// In this one, with a line over its next pass.  Also in one that nobody can rent

static Chosen Enter ( int slot, int version = 3 )
{

	Satellites &sats = TheSatellites ();
	GiveMoney ();
	if ( Me ()->IsConnected () ) Leave ();
	sats.Unlock ();
	sats.rents.clear ();

	Chosen best;
	best.slot = slot;
	best.place = -1;
	best.station = -1;
	for ( int station = 0; station < NUM_STATIONS; ++station ) {
		Orbits::Spot const here = sats.ReceiverSpot ( station );
		Orbits::Pass pass;
		if ( Orbits::NextPass ( sats.satellites [slot].orbit, here, here, Satellites::HoldOf ( version ), 330, Now () + 1000, Now () + 5 * 86400, pass ) && pass.start > Now () &&
			 ( best.station == -1 || pass.start < best.pass.start ) ) {
			best.station = station;
			best.pass = pass;
		}
	}
	SetClock ( best.pass.start + 10 );
	sats.Update ();
	RentNow ( best.station, slot, best.pass.end - Now () + 100 );
	sats.Lock ( best.station, slot, version );
	OpenTo ( best );
	game->GetInterface ()->GetRemoteInterface ()->SetSecurity ( "admin", 1 );
	game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 1, sats.Comp ( slot ) );
	return best;

}

static DataBank &Files ()
{

	return Me ()->GetGateway ( GATEWAYSTATUS_FILES )->databank;

}

static Data *KeyFile ( DataBank &bank, std::string const &satellite )
{

	for ( size_t i = 0; i < bank.GetDataSize (); ++i ) {
		Data *file = bank.GetDataFile (i);
		if ( file && ( "command_" + satellite + ".key" ) == file->title ) return file;
	}
	return NULL;

}

static void RoomFor ( int size )
{

	Files ().setSize ( Files ().GetSize () + size + 2 );

}

static Data *TakeKey ( int slot )
{

	Satellites const &sats = TheSatellites ();
	Data *copy = new Data ( KeyFile ( sats.KeyPlace ( slot )->databank, sats.Name ( slot ) ) );
	copy->SetEncryption ( 0 );
	RoomFor ( 1 );
	Files ().insert ( copy );
	return copy;

}

// As somebody who has it and selects it on the Key page

static void SelectKey ( int slot )
{

	Satellites &sats = TheSatellites ();
	for ( size_t i = 0; i < Files ().GetDataSize () && !sats.KeyAccepted ( slot ); ++i ) {
		Data const *file = Files ().GetDataFile (i);
		if ( file && sats.CheckKey ( slot, file ) == KeyAnimation::ACCEPTED ) sats.UseKey ( slot, file );
	}
	if ( !sats.KeyAccepted ( slot ) ) sats.UseKey ( slot, TakeKey ( slot ) );

}

static void Wait ( int seconds )
{

	for ( int i = 0; i < seconds; ++i ) {
		SetClock ( Now () + 1 );
		TheSatellites ().Update ();
	}

}

static std::string Opened ( int slot )				// Controls that do something
{

	Satellites &sats = TheSatellites ();
	Orbits::Spot const spot = sats.Position ( slot, Now () );
	std::string text, one = sats.Aim ( slot, spot.x, spot.y ), two = sats.ChangeOrbit ( slot, 5 ), three = sats.SetPower ( slot, Satellites::POWER_LINK );
	if ( one.empty () ) text += "camera ";
	if ( two.empty () ) text += "orbit ";
	if ( three.empty () ) text += "power ";
	sats.SetPower ( slot, Satellites::POWER_NORMAL );
	sats.satellites [slot].orbit = Orbits::Orbit ( slot );
	if ( text.empty () ) return one == two && two == three ? one : "different sentences";
	return text.substr ( 0, text.size () - 1 );

}

static int PicturesIn ( DataBank &bank )
{

	int count = 0;
	for ( size_t i = 0; i < bank.GetDataSize (); ++i ) if ( bank.GetDataFile (i) && Pictures::IsPicture ( bank.GetDataFile (i) ) ) ++count;
	return count;

}

static Data *NewestPicture ()
{

	Data *found = NULL;
	for ( size_t i = 0; i < Files ().GetDataSize (); ++i ) if ( Files ().GetDataFile (i) && Pictures::IsPicture ( Files ().GetDataFile (i) ) ) found = Files ().GetDataFile (i);
	return found;

}

static FileViewer *Viewer ( Data *file )
{

	FileViewer *viewer = (FileViewer *) SvbGetTask ( "File_Viewer" );
	if ( !viewer ) {
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "File_Viewer", 1.0f );
		viewer = (FileViewer *) SvbGetTask ( "File_Viewer" );
	}
	if ( file ) viewer->SetTarget ( &Files (), "", (int) file->position );
	return viewer;

}

static void Fill ( DataBank &bank, Data *filler )
{

	Data *copy = new Data ( filler );
	while ( bank.insert ( copy ) ) copy = new Data ( filler );
	copy->Deleteme ( true );
	filler->Deleteme ( true );

}

static bool InNews ( std::string const &headline )
{

	LList <News *> const &all = Uplink ()->news;
	for ( size_t i = 0; i < all.size (); ++i ) if ( all.valid (i) && headline == all.get (i)->headline ) return true;
	return false;

}

static void CheckBurn ( int slot, char const *which )
{

	Satellites &sats = TheSatellites ();
	Enter ( slot );
	std::string const name = sats.Name ( slot ), ip = sats.satellites [slot].ip, owner = sats.Comp ( slot )->companyname;
	int const share = game->GetWorld ()->GetCompany ( owner.c_str () )->GetSharePrice ();
	sats.BringDown ( slot );
	bool const news = InNews ( SatelliteTexts::BurnHeadline ( name ) );
	printf ( "Driver: check satellite burn %s: %s;%ld days;%s;%s;%s\n", which, !Me ()->IsConnected () && Page ( true ) == "Loss of signal" ? "line cut" : "line open",
			 ( sats.satellites [slot].launch - Now () ) / 86400, news ? "in the news" : "no news", game->GetWorld ()->GetCompany ( owner.c_str () )->GetSharePrice () < share ? "share falls" : "share stays",
			 !sats.Comp ( slot ) && !game->GetWorld ()->GetVLocation ( ip.c_str () ) && !game->GetWorld ()->GetComputer ( name.c_str () ) ? "gone from the map" : "still there" );

}

static void ControlSteps ( std::string const &step )
{

	Satellites &sats = TheSatellites ();
	std::string const name = step.substr ( 0, step.find ( ':' ) ), value = step.find ( ':' ) == std::string::npos ? "" : step.substr ( step.find ( ':' ) + 1 );
	static int const SLOTS [] = { 0, 4, 6, 7, 8 };

	if ( name == "tabs" ) {
		static char const *const KINDS [] = { "relay", "weather", "communication", "spy", "lantern" };
		for ( int i = 0; i < 5; ++i ) {
			Enter ( SLOTS [i] );
			std::string text;
			for ( int j = 0; j < 7; ++j ) {
				char tab [32];
				UplinkSnprintf ( tab, sizeof ( tab ), "satellite_tab %d", j );
				if ( EclGetButton ( tab ) ) text += std::string ( " " ) + EclGetButton ( tab )->caption;
			}
			printf ( "Driver: check satellite tabs %s:%s\n", KINDS [i], text.c_str () );
		}
	}
	else if ( name == "key" ) {
		Enter ( 6 );
		std::string const nokey = Opened ( 6 );
		Computer *home = sats.KeyPlace ( 6 );
		Data const *there = KeyFile ( home->databank, sats.Name ( 6 ) );
		int const size = there ? (int) there->size : 0, level = there ? there->encrypted : 0;
		bool const internal = home->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE && strcmp ( home->companyname, sats.Comp ( 6 )->companyname ) == 0;
		Data *copy = TakeKey ( 6 );
		copy->SetEncryption ( level );
		sats.UseKey ( 6, copy );
		std::string const locked = Opened ( 6 );
		copy->SetEncryption ( 0 );
		sats.UseKey ( 6, copy );
		std::string const with = Opened ( 6 );
		Leave ();
		SetClock ( sats.satellites [6].keyuntil + 5 );
		sats.nextcheck = 0;
		sats.Update ();
		Enter ( 6 );
		sats.UseKey ( 6, copy );
		printf ( "Driver: check satellite key %s;%d GB;level %d;%s;%s;%s;%s\n", internal ? "on the internal server" : "elsewhere", size, level, nokey.c_str (), locked.c_str (), with.c_str (), Opened ( 6 ).c_str () );
	}
	else if ( name == "picture" ) {

		// A place that it sees for the whole pass

		int place = -1;
		Chosen chosen;
		for ( int i = 0; i < 400 && place == -1; ++i ) {
			chosen = Enter ( 6 );
			SetClock ( ( chosen.pass.start + chosen.pass.end ) / 2 - 90 );
			for ( size_t j = 0; j < sats.places.size (); ++j )
				if ( Orbits::Distance ( sats.PlaceSpot ( (int) j, Now () ), sats.Position ( 6, Now () + 90 ) ) < 40 ) place = (int) j;
		}
		sats.Update ();
		SelectKey ( 6 );
		Orbits::Spot const spot = sats.PlaceSpot ( place, Now () );
		sats.Aim ( 6, spot.x, spot.y );
		int const first = sats.PictureLines ( 6 ), before = PicturesIn ( Files () );
		sats.TakePicture ( 6 );
		int seconds = 0;
		for ( ; seconds < 10; ++seconds ) Wait ( 1 );
		int const half = sats.PictureLines ( 6 );
		Leave ();
		Wait ( 2 );
		bool const stays = half > 0 && sats.PictureLines ( 6 ) == half;
		OpenTo ( chosen );
		SelectKey ( 6 );
		sats.Aim ( 6, spot.x + 1, spot.y );
		sats.TakePicture ( 6 );
		Wait ( 1 );
		bool const goeson = sats.PictureLines ( 6 ) >= half;
		RoomFor ( 2 );
		for ( ; seconds < 120 && PicturesIn ( Files () ) == before; ++seconds ) Wait ( 1 );
		Data const *file = NewestPicture ();
		printf ( "Driver: check satellite picture %d lines;%s;%s;%d;%d GB;%s\n", first, stays ? "part stays" : "part is gone", goeson ? "goes on" : "begins again", seconds, file ? (int) file->size : 0,
				 file && Pictures::Shows ( file, spot.x, spot.y ) && Pictures::Subject ( file ) == sats.places [place].kind + 1 && !Pictures::Shows ( file, spot.x + 30, spot.y ) ? "shows the place" : "shows something else" );
	}
	else if ( name == "full" ) {
		Enter ( 6 );
		SelectKey ( 6 );
		SetClock ( Now () + 60 );
		Data *filler = new Data ();
		filler->SetTitle ( "filler" );
		filler->SetDetails ( DATATYPE_DATA, 1 );
		Fill ( Files (), filler );
		sats.satellites [6].shot = 0;
		Orbits::Spot const spot = sats.Position ( 6, Now () + 20 );
		int const before = PicturesIn ( Files () );
		sats.Aim ( 6, spot.x, spot.y );
		sats.TakePicture ( 6 );
		for ( int i = 0; i < 100 && sats.shooting; ++i ) Wait ( 1 );
		std::string const says = sats.camerasays;
		bool const stays = sats.PictureLines ( 6 ) == Pictures::LINES && PicturesIn ( Files () ) == before;
		RoomFor ( 2 );
		sats.TakePicture ( 6 );
		Wait ( 2 );
		printf ( "Driver: check satellite full %s;%s;%s\n", says.c_str (), stays ? "part stays" : "part is gone", PicturesIn ( Files () ) == before + 1 ? "then it is there" : "never there" );
	}
	else if ( name == "viewer" ) {
		Data *file = NewestPicture ();
		FileViewer *viewer = Viewer ( file );
		std::string text = viewer->picture.empty () ? "nothing" : "picture";
		file->SetEncryption ( 3 );
		viewer->Tick ( 1 );
		text += viewer->picture.empty () ? ", nothing" : ", picture";
		file->SetEncryption ( 0 );
		viewer->Tick ( 1 );
		text += viewer->picture.empty () ? ", nothing" : ", picture";
		Data *memo = new Data ();
		memo->SetTitle ( "aa-data-77" );
		memo->SetDetails ( DATATYPE_DATA, 1 );
		RoomFor ( 1 );
		Files ().insert ( memo );
		Viewer ( memo );
		printf ( "Driver: check satellite viewer %s, %s\n", text.c_str (), viewer->picture.empty () && viewer->shown.size () > 20 ? "text" : "no text" );
	}
	else if ( name == "detail" ) {
		std::string const one = Pictures::Contents ( 290, 90, 1, Pictures::SHIP, 290, 90 ), two = Pictures::Contents ( 290, 90, 2, Pictures::SHIP, 290, 90 );
		int w1, h1, w2, h2;
		unsigned char const *pixels = Pictures::Pixels ( one.c_str (), w1, h1 );
		std::vector <unsigned char> const few ( pixels, pixels + w1 * h1 );
		pixels = Pictures::Pixels ( two.c_str (), w2, h2 );
		int different = 0;
		for ( int y = 0; y < h2; ++y ) for ( int x = 0; x < w2; ++x ) if ( abs ( pixels [y * w2 + x] - few [y / 2 * w1 + x / 2] ) > 60 ) ++different;
		printf ( "Driver: check satellite detail %d %d %d\n", w1 * h1, w2 * h2, different );
	}
	else if ( name == "power" ) {
		Chosen const chosen = Enter ( 6 );
		SelectKey ( 6 );
		float const normal = sats.Speed ();
		sats.SetPower ( 6, Satellites::POWER_LINK );
		float const link = sats.Speed ();
		Orbits::Spot const spot = sats.Position ( 6, Now () + 20 );
		sats.Aim ( 6, spot.x, spot.y );
		std::string const off = sats.TakePicture ( 6 );
		sats.SetPower ( 6, Satellites::POWER_CAMERA );
		float const slow = sats.Speed ();
		sats.budget = slow;
		float const pictures = sats.Take ( true );
		SetClock ( chosen.pass.end + 1 );
		int const after = sats.Power ( 6 );
		printf ( "Driver: check satellite power x%.2f;%s;x%.2f;x%.2f;%s\n", link / normal, off.c_str (), slow / normal, pictures / normal, after == Satellites::POWER_NORMAL ? "normal" : "stays" );
		sats.Update ();
	}
	else if ( name == "signal" ) {

		// Over a secret one

		int place = -1, slot = 0;
		for ( size_t i = 0; i < sats.places.size (); ++i ) if ( !sats.places [i].known ) place = (int) i;
		Chosen chosen;
		for ( int i = 0; i < 400; ++i ) {
			chosen = Enter ( slot = i % 4 );
			SetClock ( ( chosen.pass.start + chosen.pass.end ) / 2 );
			sats.Update ();
			if ( sats.InReach ( slot, sats.PlaceSpot ( place, Now () ), 60 ) && Me ()->IsConnected () ) break;
		}
		Inside ()->Show ( Satellites::TRANSPONDER );
		char button [32];
		UplinkSnprintf ( button, sizeof ( button ), "satellite_place %d", place );
		std::string const before = EclGetButton ( button ) && strstr ( EclGetButton ( "satellite_text" )->caption, "signal without a name" ) ? "signal without a name" : "nothing";
		SatelliteScreenInterface::PlaceClick ( EclGetButton ( button ) );
		VLocation const *vl = game->GetWorld ()->GetVLocation ( sats.places [place].ip.c_str () );
		printf ( "Driver: check satellite signal %s, then %s, %s\n", before.c_str (), sats.LinePlace () == place && sats.PlaceName ( place ) == vl->computer ? "its name" : "no name", vl->displayed ? "on the map" : "not on the map" );
		Leave ();
	}
	else if ( name == "shift" ) {
		Chosen const chosen = Enter ( 0 );
		SelectKey ( 0 );
		Orbits::Spot const here = sats.ReceiverSpot ( chosen.station );
		Orbits::Pass two [2], five [2];
		Orbits::NextPass ( sats.satellites [0].orbit, here, here, SATELLITE_RADIUS, SATELLITE_LEAST_PASS, Now () + 2 * 86400, Now () + 4 * 86400, two [0] );
		Orbits::NextPass ( sats.satellites [0].orbit, here, here, SATELLITE_RADIUS, SATELLITE_LEAST_PASS, Now () + 5 * 86400, Now () + 8 * 86400, five [0] );
		sats.RentPass ( chosen.station, 0, two [0].start + 30 );
		long const rent = sats.rents.back ().start;
		sats.ChangeOrbit ( 0, 20 );
		Orbits::NextPass ( sats.satellites [0].orbit, here, here, SATELLITE_RADIUS, SATELLITE_LEAST_PASS, two [0].start + 600, two [0].start + 86400, two [1] );
		Orbits::NextPass ( sats.satellites [0].orbit, here, here, SATELLITE_RADIUS, SATELLITE_LEAST_PASS, five [0].start + 5, five [0].start + 86400, five [1] );
		printf ( "Driver: check satellite shift %ld %ld %ld\n", two [1].start - two [0].start, five [1].start - five [0].start, sats.rents.back ().start - rent );
	}
	else if ( name == "twice" ) printf ( "Driver: check satellite twice %s\n", sats.ChangeOrbit ( 0, -5 ).c_str () );
	else if ( name == "burn" ) {
		CheckBurn ( 1, "first" );
		std::string const second = sats.Name ( 2 ), secondip = sats.satellites [2].ip;
		CheckBurn ( 2, "second" );
		long const day = sats.satellites [2].launch;
		SetClock ( day - 60 );
		sats.Update ();
		bool const early = sats.Comp ( 2 ) != NULL;
		SetClock ( day + 1 );
		sats.Update ();
		Computer const *comp = sats.Comp ( 2 );
		printf ( "Driver: check satellite burn new one: %s;%s;%s;%s\n", comp && second != comp->name ? "another name" : "same name", comp && secondip != comp->ip ? "another address" : "same address",
				 comp && comp->TYPE == COMPUTER_TYPE_SATELLITE && comp->GetComputerScreen ( 1 ) && sats.satellites [2].key ? "same kind" : "another kind", early ? "before its day" : "not before its day" );
	}
	else if ( name == "names" ) {
		int same = 0;
		for ( int i = 0; i < 300; ++i ) {
			std::string const before = sats.Name ( 2 );
			UplinkAssert ( sats.BringDown ( 2 ) );
			sats.satellites [2].launch = Now ();
			sats.Update ();
			same += !sats.Comp ( 2 ) || sats.Name ( 2 ) == before;
		}
		printf ( "Driver: check satellite names %d of 300 the same\n", same );
	}
	else if ( name == "secret" ) printf ( "Driver: check satellite secret lantern %s, numbers %s\n", sats.BringDown ( 8 ) ? "yes" : "no", sats.BringDown ( 9 ) ? "yes" : "no" );
	else if ( name == "noticed" ) {
		Enter ( 6 );
		SelectKey ( 6 );
		Orbits::Spot const spot = sats.Position ( 6, Now () );
		sats.Aim ( 6, spot.x, spot.y );
		sats.ChangeOrbit ( 6, 20 );
		sats.SetPower ( 6, Satellites::POWER_LINK );
		Leave ();
		SetClock ( Now () + 7200 );
		sats.Update ();
		sats.satellites [6].power = Satellites::POWER_LINK;
		sats.satellites [6].poweruntil = Now () + 1000;
		double const before = Orbits::Delay ( sats.satellites [6].orbit, Now () );
		NoticedOne ( sats.Comp ( 6 ) );
		double const at = Orbits::Delay ( sats.satellites [6].orbit, Now () ), half = Orbits::Delay ( sats.satellites [6].orbit, Now () + 1800 ), after = Orbits::Delay ( sats.satellites [6].orbit, Now () + 3600 );
		printf ( "Driver: check satellite noticed %s;%s;%s;%s;%s\n", before == 1200 && at == 1200 && half == 600 && after == 0 ? "orbit back in an hour" : "orbit is wrong", sats.satellites [6].aimuntil == 0 ? "camera back" : "camera stays",
				 sats.Power ( 6 ) == Satellites::POWER_NORMAL ? "power back" : "power stays", sats.KeyAccepted ( 6 ) ? "old key still works" : "old key is worth nothing",
				 KeyFile ( sats.KeyPlace ( 6 )->databank, sats.Name ( 6 ) ) ? "new key on the server" : "no new key" );
	}
	else if ( name == "lostkey" ) {
		sats.RemoveKeys ( 6 );
		bool const gone = !KeyFile ( sats.KeyPlace ( 6 )->databank, sats.Name ( 6 ) );
		SetClock ( Now () + 86400 );
		sats.Update ();
		printf ( "Driver: check satellite lostkey %s\n", gone && KeyFile ( sats.KeyPlace ( 6 )->databank, sats.Name ( 6 ) ) ? "another one is there a day later" : "it is gone" );
	}
	else if ( name == "forgotten" ) {								// Nobody was there for 40 days, and the companies get other files
		Date old;
		old.SetDate ( &(game->GetWorld ()->date) );
		old.AdvanceDay ( -60 );
		DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i ) if ( all->valid (i) ) all->get (i)->databank.lastused.SetDate ( &old );
		delete all;
		int files = 0, others = 0, missing = 0;
		std::vector <int> before;
		for ( int i = 0; i < (int) sats.satellites.size (); ++i ) before.push_back ( sats.satellites [i].key );
		for ( int i = 0; i < (int) sats.satellites.size (); ++i )
			if ( sats.Comp ( i ) && before [i] && !KeyFile ( sats.KeyPlace ( i )->databank, sats.Name ( i ) ) ) sats.NewKey ( i );
		for ( int i = 0; i < (int) sats.satellites.size (); ++i ) before [i] = sats.satellites [i].key;
		all = game->GetWorld ()->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i ) if ( all->valid (i) ) all->get (i)->databank.lastused.SetDate ( &old );
		delete all;
		MissionGenerator::ExpireFiles ();
		for ( int i = 0; i < (int) sats.satellites.size (); ++i ) {
			if ( !sats.Comp ( i ) || !before [i] ) continue;
			++files;
			if ( sats.satellites [i].key != before [i] ) ++others;
			if ( !KeyFile ( sats.KeyPlace ( i )->databank, sats.Name ( i ) ) ) ++missing;
		}
		printf ( "Driver: check satellite forgotten %d keys, %d new, %d missing\n", files, others, missing );
	}
	else if ( name == "crowd" ) {
		DataBank &bank = sats.KeyPlace ( 6 )->databank;
		sats.RemoveKeys ( 6 );
		Data *filler = new Data ();
		filler->SetTitle ( "aa-data-1" );
		filler->SetDetails ( DATATYPE_DATA, 1 );
		Fill ( bank, filler );
		size_t const files = bank.NumDataFiles ();
		sats.NewKey ( 6 );
		printf ( "Driver: check satellite crowd %s, %s\n", KeyFile ( bank, sats.Name ( 6 ) ) ? "key is there" : "no key", bank.NumDataFiles () == files + 1 ? "no file is lost" : "files are lost" );
	}
	else if ( name == "show" ) {
		if ( value != "viewer" ) {
			int const control = value == "transponder" ? Satellites::TRANSPONDER : value == "camera" ? Satellites::CAMERA : value == "orbit" ? Satellites::ORBIT : Satellites::POWER;
			if ( value == "transponder" ) {
				for ( int i = 0; i < 400; ++i ) {
					Chosen const chosen = Enter ( 6 );
					SetClock ( ( chosen.pass.start + chosen.pass.end ) / 2 - 60 );
					sats.Update ();
					int reached = 0;
					for ( size_t j = 0; j < sats.places.size (); ++j ) if ( sats.InReach ( 6, sats.PlaceSpot ( (int) j, Now () ), 60 ) ) ++reached;
					if ( reached >= 2 && Me ()->IsConnected () ) break;
				}
				for ( int i = 0; i < 50; ++i ) game->GetWorld ()->scheduler.Update ();
				SelectKey ( 6 );
				RoomFor ( 4 );
			}
			if ( Inside () ) Inside ()->Show ( control );
			if ( value == "camera" )
				for ( size_t j = 0; j < sats.places.size (); ++j )
					if ( sats.InReach ( 6, sats.PlaceSpot ( (int) j, Now () ), 60 ) ) {
						Orbits::Spot const spot = sats.PlaceSpot ( (int) j, Now () );
						sats.Aim ( 6, spot.x, spot.y );
						sats.TakePicture ( 6 );
						sats.satellites [6].shot = 1100;
						break;
					}
			printf ( "Driver: check satellite show %s %s\n", value.c_str (), Inside () && Inside ()->control == control && EclGetButton ( "satellite_panel" ) ? "visible" : "not visible" );
		}
		else {
			Orbits::Spot const spot ( 268, 102 );
			Data *file = new Data ();
			file->SetTitle ( "picture_TEST" );
			file->SetDetails ( DATATYPE_DATA, 2 );
			file->SetContents ( Pictures::Contents ( spot.x, spot.y, 2, Pictures::PLATFORM, spot.x + 2, spot.y ).c_str () );
			RoomFor ( 2 );
			Files ().insert ( file );
			Viewer ( file )->MoveTo ( 600, 200, 0 );
			printf ( "Driver: check satellite show viewer %s\n", Viewer ( NULL )->picture.empty () ? "not visible" : "visible" );
		}
	}

}

// ============================================================================
// Copying

static char const *const BUTTON = "fileserverscreen_check";
static char const *const OWNBUTTON = "memory_check";

static Data *NewFile ( char const *title, int size )
{

	Data *file = new Data ();
	file->SetTitle ( title );
	file->SetDetails ( DATATYPE_DATA, size );
	return file;

}

static UplinkTask *NewTool ( char const *tool, float version )
{

	if ( SvbGetTask ( tool ) ) SvbRemoveTask ( SvbGetTask ( tool ) );
	UplinkTask *task = strcmp ( tool, "File_Copier" ) == 0 ? (UplinkTask *) new FileCopier () : strcmp ( tool, "Magpie" ) == 0 ? (UplinkTask *) new Magpie () : (UplinkTask *) new FileCatalogue ();
	SvbRegisterTask ( tool, task );
	task->SetVersion ( version );
	if ( !EclGetButton ( BUTTON ) ) EclRegisterButton ( 10, 10, 10, 10, "", "", BUTTON );
	if ( !EclGetButton ( OWNBUTTON ) ) EclRegisterButton ( 10, 10, 10, 10, "", "", OWNBUTTON );
	return task;

}

// Begins with everything in this memory, as a click on the page does

static UplinkTask *Begin ( char const *tool, float version, DataBank &from, Data *file )
{

	UplinkTask *task = NewTool ( tool, version );
	if ( strcmp ( tool, "File_Catalogue" ) == 0 ) {
		FileCatalogue *catalogue = (FileCatalogue *) task;
		Take ( "File_Copier", 1 );
		Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->freeram += 20;
		for ( size_t i = 0; i < from.GetDataSize (); ++i ) if ( from.GetDataFile (i) && ( !file || from.GetDataFile (i) == file ) ) catalogue->AddItem ( from.GetDataFile (i)->title );
		catalogue->source = &from;
		catalogue->remote = &from != &Files ();
		DataBank &to = catalogue->remote ? Files () : Me ()->GetRemoteHost ()->GetComputer ()->databank;
		catalogue->SetTarget ( &to, BUTTON, (int) to.GetSize () - 1 );
	}
	else task->SetTarget ( &from, &from == &Files () ? OWNBUTTON : BUTTON, file ? (int) file->position : 0 );
	return task;

}

static int CountOf ( DataBank &bank, char const *title )
{

	int count = 0;
	for ( size_t i = 0; i < bank.GetDataSize (); ++i ) if ( bank.GetDataFile (i) && strncmp ( bank.GetDataFile (i)->title, title, strlen ( title ) ) == 0 ) ++count;
	return count;

}

static void CopyTicks ()
{

	static char const *const TOOLS [] = { "File_Copier", "File_Copier", "File_Copier", "File_Catalogue", "Magpie" };
	Computer *comp = OpenServer ();
	Empty ( comp );
	comp->databank.insert ( NewFile ( "aa-data-61", 6 ) );
	comp->databank.insert ( NewFile ( "aa-data-62", 3 ) );
	Route ( comp, 3 );
	RoomFor ( 100 );
	std::ostringstream text;
	for ( int i = 0; i < 5; ++i ) {
		for ( size_t j = Files ().GetDataSize (); j-- > 0; ) if ( Files ().GetDataFile (j) && strncmp ( Files ().GetDataFile (j)->title, "aa-data-6", 9 ) == 0 ) Files ().RemoveDataFile (j);
		UplinkTask *task = Begin ( TOOLS [i], i < 3 ? i + 1.0f : 1.0f, comp->databank, i < 3 ? comp->databank.get ( "aa-data-61" ) : NULL );
		int ticks = 0;
		for ( ; ticks < 100000; ++ticks ) {
			if ( i == 0 && ( (FileCopier *) task )->GetState () == FILECOPIER_WAITINGFORTARGET ) break;
			if ( CountOf ( Files (), "aa-data-6" ) == ( i < 3 ? 1 : 2 ) ) break;
			task->Tick ( i == 3 ? 1 + ticks * 7 % 5 : 1 );							// As in 1.3 it never ends when all are the same
		}
		text << ( i ? " " : "" ) << ticks;
	}
	Leave ();
	printf ( "Driver: check satellite ticks %s, bandwidth %d\n", text.str ().c_str (), (int) Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->GetBandwidth () );

}

static bool ByStart ( Orbits::Pass const &a, Orbits::Pass const &b )
{

	return a.start < b.start;

}

static Chosen AtPlace ()								// With the line to a place, for some minutes
{

	Satellites &sats = TheSatellites ();
	if ( Me ()->IsConnected () ) Leave ();
	sats.Unlock ();
	sats.rents.clear ();
	Chosen chosen;
	do chosen = Visit ( true, 3 ); while ( chosen.pass.Length () < 300 );
	sats.Update ();
	sats.OpenLink ( sats.places [chosen.place].ip.c_str () );
	return chosen;

}

static UplinkTask *Ticked ( UplinkTask *task )
{

	for ( int i = 0; i < 4; ++i ) task->Tick ( 10 );
	return task;

}

static void CopyLoop ( UplinkTask *task, int seconds, char const *title, int wanted, DataBank &to, double &carried, int &took )
{

	for ( took = 0; took < seconds && CountOf ( to, title ) < wanted; ++took ) {
		SetClock ( Now () + 1 );
		TheSatellites ().Update ();
		carried += TheSatellites ().budget;
		Ticked ( task );
	}

}

static void CopySteps ( std::string const &step )
{

	Satellites &sats = TheSatellites ();
	std::string const name = step.substr ( 0, step.find ( ':' ) ), tool = step.find ( ':' ) == std::string::npos ? "" : step.substr ( step.find ( ':' ) + 1 );
	char const *const TITLE = "aa-data-7";

	if ( step == "ticks" ) CopyTicks ();
	else if ( name == "speed" ) {

		// All passes of a place in three days, from the station that it lies next to

		int place = 0, station = 0;
		for ( int i = 0; i < NUM_STATIONS; ++i ) if ( Orbits::Distance ( sats.PlaceSpot ( place, START ), sats.ReceiverSpot ( i ) ) < Orbits::Distance ( sats.PlaceSpot ( place, START ), sats.ReceiverSpot ( station ) ) ) station = i;
		Orbits::Spot const here = sats.ReceiverSpot ( station ), there = sats.PlaceSpot ( place, Now () );
		std::vector <Orbits::Pass> passes;
		for ( int slot = 0; Satellites::Listed ( slot ); ++slot ) {
			std::vector <Orbits::Pass> const some = sats.Passes ( slot, here, there, Satellites::HoldOf ( 1 ), SATELLITE_LEAST_PASS, Now () + 500, Now () + 3 * 86400 );
			passes.insert ( passes.end (), some.begin (), some.end () );
		}
		std::sort ( passes.begin (), passes.end (), ByStart );
		std::vector <int> seconds [3];
		for ( size_t i = 0; i < passes.size (); ++i )
			for ( int level = 0; level < 3; ++level ) {
				double got = 0;
				for ( long second = passes [i].start; second < passes [i].end; ++second ) got += Satellites::SpeedFor ( here, there, sats.Position ( passes [i].slot, second ), Satellites::HoldOf ( 1 ), level );
				seconds [level].push_back ( (int) ( 6000 * passes [i].Length () / got ) );				// At the mean speed of the pass
			}
		for ( int level = 0; level < 3; ++level ) std::sort ( seconds [level].begin (), seconds [level].end () );
		Orbits::Spot const a ( 200, 100 ), b ( 240, 100 );
		printf ( "Driver: check satellite speed %d %d %d %d %d\n", seconds [0] [passes.size () / 2], seconds [1] [passes.size () / 2], seconds [2] [passes.size () / 2], (int) ( Satellites::SpeedFor ( a, b, Orbits::Spot ( 220, 100 ), 60, 0 ) + 0.5f ),
				 (int) ( Satellites::SpeedFor ( a, b, Orbits::Spot ( 180, 100 ), 60, 0 ) + 0.5f ) );
	}
	else if ( name == "booster" ) {
		AtPlace ();
		float const plain = sats.Speed ();
		float with [3];
		for ( int i = 0; i < 3; ++i ) {
			if ( SvbGetTask ( "Link_Booster" ) ) SvbRemoveTask ( SvbGetTask ( "Link_Booster" ) );
			game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Link_Booster", i + 1.0f );
			with [i] = sats.Speed ();
		}
		SvbRemoveTask ( SvbGetTask ( "Link_Booster" ) );
		printf ( "Driver: check satellite booster x%.2f x%.2f x%.2f, closed x%.2f\n", with [0] / plain, with [1] / plain, with [2] / plain, sats.Speed () / plain );
	}
	else if ( name == "two" ) {
		Chosen const chosen = AtPlace ();
		DataBank &from = Of ( sats.places [chosen.place].ip )->databank;
		from.setSize ( from.GetSize () + 20 );
		from.insert ( NewFile ( "aa-data-71", 6 ) );
		from.insert ( NewFile ( "aa-data-72", 6 ) );
		RoomFor ( 20 );
		UplinkTask *one = Begin ( "File_Copier", 3, from, from.get ( "aa-data-71" ) );
		FileCopier *two = new FileCopier ();
		int const pid = SvbRegisterTask ( "File_Copier", two );
		two->SetVersion ( 3 );
		two->SetTarget ( &from, BUTTON, (int) from.get ( "aa-data-72" )->position );
		double carried = 0;
		for ( int i = 0; i < 280 && CountOf ( Files (), TITLE ) < 2; ++i ) {
			SetClock ( Now () + 1 );
			sats.Update ();
			carried += sats.budget;
			Ticked ( i % 2 ? one : two );
			Ticked ( i % 2 ? two : one );
		}
		printf ( "Driver: check satellite two %d %d\n", CountOf ( Files (), TITLE ), (int) carried );
		SvbRemoveTask ( pid );
		Leave ();
	}
	else if ( name == "clock" ) {
		Chosen const chosen = AtPlace ();
		long const begin = ( chosen.pass.start + chosen.pass.end ) / 2 - 50;
		double carried [2] = { 0, 0 };
		for ( int fast = 0; fast < 2; ++fast ) {
			SetClock ( begin );
			sats.Update ();
			for ( int i = 0; i < 100; i += fast ? 5 : 1 ) {
				SetClock ( Now () + ( fast ? 5 : 1 ) );
				sats.Update ();
				carried [fast] += sats.budget;
			}
		}
		SetClock ( Now () + 3600 );
		sats.Update ();
		printf ( "Driver: check satellite clock %d %d %d\n", (int) carried [0], (int) carried [1], (int) sats.budget );
	}
	else if ( name == "part" || name == "full" ) {
		Chosen const chosen = AtPlace ();
		Computer *comp = Of ( sats.places [chosen.place].ip );
		comp->databank.Format ();
		comp->databank.insert ( NewFile ( TITLE, 6 ) );
		sats.parts.clear ();
		for ( size_t i = Files ().GetDataSize (); i-- > 0; ) if ( Files ().GetDataFile (i) && strncmp ( Files ().GetDataFile (i)->title, TITLE, strlen ( TITLE ) ) == 0 ) Files ().RemoveDataFile (i);
		double carried = 0;
		int took;
		if ( name == "part" ) {
			RoomFor ( 6 );
			CopyLoop ( Begin ( tool.c_str (), 3, comp->databank, NULL ), 25, TITLE, 1, Files (), carried, took );
			int const first = sats.parts.empty () ? 0 : (int) ( sats.parts [0].mq / 60 );
			if ( SvbGetTask ( tool.c_str () ) ) SvbRemoveTask ( SvbGetTask ( tool.c_str () ) );
			Leave ();
			OpenTo ( chosen );
			sats.OpenLink ( comp->ip );
			UplinkTask *task = Begin ( tool.c_str (), 3, comp->databank, NULL );
			Ticked ( task );
			int const second = sats.parts.empty () ? 0 : (int) ( sats.parts [0].mq / 60 );
			CopyLoop ( task, 250, TITLE, 1, Files (), carried, took );
			printf ( "Driver: check satellite part %s: %d %d %d %d\n", tool.c_str (), first, second, (int) carried, CountOf ( Files (), TITLE ) );
		}
		else {
			Data *filler = NewFile ( "filler", 1 );
			Fill ( Files (), filler );
			CopyLoop ( Begin ( tool.c_str (), 3, comp->databank, NULL ), 250, TITLE, 1, Files (), carried, took );
			bool const stays = sats.parts.size () == 1 && sats.parts [0].mq >= 6000 && CountOf ( Files (), TITLE ) == 0;
			RoomFor ( 6 );
			CopyLoop ( Begin ( tool.c_str (), 3, comp->databank, NULL ), 250, TITLE, 1, Files (), carried, took );
			printf ( "Driver: check satellite full %s: %s, then %s\n", tool.c_str (), stays ? "part stays" : "part is gone", took <= 2 ? "at once" : "from the beginning" );
		}
		if ( SvbGetTask ( tool.c_str () ) ) SvbRemoveTask ( SvbGetTask ( tool.c_str () ) );
		Leave ();
	}
	else if ( name == "up" ) {
		int seconds [2];
		for ( int i = 0; i < 2; ++i ) {
			char const *const title = i ? "aa-data-92" : "aa-data-91";
			RoomFor ( 4 );
			Files ().insert ( NewFile ( title, 3 ) );
			UplinkTask *task = NULL;
			if ( i == 0 ) {
				task = Begin ( "File_Copier", 3, Files (), Files ().get ( title ) );
				for ( int j = 0; j < 500 && ( (FileCopier *) task )->GetState () != FILECOPIER_WAITINGFORTARGET; ++j ) task->Tick ( 10 );
			}
			Chosen const chosen = AtPlace ();
			Computer *comp = Of ( sats.places [chosen.place].ip );
			comp->databank.Format ();
			comp->security.RemoveAllSystems ();
			if ( i == 0 )	task->SetTarget ( &comp->databank, BUTTON, 0 );
			else			task = Begin ( "File_Catalogue", 1, Files (), Files ().get ( title ) );
			double carried = 0;
			CopyLoop ( task, 200, title, 1, comp->databank, carried, seconds [i] );
			if ( CountOf ( comp->databank, title ) != 1 ) seconds [i] = -1;
			Leave ();
		}
		printf ( "Driver: check satellite up %d %d\n", seconds [0], seconds [1] );
	}
	else if ( name == "loaded" ) {
		AtPlace ();
		sats.parts.clear ();
		float done;
		Data *file = NewFile ( "aa-data-95", 5 );
		sats.budget = 1234;
		sats.Receive ( file, true, done );
		file->Deleteme ( true );
		DataFormat data;
		sats.Save ( &data );
		Satellites other;
		other.Load ( &data );
		bool const same = other.parts.size () == 1 && other.parts [0].title == "aa-data-95" && other.parts [0].mq == 1234 && other.parts [0].up && other.parts [0].until == sats.parts [0].until && other.parts [0].ip == sats.parts [0].ip &&
						  other.satellites [3].key == sats.satellites [3].key && other.places.size () == NUM_PLACES;
		printf ( "Driver: check satellite loaded %s\n", same ? "the same parts" : "other parts" );
	}
	else if ( name == "old" ) {
		Leave ();
		SetClock ( Now () + 6 * 86400 );
		sats.Update ();
		bool const there = sats.parts.size () == 1;
		SetClock ( Now () + 2 * 86400 );
		sats.Update ();
		printf ( "Driver: check satellite old 6 days: %s, 8 days: %s\n", there ? "there" : "gone", sats.parts.empty () ? "gone" : "there" );
	}
	else if ( name == "most" ) {
		AtPlace ();
		for ( int i = 0; i < 60; ++i ) {
			char title [32];
			UplinkSnprintf ( title, sizeof ( title ), "aa-data-%d", 100 + i );
			Data *file = NewFile ( title, 5 );
			float done;
			sats.Receive ( file, false, done );
			file->Deleteme ( true );
		}
		printf ( "Driver: check satellite most %d\n", (int) sats.parts.size () );
		Leave ();
	}

}

// ============================================================================
// The dish of the player

static Gateway *Box ()
{

	return Me ()->GetGateway ( GATEWAYSTATUS_PURCHASES );

}

static HWSalesScreenInterface *Shop ( char const *item )			// With this one selected
{

	Computer *comp = Of ( IP_UPLINKINTERNALSERVICES );
	bool const labs = strcmp ( item, PHASED_ARRAY ) == 0;
	if ( labs ) comp = Of ( "216.215.44.130" );
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	Route ( comp, 1 );
	remote->SetSecurity ( "admin", 1 );
	for ( size_t i = 0; i < comp->screens.size (); ++i )
		if ( comp->screens.valid (i) && comp->screens.get (i)->GetOBJECTID () == OID_GENERICSCREEN && ( (GenericScreen *) comp->screens.get (i) )->SCREEN_TYPE == SCREEN_HWSALESSCREEN ) remote->RunScreen ( (int) i, comp );
	HWSalesScreenInterface *shop = (HWSalesScreenInterface *) remote->GetInterfaceScreen ();
	if ( !labs ) {
		shop->RemoveMenu ();
		shop->SetHWType ( GATEWAYUPGRADETYPE_UPGRADE );
		shop->CreateSalesMenu ( shop->GetComputerScreen () );
	}
	for ( size_t i = 0; i < shop->items.size (); ++i ) if ( strcmp ( shop->items.get (i)->title, item ) == 0 ) HWSalesScreenInterface::currentselect = (int) i;
	return shop;

}

static int CityRows ()
{

	int count = 0;
	for ( int i = 0; i < 40; ++i ) {
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "dish_city %d", i );
		if ( EclGetButton ( name ) ) ++count;
	}
	return count;

}

static void ClickCity ( int city )
{

	char name [32];
	UplinkSnprintf ( name, sizeof ( name ), "dish_city %d", city );
	DishCities::RowClick ( EclGetButton ( name ) );

}

static void Later ( long seconds )
{

	SetClock ( Now () + seconds );
	for ( int i = 0; i < 200; ++i ) game->GetWorld ()->scheduler.Update ();
	TheSatellites ().Update ();

}

// A line from the dish, to a satellite or on to a place.  The dish is put where it works

static bool FromDish ( bool toplace, int device = 1 )
{

	Satellites &sats = TheSatellites ();
	if ( Me ()->IsConnected () ) Leave ();
	sats.Unlock ();
	sats.rents.clear ();
	if ( device == 1 && !Box ()->IsHWInstalled ( TRACKING_DISH ) ) Box ()->GiveHardware ( TRACKING_DISH );
	Chosen const chosen = Choose ( toplace, 3 );
	sats.dish = sats.ReceiverSpot ( chosen.station );
	sats.dishcity = "Test";
	sats.dishready = 0;
	SetClock ( chosen.pass.start + 20 );
	sats.Update ();
	sats.Lock ( NUM_STATIONS, chosen.slot, 3 );
	Line ()->Reset ();
	Line ()->AddVLocation ( sats.satellites [chosen.slot].ip.c_str () );
	bool const open = Routes::Open ();
	return open && ( !toplace || sats.OpenLink ( sats.places [chosen.place].ip.c_str () ) );

}

static int TraceSeconds ( UplinkTask *helper )				// Until it has arrived, by the loop of the game
{

	Me ()->GetRemoteHost ()->GetComputer ()->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT );		// The police would take the gateway and end the game
	Line ()->BeginTrace ();
	int seconds = 0;
	for ( ; seconds < 400 && Me ()->IsConnected () && !Line ()->Traced (); ++seconds ) {
		if ( helper ) helper->Tick ( 1 );
		SetClock ( Now () + 1 );
		Me ()->Update ();
	}
	return seconds;

}

static void DishSteps ( std::string const &step )
{

	Satellites &sats = TheSatellites ();
	std::string const name = step.substr ( 0, step.find ( ':' ) ), value = step.find ( ':' ) == std::string::npos ? "" : step.substr ( step.find ( ':' ) + 1 );
	static int chosencity = 1;

	if ( name == "seenas" ) {
		bool const open = FromDish ( false );
		game->GetInterface ()->GetLocalInterface ()->GetHUD ()->Update ();
		printf ( "Driver: check satellite seenas %s, %s, %d places\n", open ? "open" : "closed", EclGetButton ( "hud_seenas" )->caption, Line ()->TraceSize () );
		Leave ();
		return;
	}
	if ( name == "noslot" || name == "buy" ) {
		Me ()->ChangeBalance ( 500000 - Me ()->GetBalance (), "Test" );
		Box ()->curgatewaydef->SetMaxUpgrades ( name == "buy" ? 1 : 0 );
		Shop ( TRACKING_DISH );
		int const before = Me ()->GetBalance ();
		HWSalesScreenInterface::AcceptClick ( NULL );
		if ( name == "noslot" ) {
			for ( int i = 0; i < 200; ++i ) { usleep ( 20000 ); EclUpdateAllAnimations (); }			// The text is being typed
			printf ( "Driver: check satellite noslot %s;%d cities;%d credits\n", EclGetButton ( "hwsales_details" )->caption, CityRows (), before - Me ()->GetBalance () );
			Leave ();
			return;
		}
		int const cities = CityRows (), paid = before - Me ()->GetBalance ();
		ClickCity ( chosencity );
		printf ( "Driver: check satellite buy %d cities;%d credits;%d credits;%s\n", cities, paid, before - Me ()->GetBalance (), sats.HasDish () || DishCities::Visible () ? "there at once" : "not there yet" );
		Leave ();
	}
	else if ( name == "installed" ) {
		Leave ();
		Later ( 2 * 86400 );
		std::vector <int> const receivers = sats.Receivers ();
		printf ( "Driver: check satellite installed level %d, stands in %s, %s\n", sats.DishLevel (), sats.ReceiverName ( NUM_STATIONS ) == Satellites::CityName ( chosencity ) ? "the city" : "another city",
				 std::find ( receivers.begin (), receivers.end (), NUM_STATIONS ) != receivers.end () ? "can be used" : "cannot be used" );
	}
	else if ( name == "cities" ) {
		sats.places [2].known = sats.places [3].known = true;
		Box ()->GiveHardware ( TRACKING_DISH );
		Shop ( TRACKING_DISH );
		HWSalesScreenInterface::AcceptClick ( NULL );
		Box ()->RemoveHardware ( TRACKING_DISH );
	}
	else if ( name == "route" ) {
		Orbits::Spot const where = sats.dish;
		std::string const city = sats.dishcity;
		bool const open = FromDish ( false );
		int const slot = sats.LineSlot ();
		Me ()->GetConnection ()->Disconnect ();
		Line ()->Reset ();
		Line ()->AddVLocation ( IP_INTERNIC );
		Line ()->AddVLocation ( sats.satellites [std::max ( 0, slot )].ip.c_str () );
		Routes::Open ();
		printf ( "Driver: check satellite route direct %s, with a hop: %s\n", open ? "open" : "closed", Page ( false ).c_str () );
		Line ()->Reset ();
		sats.Unlock ();
		sats.dish = where;
		sats.dishcity = city;
	}
	else if ( name == "move" ) {
		Shop ( TRACKING_DISH );
		HWSalesScreenInterface::AcceptClick ( NULL );
		bool const offered = CityRows () > 0;
		int const before = Me ()->GetBalance ();
		chosencity = 3;
		ClickCity ( chosencity );
		int const paid = before - Me ()->GetBalance ();
		if ( EclGetButton ( "msgbox_title" ) ) remove_msgbox ();
		Leave ();
		Later ( 86400 - 100 );
		bool const nothing = sats.DishLevel () == 0 && sats.HasDish ();
		Later ( 200 );
		printf ( "Driver: check satellite move %s;%d credits;%s;%s\n", offered ? "offered" : "not offered", paid, nothing ? "nothing for a day" : "at once",
				 sats.DishLevel () == 1 && sats.ReceiverName ( NUM_STATIONS ) == Satellites::CityName ( 3 ) ? "then it stands in the other city" : "then nothing" );
	}
	else if ( name == "array" ) {
		Me ()->ChangeBalance ( 500000 - Me ()->GetBalance (), "Test" );
		int const before = Me ()->GetBalance ();
		Shop ( PHASED_ARRAY );
		HWSalesScreenInterface::AcceptClick ( NULL );
		int const paid = before - Me ()->GetBalance ();
		Leave ();
		Later ( 2 * 86400 );
		printf ( "Driver: check satellite array %d credits;level %d;%s;%d device\n", paid, sats.DishLevel (), sats.ReceiverName ( NUM_STATIONS ) == Satellites::CityName ( 3 ) ? "same city" : "another city", (int) Box ()->GetNumUpgrades () );
	}
	else if ( name == "lost" ) {
		FromDish ( false, 2 );
		Box ()->RemoveHardware ( PHASED_ARRAY );
		sats.Update ();
		printf ( "Driver: check satellite lost %s;level %d\n", Me ()->IsConnected () ? "still open" : Page ( true ).c_str (), sats.DishLevel () );
	}
	else if ( name == "trace" ) {
		FromDish ( value == "place" );
		Line ()->BeginTrace ();
		int const shown = Me ()->TimeRemaining (), took = TraceSeconds ( NULL );
		printf ( "Driver: check satellite trace %s: %d %d\n", value.c_str (), took, shown );
		if ( Me ()->IsConnected () ) Leave ();
	}
	else if ( name == "scrambler" || name == "jammer" ) {
		FromDish ( false );
		char const *const tool = name == "jammer" ? "Trace_Jammer" : "Bearing_Scrambler";
		int const version = name == "jammer" ? 1 : atoi ( value.c_str () );
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( tool, (float) version );
		UplinkTask *task = (UplinkTask *) SvbGetTask ( tool );
		if ( name == "jammer" ) {
			Line ()->BeginTrace ();
			( (TraceJammer *) task )->Start ();
		}
		int const took = TraceSeconds ( task );
		SvbRemoveTask ( task );
		printf ( "Driver: check satellite %s %s%s%d\n", name.c_str (), value.c_str (), value.empty () ? "" : ": ", took );
		if ( Me ()->IsConnected () ) Leave ();
	}
	else if ( name == "late" ) {
		std::string text [2];
		for ( int i = 0; i < 2; ++i ) {
			FromDish ( false );
			Computer *comp = sats.Comp ( sats.LineSlot () );
			GiveLogin ( comp );
			std::string const before = ( (LogInRecord *) comp->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) )->getPassword ();
			Line ()->BeginTrace ();
			SetClock ( Now () + ( i ? 40 : 20 ) );
			Leave ();
			text [i] = before == ( (LogInRecord *) comp->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) )->getPassword () ? "kept" : "changed";
		}
		printf ( "Driver: check satellite late after 20 s: %s, after 40 s: %s\n", text [0].c_str (), text [1].c_str () );
	}
	else if ( name == "investigation" ) {
		std::vector <Computer *> visited;
		int const mails = Me ()->messages.size ();
		for ( int i = 0; i < 20; ++i ) {
			FromDish ( i % 2 == 1 );
			Computer *comp = Me ()->GetRemoteHost ()->GetComputer ();
			visited.push_back ( comp );
			visited.push_back ( sats.Comp ( sats.LineSlot () ) );
			if ( comp->logbank.logs.used () == 0 ) printf ( "Driver: check satellite investigation found no log\n" );
			sats.AddLog ( sats.LineSlot (), "Test" );
			Line ()->BeginTrace ();
			SetClock ( Now () + 10 );
			Leave ();
		}
		int suspicious = 0, address = 0;
		for ( size_t i = 0; i < visited.size (); ++i )
			for ( size_t j = 0; j < visited [i]->logbank.logs.size (); ++j ) {
				AccessLog const *log = visited [i]->logbank.logs.valid (j) ? visited [i]->logbank.logs.get (j) : NULL;
				if ( !log ) continue;
				if ( log->SUSPICIOUS ) ++suspicious;
				if ( strcmp ( log->fromip, "unknown" ) != 0 || strcmp ( log->fromname, "PLAYER" ) == 0 ) ++address;
			}
		for ( int day = 0; day < 30; ++day ) {
			SetClock ( Now () + 86400 );
			for ( size_t i = 0; i < visited.size (); ++i ) visited [i]->CheckForSecurityBreaches ();
		}
		printf ( "Driver: check satellite investigation 20 visits, %d suspicious logs, %d with an address, %d mails\n", suspicious, address, (int) Me ()->messages.size () - mails );
	}
	else if ( name == "station" ) {
		std::string text [2];
		for ( int i = 0; i < 2; ++i ) {
			Box ()->RemoveHardware ( TRACKING_DISH );
			Chosen const chosen = Visit ( false, 3 );
			LogBank &up = sats.Comp ( chosen.slot )->logbank, &down = Of ( sats.stations [chosen.station] )->logbank;
			Line ()->BeginTrace ();
			Leave ();
			if ( i ) for ( size_t j = down.logs.size (); j-- > 0; ) if ( down.logs.valid (j) ) down.RemoveLog ( (int) j );
			bool found = false;
			for ( size_t j = 0; j < up.logs.size (); ++j )
				if ( up.logs.valid (j) && up.logs.get (j)->SUSPICIOUS == LOG_SUSPICIOUS && up.LeadsToPlayer ( sats.satellites [chosen.slot].ip.c_str (), &(up.logs.get (j)->date) ) ) found = true;
			text [i] = found ? "found" : "not found";
			for ( size_t j = up.logs.size (); j-- > 0; ) if ( up.logs.valid (j) ) up.RemoveLog ( (int) j );
			sats.Unlock ();
			Later ( 7200 );
		}
		printf ( "Driver: check satellite station kept: %s, deleted: %s\n", text [0].c_str (), text [1].c_str () );
	}
	else if ( name == "hop" ) {

		// Two with a transponder over the same two places, for a minute at least

		float const radius = Satellites::HoldOf ( 3 );
		GiveMoney ();
		for ( int station = 0; station < NUM_STATIONS; ++station )
			for ( int place = 0; place < (int) sats.places.size (); ++place )
				for ( int pair = 0; pair < 49; ++pair ) {
					int const one = pair / 7, two = pair % 7;
					if ( one == two || one == 4 || one == 5 || two == 4 || two == 5 ) continue;
					Orbits::Spot const here = sats.ReceiverSpot ( station ), there = sats.PlaceSpot ( place, Now () );
					if ( Orbits::Distance ( here, there ) > 50 ) continue;
					Orbits::Pass first, second;
					if ( !Orbits::NextPass ( sats.satellites [one].orbit, here, there, radius, SATELLITE_LEAST_PASS, Now () + 1000, Now () + 86400, first ) ||
						 !Orbits::NextPass ( sats.satellites [two].orbit, here, there, radius, SATELLITE_LEAST_PASS, first.start, first.end, second ) ) continue;
					long const both = std::max ( first.start, second.start );
					if ( std::min ( first.end, second.end ) - both < 60 ) continue;

					SetClock ( both + 10 );
					sats.dish = here;
					sats.dishcity = "Test";
					Box ()->GiveHardware ( TRACKING_DISH );
					sats.Lock ( NUM_STATIONS, one, 3 );
					Line ()->Reset ();
					Line ()->AddVLocation ( sats.satellites [one].ip.c_str () );
					Routes::Open ();
					sats.OpenLink ( sats.places [place].ip.c_str () );
					GiveLogin ( sats.Comp ( two ) );
					bool const dish = sats.CanHopTo ( two );
					Box ()->RemoveHardware ( TRACKING_DISH );
					Box ()->GiveHardware ( PHASED_ARRAY );
					bool const array = sats.HopTo ( two );
					sats.Update ();
					printf ( "Driver: check satellite array hop dish: %s, array: %s, %s\n", dish ? "yes" : "no", array ? "yes" : "no", sats.LinePlace () == place && sats.LineSlot () == two ? "same place" : "other place" );
					Leave ();
					return;
				}
		printf ( "Driver: check satellite array hop nowhere\n" );
	}
	else if ( name == "loaded" ) {
		sats.PlaceDish ( 4 );
		DataFormat data;
		sats.Save ( &data );
		Satellites other;
		other.Load ( &data );
		printf ( "Driver: check satellite dish loaded %s\n", other.dishcity == Satellites::CityName ( 4 ) && Orbits::Distance ( other.dish, Satellites::CitySpot ( 4 ) ) < 0.1f ? "the same city" : "another city" );
	}

}

// ============================================================================
// Downlink_Recorder and Orbit_Planner

static UplinkTask *NewProgram ( char const *title, int version )		// A new one of it
{

	if ( SvbGetTask ( title ) ) SvbRemoveTask ( SvbGetTask ( title ) );
	game->GetInterface ()->GetTaskManager ()->RunSoftware ( title, (float) version );
	return (UplinkTask *) SvbGetTask ( title );

}

static void LockOver ( int slot )									// At the beginning of a pass over the first station
{

	Satellites &sats = TheSatellites ();
	Orbits::Pass pass;
	sats.Unlock ();
	PassOf ( slot, 0, Satellites::HoldOf ( 3 ), pass );
	SetClock ( pass.start + 5 );
	RentNow ( 0, slot, pass.end - Now () );
	sats.Lock ( 0, slot, 3 );

}

static int RecordedFiles ()
{

	int count = 0;
	for ( size_t i = 0; i < Files ().GetDataSize (); ++i ) if ( Files ().GetDataFile (i) && SatelliteTexts::IsRecording ( Files ().GetDataFile (i) ) ) ++count;
	return count;

}

static Data *Recorded ()
{

	for ( size_t i = 0; i < Files ().GetDataSize (); ++i ) if ( Files ().GetDataFile (i) && SatelliteTexts::IsRecording ( Files ().GetDataFile (i) ) ) return Files ().GetDataFile (i);
	return NULL;

}

static int Record ( DownlinkRecorder *task, int most )			// Seconds, until it does not record any more
{

	int seconds = 0;
	for ( ; seconds < most && task->slot != -1; ++seconds ) {
		SetClock ( Now () + 1 );
		task->Tick ( 1 );
	}
	return seconds;

}

static std::string RecorderSays ( DownlinkRecorder *task )
{

	task->Tick ( 1 );
	return EclGetButton ( task->PartName ( "says" ).c_str () )->caption;

}

static int NearPlace ()											// That a station reaches, and is known
{

	return Choose ( true, 1 ).place;

}

static void ToolSteps ( std::string const &step )
{

	Satellites &sats = TheSatellites ();
	std::string const name = step.substr ( 0, step.find ( ':' ) ), value = step.find ( ':' ) == std::string::npos ? "" : step.substr ( step.find ( ':' ) + 1 );

	if ( name == "record" ) {
		LockOver ( 0 );
		RoomFor ( 1 );
		int const before = RecordedFiles ();
		DownlinkRecorder *task = (DownlinkRecorder *) NewProgram ( "Downlink_Recorder", atoi ( value.c_str () ) );
		task->Start ();
		int const took = Record ( task, 400 );
		Data const *file = Recorded ();
		std::string title = file ? file->title : "nothing";
		if ( title == "downlink_" + sats.Name ( 0 ) + ".rec" ) title = "downlink_NAME.rec";
		printf ( "Driver: check satellite record %s: %d;%s;%d GB\n", value.c_str (), took, RecordedFiles () == before + 1 ? title.c_str () : "no new file", file ? file->size : 0 );
	}
	else if ( name == "nolock" ) {
		sats.Unlock ();
		DownlinkRecorder *task = (DownlinkRecorder *) NewProgram ( "Downlink_Recorder", 1 );
		task->Start ();
		printf ( "Driver: check satellite nolock %s\n", RecorderSays ( task ).c_str () );
	}
	else if ( name == "cut" ) {
		int const before = RecordedFiles ();
		LockOver ( 0 );
		DownlinkRecorder *task = (DownlinkRecorder *) NewProgram ( "Downlink_Recorder", 2 );
		task->Start ();
		Record ( task, 60 );
		int const half = task->done * 100 / DownlinkRecorder::Seconds ( 2 );
		sats.Unlock ();
		SetClock ( Now () + 1 );
		task->Tick ( 1 );
		LockOver ( 0 );
		task->Start ();
		printf ( "Driver: check satellite cut short %d percent, %d percent, %d files\n", half, task->done * 100 / DownlinkRecorder::Seconds ( 2 ), RecordedFiles () - before );
	}
	else if ( name == "full" ) {
		LockOver ( 0 );
		Data *filler = new Data ();
		filler->SetTitle ( "filler" );
		filler->SetDetails ( DATATYPE_DATA, 1 );
		Fill ( Files (), filler );
		int const before = RecordedFiles ();
		DownlinkRecorder *task = (DownlinkRecorder *) NewProgram ( "Downlink_Recorder", 2 );
		task->Start ();
		Record ( task, 200 );
		std::string const says = RecorderSays ( task );
		int const while_full = RecordedFiles () - before;
		RoomFor ( 1 );
		task->Tick ( 1 );
		printf ( "Driver: check satellite full record %s;%d files;then %d file\n", says.c_str (), while_full, RecordedFiles () - before );
	}
	else if ( name == "quiet" ) {
		LockOver ( 0 );
		RoomFor ( 1 );
		int const before = LogsIn ( sats.satellites [0].ip ) + LogsIn ( sats.stations [0] );
		DownlinkRecorder *task = (DownlinkRecorder *) NewProgram ( "Downlink_Recorder", 2 );
		task->Start ();
		Record ( task, 200 );
		printf ( "Driver: check satellite quiet record %d logs, %s, %s\n", LogsIn ( sats.satellites [0].ip ) + LogsIn ( sats.stations [0] ) - before,
				 Line ()->TraceInProgress () ? "a trace" : "no trace", Me ()->IsConnected () ? "connected" : "no connection" );
	}
	else if ( name == "text" ) {
		for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
			Data *file = new Data ();
			file->SetTitle ( "downlink.rec" );
			file->SetDetails ( DATATYPE_DATA, 1 );
			file->SetContents ( SatelliteTexts::Recording ( slot ).c_str () );
			std::string text = FileTexts::Read ( file );
			std::replace ( text.begin (), text.end (), '\n', ' ' );
			printf ( "Driver: check satellite text %s\n", SatelliteTexts::RecordedFrom ( file ) == sats.satellites [slot].ip ? text.c_str () : "wrong satellite" );
			file->Deleteme ( true );
		}
	}
	else if ( name == "passes" ) {
		int const place = NearPlace ();
		Orbits::Spot const spot = sats.PlaceSpot ( place, Now () );
		std::vector <OrbitPlanner::Row> const rows = OrbitPlanner::Passes ( place, 10 );
		printf ( "Driver: check satellite passes at %ld %f %f %f", Now (), Satellites::BestHold (), spot.x, spot.y );
		for ( int i = 0; i < NUM_STATIONS; ++i ) printf ( " %f %f", sats.ReceiverSpot ( i ).x, sats.ReceiverSpot ( i ).y );
		printf ( "\n" );
		for ( size_t i = 0; i < rows.size (); ++i ) printf ( "Driver: check satellite passes row %d %d %ld %ld\n", rows [i].pass.slot, rows [i].receiver, rows [i].pass.start, rows [i].pass.end );
	}
	else if ( name == "satellite" ) {
		std::vector <OrbitPlanner::Row> const rows = OrbitPlanner::Passes ( NUM_PLACES + 2, 10 );
		bool all = true;
		for ( size_t i = 0; i < rows.size (); ++i ) if ( rows [i].pass.slot != 2 ) all = false;
		printf ( "Driver: check satellite over it %d rows, %s\n", (int) rows.size (), all ? "all of this satellite" : "others too" );
	}
	else if ( name == "mark" ) {
		OrbitPlanner *task = (OrbitPlanner *) NewProgram ( "Orbit_Planner", 1 );
		task->target = NearPlace ();
		task->cities = false;
		task->Plan ();
		sats.rents.clear ();
		int const before = Me ()->GetBalance ();
		size_t which = 0;
		while ( which + 1 < task->rows.size () && task->rows [which].pass.start < Now () + 1000 ) ++which;
		OrbitPlanner::Row const row = task->rows [which];
		long const middle = ( row.pass.start + row.pass.end ) / 2;
		bool const marked = sats.FindRent ( row.receiver, row.pass.slot, middle ) != NULL;
		OrbitPlanner::RowClick ( EclGetButton ( task->PartName ( "row", (int) which + 1 ).c_str () ) );
		Satellites::Rent const *rent = sats.FindRent ( row.receiver, row.pass.slot, middle );
		printf ( "Driver: check satellite marked %s, %s, %ld s before, %d credits\n", marked ? "marked" : "not marked", rent ? "marked" : "not marked", rent ? row.pass.start - rent->alarm : 0L, before - Me ()->GetBalance () );
		sats.rents.clear ();
	}
	else if ( name == "cities" ) {
		int const place = NearPlace ();
		std::vector <OrbitPlanner::Row> const rows = OrbitPlanner::Cities ( place );
		int right = 0;
		for ( size_t i = 0; i < rows.size (); ++i ) {
			std::vector <int> const reached = sats.CityReaches ( (int) i );
			bool const reaches = std::find ( reached.begin (), reached.end (), place ) != reached.end ();
			if ( reaches == ( rows [i].count > 0 ) && ( !reaches || Satellites::Controls ( rows [i].pass.slot ) & Satellites::TRANSPONDER ) ) ++right;
		}
		printf ( "Driver: check satellite cities %d %d\n", (int) rows.size (), right );
	}
	else if ( name == "nodish" ) {
		int const place = NearPlace ();
		int count [2] = { 0, 0 };
		for ( int i = 0; i < 2; ++i ) {
			if ( i ) {
				Box ()->GiveHardware ( TRACKING_DISH );
				sats.PlaceDish ( 0 );
				sats.dish = sats.PlaceSpot ( place, Now () );
			}
			std::vector <OrbitPlanner::Row> const rows = OrbitPlanner::Passes ( place, 10 );
			for ( size_t j = 0; j < rows.size (); ++j ) if ( rows [j].receiver == NUM_STATIONS ) ++count [i];
		}
		Box ()->RemoveHardware ( TRACKING_DISH );
		printf ( "Driver: check satellite nodish without: %s, with: %s from the dish\n", count [0] ? "some rows" : "no row", count [1] ? "some rows" : "no row" );
	}
	else if ( name == "far" ) {
		double const begin = EclGetAccurateTime ();
		for ( int i = 0; i < (int) sats.NumPlaces (); ++i ) OrbitPlanner::Passes ( i, 10 );
		double const passes = EclGetAccurateTime () - begin;
		for ( int i = 0; i < (int) sats.NumPlaces (); ++i ) OrbitPlanner::Cities ( i );
		printf ( "Driver: check satellite far %d ms for one place, all places: passes %d ms, cities %d ms\n", (int) ( ( EclGetAccurateTime () - begin ) / sats.NumPlaces () ), (int) passes, (int) ( EclGetAccurateTime () - begin - passes ) );
	}
	else if ( name == "show" || name == "showcities" ) {
		OrbitPlanner *task = (OrbitPlanner *) SvbGetTask ( "Orbit_Planner" );
		if ( !task ) task = (OrbitPlanner *) NewProgram ( "Orbit_Planner", 1 );
		task->target = NearPlace ();
		task->cities = name == "showcities";
		task->Plan ();
		printf ( "Driver: check satellite seen %s %s\n", task->cities ? "cities" : "planner", EclGetButton ( task->PartName ( "row", 1 ).c_str () ) ? "visible" : "not there" );
	}

}

// ============================================================================
// Jobs

static char const *const JOBNAMES [] = { "listen", "picture", "fetch", "falsify", "lookaway", "burn" };

static Company *AnyCompany ()
{

	std::vector <Company *> const all = Companies ();
	return all [NumberGenerator::RandomNumber ( (int) all.size () )];

}

static void TakeOff ( Mission *mission )									// The list
{

	Uplink ()->RemoveMission ( Uplink ()->missions.find ( mission ) );

}

static void RemoveJobs ()
{

	for ( size_t i = Uplink ()->missions.size (); i-- > 0; ) {
		Mission *mission = Uplink ()->missions.get (i);
		if ( mission->TYPE != MISSION_SATELLITE ) continue;
		Uplink ()->RemoveMission (i);
		mission->Deleteme ( true );
	}
	for ( size_t i = Me ()->missions.size (); i-- > 0; ) if ( Me ()->missions.get (i)->TYPE == MISSION_SATELLITE ) Me ()->RemoveMission (i);

}

static Mission *Offer ( int kind )
{

	Mission *mission = NULL;
	for ( int i = 0; !mission && i < 50; ++i ) mission = SatelliteJobs::Generate ( AnyCompany (), kind );
	return mission;

}

static Mission *TakeJob ( int kind )
{

	Mission *mission = Offer ( kind );
	if ( !mission ) return NULL;
	TakeOff ( mission );
	Me ()->GiveMission ( mission, 14 );
	return mission;

}

static bool Running ( Mission const *mission )
{

	for ( size_t i = 0; i < Me ()->missions.size (); ++i ) if ( Me ()->missions.get (i) == mission ) return true;
	return false;

}

static bool Report ( Mission *mission, Data *file )							// As the mail program does it
{

	Message *message = new Message ();
	message->SetTo ( mission->contact );
	message->SetFrom ( "PLAYER" );
	message->SetSubject ( mission->description );
	message->SetBody ( mission->description );
	if ( file ) message->AttachData ( file );
	bool const done = MissionGenerator::IsMissionComplete ( mission, Me (), message );
	message->Deleteme ( true );
	if ( done ) for ( size_t i = Me ()->missions.size (); i-- > 0; ) if ( Me ()->missions.get (i) == mission ) Me ()->RemoveMission (i);
	return done;

}

static std::string Answer ()												// The first line of the last mail
{

	std::string const text = LastMail ()->GetBody ();
	return text.substr ( 0, text.find ( '\n' ) );

}

static int MailsWith ( char const *subject )
{

	int count = 0;
	for ( size_t i = 0; i < Me ()->messages.size (); ++i ) if ( strcmp ( Me ()->messages.get (i)->GetSubject (), subject ) == 0 ) ++count;
	return count;

}

// A line over the next pass of a satellite, any one with these controls for -1.  With a place the pass is over both

static int GoTo ( int wanted, int place, bool dish, int controls )
{

	Satellites &sats = TheSatellites ();
	if ( Me ()->IsConnected () ) Leave ();
	sats.Unlock ();
	sats.rents.clear ();
	Orbits::Pass best;
	best.slot = -1;
	int from = -1;
	for ( int station = 0; station < NUM_STATIONS; ++station )
		for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
			if ( !sats.Comp ( slot ) || ( wanted == -1 ? !Satellites::Listed ( slot ) || !( Satellites::Controls ( slot ) & controls ) : slot != wanted ) ) continue;
			Orbits::Spot const here = sats.ReceiverSpot ( station ), there = place == -1 ? here : sats.PlaceSpot ( place, Now () );
			Orbits::Pass pass;
			if ( Orbits::NextPass ( sats.satellites [slot].orbit, here, there, Satellites::HoldOf ( 3 ), 330, Now () + 1000, Now () + 86400, pass ) && pass.start > Now () && ( best.slot == -1 || pass.start < best.start ) ) {
				best = pass;
				best.slot = slot;
				from = station;
			}
		}
	if ( best.slot == -1 ) return -1;
	SetClock ( best.start + 10 );
	sats.Update ();
	if ( dish ) {
		if ( !Box ()->IsHWInstalled ( TRACKING_DISH ) ) Box ()->GiveHardware ( TRACKING_DISH );
		sats.dish = sats.ReceiverSpot ( from );
		sats.dishcity = "Test";
		sats.dishready = 0;
		sats.Lock ( NUM_STATIONS, best.slot, 3 );
		Line ()->Reset ();
		Line ()->AddVLocation ( sats.satellites [best.slot].ip.c_str () );
		Routes::Open ();
	}
	else {
		RentNow ( from, best.slot, best.end - Now () + 100 );
		sats.Lock ( from, best.slot, 3 );
		Chosen chosen;
		chosen.station = from;
		chosen.slot = best.slot;
		OpenTo ( chosen );
	}
	if ( place != -1 && controls == Satellites::TRANSPONDER ) sats.OpenLink ( sats.places [place].ip.c_str () );
	return best.slot;

}

static void PassOfJob ( Mission const *mission, long &middle, long &start, long &end )
{

	middle = start = end = 0;
	sscanf ( mission->completionD, "%ld %ld %ld", &middle, &start, &end );

}

static void Until ( long when )
{

	SetClock ( when );
	TheSatellites ().Update ();

}

static void Blindfold ( Mission const *mission )							// Its camera looks elsewhere during the pass
{

	Satellites &sats = TheSatellites ();
	long middle, start, end;
	PassOfJob ( mission, middle, start, end );
	Satellites::Satellite &satellite = sats.satellites [sats.SlotOf ( mission->completionA )];
	Orbits::Spot const spot = sats.PlaceSpot ( sats.PlaceOf ( mission->completionB ), middle );
	satellite.aim = Orbits::Spot ( spot.x < 300 ? spot.x + 40 : spot.x - 40, spot.y );
	satellite.aimuntil = middle + 3600;

}

static void ThroughPass ( Mission const *mission )
{

	long middle, start, end;
	PassOfJob ( mission, middle, start, end );
	Until ( middle );
	Until ( end );

}

static void Restore ()														// All are up there again
{

	RemoveJobs ();
	Until ( Now () + 46 * 86400L );

}

static Data *CopyOfFile ( Data const *file )
{

	return new Data ( (Data *) file );

}

// Everything by the programs and the pages of the game

static Data *DoJob ( Mission *mission, int kind, bool dish )
{

	Satellites &sats = TheSatellites ();
	int const slot = sats.SlotOf ( mission->completionA ), place = sats.PlaceOf ( mission->completionA );
	RoomFor ( 12 );

	if ( kind == SatelliteJobs::LISTEN ) {
		GoTo ( slot, -1, dish, 0 );
		Leave ();
		DownlinkRecorder *task = (DownlinkRecorder *) NewProgram ( "Downlink_Recorder", 2 );
		task->Start ();
		Record ( task, 300 );
		Data const *newest = NULL;
		for ( size_t i = 0; i < Files ().GetDataSize (); ++i ) {
			Data const *file = Files ().GetDataFile (i);
			if ( file && SatelliteTexts::RecordedFrom ( file ) == mission->completionA && ( !newest || SatelliteTexts::RecordedAt ( file ) > SatelliteTexts::RecordedAt ( newest ) ) ) newest = file;
		}
		return newest ? CopyOfFile ( newest ) : NULL;
	}
	else if ( kind == SatelliteJobs::PICTURE ) {
		int const camera = GoTo ( -1, place, dish, Satellites::CAMERA );
		if ( camera == -1 ) return NULL;
		SelectKey ( camera );
		Orbits::Spot const spot = sats.PlaceSpot ( place, Now () );
		sats.Aim ( camera, spot.x, spot.y );
		sats.TakePicture ( camera );
		for ( int i = 0; i < 300 && sats.Shooting (); ++i ) Until ( Now () + 1 );
		Data const *file = NewestPicture ();
		return file ? CopyOfFile ( file ) : NULL;
	}
	else if ( kind == SatelliteJobs::FETCH ) {
		GoTo ( -1, place, dish, Satellites::TRANSPONDER );
		Computer *comp = Me ()->GetRemoteHost ()->GetComputer ();
		UplinkTask *task = Begin ( "File_Copier", 3, comp->databank, comp->databank.get ( mission->completionB ) );
		double carried = 0;
		int took;
		CopyLoop ( task, 300, mission->completionB, 1, Files (), carried, took );
		Data *file = Files ().get ( mission->completionB );
		if ( file ) file->SetEncryption ( 0 );
		return file ? CopyOfFile ( file ) : NULL;
	}
	else if ( kind == SatelliteJobs::FALSIFY ) {
		for ( size_t i = 0; i < Me ()->messages.size (); ++i ) {
			Data const *file = Me ()->messages.get (i)->get ();
			if ( file && strcmp ( file->title, mission->completionB ) == 0 ) Files ().insert ( CopyOfFile ( file ) );
		}
		UplinkTask *task = Begin ( "File_Copier", 3, Files (), Files ().get ( mission->completionB ) );
		for ( int j = 0; j < 500 && ( (FileCopier *) task )->GetState () != FILECOPIER_WAITINGFORTARGET; ++j ) task->Tick ( 10 );
		GoTo ( -1, place, dish, Satellites::TRANSPONDER );
		Computer *comp = Me ()->GetRemoteHost ()->GetComputer ();
		DeleteFile ( comp, mission->completionB );
		comp->security.RemoveAllSystems ();
		task->SetTarget ( &comp->databank, BUTTON, (int) comp->databank.FindValidPlacement ( atoi ( mission->completionD ) ) );
		double carried = 0;
		int took;
		CopyLoop ( task, 300, mission->completionB, 1, comp->databank, carried, took );
	}
	else if ( kind == SatelliteJobs::LOOKAWAY ) {
		long middle, start, end;
		PassOfJob ( mission, middle, start, end );
		SetClock ( start - 9 * 3600 );
		GoTo ( slot, -1, dish, 0 );
		SelectKey ( slot );
		Orbits::Spot const now = sats.Position ( slot, Now () ), spot = sats.PlaceSpot ( sats.PlaceOf ( mission->completionB ), middle );
		sats.Aim ( slot, Orbits::Distance ( now, spot ) > 2 * PICTURE_WIDTH ? now.x : now.x + 2.5f * PICTURE_WIDTH, now.y );
		Leave ();
		ThroughPass ( mission );
	}
	else {
		GoTo ( slot, -1, dish, 0 );
		SelectKey ( slot );
		sats.BringDown ( slot );
	}
	return NULL;

}

static int PlaceFiles ()
{

	int count = 0;
	for ( size_t i = 0; i < TheSatellites ().places.size (); ++i ) count += (int) At ( TheSatellites ().places [i].ip.c_str () )->databank.NumDataFiles ();
	return count;

}

static void OfferSteps ( std::string const &name )
{

	Satellites &sats = TheSatellites ();

	if ( name == "first" ) {
		RemoveJobs ();
		sats.explained = 0;
		Me ()->rating.uplinkrating = 4;
		Until ( Now () + 2 );
		int const before = SatelliteJobs::Offered (), mails = MailsWith ( "Satellites" );
		Me ()->rating.uplinkrating = 5;
		Until ( Now () + 2 );
		int const there = SatelliteJobs::Offered (), more = MailsWith ( "Satellites" ) - mails;
		int counts [2];
		for ( int round = 0; round < 2; ++round ) {
			for ( size_t i = Uplink ()->missions.size (); i-- > 0; )
				if ( Uplink ()->missions.get (i)->TYPE == MISSION_SATELLITE ) Me ()->GiveMission ( Uplink ()->RemoveMission ( (int) i ) );
			if ( round ) {
				Me ()->rating.uplinkrating = 8;
				for ( int kind = SatelliteJobs::PICTURE; kind <= SatelliteJobs::FALSIFY; ++kind ) TakeJob ( kind );
			}
			Until ( Now () + 11 * 60 );
			counts [round] = SatelliteJobs::Offered ();
		}
		printf ( "Driver: check satellite first before %d, at Intermediate %d, %s, taken: %d after 11 minutes, with three of their own %d\n", before, there, more == 1 ? "a mail" : "no mail", counts [0], counts [1] );
		RemoveJobs ();
	}
	else if ( name == "offer" ) {
		for ( int kind = 0; kind < SatelliteJobs::NUM_KINDS; ++kind ) {
			std::vector <int> shares;
			int tier = 0, rating = 99, difficulty = 99, passes = 99;
			for ( int i = 0; i < 300; ++i ) {
				Mission *mission = SatelliteJobs::Generate ( AnyCompany (), kind );
				if ( !mission ) continue;
				tier = std::max ( tier, mission->tier );
				rating = std::min ( rating, mission->minuplinkrating );
				difficulty = std::min ( difficulty, mission->difficulty );
				shares.push_back ( mission->payment * 100 / ( SATELLITE_JOBS [kind].payment * mission->difficulty ) );

				// Counted in another way, one after the other

				if ( i % 20 == 0 ) {
					int const slot = sats.SlotOf ( mission->completionA ), place = sats.PlaceOf ( mission->completionA );
					int best = 0;
					for ( int station = 0; station < NUM_STATIONS; ++station ) {
						Orbits::Spot const here = sats.ReceiverSpot ( station ), there = place == -1 ? here : sats.PlaceSpot ( place, Now () );
						int count = 0;
						for ( int j = 0; j < 7; ++j ) {
							if ( slot != -1 ? j != slot : !( Satellites::Controls ( j ) & ( kind == SatelliteJobs::PICTURE ? Satellites::CAMERA : Satellites::TRANSPONDER ) ) ) continue;
							Orbits::Pass pass;
							long const until = Now () + ( kind == SatelliteJobs::LOOKAWAY ? 2 : 5 ) * 86400L;
							for ( long at = Now (); Orbits::NextPass ( sats.satellites [j].orbit, here, there, Satellites::HoldOf ( 1 ), 240, at, until, pass ); at = pass.end + 1 ) ++count;
						}
						best = std::max ( best, count );
					}
					passes = std::min ( passes, best );
				}
				if ( *mission->completionB && kind != SatelliteJobs::LOOKAWAY ) DeleteFile ( At ( mission->completionA ), mission->completionB );
				TakeOff ( mission );
				mission->Deleteme ( true );
			}
			std::sort ( shares.begin (), shares.end () );
			Mission const *mission = TakeJob ( kind );
			printf ( "Driver: check satellite offer %s: %d %d %d %d %d %d %d %d %d\n", JOBNAMES [kind], (int) shares.size (), tier, rating, difficulty, shares.front (), shares.back (), shares [shares.size () / 2],
					 HoursLeft ( mission ) / 24, passes );
			RemoveJobs ();
		}
	}
	else if ( name == "mix" ) {
		static int const RATINGS [] = { 4, 5, 6, 8 };
		for ( int i = 0; i < 4; ++i ) {
			int count [SatelliteJobs::NUM_KINDS] = { 0, 0, 0, 0, 0, 0 };
			for ( int j = 0; j < 1000; ++j ) {
				int const kind = SatelliteJobs::Draw ( RATINGS [i] );
				if ( kind != -1 ) ++count [kind];
			}
			printf ( "Driver: check satellite mix rating %d", RATINGS [i] );
			for ( int j = 0; j < SatelliteJobs::NUM_KINDS; ++j ) printf ( " %d", count [j] / 10 );
			printf ( "\n" );
		}
	}
	else if ( name == "most" || name == "tiers" ) {
		RemoveJobs ();
		Me ()->rating.uplinkrating = 9;
		int before [11], after [11], most = 0;
		for ( int i = 0; i < 11; ++i ) before [i] = after [i] = 0;
		for ( size_t i = 0; i < Uplink ()->missions.size (); ++i ) ++before [Uplink ()->missions.get (i)->tier];
		for ( int i = 0; i < 300; ++i ) {
			SatelliteJobs::MaybeGenerate ();
			most = std::max ( most, SatelliteJobs::Offered () );
		}
		for ( size_t i = 0; i < Uplink ()->missions.size (); ++i ) ++after [Uplink ()->missions.get (i)->tier];
		bool same = true;
		for ( int i = 1; i < 11; ++i ) if ( before [i] != after [i] ) same = false;
		if ( name == "most" )	printf ( "Driver: check satellite most %d offered, %d reached\n", SatelliteJobs::Offered (), most );
		else					printf ( "Driver: check satellite tiers %s\n", same && after [0] == before [0] + 3 ? "the same" : "others" );
	}
	else if ( name == "expire" ) {
		int const before = SatelliteJobs::Offered ();
		SetClock ( Now () + 8 * 86400 );
		Uplink ()->ExpireOldStuff ();
		printf ( "Driver: check satellite expire %d before, %d after\n", before, SatelliteJobs::Offered () );
	}
	else if ( name == "others" ) {
		for ( size_t i = Uplink ()->missions.size (); i-- > 0; ) {
			Mission *mission = Uplink ()->missions.get (i);
			Uplink ()->RemoveMission (i);
			mission->Deleteme ( true );
		}
		for ( int i = 0; i < 3; ++i ) {
			Mission *mission = Offer ( i );
			mission->SetMinRating ( 1 );
			Date old;
			old.SetDate ( &(game->GetWorld ()->date) );
			old.AdvanceDay ( -8 );
			mission->SetCreateDate ( &old );
		}
		for ( int i = 0; i < 100; ++i ) {
			NotificationEvent event;
			event.SetRunDate ( &(game->GetWorld ()->date) );
			event.GiveMissionToNPC ();
		}
		printf ( "Driver: check satellite others %d taken of 3, rival: %s\n", 3 - SatelliteJobs::Offered (), TheRival ().TakeJob () ? "one" : "none" );
		RemoveJobs ();
	}
	else if ( name == "extras" ) {
		int races = 0, surprises = 0, fakes = 0, traps = 0;
		for ( int i = 0; i < 60; ++i ) {
			Mission const *mission = TakeJob ( i % SatelliteJobs::NUM_KINDS );
			if ( mission->race != Mission::RACE_NONE ) ++races;
			if ( Surprises::Possible ( mission ) ) ++surprises;
			if ( game->GetWorld ()->plotgenerator.doubles.Is ( mission->completionA ) ) ++fakes;
			if ( mission->trap ) ++traps;
			RemoveJobs ();
		}
		printf ( "Driver: check satellite extras 60 jobs: %d races, %d surprises, %d fake servers, %d traps\n", races, surprises, fakes, traps );
	}
	else if ( name == "mails" ) {
		sats.explained = 0;
		int count [3];
		static int const RATINGS [] = { 4, 5, 8 };
		int const old = MailsWith ( "Satellites" );
		for ( int i = 0; i < 3; ++i ) {
			Me ()->rating.uplinkrating = RATINGS [i];
			SatelliteJobs::Introduce ();
			count [i] = MailsWith ( "Satellites" ) - old;
		}
		printf ( "Driver: check satellite mail uplink %d before, %d at Intermediate, %d later\n", count [0], count [1], count [2] );
		for ( int kind = 0; kind < SatelliteJobs::NUM_KINDS; ++kind ) {
			int const before = MailsWith ( "How this works" );
			TakeJob ( kind );
			int const first = MailsWith ( "How this works" ) - before;
			std::string const text = LastMail ()->GetBody ();
			int sentences = 1;
			for ( size_t i = 0; i + 1 < text.size (); ++i ) if ( text [i] == '.' && text [i + 1] == ' ' ) ++sentences;
			RemoveJobs ();
			TakeJob ( kind );
			printf ( "Driver: check satellite mail kind %d: %d %d %d\n", kind, first, MailsWith ( "How this works" ) - before, sentences );
			RemoveJobs ();
		}
	}

}

// The game makes the jobs itself.  Nobody takes one, and now and then a satellite burns up

static void SixtyDays ( int rating )
{

	Satellites &sats = TheSatellites ();
	RemoveJobs ();
	Me ()->rating.uplinkrating = rating;
	std::map <std::string, int> first;											// The day when each one was seen first
	std::vector <int> kinds ( SatelliteJobs::NUM_KINDS, 0 );
	int without = 0, longest = 0, burned = 0, most = 0;
	for ( int day = 0; day < 60; ++day ) {
		if ( day % 15 == 14 )
			for ( int slot = 0; Satellites::Listed ( slot ); ++slot )
				if ( sats.Comp ( slot ) && SatelliteJobs::Spare ( slot ) ) {
					if ( sats.BringDown ( slot ) ) ++burned;
					break;
				}
		Day ();
		int now = 0;
		for ( size_t i = 0; i < Uplink ()->missions.size (); ++i ) {
			Mission const *mission = Uplink ()->missions.valid (i) ? Uplink ()->missions.get (i) : NULL;
			int const kind = SatelliteJobs::Kind ( mission );
			if ( kind == -1 ) continue;
			++now;
			std::string const key = std::string ( mission->completionC ) + mission->completionA + mission->completionB + mission->createdate.GetLongString ();
			if ( first.find ( key ) == first.end () ) {
				first [key] = day;
				++kinds [kind];
			}
			longest = std::max ( longest, day - first [key] );
			bool const there = kind == SatelliteJobs::PICTURE || kind == SatelliteJobs::FETCH || kind == SatelliteJobs::FALSIFY;
			if ( SatelliteJobs::MostPasses ( kind, there ? -1 : sats.SlotOf ( mission->completionA ), there ? sats.PlaceOf ( mission->completionA ) : -1, kind == SatelliteJobs::LOOKAWAY ? 2 : 5 ) < 3 ) ++without;
		}
		most = std::max ( most, now );
	}
	printf ( "Driver: check satellite days %d offered, %d kinds, %d without, %d days, %d burned, %d at once\n", (int) first.size (), (int) ( kinds.size () - std::count ( kinds.begin (), kinds.end (), 0 ) ), without, longest, burned, most );

}

static void JobSteps ( std::string const &step )
{

	Satellites &sats = TheSatellites ();
	std::string const name = step.substr ( 0, step.find ( ':' ) ), value = step.find ( ':' ) == std::string::npos ? "" : step.substr ( step.find ( ':' ) + 1 );

	OfferSteps ( name );
	if ( name == "days" ) SixtyDays ( atoi ( value.c_str () ) );
	else if ( name == "end" ) {
		std::string const which = value.substr ( 0, value.find ( ':' ) ), way = value.substr ( value.find ( ':' ) + 1 );
		int const kind = (int) ( std::find ( JOBNAMES, JOBNAMES + 6, which ) - JOBNAMES );
		if ( way == "station" && Box ()->IsHWInstalled ( TRACKING_DISH ) ) Box ()->RemoveHardware ( TRACKING_DISH );
		Mission *mission = TakeJob ( kind );
		if ( !mission ) {
			printf ( "Driver: check satellite end %s %s: not offered\n", which.c_str (), way.c_str () );
			return;
		}
		int const payment = mission->payment;
		GiveMoney ();
		bool const before = Report ( mission, NULL );
		int balance = Me ()->GetBalance ();
		Data *file = DoJob ( mission, kind, way == "dish" );
		if ( Me ()->IsConnected () ) Leave ();
		bool done = !Running ( mission );
		if ( !done ) {
			balance = Me ()->GetBalance ();
			done = Report ( mission, file );
		}
		printf ( "Driver: check satellite end %s %s: %s, %s, %s, %s\n", which.c_str (), way.c_str (), before ? "before" : "not before", done ? "done" : ( "not done: " + Answer () ).c_str (),
				 Me ()->GetBalance () - balance == payment ? "paid" : "not paid", Running ( mission ) ? "still there" : "off the list" );
		RemoveJobs ();
		if ( kind == SatelliteJobs::BURN ) Restore ();
	}
	else if ( name == "wrong" ) {
		Mission *mission = TakeJob ( SatelliteJobs::LISTEN );
		int const slot = sats.SlotOf ( mission->completionA );
		Report ( mission, NULL );
		printf ( "Driver: check satellite wrong listen nothing: %s\n", Answer ().c_str () );
		for ( int i = 0; i < 2; ++i ) {
			Data *file = NewFile ( "downlink.rec", 1 );
			file->SetContents ( SatelliteTexts::Recording ( i ? slot : ( slot + 1 ) % 7 ).c_str () );
			if ( i ) UplinkSnprintf ( mission->completionD, sizeof ( mission->completionD ), "%ld", Now () + 5 );
			Report ( mission, file );
			printf ( "Driver: check satellite wrong listen %s: %s\n", i ? "old" : "other", Answer ().c_str () );
		}
		RemoveJobs ();
		mission = TakeJob ( SatelliteJobs::PICTURE );
		Report ( mission, NULL );
		printf ( "Driver: check satellite wrong picture nothing: %s\n", Answer ().c_str () );
		Data *file = NewFile ( "picture", 2 );
		Orbits::Spot const spot = sats.PlaceSpot ( sats.PlaceOf ( mission->completionA ), Now () );
		file->SetContents ( sats.PictureOf ( 4, Orbits::Spot ( spot.x < 300 ? spot.x + 100 : spot.x - 100, 130 ) ).c_str () );
		Report ( mission, file );
		printf ( "Driver: check satellite wrong picture other: %s\n", Answer ().c_str () );
		RemoveJobs ();
		mission = TakeJob ( SatelliteJobs::FETCH );
		Report ( mission, NULL );
		printf ( "Driver: check satellite wrong fetch nothing: %s\n", Answer ().c_str () );
		RemoveJobs ();
		mission = TakeJob ( SatelliteJobs::FALSIFY );
		Report ( mission, NULL );
		printf ( "Driver: check satellite wrong falsify real: %s\n", Answer ().c_str () );
		DeleteFile ( At ( mission->completionA ), mission->completionB );
		Report ( mission, NULL );
		printf ( "Driver: check satellite wrong falsify nothing: %s\n", Answer ().c_str () );
		RemoveJobs ();
	}
	else if ( name == "early" ) {
		Mission *mission = TakeJob ( SatelliteJobs::LOOKAWAY );
		long middle, start, end;
		PassOfJob ( mission, middle, start, end );
		int const hours = (int) ( ( start - Now () ) / 3600 );
		Blindfold ( mission );
		Until ( middle );
		Report ( mission, NULL );
		printf ( "Driver: check satellite early %s;%d\n", Answer ().c_str (), hours );
		RemoveJobs ();
	}
	else if ( name == "missed" ) {
		Mission *mission = TakeJob ( SatelliteJobs::LOOKAWAY );
		int const mails = MailsWith ( "It has seen us" ), failed = MailsWith ( "Mission FAILED" );
		ThroughPass ( mission );
		bool const second = Running ( mission ) && mission->completionE == std::string ( "2" );
		int const more = MailsWith ( "It has seen us" ) - mails;
		if ( second ) ThroughPass ( mission );
		printf ( "Driver: check satellite missed %s, %d mail, %s\n", second ? "second pass" : "no second pass", more, !Running ( mission ) && MailsWith ( "Mission FAILED" ) == failed + 1 ? "then failed" : "then not failed" );
		RemoveJobs ();
	}
	else if ( name == "noticed" ) {
		std::string text [3];
		for ( int i = 0; i < 3; ++i ) {
			Mission *mission = TakeJob ( SatelliteJobs::LOOKAWAY );
			long middle, start, end;
			PassOfJob ( mission, middle, start, end );
			std::string const ip = mission->completionA;
			int const before = Me ()->GetBalance (), payment = mission->payment;
			Blindfold ( mission );
			if ( i == 0 ) sats.Noticed ( ip.c_str () );
			Until ( middle );
			if ( i == 1 ) sats.Noticed ( ip.c_str () );
			Until ( end );
			if ( i == 2 ) sats.Noticed ( ip.c_str () );
			text [i] = Running ( mission ) && mission->completionE [0] == '2' ? "second pass" : Me ()->GetBalance () == before + payment ? "paid" : "nothing";
			RemoveJobs ();
		}
		printf ( "Driver: check satellite noticed %s, %s, after the pass: %s\n", text [0].c_str (), text [1].c_str (), text [2].c_str () );
	}
	else if ( name == "shifted" ) {
		Mission *mission = TakeJob ( SatelliteJobs::LOOKAWAY );
		long middle, start, end;
		PassOfJob ( mission, middle, start, end );
		Until ( start - 5 * 3600 );
		Orbits::Orbit orbit = sats.satellites [sats.SlotOf ( mission->completionA )].orbit;
		orbit.changed = Now ();
		orbit.minutes = 10;
		sats.SetOrbit ( orbit.slot, orbit );
		int const before = Me ()->GetBalance (), payment = mission->payment;
		ThroughPass ( mission );
		printf ( "Driver: check satellite shifted 10 minutes: %s\n", !Running ( mission ) && Me ()->GetBalance () == before + payment ? "paid" : "not paid" );
		Until ( Now () + 5 * 86400 );
		RemoveJobs ();
	}
	else if ( name == "late" ) {
		int seconds = 0, right = 0;
		for ( int i = 0; i < 30; ++i ) {
			Mission *mission = TakeJob ( SatelliteJobs::LOOKAWAY );
			if ( !mission ) continue;
			ThroughPass ( mission );
			long middle, start, end;
			PassOfJob ( mission, middle, start, end );
			if ( mission->completionE == std::string ( "2" ) && start > Now () ) ++seconds;
			if ( end < Orbits::Seconds ( mission->GetDueDate () ) ) ++right;
			RemoveJobs ();
		}
		printf ( "Driver: check satellite late %d second passes, %s\n", seconds, right == 30 ? "all before the due date" : "some too late" );
	}
	else if ( name == "again" ) {											// Every satellite, every place: there is always a second pass, and it is over the place then, also if that is a ship
		Mission *mission = TakeJob ( SatelliteJobs::LOOKAWAY );
		int tried = 0, found = 0, intime = 0, over = 0, beside = 0;
		for ( int day = 0; day < 16; ++day ) {
			for ( int slot = 0; slot < (int) sats.satellites.size (); ++slot ) {
				if ( !sats.Comp ( slot ) || !( Satellites::Controls ( slot ) & Satellites::CAMERA ) ) continue;
				for ( int place = 0; place < (int) sats.NumPlaces (); ++place ) {
					std::vector <Orbits::Pass> const last = sats.Passes ( slot, sats.PlaceSpot ( place, Now () ), sats.PlaceSpot ( place, Now () ), SATELLITE_RADIUS, SATELLITE_LEAST_PASS, Now () - 86400, Now () );
					if ( last.empty () || last.back ().end > Now () ) continue;
					char pass [SIZE_MISSION_COMPLETION];
					UplinkSnprintf ( pass, sizeof ( pass ), "%ld %ld %ld", ( last.back ().start + last.back ().end ) / 2, last.back ().start, last.back ().end );
					mission->SetCompletion ( sats.Comp ( slot )->ip, sats.GetPlace ( place ).ip.c_str (), mission->completionC, pass, "1s" );
					Date due;
					due.SetDate ( &(game->GetWorld ()->date) );
					due.AdvanceDay ( SATELLITE_JOB_DAYS - SATELLITE_PASS_UNTIL / 24 );
					mission->SetDueDate ( &due );
					SatelliteJobs::Update ();
					long middle, start, end;
					PassOfJob ( mission, middle, start, end );
					++tried;
					if ( mission->completionE == std::string ( "2" ) && start > Now () ) ++found;
					if ( end < Orbits::Seconds ( mission->GetDueDate () ) ) ++intime;
					if ( sats.Sees ( slot, place, middle ) ) ++over;
					if ( sats.GetPlace ( place ).kind != Satellites::SHIP ) continue;
					SatelliteJobs::Accepted ( mission );											// The first pass is later still
					PassOfJob ( mission, middle, start, end );
					if ( start > Now () && !sats.Sees ( slot, place, middle ) ) ++beside;
				}
			}
			Until ( Now () + 86400 + 5 * 3600 );
			if ( !Running ( mission ) ) mission = TakeJob ( SatelliteJobs::LOOKAWAY );
		}
		printf ( "Driver: check satellite again %s, %d without a second pass, %d too late, %d beside the place\n", tried > 200 ? "many" : "few", tried - found, tried - intime, tried - over + beside );
		RemoveJobs ();
	}
	else if ( name == "gone" ) {
		Mission *mission = TakeJob ( SatelliteJobs::LISTEN );
		std::string const old = mission->completionA;
		int const mails = MailsWith ( "Another satellite" );
		sats.BringDown ( sats.SlotOf ( old.c_str () ) );
		printf ( "Driver: check satellite gone listen: %s, %d mail\n", Running ( mission ) && old != mission->completionA && sats.SlotOf ( mission->completionA ) != -1 ? "another satellite" : "the old one", MailsWith ( "Another satellite" ) - mails );
		Restore ();
		mission = TakeJob ( SatelliteJobs::LOOKAWAY );
		int before = Me ()->GetBalance (), payment = mission->payment;
		sats.BringDown ( sats.SlotOf ( mission->completionA ) );
		printf ( "Driver: check satellite gone lookaway: %s\n", !Running ( mission ) && Me ()->GetBalance () == before + payment ? "paid" : "not paid" );
		Restore ();
		mission = TakeJob ( SatelliteJobs::BURN );
		before = Me ()->GetBalance ();
		payment = mission->payment;
		sats.BringDown ( sats.SlotOf ( mission->completionA ) );
		printf ( "Driver: check satellite gone burn: %s\n", Report ( mission, NULL ) && Me ()->GetBalance () == before + payment ? "paid" : "not paid" );
		Restore ();
		mission = Offer ( SatelliteJobs::LISTEN );
		sats.BringDown ( sats.SlotOf ( mission->completionA ) );
		printf ( "Driver: check satellite gone offered: %s\n", SatelliteJobs::Offered () == 0 ? "gone from the list" : "still in the list" );
		Restore ();
	}
	else if ( name == "route" ) {
		Chosen const chosen = Visit ( false, 3 );
		Leave ();
		sats.BringDown ( chosen.slot );
		Me ()->LoadConnection ();
		Routes::Open ();
		printf ( "Driver: check satellite route %s, still running\n", Me ()->GetRemoteHost ()->GetComputer ()->ip == sats.stations [chosen.station] ? "ends at the station" : "ends elsewhere" );
		if ( Me ()->IsConnected () ) Leave ();
		Line ()->Reset ();
		Restore ();
	}
	else if ( name == "operator" ) {
		Mission *mission = Offer ( SatelliteJobs::BURN );
		int const slot = sats.SlotOf ( mission->completionA );
		RemoveJobs ();
		sats.KeyPlace ( slot )->SetIsRunning ( false );
		sats.CheckKeys ();
		mission = NULL;
		for ( int i = 0; i < 200 && !mission; ++i ) {
			mission = TakeJob ( SatelliteJobs::BURN );
			if ( sats.SlotOf ( mission->completionA ) != slot ) { RemoveJobs (); mission = NULL; }
		}
		bool const key = sats.KeyPlace ( slot ) == sats.Comp ( slot ) && KeyFile ( sats.Comp ( slot )->databank, sats.Name ( slot ) );
		GoTo ( slot, -1, false, 0 );
		SelectKey ( slot );
		bool const works = sats.KeyAccepted ( slot );
		sats.BringDown ( slot );
		printf ( "Driver: check satellite operator %s, %s, %s\n", mission ? "offered" : "not offered", key && works ? "key in the satellite" : "no key", mission && Report ( mission, NULL ) ? "paid" : "not paid" );
		Restore ();
	}
	else if ( name == "targets" ) {
		bool listed = true, own = false, needed = false;
		int made = 0;
		for ( int i = 0; i < 200; ++i ) {
			if ( i % 10 == 0 ) { RemoveJobs (); Offer ( SatelliteJobs::LISTEN ); TakeJob ( SatelliteJobs::LOOKAWAY ); }
			Mission *mission = Offer ( SatelliteJobs::BURN );
			if ( !mission ) continue;
			++made;
			int const slot = sats.SlotOf ( mission->completionA );
			if ( !Satellites::Listed ( slot ) ) listed = false;
			if ( strcmp ( sats.Comp ( slot )->companyname, mission->employer ) == 0 ) own = true;
			TakeOff ( mission );
			mission->Deleteme ( true );
			for ( size_t j = 0; j < Uplink ()->missions.size (); ++j ) if ( SatelliteJobs::Needs ( Uplink ()->missions.get (j), slot ) ) needed = true;
			for ( size_t j = 0; j < Me ()->missions.size (); ++j ) if ( SatelliteJobs::Needs ( Me ()->missions.get (j), slot ) ) needed = true;
		}
		printf ( "Driver: check satellite targets %d draws: %s, %s of the client, %s needed by another\n", made, listed ? "listed" : "secret ones", own ? "sometimes" : "never", needed ? "sometimes" : "never" );
		RemoveJobs ();
		Offer ( SatelliteJobs::BURN );
		printf ( "Driver: check satellite targets 2 at once: %s\n", Offer ( SatelliteJobs::BURN ) ? "yes" : "no" );
		for ( int i = 0; i < 2; ++i ) {
			Restore ();
			sats.BringDown ( i ? 4 : 0 );
			bool wrong = false;
			for ( int j = 0; j < 100; ++j ) {
				Mission *mission = SatelliteJobs::Generate ( AnyCompany (), SatelliteJobs::BURN );
				if ( !mission ) continue;
				int const slot = sats.SlotOf ( mission->completionA );
				if ( i ? ( Satellites::Controls ( slot ) & Satellites::CAMERA ) != 0 : Satellites::Kind ( slot ) == Satellites::RELAY ) wrong = true;
				RemoveJobs ();
			}
			printf ( "Driver: check satellite targets %s: %s\n", i ? "2 cameras left" : "3 relays left", wrong ? "one of them" : i ? "no camera" : "no relay" );
		}
		Restore ();
	}
	else if ( name == "ship" ) {
		Mission *mission = NULL;
		for ( int i = 0; i < 300 && !mission; ++i ) {
			mission = TakeJob ( SatelliteJobs::PICTURE );
			if ( sats.places [sats.PlaceOf ( mission->completionA )].kind != Satellites::SHIP ) { RemoveJobs (); mission = NULL; }
		}
		int const place = sats.PlaceOf ( mission->completionA );
		Orbits::Spot const then = sats.PlaceSpot ( place, Now () );
		std::ostringstream contents;
		contents << sats.PictureOf ( 4, then ) << ";@" << Now ();
		Data *file = NewFile ( "picture", 2 );
		file->SetContents ( contents.str ().c_str () );
		for ( int i = 0; i < 100 && Orbits::Distance ( then, sats.PlaceSpot ( place, Now () ) ) < 5; ++i ) SetClock ( Now () + 3600 );
		bool const moved = Orbits::Distance ( then, sats.PlaceSpot ( place, Now () ) ) >= 5;
		printf ( "Driver: check satellite ship %s\n", !moved ? "it does not move" : Report ( mission, file ) ? "paid" : Answer ().c_str () );
		RemoveJobs ();
	}
	else if ( name == "keep" ) {
		int const before = PlaceFiles ();
		SetClock ( Now () + 60 * 86400L );
		MissionGenerator::ExpireFiles ();
		printf ( "Driver: check satellite keep %d %d\n", before, PlaceFiles () );
	}
	else if ( name == "tidy" ) {
		Mission *mission = TakeJob ( SatelliteJobs::FETCH );
		Computer *comp = At ( mission->completionA );
		comp->databank.setSize ( 200 );
		for ( int i = 0; i < 30; ++i ) {
			char title [32];
			UplinkSnprintf ( title, sizeof ( title ), "old-%d.log", i );
			comp->databank.insert ( NewFile ( title, 2 ) );
		}
		SatelliteJobs::Daily ();
		printf ( "Driver: check satellite tidy %d files, %s\n", (int) comp->databank.NumDataFiles (), comp->databank.ContainsData ( mission->completionB ) ? "the one of the job too" : "without the one of the job" );
		RemoveJobs ();
	}
	else if ( name == "kept" ) {														// After loading the game
		for ( size_t i = 0; i < Me ()->missions.size (); ++i )
			if ( Me ()->missions.get (i)->TYPE == MISSION_SATELLITE ) printf ( "Driver: check satellite kept pass %s\n", Me ()->missions.get (i)->completionD );
	}
	else if ( name == "loaded" ) {
		sats.explained = 37;
		DataFormat data;
		sats.Save ( &data );
		Satellites other;
		other.Load ( &data );
		Mission *mission = TakeJob ( SatelliteJobs::LOOKAWAY );
		SaveNow ();
		printf ( "Driver: check satellite loaded %s, pass %s\n", other.explained == 37 ? "same kinds explained" : "others explained", mission->completionD );
		if ( value == "keep" ) return;													// It is in the saved game then
		RemoveJobs ();
	}

}

// ============================================================================
// Secrets

static Data *PictureWith ( char kind, long &key )							// From the memories of the satellites.  New ones until there is one
{

	Satellites &sats = TheSatellites ();
	for ( int tries = 0; tries < 200; ++tries )
		for ( int slot = 4; slot < 8; ++slot ) {
			DataBank &bank = sats.Comp ( slot )->databank;
			for ( size_t i = 0; i < bank.GetDataSize (); ++i ) {
				Data const *file = bank.GetDataFile (i);
				if ( !Pictures::IsPicture ( file ) || Pictures::MarkOf ( file ).empty () || Pictures::MarkOf ( file ) [0] != kind || Pictures::TakenAt ( file ) <= key ) continue;
				key = Pictures::TakenAt ( file );
				return CopyOfFile ( file );
			}
			Secrets::NewPictures ( slot );
		}
	return NULL;

}

static Data *InLantern ( char const *title )
{

	return TheSatellites ().Comp ( 8 )->databank.get ( title );

}

static std::string LastText ()
{

	Data const *file = InLantern ( "last_entry.txt" );
	return file ? FileTexts::Read ( file ) : "";

}

static void SecretSteps ( std::string const &name )
{

	Satellites &sats = TheSatellites ();
	Secrets &secrets = TheSecrets ();
	std::string note;

	if ( name == "noname" ) {
		int const place = 3;
		VLocation *vl = game->GetWorld ()->GetVLocation ( sats.places [place].ip.c_str () );
		std::string const before = sats.PlaceName ( place );
		bool const shown = vl->displayed;
		GoTo ( -1, place, false, Satellites::TRANSPONDER );
		printf ( "Driver: check satellite noname %s, %s, then %s, %s\n", before.c_str (), shown ? "on the map" : "not on the map", sats.PlaceName ( place ) == vl->GetComputer ()->name ? "a name of its own" : "no name", vl->displayed ? "on the map" : "not on the map" );
		Leave ();
	}
	else if ( name == "numbers" ) {

		// Over a station with a rented pass of another one

		int station = -1;
		Orbits::Pass pass;
		for ( int i = 0; i < NUM_STATIONS && station == -1; ++i )
			if ( Orbits::NextPass ( sats.satellites [9].orbit, sats.ReceiverSpot ( i ), sats.ReceiverSpot ( i ), Satellites::HoldOf ( 2 ), 200, Now () + 1000, Now () + 5 * 86400, pass ) && pass.start > Now () ) station = i;
		SetClock ( pass.start + 20 );
		sats.Update ();
		RentNow ( station, 0, pass.end - Now () );
		bool heard [2];
		for ( int version = 1; version <= 2; ++version ) {
			heard [version - 1] = false;
			for ( int i = 0; i < 8; ++i ) if ( SdrTuner::Strength ( 9, station, version, Now () + i ) > 0 ) heard [version - 1] = true;
		}
		RoomFor ( 2 );
		sats.Lock ( station, 9, 2 );
		DownlinkRecorder *task = (DownlinkRecorder *) NewProgram ( "Downlink_Recorder", 2 );
		task->Start ();
		Record ( task, 200 );
		Data const *file = Recorded ();
		std::string const code = ( (LogInRecord *) sats.Comp ( 7 )->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) )->getPassword ();
		std::string const text = file ? FileTexts::Read ( file ) : "";
		std::string read;
		size_t at = text.find ( "DIGITS\n\n" );
		for ( at = at == std::string::npos ? text.size () : at + 8; at + 1 < text.size () && isdigit ( (unsigned char) text [at] ); at += 3 ) {
			int const number = atoi ( text.substr ( at, 2 ).c_str () );
			read += (char) ( number <= 26 ? 'a' + number - 1 : '0' + number - 30 );
		}
		int const hint = file ? FileTexts::Hint ( file, note ) : 0;
		printf ( "Driver: check satellite numbers v1 %s, v2 %s;%s;%s;%s\n", heard [0] ? "yes" : "no", heard [1] ? "yes" : "no", read == code ? "the digits are the code" : ( read + " is not " + code ).c_str (), hint == FileTexts::LOGIN ? "can be copied to the notes" : "no note",
				 note.find ( sats.satellites [7].ip + "\nName: admin\nCode: " + code ) != std::string::npos ? "opens the spy satellite" : "opens nothing" );
	}
	else if ( name == "pictures" ) {
		int made = 0, ships = 0, sheets = 0;
		for ( int i = 0; i < 100; ++i )
			for ( int slot = 4; slot < 8; ++slot ) {
				Secrets::NewPictures ( slot );
				DataBank &bank = sats.Comp ( slot )->databank;
				for ( size_t j = 0; j < bank.GetDataSize (); ++j ) {
					Data const *file = bank.GetDataFile (j);
					if ( !Pictures::IsPicture ( file ) ) continue;
					++made;
					std::string const mark = Pictures::MarkOf ( file );
					if ( mark == "S" && Pictures::Subject ( file ) == Pictures::SHIP ) ++ships;
					if ( !mark.empty () && mark [0] == 'L' && Pictures::Subject ( file ) == Pictures::PLATFORM ) ++sheets;
				}
			}
		long before = 0, after = 0;
		for ( int i = 0; i < 2; ++i ) {
			DataBank &bank = sats.Comp ( 4 )->databank;
			long &newest = i ? after : before;
			for ( size_t j = 0; j < bank.GetDataSize (); ++j ) newest = std::max ( newest, Pictures::IsPicture ( bank.GetDataFile (j) ) ? Pictures::TakenAt ( bank.GetDataFile (j) ) : 0L );
			if ( i == 0 ) Until ( Now () + 30 * 86400L );
		}
		printf ( "Driver: check satellite pictures %d %d %d %d\n", made, ships, sheets, after > before ? 1 : 0 );
	}
	else if ( name == "sheet" ) {
		long key = 0;
		Data *file = PictureWith ( 'L', key );
		int const hint = FileTexts::Hint ( file, note );
		bool works = false;
		for ( size_t i = 0; i < sats.places.size (); ++i )
			if ( note.find ( sats.places [i].ip + "\nName: admin\nCode: " + ( (LogInRecord *) At ( sats.places [i].ip.c_str () )->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) )->getPassword () ) != std::string::npos ) works = true;

		// The paper makes another picture

		int columns, rows, different = 0;
		std::string const with = file->contents, without = with.substr ( 0, with.find ( ";#" ) );
		std::vector <unsigned char> one;
		unsigned char const *pixels = Pictures::Pixels ( with.c_str (), columns, rows );
		one.assign ( pixels, pixels + columns * rows );
		pixels = Pictures::Pixels ( without.c_str (), columns, rows );
		for ( int i = 0; i < columns * rows; ++i ) if ( pixels [i] != one [i] ) ++different;
		printf ( "Driver: check satellite sheet %s, %s, seen: %d\n", Pictures::Subject ( file ) == Pictures::PLATFORM ? "a platform" : "something else", hint == FileTexts::LOGIN && works ? "login works" : "no login", different >= 4 && different <= 120 ? 1 : different );
		file->Deleteme ( true );
	}
	else if ( name == "show" ) {
		long key = 0;
		Data *file = PictureWith ( 'L', key );
		RoomFor ( 3 );
		Files ().insert ( file );
		Viewer ( file );
	}
	else if ( name == "ship" ) {
		long key = 0;
		Data *file = PictureWith ( 'S', key );
		FileTexts::Opened ( file );
		int const hint = FileTexts::Hint ( file, note );
		std::string const number = secrets.tip.number;
		FreightRecord *record = Freight::Find ( number.c_str () );
		Date later;
		later.SetDate ( &(game->GetWorld ()->date) );
		later.AdvanceDay ( 4 );
		bool const waits = record && record->getDeparture ()->After ( &later ) && hint != FileTexts::NOTHING && note.find ( number ) != std::string::npos;
		int const before = Me ()->GetBalance (), mails = MailsWith ( "A gift from the sea" ), sum = secrets.tip.sum;
		Until ( Now () + 1 );
		bool const early = Me ()->GetBalance () != before;
		if ( record ) {
			Freight::Change ( number.c_str (), "Receiver", secrets.tip.receiver.c_str () );
			Freight::Change ( number.c_str (), "Destination", secrets.tip.city.c_str () );
		}
		Until ( Now () + 1 );
		bool const paid = !early && Me ()->GetBalance () == before + sum;
		int const more = MailsWith ( "A gift from the sea" ) - mails;
		FileTexts::Opened ( file );
		Until ( Now () + 1 );
		printf ( "Driver: check satellite ship %s, %s, %s, %s;%d\n", waits ? "waits for days" : "does not wait", paid ? "paid" : "not paid", more == 1 ? "one mail" : "no mail",
				 secrets.tip.number.empty () && Me ()->GetBalance () == before + sum && FileTexts::Hint ( file, note ) == FileTexts::NOTHING ? "and not again" : "and again", sum );
		file->Deleteme ( true );
	}
	else if ( name == "domains" ) {
		std::vector <Company *> const all = Companies ();
		std::vector <std::string> domains;
		bool dots = true, different = true;
		for ( size_t i = 0; i < all.size (); ++i ) {
			std::string const domain = NameGenerator::GenerateEmailDomain ( all [i]->name );
			if ( domain.empty () || domain.find ( '.' ) != std::string::npos ) dots = false;
			if ( std::find ( domains.begin (), domains.end (), domain ) != domains.end () ) different = false;
			domains.push_back ( domain );
		}
		printf ( "Driver: check satellite domains %s.net, %s, %s\n", NameGenerator::GenerateEmailDomain ( "Candela Tech." ), dots ? "every address has one dot" : "some have more dots", different ? "all are different" : "some are the same" );
	}
	else if ( name == "memory" ) {
		Until ( Now () + 7 * 3600 );
		DataBank &bank = sats.Comp ( 8 )->databank;
		int messages = 0, known = 0, used = 0;
		for ( size_t i = 0; i < bank.GetDataSize (); ++i ) {
			Data const *file = bank.GetDataFile (i);
			if ( !file ) continue;
			used += file->size;
			if ( Secrets::IsText ( file ) ) ++messages;
			std::string const text = FileTexts::Read ( file ), last = text.substr ( text.rfind ( '\n' ) + 1 );
			DArray <Person *> *people = game->GetWorld ()->people.ConvertToDArray ();
			for ( size_t j = 0; j < people->size (); ++j )
				if ( people->valid (j) && people->get (j)->GetOBJECTID () == OID_AGENT && last == ( (Agent *) people->get (j) )->handle ) { ++known; break; }
			delete people;
		}
		printf ( "Driver: check satellite memory %d %d %d\n", messages, known, (int) bank.GetSize () - used );
	}
	else if ( name == "upload" ) {
		RoomFor ( 12 );
		Files ().insert ( NewFile ( "aa-mine", 10 ) );
		UplinkTask *task = Begin ( "File_Copier", 3, Files (), Files ().get ( "aa-mine" ) );
		for ( int j = 0; j < 500 && ( (FileCopier *) task )->GetState () != FILECOPIER_WAITINGFORTARGET; ++j ) task->Tick ( 10 );
		DataBank &bank = sats.Comp ( 8 )->databank;
		for ( int visit = 0; visit < 4 && !InLantern ( "aa-mine" ); ++visit ) {						// It can take more than one pass
			GoTo ( 8, -1, true, 0 );
			if ( visit ) task = Begin ( "File_Copier", 3, Files (), Files ().get ( "aa-mine" ) );
			for ( int j = 0; j < 500 && ( (FileCopier *) task )->GetState () != FILECOPIER_WAITINGFORTARGET; ++j ) task->Tick ( 10 );
			task->SetTarget ( &bank, BUTTON, (int) bank.FindValidPlacement ( 10 ) );
			double carried = 0;
			int took;
			CopyLoop ( task, 400, "aa-mine", 1, bank, carried, took );
			Leave ();
		}
		printf ( "Driver: check satellite upload %s\n", InLantern ( "aa-mine" ) ? "there" : "not there" );
	}
	else if ( name == "seized" ) {
		Box ()->databank.Format ();
		Until ( Now () + 60 * 86400L );
		MissionGenerator::ExpireFiles ();
		printf ( "Driver: check satellite seized %s\n", InLantern ( "aa-mine" ) ? "still there" : "gone" );
	}
	else if ( name == "thief" ) {
		RoomFor ( 20 );
		for ( int i = 0; i < 3; ++i ) {
			Files ().insert ( NewFile ( "aa-data-71", 2 ) );
			game->GetWorld ()->plotgenerator.breakin.Take ();
		}
		printf ( "Driver: check satellite thief %s\n", InLantern ( "aa-mine" ) ? "still there" : "gone" );
	}
	else if ( name == "entry" ) {
		Prototypes &prototypes = game->GetWorld ()->plotgenerator.prototypes;
		std::string const before = LastText ();
		bool const nothing = FileTexts::Hint ( InLantern ( "last_entry.txt" ), note ) == FileTexts::NOTHING;
		Me ()->rating.uplinkrating = 9;
		prototypes.Look ();
		secrets.Daily ();
		std::string const text = LastText ();
		bool const copied = FileTexts::Hint ( InLantern ( "last_entry.txt" ), note ) == FileTexts::PROTOTYPE;
		Computer const *comp = At ( prototypes.Where ( secrets.told.c_str () ).c_str () );
		std::string flat = text;
		std::replace ( flat.begin (), flat.end (), '\n', ' ' );
		bool const where = comp && ( flat.find ( comp->companyname ) != std::string::npos || flat.find ( comp->name ) != std::string::npos );
		printf ( "Driver: check satellite entry %s, then %s, %s, %s\n", nothing && before.find ( "nothing today" ) != std::string::npos ? "nothing at first" : "something at first",
				 !secrets.told.empty () && flat.find ( secrets.told ) != std::string::npos ? "a prototype" : "no prototype", where ? "where it is" : "not where it is", copied ? "can be copied to the notes" : "no note" );
	}
	else if ( name == "once" ) {

		// Somebody else was faster, and then the player

		Prototypes &prototypes = game->GetWorld ()->plotgenerator.prototypes;
		std::string const first = secrets.told;
		Computer *comp = At ( prototypes.Where ( first.c_str () ).c_str () );
		if ( comp ) DeleteFile ( comp, first.c_str () );
		prototypes.Look ();
		secrets.Daily ();
		std::string const second = secrets.told, text = LastText ();
		Prototype const *wanted = Prototypes::Get ( second.c_str () );
		RoomFor ( 20 );
		if ( wanted ) {
			Data *file = new Data ();
			file->SetTitle ( wanted->title );
			file->SetDetails ( DATATYPE_PROGRAM, wanted->size, 0, 0, 0, 1.0f, wanted->softwareTYPE );
			Files ().insert ( file );
		}
		prototypes.Look ();
		Leave ();
		prototypes.Look ();
		secrets.Daily ();
		secrets.Daily ();
		printf ( "Driver: check satellite once found: %s, lost: %s\n", wanted && LastText () == text ? "the same text" : "another text", !second.empty () && second != first ? "another one" : "the same one" );
	}
	else if ( name == "prototypes" ) {
		Prototypes &prototypes = game->GetWorld ()->plotgenerator.prototypes;
		int free = 0;
		while ( Prototypes::Owned ( Prototypes::Get ( free ).title ) ) ++free;								// From the step before
		Prototype const &one = Prototypes::Get ( free );
		int count [2] = { 0, 0 };
		Computer *remote = NULL;
		for ( int i = 0; i < 2; ++i ) {
			if ( i ) Take ( "SDR_Tuner", 1 );
			for ( int j = 0; j < 300; ++j ) {
				Computer *home = prototypes.Home ( one );
				if ( !home || sats.PlaceOf ( home->ip ) == -1 ) continue;
				++count [i];
				if ( sats.GetPlace ( sats.PlaceOf ( home->ip ) ).known && Relations::Ordinary ( Named ( home->companyname ) ) ) remote = home;		// Nobody talks about the others
			}
		}
		bool named = false;
		if ( remote ) {
			prototypes.Put ( one, remote );
			for ( int i = 0; i < 100 && !named; ++i ) {
				std::string title, where;
				named = prototypes.Hint ( title, where, true ) && title == one.title && where == remote->name;
			}
			for ( int i = 0; i < 100; ++i ) {
				std::string title, where;
				if ( prototypes.Hint ( title, where, false ) && where == remote->name ) named = false;
			}
		}
		printf ( "Driver: check satellite prototypes %d %d %d\n", count [0], count [1], named ? 1 : 0 );
	}
	else if ( name == "save" || name == "loaded" ) {
		if ( name == "save" ) {
			long key = 0;
			Until ( Now () + 7 * 3600 );
			FileTexts::Opened ( PictureWith ( 'S', key ) );
			secrets.told = "Test";
			secrets.Dirty ();
			SaveNow ();
		}
		printf ( "Driver: check satellite %s %s %s %s %d %ld %d %s\n", name.c_str (), secrets.tip.number.c_str (), secrets.tip.receiver.c_str (), secrets.tip.city.c_str (), secrets.tip.sum, secrets.tip.picture, secrets.filled ? 1 : 0, secrets.told.c_str () );
	}

}

// For a busy agent: one job over a satellite, of each kind in turn

bool SatelliteDay ( int number )
{

	int const kind = number % SatelliteJobs::NUM_KINDS;
	Mission *mission = TakeJob ( kind );
	if ( !mission ) {
		printf ( "Driver: check sky %s not offered\n", JOBNAMES [kind] );
		return false;
	}
	GiveMoney ();
	Data *file = DoJob ( mission, kind, false );
	if ( Me ()->IsConnected () ) Leave ();
	bool const done = !Running ( mission ) || Report ( mission, file );
	if ( !done ) printf ( "Driver: check sky %s not done: %s\n", JOBNAMES [kind], file ? Answer ().c_str () : "no file" );
	RemoveJobs ();
	return done;

}

// ============================================================================
// What a review has found

static int TracesOf ( LList <Mission *> &list, std::string const &ip )
{

	int count = 0;
	for ( size_t i = 0; i < list.size (); ++i ) if ( list.valid (i) && list.get (i)->TYPE == MISSION_TRACEUSER && ip == list.get (i)->completionA ) ++count;
	return count;

}

static void Settle ()													// Events that a jump of the clock has passed, or the clock would go back to them
{

	for ( int i = 0; i < 50; ++i ) game->GetWorld ()->Update ();

}

static void TickClock ()													// As fast as the game is set
{

	Date &date = game->GetWorld ()->date;
	date.previousupdate = (int) EclGetAccurateTime () - 2000;
	date.Update ();
	TheSatellites ().Update ();

}

static std::string PlaceOnceInSight ( bool known )
{

	Satellites const &sats = TheSatellites ();
	for ( size_t i = 0; i < sats.places.size (); ++i ) if ( sats.places [i].known == known ) return sats.places [i].ip;
	return "";

}

static std::string HintOnly ( std::string const &ip, bool places )			// With nothing but a prototype there
{

	Prototypes &prototypes = game->GetWorld ()->plotgenerator.prototypes;
	prototypes.places.clear ();
	prototypes.Put ( Prototypes::Get ( 0 ), At ( ip.c_str () ) );
	std::string title, where;
	bool const found = places ? prototypes.Hint ( title, where, true ) : prototypes.Hint ( title, where );
	return found ? where : "";

}

static void ReviewSteps ( std::string const &step )
{

	Satellites &sats = TheSatellites ();
	std::string const name = step.substr ( 0, step.find ( ':' ) ), value = step.find ( ':' ) == std::string::npos ? "" : step.substr ( step.find ( ':' ) + 1 );
	if ( name != "second" && Me ()->IsConnected () ) Leave ();

	if ( name == "police" ) {
		int const slot = 4;
		std::string const ip = sats.satellites [slot].ip;
		Agent *other = NULL;
		while ( !other || other == (Agent *) Me () || other->missions.size () > 0 ) other = WorldGenerator::GetRandomAgent ();
		for ( int i = 0; i < 3; ++i ) {
			MissionGenerator::Generate_TraceHacker ( sats.Comp ( slot ), other, &(game->GetWorld ()->date), 5 );
			if ( i == 2 ) break;
			for ( size_t j = Uplink ()->missions.size (); j-- > 0; )
				if ( Uplink ()->missions.get (j)->TYPE == MISSION_TRACEUSER && ip == Uplink ()->missions.get (j)->completionA ) {
					Mission *mission = Uplink ()->RemoveMission ( (int) j );
					if ( i == 0 )	Me ()->GiveMission ( mission );
					else			other->GiveMission ( mission );
				}
		}
		int const list = TracesOf ( Uplink ()->missions, ip ), own = TracesOf ( Me ()->missions, ip ), others = TracesOf ( other->missions, ip ), mails = MailsWith ( "Nothing left to trace" );
		sats.BringDown ( slot );
		if ( other->missions.size () > 0 ) other->AttemptMission ();
		ArrestEvent *arrest = new ArrestEvent ();
		arrest->SetName ( other->name );
		arrest->SetIP ( ip.c_str () );
		arrest->SetReason ( "unauthorised systems access" );
		arrest->Run ();
		printf ( "Driver: check review police before %d %d %d, after %d %d %d, %d mail, arrest %s\n", list, own, others, TracesOf ( Uplink ()->missions, ip ), TracesOf ( Me ()->missions, ip ), TracesOf ( other->missions, ip ),
				 MailsWith ( "Nothing left to trace" ) - mails, other->GetStatus () == PERSON_STATUS_INJAIL ? "without it" : "impossible" );
		arrest->Deleteme ( true );
	}
	else if ( name == "fast" ) {
		double carried [2] = { 0, 0 };
		Chosen const chosen = AtPlace ();
		long const begin = Now ();
		for ( long now = begin; now < chosen.pass.end; ++now ) { carried [0] += sats.Speed (); SetClock ( now + 1 ); sats.MoveAll (); }
		SetClock ( begin );
		sats.MoveAll ();
		Settle ();
		game->SetGameSpeed ( atoi ( value.c_str () ) );
		for ( int i = 0; i < 2000 && Me ()->IsConnected (); ++i ) { TickClock (); carried [1] += sats.budget; }
		game->SetGameSpeed ( GAMESPEED_NORMAL );
		printf ( "Driver: check review fast %s: %d %d %d\n", value.c_str (), (int) carried [0], (int) carried [1], Me ()->IsConnected () ? 0 : 1 );
	}
	else if ( name == "recording" ) {
		RoomFor ( 4 );
		GoTo ( 0, -1, false, 0 );
		Leave ();
		Settle ();
		DownlinkRecorder *task = (DownlinkRecorder *) NewProgram ( "Downlink_Recorder", 2 );
		task->Start ();
		game->SetGameSpeed ( GAMESPEED_FAST );
		for ( int i = 0; i < 300 && !Recorded (); ++i ) { TickClock (); task->Tick ( 10 ); }
		game->SetGameSpeed ( GAMESPEED_NORMAL );
		printf ( "Driver: check review recording %s\n", Recorded () ? "complete" : task->says.c_str () );
		if ( !Recorded () ) printf ( "Driver: check recorder %d of %d, lock %d, %d\n", task->done, DownlinkRecorder::Seconds ( 2 ), sats.lockslot, sats.Locked () );
		SvbRemoveTask ( task );
	}
	else if ( name == "pause" ) {
		UplinkTask *tuner = NewProgram ( "SDR_Tuner", 3 );
		Visit ( false, 3 );
		game->SetGameSpeed ( GAMESPEED_PAUSED );
		SvbRemoveTask ( tuner );
		game->SetGameSpeed ( GAMESPEED_NORMAL );
		SetClock ( Now () + 1 );
		sats.Update ();
		printf ( "Driver: check review pause %s, %s\n", sats.lockslot == -1 ? "no lock" : "locked", Me ()->IsConnected () ? "line open" : "line cut" );
	}
	else if ( name == "saved" ) {
		Visit ( false, 3 );
		Leave ();
		bool const open = Routes::OpenTo ( IP_INTERNIC );
		printf ( "Driver: check review saved InterNIC is %s, %d places\n", open ? "open" : "closed", (int) Line ()->GetSize () );
		Leave ();
		Line ()->Reset ();
		Me ()->SaveConnection ();
	}
	else if ( name == "gone" ) {
		FromDish ( false );
		Box ()->RemoveHardware ( TRACKING_DISH );
		SetClock ( Now () + 1 );
		sats.Update ();
		printf ( "Driver: check review gone %s\n", Page ( false ).substr ( 0, Page ( false ).find ( '\n' ) ).c_str () );
	}
	else if ( name == "better" ) {
		for ( size_t i = Files ().GetDataSize (); i-- > 0; ) if ( Files ().GetDataFile (i) && strcmp ( Files ().GetDataFile (i)->title, "SDR_Tuner" ) == 0 ) Files ().RemoveDataFile (i);
		NewProgram ( "SDR_Tuner", 1 );
		Visit ( false, 1 );
		Take ( "SDR_Tuner", 3 );
		Gateway *gateway = Me ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
		gateway->AdjustRAM ();
		int const free = (int) gateway->freeram;
		gateway->AllocateRAM ( free );
		game->GetInterface ()->GetTaskManager ()->RunSoftware ( "SDR_Tuner", 3.0f );
		if ( EclGetButton ( "msgbox_title" ) ) remove_msgbox ();
		UplinkTask const *running = (UplinkTask *) SvbGetTask ( "SDR_Tuner" );
		printf ( "Driver: check review better v%d is still running, %s\n", running ? (int) running->version : 0, sats.lockslot != -1 ? "locked" : "no lock" );
		gateway->AllocateRAM ( -free );
	}
	else if ( name == "poor" || name == "second" ) {
		Box ()->curgatewaydef->SetMaxUpgrades ( 2 );
		if ( name == "poor" ) {
			Box ()->GiveHardware ( TRACKING_DISH );
			sats.PlaceDish ( 0 );
		}
		else {
			Box ()->RemoveHardware ( TRACKING_DISH );
			Box ()->GiveHardware ( PHASED_ARRAY );
			sats.dishready = 0;
		}
		Me ()->ChangeBalance ( ( name == "poor" ? 3000 : 90000 ) - Me ()->GetBalance (), "Test" );
		int const before = Me ()->GetBalance ();
		Shop ( TRACKING_DISH );
		HWSalesScreenInterface::AcceptClick ( NULL );
		bool const offered = CityRows () > 0;
		if ( offered ) ClickCity ( name == "poor" ? 2 : 4 );
		if ( EclGetButton ( "msgbox_title" ) ) remove_msgbox ();
		printf ( "Driver: check review %s %s, then %d credits", name.c_str (), offered ? "cities" : "no cities", before - Me ()->GetBalance () );
		if ( name == "second" ) printf ( ", %d device", (int) Box ()->GetNumUpgrades () );
		printf ( "\n" );
		Leave ();
	}
	else if ( name == "marks" ) {
		sats.rents.clear ();
		GiveMoney ();
		std::vector <Orbits::Pass> const passes = sats.Timetable ( 0, 30 );
		for ( size_t i = 1; i < passes.size () && sats.rents.size () < RENT_MOST; ++i ) sats.Mark ( 0, passes [i].slot, ( passes [i].start + passes [i].end ) / 2 );
		int const marked = (int) sats.rents.size ();
		bool const rented = sats.RentPass ( 0, passes [0].slot, ( passes [0].start + passes [0].end ) / 2 );
		int const all = (int) sats.rents.size ();

		// Somebody else was faster with this satellite

		Route ( At ( sats.stations [0].c_str () ), 1 );
		RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
		remote->RunScreen ( 2, At ( sats.stations [0].c_str () ) );
		StationScreenInterface *page = (StationScreenInterface *) remote->GetInterfaceScreen ();
		int row = 0;
		while ( row + 1 < (int) page->passes.size () && sats.FindRent ( 0, page->passes [row].slot, ( page->passes [row].start + page->passes [row].end ) / 2 ) ) ++row;
		sats.BringDown ( page->passes [row].slot );
		char button [32];
		UplinkSnprintf ( button, sizeof ( button ), "station_rent %d", row );
		StationScreenInterface::RentClick ( EclGetButton ( button ) );
		for ( int i = 0; i < 200; ++i ) { usleep ( 20000 ); EclUpdateAllAnimations (); }			// The text is being typed
		printf ( "Driver: check review marks %d marked, %s, %d in all, burned: %s\n", marked, rented ? "rented" : "not rented", all, EclGetButton ( "msgbox_text" ) ? EclGetButton ( "msgbox_text" )->caption : "nothing" );
		if ( EclGetButton ( "msgbox_title" ) ) remove_msgbox ();
		Leave ();
	}
	else if ( name == "tracker" ) {
		TraceTracker *tracker = (TraceTracker *) NewProgram ( "Trace_Tracker", atoi ( value.c_str () ) );
		FromDish ( false );
		Line ()->BeginTrace ();
		std::string captions [2];
		char button [64];
		UplinkSnprintf ( button, sizeof ( button ), "tracetracker_display %d", SvbLookupPID ( tracker ) );
		for ( int i = 0; i < 52; ++i ) {
			SetClock ( Now () + 1 );
			Line ()->Update ();
			tracker->lastupdate = 0;
			tracker->Tick ( 10 );
			if ( i == 20 ) captions [0] = EclGetButton ( button )->caption;
		}
		captions [1] = EclGetButton ( button )->caption;
		printf ( "Driver: check review tracker %s: %s, %s\n", value.c_str (), captions [0].c_str (), captions [1].c_str () );
		SvbRemoveTask ( tracker );
	}
	else if ( name == "known" ) {
		std::string const ip = PlaceOnceInSight ( false );
		bool const before = Me ()->HasLink ( ip.c_str () );
		sats.SetKnown ( sats.PlaceOf ( ip.c_str () ) );
		printf ( "Driver: check review known %s before, %s after\n", before ? "link" : "no link", Me ()->HasLink ( ip.c_str () ) ? "link" : "no link" );
	}
	else if ( name == "joblink" ) {
		int linked [3];
		for ( int kind = SatelliteJobs::PICTURE; kind <= SatelliteJobs::FALSIFY; ++kind ) {
			Mission const *mission = TakeJob ( kind );
			linked [kind - 1] = mission && Me ()->HasLink ( mission->completionA ) ? 1 : 0;
			RemoveJobs ();
		}
		printf ( "Driver: check review joblink picture %d, fetch %d, falsify %d\n", linked [0], linked [1], linked [2] );
	}
	else if ( name == "hint" ) {
		std::string const known = PlaceOnceInSight ( true );
		std::string unknown = PlaceOnceInSight ( false );
		printf ( "Driver: check review hint others %d, known place %d, unknown place %d\n", HintOnly ( known, false ).empty () ? 0 : 1, HintOnly ( known, true ) == At ( known.c_str () )->name ? 1 : 0, HintOnly ( unknown, true ).empty () ? 0 : 1 );
		game->GetWorld ()->plotgenerator.prototypes.places.clear ();
	}
	else if ( name == "expire" || name == "keyhome" ) {
		int slot = 4;
		Computer *home = sats.KeyPlace ( slot );
		if ( name == "expire" ) {
			bool renewed = false;												// Some of them have a job, or source code.  Those stay
			for ( size_t i = Uplink ()->missions.size (); i-- > 0; ) Uplink ()->RemoveMission ( (int) i )->Deleteme ( true );
			for ( int i = 0; i < 7 && !renewed; ++i ) {
				if ( !sats.Comp ( i ) ) continue;
				slot = i;
				home = sats.KeyPlace ( slot );
				if ( home->databank.generate ) generateRandomData ( home );
				sats.NewKey ( slot );
				Data *old = new Data ();
				old->SetTitle ( "zz-data-1" );
				old->SetDetails ( DATATYPE_DATA, 1 );
				if ( home->databank.FindValidPlacement ( old ) == (size_t) -1 ) home->databank.setSize ( home->databank.GetSize () + 4 );
				home->databank.insert ( old );
				char const *const group [] = { home->ip, home->gatewayip, home->serverip };				// All of them change together
				for ( int j = 0; j < 3; ++j ) if ( *group [j] && At ( group [j] ) ) At ( group [j] )->databank.lastused.SetDate ( 0, 0, 0, 1, 1, 2000 );
				MissionGenerator::ExpireFiles ();
				renewed = !home->databank.ContainsData ( "zz-data-1" );			// Their new files and the key are there at once
			}
			sats.CheckKeys ();
			printf ( "Driver: check review expire %s, key %s\n", renewed ? "renewed" : "kept", KeyFile ( home->databank, sats.Name ( slot ) ) ? "there" : "gone" );
		}
		else {
			home->SetIsRunning ( false );
			sats.NewKey ( slot );
			bool const inside = sats.KeyPlace ( slot ) == sats.Comp ( slot );
			home->SetIsRunning ( true );
			sats.NewKey ( slot );
			printf ( "Driver: check review keyhome %s, then %s\n", inside ? "in the satellite" : "elsewhere", sats.KeyPlace ( slot ) == home ? "at home" : "not at home" );
		}
	}
	else if ( name == "packed" ) {
		Mission *mission = TakeJob ( SatelliteJobs::FALSIFY );
		Computer *comp = At ( mission->completionA );
		DeleteFile ( comp, mission->completionB );
		Data *file = NewFile ( mission->completionB, 2 );
		file->SetCompression ( 1 );
		comp->databank.insert ( file );
		Report ( mission, NULL );
		printf ( "Driver: check review packed %s\n", Answer ().c_str () );
		RemoveJobs ();
	}

}

// ============================================================================
// Agents for the owner to play with

static void GiveKey ( int controls )										// Login and key of a satellite that can do this
{

	Satellites const &sats = TheSatellites ();
	for ( int slot = 0; Satellites::Listed ( slot ); ++slot ) {
		if ( !sats.Comp ( slot ) || !( Satellites::Controls ( slot ) & controls ) ) continue;
		GiveLogin ( sats.Comp ( slot ) );
		TakeKey ( slot );
		printf ( "Driver: check tester login and key of %s\n", sats.Comp ( slot )->name );
		return;
	}

}

static void TesterSteps ( std::string const &name )
{

	Satellites &sats = TheSatellites ();
	RemoveJobs ();
	sats.rents.clear ();
	Files ().setSize ( 64 );
	std::vector <int> kinds;
	if ( name == "first" ) {												// A station and the cheapest tools
		Me ()->rating.SetUplinkRating ( 5 );
		Take ( "SDR_Tuner", 1 );
		Take ( "Downlink_Recorder", 1 );
		Take ( "File_Viewer", 1 );
		kinds.push_back ( SatelliteJobs::LISTEN );
	}
	else if ( name == "places" ) {
		Me ()->rating.SetUplinkRating ( 7 );
		Take ( "SDR_Tuner", 2 );
		Take ( "Downlink_Recorder", 2 );
		Take ( "Link_Booster", 2 );
		Take ( "Orbit_Planner", 1 );
		Take ( "File_Viewer", 1 );
		Take ( "Decrypter", 7 );
		GiveKey ( Satellites::CAMERA );
		for ( size_t i = 0; i < sats.places.size (); ++i ) if ( sats.places [i].known && i % 2 == 0 ) GiveLogin ( At ( sats.places [i].ip.c_str () ) );
		kinds.push_back ( SatelliteJobs::PICTURE );
		kinds.push_back ( SatelliteJobs::FETCH );
		kinds.push_back ( SatelliteJobs::FALSIFY );
	}
	else {																	// With a dish
		Me ()->rating.SetUplinkRating ( 9 );
		Box ()->ExchangeGateway ( game->GetWorld ()->gatewaydefs.get (5) );
		Box ()->ExchangeGatewayComplete ();
		Files ().setSize ( 64 );
		Box ()->GiveHardware ( TRACKING_DISH );
		sats.PlaceDish ( 0 );
		Take ( "SDR_Tuner", 3 );
		Take ( "Downlink_Recorder", 2 );
		Take ( "Link_Booster", 3 );
		Take ( "Orbit_Planner", 1 );
		Take ( "Bearing_Scrambler", 2 );
		Take ( "File_Viewer", 1 );
		Take ( "Decrypter", 7 );
		GiveKey ( Satellites::CAMERA );
		GiveLogin ( sats.Comp ( 8 ) );
		kinds.push_back ( SatelliteJobs::LOOKAWAY );
		kinds.push_back ( SatelliteJobs::BURN );
		kinds.push_back ( SatelliteJobs::FETCH );
		Me ()->ChangeBalance ( 150000, "Savings" );
	}
	Me ()->ChangeBalance ( 30000, "Savings" );
	for ( int i = 0; i < NUM_STATIONS; ++i ) Me ()->GiveLink ( sats.stations [i].c_str () );
	for ( size_t i = 0; i < kinds.size (); ++i ) {
		Mission *mission = Offer ( kinds [i] );
		printf ( "Driver: check tester %s: %s\n", JOBNAMES [kinds [i]], mission ? mission->description : "not offered" );
	}

}

// ============================================================================
// The page where the command key is selected


static Chosen keyline;

static void KeyState ( std::string const &when )
{

	Satellites &sats = TheSatellites ();
	SatelliteScreenInterface *page = Inside ();
	int const slot = sats.LineSlot ();
	if ( !page || slot == -1 ) {
		printf ( "Driver: check satellite state %s: outside\n", when.c_str () );
		return;
	}
	int const ms = page->KeyTime ();
	std::string const text = page->control == Satellites::KEY && EclGetButton ( "satellite_text" ) ? OneLine ( EclGetButton ( "satellite_text" )->caption ) : "";
	printf ( "Driver: check satellite state %s: %s; %s; %s\n", when.c_str (), ms < 0 ? "no file" : ms < KeyAnimation::LENGTH ? "loading" : KeyAnimation::Word ( page->KeyEnding () ), sats.KeyAccepted ( slot ) ? "open" : "closed", text.c_str () );

}

// Copies of files with this key, in all states

static Data *KeyCopy ( int slot, std::string const &kind )
{

	Satellites &sats = TheSatellites ();
	int const other = slot == 6 ? 5 : 6;
	bool const foreign = kind.find ( "foreign" ) != std::string::npos;
	if ( kind.find ( "inside" ) != std::string::npos ) {		// Without the server of the operator
		sats.KeyPlace ( slot )->SetIsRunning ( false );
		sats.CheckKeys ();
	}
	Data *copy = TakeKey ( foreign ? other : slot );
	if ( kind.find ( "old" ) != std::string::npos ) sats.NewKey ( slot );
	if ( kind.find ( "locked" ) != std::string::npos ) copy->SetEncryption ( 3 );
	if ( kind.find ( "zipped" ) != std::string::npos ) copy->SetCompression ( 1 );
	if ( kind.find ( "damaged" ) != std::string::npos ) copy->SetCorrupt ( 1 );
	if ( kind.find ( "nokey" ) != std::string::npos ) copy->SetContents ( "somebody has written this" );
	if ( kind.find ( "nothing" ) != std::string::npos ) copy->SetContents ( NULL );
	return copy;

}

static int stripending = 0;

static void StripDraw ( EclButton *button, bool highlighted, bool clicked )
{

	static int const TIMES [] = { 300, 900, 1500, 2100, 2500 };
	for ( int i = 0; i < 5; ++i ) KeyAnimation::Draw ( button->x + i * 190, button->y, 180, TIMES [i], stripending, 3, 40, "command_ASTRA-4.key", "ASTRA-4" );

}

static void KeySteps ( std::string const &step )
{

	Satellites &sats = TheSatellites ();
	std::string const name = step.substr ( 0, step.find ( ':' ) ), value = step.find ( ':' ) == std::string::npos ? "" : step.substr ( step.find ( ':' ) + 1 );

	if ( name == "state" ) KeyState ( value );
	else if ( name == "enter" ) {								// A satellite, and this is the only file in the memory
		int const slot = value.find ( "relay" ) != std::string::npos ? 0 : value.find ( "weather" ) != std::string::npos ? 4 : value.find ( "spy" ) != std::string::npos ? 7 : 6;
		sats.KeyPlace ( slot );
		sats.CheckKeys ();
		keyline = Enter ( slot );
		for ( size_t i = Files ().GetDataSize (); i-- > 0; ) if ( Files ().GetDataFile (i) ) Files ().RemoveDataFile (i);
		if ( value != "empty" ) KeyCopy ( slot, value );
		printf ( "Driver: check satellite enter %s: %s of %s\n", value.c_str (), sats.Name ( slot ).c_str (), sats.Comp ( slot )->companyname );
		printf ( "Driver: check satellite keyplace %s: %s\n", value.c_str (), sats.KeyPlace ( slot ) == sats.Comp ( slot ) ? "satellite" : sats.KeyPlace ( slot )->name );
	}
	else if ( name == "controls" ) printf ( "Driver: check satellite controls %s: %s\n", value.c_str (), Opened ( sats.LineSlot () ).c_str () );
	else if ( name == "again" ) {								// The line ends in some way, and there is a new one
		int const slot = 6;
		if ( value == "disconnect" )		Leave ();
		else if ( value == "signal" )		sats.Cut ( "The signal is gone." );
		else if ( value == "link" || value == "hop" ) {
			for ( int i = 0; i < (int) sats.places.size () && sats.LinePlace () == -1; ++i ) sats.OpenLink ( sats.places [i].ip.c_str () );
			if ( sats.LinePlace () == -1 ) printf ( "Driver: check satellite no place in reach\n" );
			if ( value == "hop" ) {
				Connection *connection = Line ();
				connection->ReplaceVLocation ( connection->vlocations.size () - 2, sats.satellites [5].ip.c_str () );
				connection->ReplaceVLocation ( connection->vlocations.size () - 2, sats.satellites [slot].ip.c_str () );
			}
		}
		bool const during = sats.KeyAccepted ( slot );
		if ( sats.Locked () == -1 ) sats.Lock ( keyline.station, slot, 3 );
		OpenTo ( keyline );
		game->GetInterface ()->GetRemoteInterface ()->SetSecurity ( "admin", 1 );
		game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 1, sats.Comp ( slot ) );
		std::string const before = Opened ( slot );
		SelectKey ( slot );
		printf ( "Driver: check satellite again %s: %s, %s, %s\n", value.c_str (), during ? "open" : "closed", before.substr ( 0, 19 ).c_str (), Opened ( slot ).c_str () );
	}
	else if ( name == "place" ) {								// A time when a place is in reach, for the links
		for ( int i = 0; i < 400; ++i ) {
			keyline = Enter ( 6 );
			SetClock ( ( keyline.pass.start + keyline.pass.end ) / 2 - 60 );
			sats.Update ();
			int reached = 0;
			for ( size_t j = 0; j < sats.places.size (); ++j ) reached += sats.InReach ( 6, sats.PlaceSpot ( (int) j, Now () ), 60 );
			if ( reached && Me ()->IsConnected () ) break;
		}
		SelectKey ( 6 );
		printf ( "Driver: check satellite place %s\n", Opened ( 6 ).c_str () );
	}
	else if ( name == "change" ) {								// During the line
		int const slot = sats.LineSlot ();
		if ( value == "noticed" )		sats.Noticed ( sats.satellites [slot].ip.c_str () );
		else if ( value == "days" )		{ sats.satellites [slot].keyuntil = Now () - 1; sats.CheckKeys (); }
		else if ( value == "deleted" )	{ for ( size_t i = Files ().GetDataSize (); i-- > 0; ) if ( Files ().GetDataFile (i) ) Files ().RemoveDataFile (i); }
		else if ( value == "cut" )		{ sats.Cut ( "The signal is gone." ); }
		else if ( value == "decrypted" ) { for ( size_t i = 0; i < Files ().GetDataSize (); ++i ) if ( Files ().GetDataFile (i) ) Files ().GetDataFile (i)->SetEncryption ( 0 ); }
		else if ( value == "first" )	Files ().RemoveDataFile ( 0 );
		else if ( value == "new" )		KeyCopy ( slot, "nokey" )->SetTitle ( "aa-new" );
		else if ( value == "many" )		for ( int i = 0; i < 14; ++i ) {
			char title [32];
			UplinkSnprintf ( title, sizeof ( title ), "file-%02d", i );
			RoomFor ( 2 );
			KeyCopy ( slot, "nokey" )->SetTitle ( title );
		}
		else if ( value == "program" )	{
			Data *tool = new Data ();
			tool->SetTitle ( "Decrypter" );
			tool->SetDetails ( DATATYPE_PROGRAM, 1, 0, 0, 0, 1, SOFTWARETYPE_FILEUTIL );
			RoomFor ( 1 );
			Files ().insert ( tool );
		}
		printf ( "Driver: check satellite change %s\n", value.c_str () );
	}
	else if ( name == "logs" ) {
		static size_t before = 0;
		Computer *comp = sats.Comp ( 6 );
		if ( value == "before" ) before = comp->logbank.logs.used ();
		else printf ( "Driver: check satellite logs %d new, %s\n", (int) ( comp->logbank.logs.used () - before ), Line ()->TraceInProgress () ? "trace" : "no trace" );
	}
	else if ( name == "rows" ) {
		std::string text;
		for ( int i = 0; i < 20; ++i ) {
			char row [32];
			UplinkSnprintf ( row, sizeof ( row ), "satellite_file %d", i );
			if ( EclGetButton ( row ) && EclGetButton ( row )->caption [0] ) text += std::string ( EclGetButton ( row )->caption ) + "|";
		}
		printf ( "Driver: check satellite rows %s: %s %s; %s\n", value.c_str (), text.c_str (), ScrollBox::GetScrollBox ( "satellite_files" ) ? "scrolls" : "", EclGetButton ( "satellite_nofiles" ) ? EclGetButton ( "satellite_nofiles" )->caption : "" );
	}
	else if ( name == "scroll" ) {
		ScrollBox *box = ScrollBox::GetScrollBox ( "satellite_files" );
		if ( box ) box->ScrollDown ( 3 );
	}
	else if ( name == "stale" ) {								// The file of the first row goes, and somebody clicks before the page has seen it
		Files ().RemoveDataFile ( 0 );
		SatelliteScreenInterface::FileClick ( EclGetButton ( "satellite_file 0" ) );
		printf ( "Driver: check satellite stale %s\n", Inside ()->KeyTime () == -1 ? "nothing handed over" : "another file" );
	}
	else if ( name == "pass" ) {								// The shortest pass of a job, the slowest tools and the time at the keyboard

		int const slot = 6;
		keyline = Enter ( slot, 1 );
		long const rise = keyline.pass.start;
		SetClock ( rise + TUNER_LOCK [0] + 30 );
		sats.Update ();
		TakeKey ( slot );
		SetClock ( Now () + KeyAnimation::LENGTH / 1000 + 1 );
		SelectKey ( slot );
		Orbits::Spot const spot = sats.Position ( slot, Now () );
		sats.Aim ( slot, spot.x, spot.y );
		sats.TakePicture ( slot );
		RoomFor ( 4 );
		int const before = PicturesIn ( Files () );
		while ( Now () < rise + SATELLITE_LEAST_PASS && PicturesIn ( Files () ) == before && Me ()->IsConnected () ) Wait ( 1 );
		printf ( "Driver: check satellite pass picture %s, %d seconds left, trace %d\n", PicturesIn ( Files () ) > before ? "there" : "missing", (int) ( rise + SATELLITE_LEAST_PASS - Now () ), TRACE_TO_SATELLITE );

	}
	else if ( name == "frame" ) {								// For a film: the animation as it is after so many milliseconds
		SatelliteScreenInterface *page = Inside ();
		if ( !page || !page->began ) return;
		ActiveTime::SetPaused ( true );
		page->began = ActiveTime::Now () - atoi ( value.c_str () );
		page->answered = page->began + KeyAnimation::LENGTH;
	}
	else if ( name == "strip" ) {								// Pictures of one ending, side by side
		stripending = atoi ( value.c_str () );
		EclRemoveButton ( "satellite_strip" );
		EclRegisterButton ( 20, 420, 950, 190, "", "", "satellite_strip" );
		EclRegisterButtonCallbacks ( "satellite_strip", StripDraw, NULL, NULL, NULL );
	}

}

// ============================================================================


void SatelliteCheck ( char const *what, char const *step )
{

	std::string const name = what;
	if ( name == "orbits" )			OrbitCheck ( step );
	else if ( name == "world" )		WorldSteps ( step );
	else if ( name == "link" )		LinkSteps ( step );
	else if ( name == "screen" )	ScreenSteps ( step );
	else if ( name == "control" )	ControlSteps ( step );
	else if ( name == "select" )	KeySteps ( step );
	else if ( name == "copy" )		CopySteps ( step );
	else if ( name == "dish" )		DishSteps ( step );
	else if ( name == "tools" )		ToolSteps ( step );
	else if ( name == "job" )		JobSteps ( step );
	else if ( name == "secret" )		SecretSteps ( step );
	else if ( name == "tester" )		TesterSteps ( step );
	else if ( name == "review" )		ReviewSteps ( step );
	else							printf ( "Driver: check satellite %s is unknown\n", what );

}

#endif
