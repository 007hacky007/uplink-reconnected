/*

  Satellites

	Ten satellites cross the map, and seven places have no cable: whoever
	wants to go there needs one of them overhead.  The line to it comes from
	a rented ground station or from a dish of the player.
	Where they are follows from the date, see orbits.h

  */

#ifndef _included_satellites_h
#define _included_satellites_h

#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "game/data/satellitedata.h"

#include "world/date.h"
#include "world/generator/orbits.h"

class Company;
class Computer;
class Connection;
class Data;
class DataFormat;


class Satellites
{

public:

	enum { RELAY, WEATHER, COMMUNICATION, SPY, LANTERN, NUMBERS };					// Kinds of satellites
	enum { PLATFORM, POLAR, SHIP, BUNKER };											// Kinds of places
	enum { POWER_NORMAL, POWER_LINK, POWER_CAMERA };
	enum { TRANSPONDER = 1, CAMERA = 2, ORBIT = 4, POWER = 8, MEMORY = 16, LOG = 32,
		   KEY = 64 };																// What can be done in one. The key has a page, but is none of its controls

	struct Satellite
	{
		std::string ip;
		Orbits::Orbit orbit;														// And how somebody has changed it
		bool found;																	// Was locked once.  Only matters for those that are not listed
		std::string keyplace;														// Address of the computer that has its command key
		int key;																	// Its number, which changes
		long keyuntil;
		Orbits::Spot aim;															// Of the camera
		long aimuntil;																// 0 = nobody has turned it
		Orbits::Spot shotat;														// A picture that has begun, and so many MB of it
		float shot;
		long shotuntil;
		long launch;																// 0 = it is up there.  Otherwise it has burned up, and then comes the next one
		int power;																	// For this pass only.  Not saved
		long poweruntil;
		Satellite () : found (false), key (0), keyuntil (0), aimuntil (0), shot (0), shotuntil (0), launch (0), power (POWER_NORMAL), poweruntil (0) {}
	};

	struct Place
	{
		int kind;
		std::string ip;
		float x, y;																	// The home of a ship, which moves around it
		bool known;																	// To the player, or to everybody
	};

	struct Rent																		// Or a pass that was only marked for the clock
	{
		int slot, receiver;
		long start, end;
		long alarm;																	// The clock goes back to normal
		bool paid, rung;
	};

	struct Part																		// Of a file that has come over a satellite, or gone up
	{
		std::string ip, title;														// Of the other side
		int size;																	// GB
		bool up;
		float mq;
		long until;
	};

protected:

	std::vector <Satellite> satellites;												// NUM_SATELLITES, one for each orbit
	std::vector <std::string> stations;												// Addresses, NUM_STATIONS
	std::vector <Place> places;
	std::vector <Rent> rents;
	std::vector <Part> parts;
	Orbits::Spot dish;																// Where the dish of the player stands
	std::string dishcity;															// Empty = nowhere
	long dishready;																	// On its way until then
	mutable CrissCross::System::Mutex m;											// All this is saved by another thread

	// What the SDR_Tuner holds.  Not saved, after loading nothing is connected

	int lockslot, lockreceiver, lockversion;
	bool warned, opening;

	// What comes over the line

	float budget;																	// MB that arrived in the last second and that nobody has used
	long lastsecond;
	bool shooting;																	// The camera sends a picture
	std::string camerasays;

	// The command key that the satellite has accepted, for this line only.  Not saved

	int keyslot, keynumber;
	unsigned long keyline;

	long nextcheck;
	int explained;																	// One bit for each kind of job

protected:

	static void Dirty ();
	int PartOf ( Data const *file, bool up ) const;									// For the other side of the line, -1 = none
	void MakeStations ();
	void MakeSatellites ();
	void MakeSatellite ( int slot, std::string const &owner, std::string const &before = "" );
	void NewKey ( int slot );														// Another one, in the place of the old one
	void RemoveKeys ( int slot );
	void SetOrbit ( int slot, Orbits::Orbit const &orbit );							// Rented passes move along
	bool InControl ( int slot ) const;												// The line of the player ends in it
	void AddLog ( int slot, std::string const &action );
	void UpdateCamera ();
	void MakePlaces ();
	void MoveAll ();																// The dots on the map
	bool AddRent ( int receiver, int slot, long when, bool paid );
	void UpdateRents ();
	void UpdateLine ();
	void Cut ( char const *reason );

public:

	void CheckKeys ();																// Every command key lies where it belongs

	Satellites ();

	// What is what

	static int Kind ( int slot );
	static bool Listed ( int slot );												// Everybody may use it, for a rent
	static int Controls ( int slot );												// A sum
	int SlotOf ( char const *ip ) const;											// -1 = is no satellite
	int StationOf ( char const *ip ) const;
	int PlaceOf ( char const *ip ) const;
	bool Any ( char const *ip ) const;												// Nothing that does not know about them may use these
	bool Secret ( char const *ip ) const;											// The player has not found it yet

	Satellite const &Get ( int slot ) const { return satellites [slot]; }
	Place const &GetPlace ( int place ) const { return places [place]; }
	size_t NumPlaces () const { return places.size (); }
	std::string PlaceName ( int place ) const;										// "signal without a name" until somebody has been there
	std::string const &Station ( int station ) const { return stations [station]; }
	Computer *Comp ( int slot ) const;
	std::string Name ( int slot ) const;

	// Where and when

	static std::string PictureTitle ( std::string const &name, long when );			// Of the file
	static Orbits::Spot SpotOf ( char const *ip );									// On the map, of anything that does not move
	Orbits::Spot Position ( int slot, long seconds ) const;
	Orbits::Spot PlaceSpot ( int place, long seconds ) const;
	std::vector <Orbits::Pass> Passes ( int slot, Orbits::Spot const &a, Orbits::Spot const &b, float radius, int least, long from, long until ) const;
	static float HoldOf ( int version );											// Radius that the SDR_Tuner v1 to v3 holds
	static double LongestWait ( std::vector <Orbits::Pass> const &passes, long from, long until );		// Hours

	// Who can hear them: a station with a rented pass, or the dish.  The number NUM_STATIONS is the dish

	static int NumCities ();														// Where a dish can stand, on the map that is used
	static std::string CityName ( int city );
	static Orbits::Spot CitySpot ( int city );
	std::vector <int> CityReaches ( int city ) const;								// Known places that have a good pass together with it within a day
	void PlaceDish ( int city, long ready = 0 );									// It was bought for there
	bool MoveDish ( int city );														// For money, and it takes a day
	bool HasDish () const;															// Also while it is on its way
	int DishLevel () const;															// 0 = none, 1 = Tracking Dish, 2 = Phased Array
	Orbits::Spot ReceiverSpot ( int receiver ) const;
	std::string ReceiverName ( int receiver ) const;
	std::vector <int> Receivers () const;
	static int TunerVersion ();														// In the memory of the gateway, 0 = none
	static float BestHold ();														// With that one, or with v1

	// Passes that were rented or marked

	std::vector <Orbits::Pass> Timetable ( int receiver, size_t most ) const;		// For the tuner of the player
	std::vector <int> Reaches ( int receiver, Orbits::Pass const &pass ) const;		// Known places
	bool RentPass ( int station, int slot, long when );								// A second in the pass.  False = no money, not possible
	bool Mark ( int receiver, int slot, long when );
	Rent const *FindRent ( int receiver, int slot, long when ) const;				// Also one that was only marked
	bool Rented ( int receiver, int slot ) const;									// It can be used now.  Always with the dish
	bool PassNow () const;															// Nothing should disturb the player
	long NextStop () const;															// The clock must not jump over it.  0 = nothing

	// The signal

	bool Lock ( int receiver, int slot, int version );								// By the tuner
	void Unlock ();
	int Locked () const { return lockslot; }										// -1 = nothing
	int LockedReceiver () const { return lockreceiver; }
	float Hold () const;															// Radius, of the tuner that runs
	float Speed () const;															// MB a second that the line carries now
	static float SpeedFor ( Orbits::Spot const &a, Orbits::Spot const &b, Orbits::Spot const &satellite, float hold, int level );	// Level 0 is a station, without power and booster
	bool InReach ( int slot, Orbits::Spot const &spot, float radius ) const;

	// The line of the player

	std::string Refuses ( Connection const *connection ) const;						// Empty = it can be opened
	std::string RefusesOnMap ( Connection const *connection, char const *ip ) const;	// To add this one
	int LineSlot () const;															// The satellite that it goes over, -1 = none
	int LinePlace () const;															// Where it ends, -1 = in the satellite
	bool Direct () const;															// From the dish
	int TraceTime () const;															// Seconds of a live trace to it
	int TraceStep () const;															// For one part of the route
	int SecondsLeft () const;														// Until it is cut
	bool OpenLink ( char const *ip );												// From the satellite down to a place
	bool CanHopTo ( int slot ) const;
	bool HopTo ( int slot );

	// Inside a satellite.  Those with a text say why it does not work, empty = it has worked

	Computer *KeyPlace ( int slot ) const;											// Who has the command key
	int CheckKey ( int slot, Data const *file ) const;								// How KeyAnimation ends with it.  Changes nothing
	std::string UseKey ( int slot, Data const *file );								// Why it is refused, empty = accepted
	bool KeyAccepted ( int slot ) const;											// On this line, and it is still the right one
	std::string OldKey ( int slot ) const;
	std::string NeedsKey ( int slot ) const;										// The sentence, empty = it is accepted
	static std::string KeyOpens ( int slot );										// What is open with it
	std::string Aim ( int slot, float x, float y );
	std::string TakePicture ( int slot );											// It comes as long as the line holds, and goes on later
	int PictureLines ( int slot ) const;											// That are there, of Pictures::LINES
	std::string const &CameraSays () const { return camerasays; }
	bool Shooting () const { return shooting; }
	std::string PictureOf ( int slot, Orbits::Spot const &spot ) const;				// What the camera would see there now, see pictures.h
	std::string ChangeOrbit ( int slot, int minutes );
	bool CanBurn ( int slot ) const;
	bool BringDown ( int slot );													// Without a question, and without a key
	std::string SetPower ( int slot, int power );
	int Power ( int slot ) const;
	void Noticed ( char const *ip );												// The operator turns everything back
	float Take ( bool camera );														// MB that have come since the last time.  One budget for everybody who copies
	void SetKnown ( int place );
	bool Explain ( int kind );														// True only once for each
	bool Over ( int slot, int place, long when ) const;								// Wherever its camera looks
	bool Sees ( int slot, int place, long when ) const;								// If nobody does anything until then

	// Everything that copies over the line.  Anywhere else files take their usual time

	bool OverSatellite () const { return LineSlot () != -1; }
	bool Receive ( Data const *file, bool up, float &done );						// True when all of it is there.  Done is from 0 to 1
	bool Complete ( Data const *file, bool up ) const;								// It has come over the line already
	void Received ( Data const *file, bool up );									// It has its place, so its part is not needed any more

	void Ensure ();																	// Makes them, if this world has none
	void Update ();

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;											// Field "satellites"

};

// Pages of these computers, which are not saved

void GenerateSatelliteScreens ( Computer *comp );
void GenerateStationScreens ( Computer *comp );
void GeneratePlaceScreens ( Computer *comp );

Satellites &TheSatellites ();


#endif
