
/*

	Drags the large world map and the view of a local network
	with the mouse, and gives them the wheel

  */

#ifndef _included_mapdrag_h
#define _included_mapdrag_h


// ============================================================================

class MapDrag
{

public:

	static void Press ( int x, int y );								// Left button down. Only over a map or a place on it
	static void Move ( int x, int y );								// Drags from 4 pixels on
	static bool Release ();											// True: it was a drag, so it is no click
	static bool IsDragging ();

	static bool Wheel ( int x, int y, int step, bool shift );		// step 1 = up, 0 = nothing. True: a map lies there
	static void NewFrame ();										// A trackpad sends many small steps, one counts

	static bool EdgesRest ( bool atedge );							// After a drag, until the pointer has left the edge

};


#endif

