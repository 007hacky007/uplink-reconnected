/*

  Satellite screen interface

	What somebody can do in a satellite after the login.  Its controls are on
	the left, and the time until it sets is always in sight

  */

#ifndef _included_satellitescreeninterface_h
#define _included_satellitescreeninterface_h

#include <string>
#include <vector>

#include "world/computer/computerscreen/genericscreen.h"

#include "interface/remoteinterface/remoteinterfacescreen.h"

class Data;


class SatelliteScreenInterface : public RemoteInterfaceScreen
{

protected:

	int control;											// That is shown, a bit as in Satellites
	std::vector <std::string> parts;						// Its buttons
	std::string answer;										// To the last click, why it did not work
	int lastupdate;

	// The page for the command key

	std::vector <Data const *> files;						// In the rows, only to be compared
	std::vector <std::string> titles;
	int firstfile;
	Data *handed;											// A copy of what the satellite is trying
	int ending, began, from;								// Of the animation.  Began is 0 before the first file
	int answered, ticks;
	std::string keytitle;
	std::string keysays;

protected:

	int Slot () const;
	static SatelliteScreenInterface *Shown ();

	void Show ( int newcontrol );
	void Hide ();
	void AddPart ( std::string const &name, int x, int y, int w, int h, char const *caption, char const *tooltip,
				   void (*draw) (EclButton *, bool, bool), void (*click) (EclButton *) );
	void SetText ( std::string const &name, std::string const &text );
	void UpdatePlaces ();
	void UpdateTexts ();
	void UpdateFiles ();
	void UpdateKey ();
	void ForgetKey ();
	int KeyTime () const;									// Of the animation, -1 = there is none
	int KeyEnding () const;									// How the lock looks at the end

	static void TabDraw     ( EclButton *button, bool highlighted, bool clicked );
	static void TabClick    ( EclButton *button );
	static void PanelDraw   ( EclButton *button, bool highlighted, bool clicked );
	static void TextDraw    ( EclButton *button, bool highlighted, bool clicked );
	static void SetsDraw    ( EclButton *button, bool highlighted, bool clicked );
	static void MapDraw     ( EclButton *button, bool highlighted, bool clicked );
	static void MapClick    ( EclButton *button );
	static void PlaceDraw   ( EclButton *button, bool highlighted, bool clicked );
	static void PlaceClick  ( EclButton *button );
	static void PictureDraw ( EclButton *button, bool highlighted, bool clicked );
	static void TakeClick   ( EclButton *button );
	static void OrbitClick  ( EclButton *button );
	static void BurnClick   ( EclButton *button );
	static void BurnYes     ( EclButton *button );
	static void PowerDraw   ( EclButton *button, bool highlighted, bool clicked );
	static void PowerClick  ( EclButton *button );
	static void CloseClick  ( EclButton *button );
	static void FileDraw    ( EclButton *button, bool highlighted, bool clicked );
	static void FileClick   ( EclButton *button );
	static void KeyDraw     ( EclButton *button, bool highlighted, bool clicked );
	static void FilesScroll ( char const *name, int value );

public:

	SatelliteScreenInterface ();

	void Create ( ComputerScreen *newcs );
	void Remove ();
	void Update ();
	bool IsVisible () const;

	bool EscapeKeyPressed ();

	int ScreenID () const;
	GenericScreen *GetComputerScreen () const;

};


#endif
