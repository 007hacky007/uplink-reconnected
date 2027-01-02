
#ifndef _included_note_h
#define _included_note_h

/*

	Something that the player wrote down

  */

#include "app/uplinkobject.h"
#include "world/date.h"

// ============================================================================

class Note : public UplinkObject
{

protected:

	char *title;
	char *body;
	Date date;								// When it was last changed
	bool kept;								// The player has it. Else it is a draft, which is not saved

	void Changed ();

public:

	bool locked;							// Open in the notepad

public:

	Note ();
	~Note ();

	void SetTitle ( char const *newtitle );
	void SetBody  ( char const *newbody );
	void SetDate  ( Date const *newdate );

	char const *GetTitle () const;
	char const *GetBody  () const;

	void SaveNote ();						// Gives it to the player
	void Keep ();							// The player has it from now on

	// Common functions

	void Load ( DataFormat *data );
	DataFormat *Save ( bool &children, bool &removed );
	int  GetOBJECTID () const;

};

#endif
