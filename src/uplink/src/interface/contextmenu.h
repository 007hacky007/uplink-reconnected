
/*

    What the right button offers for a file or a log

  */

#ifndef _included_contextmenu_h
#define _included_contextmenu_h

#include <string>
#include <vector>

struct EclButton;


class ContextMenu
{

protected:

	struct Entry { std::string caption, program; };

	static std::vector <Entry> entries;
	static void const *chosenfile;								// The file or log it is about, only to be compared
	static std::string row;										// The button that showed it
	static int left, top, wide, high;

	static void const *ShownBy ( EclButton *button );			// The file or log in this row, or NULL
	static EclButton *FindRow ();								// It can have moved, NULL if it is gone
	static void Offer ( char const *caption, char const *program );

	static void EntryClick ( EclButton *button );

public:

	static bool Open ( int x, int y );							// False: there is nothing to offer
	static void Close ();
	static bool IsOpen ();
	static bool Covers ( int x, int y );
	static void Choose ( int entry );
	static void Update ();										// Closes it when its file is gone

};


#endif

