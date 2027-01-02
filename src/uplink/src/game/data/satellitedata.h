/*

  Satellite data

	All numbers about satellites: orbits, stations, prices, speeds and jobs

  */

#ifndef _included_satellitedata_h
#define _included_satellitedata_h

// ============================================================================
// Orbits

#define NUM_SATELLITES			10						// Relay 0-3, weather 4 and 5, communication 6, spy 7, LANTERN 8, number station 9
#define NUM_STATIONS			6
#define NUM_PLACES				7

#define SATELLITE_RADIUS		75						// Of the circle, in units of the world map
#define SATELLITE_LEAST_PASS	240						// Seconds.  Shorter passes are not worth the way
#define SATELLITE_WAIT_HOURS	8						// The next good one is never further away
#define ORBIT_DAYS				3						// That a changed orbit stays changed
#define ORBIT_MOST_MINUTES		20
#define ORBIT_MOVE_SECONDS		3600					// Until all of the change is there

struct OrbitDef
{
	int period;											// Seconds for one way across the map
	int direction;										// 1 = to the right, -1 = to the left
	float middle, height;								// Of the wave line
	float offset;										// Part of a round
};

struct StationDef
{
	char const *city;
	int x, y;
};

extern OrbitDef const SATELLITE_ORBITS [NUM_SATELLITES];
extern int const SATELLITE_HOLD [3];					// Percent of the circle that each version of the SDR_Tuner holds
extern StationDef const SATELLITE_STATIONS [NUM_STATIONS];				// On the first map
extern StationDef const SATELLITE_STATIONS_DEFCON [NUM_STATIONS];		// On the two others

// ============================================================================
// Satellites, stations and places

#define STATION_COMPANY			"Meridian Ground Stations"
#define PLACE_NEAREST			28						// Between a station and its place, in units of the map
#define PLACE_FARTHEST			42						// From 45 on there are not enough passes
#define PLACE_APART				20						// Between two places
#define SHIP_WAY				6						// That a ship moves around its home
#define PLACE_MEMORY			40						// GB
#define PLACE_FILES				12						// Then the oldest go
#define SATELLITE_MEMORY		24
#define TRACESPEED_SATELLITE	12
#define TRACESPEED_PLACE		12
#define TRACESPEED_BUNKER		8
#define BUNKER_LEVEL			3						// Of all its systems

// ============================================================================
// The line

#define RENT_PRICE				500						// One pass of one satellite
#define RENT_EARLY				300						// Seconds that the station waits before the satellite rises
#define RENT_MOST				12						// At once
#define PASS_WARNING			60						// Seconds: the clock stops so long before, and the warning comes so long before the end
#define PASS_STEP				5						// Seconds that the fast clock takes at once while a signal is locked
#define TIMETABLE_LEAST			120						// Shorter passes are not in it

// ============================================================================
// Inside a satellite

#define COMMANDKEY_DAYS			14						// Then there is another one
#define ORBIT_STEP				5						// Minutes
#define CAMERA_HOURS			12						// Until the operator turns it back
#define PICTURE_SIZE			2						// GB
#define PICTURE_WIDTH			16						// Units of the map
#define PICTURE_HEIGHT			8
#define PICTURE_KEPT_DAYS		7						// That a part of one waits
#define POWER_MORE				1.5f					// The link with all of it
#define POWER_LESS				0.5f					// And without.  Then pictures come twice as fast
#define NEXT_SATELLITE_DAYS		45						// After one has burned up
#define NEXT_SATELLITE_SOON		10						// When too few are left:
#define LEAST_RELAYS			3
#define LEAST_CAMERAS			2
#define BURN_SHARE				15						// Percent that its owner loses

// ============================================================================
// Jobs

struct SatelliteJobDef
{
	int rating, difficulty;
	int payment;										// Times the difficulty
};

extern SatelliteJobDef const SATELLITE_JOBS [6];		// In the order of SatelliteJobs

#define SATELLITE_JOB_CHANCE	12						// Percent, with every other new mission
#define SATELLITE_JOB_MOST		3						// In the list at once
#define SATELLITE_JOB_SOON		600						// Seconds after the last one was taken, then there is another
#define SATELLITE_JOB_DAYS		7						// After it was accepted
#define SATELLITE_JOB_LEAST_DAYS	5					// In this time there must be so many good passes:
#define SATELLITE_JOB_PASSES	6
#define SATELLITE_PASS_FROM		48						// Hours until the one that must see nothing
#define SATELLITE_PASS_UNTIL	96
#define SATELLITE_SECOND_FROM	20						// And until the second one
#define SATELLITE_SECOND_UNTIL	60

// ============================================================================
// Secrets

#define SECRET_PICTURE_CHANCE	33						// Percent of the pictures of others, half a ship and half a sheet of paper
#define LANTERN_ROOM			10						// GB for the files of the player
#define PLACE_PROTOTYPE_ONE_IN	3						// So many prototypes lie in a place without a cable

// ============================================================================
// The dish of the player

#define TRACKING_DISH			"Tracking Dish"			// Names of the hardware
#define PHASED_ARRAY			"Phased Array"
#define DISH_MOVE_PRICE			2000
#define DISH_MOVE_SECONDS		86400
#define TRACE_TO_SATELLITE		63						// Seconds of a live trace, whatever else is done. 3 of them are for the command key
#define TRACE_TO_PLACE			90

extern int const SCRAMBLER_SECONDS [2];
extern int const RECORDING_SECONDS [2];					// Of each version of the Downlink_Recorder
extern int const TUNER_LOCK [3];						// Seconds until each version has locked a signal
extern float const LINK_BOOST [3];						// Of the Link_Booster
#define PART_DAYS				7						// That a part of a file is kept
#define PART_MOST				40
extern int const LINK_SPEED [3];						// MB a second at best: station, Tracking Dish, Phased Array


#endif
