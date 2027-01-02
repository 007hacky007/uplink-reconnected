
/*

	Switches all systems of one kind off, if its version is not below theirs

	*/

#ifndef included_securitydisable_h
#define included_securitydisable_h

// ============================================================================

#include <time.h>

#include "interface/taskmanager/uplinktask.h"

#include "world/vlocation.h"

// ============================================================================


class SecurityDisable : public UplinkTask
{

protected:

	char ip [SIZE_VLOCATION_IP];				// The computer it was started on
	time_t timersync;							// The result stays until then
	int TYPE;									// Security system type

	static void GoClick ( EclButton *button );

public:

	SecurityDisable ();
	SecurityDisable ( int newTYPE );
	~SecurityDisable ();

	void SetTYPE ( int newTYPE );

	void Tick ( int n );

	void CreateInterface ();
	void RemoveInterface ();
	void ShowInterface ();

	bool IsInterfaceVisible ();

	void StandBelow ( EclButton const *place );	// Where the Connection Analyser opens it

};


#endif

