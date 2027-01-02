/*

  Key animation

	What is seen while a satellite tries a command key: a lock with a ring for
	each control, and the key as a block of characters in its middle.
	It only draws. The same input always gives the same picture

  */

#ifndef _included_keyanimation_h
#define _included_keyanimation_h


class KeyAnimation
{

public:

	enum { ACCEPTED, ENCRYPTED, COMPRESSED, DAMAGED, OLD, FOREIGN, NOKEY };				// Ways it can end
	static int const LENGTH = 2500;														// Milliseconds

	static char const *Word ( int ending );												// Large, across the field
	static int RingStops ( int ring );													// When this ring of an accepted key comes to rest

	// From is the height in the field where the file comes in from the left. Later than LENGTH an open lock turns on.
	// Before the first file, with ms = -1, there is only the lock

	static void Draw ( int x, int y, int size, int ms, int ending, int rings, int from, char const *title, char const *satellite );

};


#endif
