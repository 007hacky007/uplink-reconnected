/*

  Active time

	Milliseconds of real time, without those in which the game was paused.
	For everything that the player watches and that is not bound to the date

  */

#ifndef _included_activetime_h
#define _included_activetime_h


class ActiveTime
{

public:

	static int  Now ();
	static void SetPaused ( bool newpaused );				// By the speed of the game

};


#endif
