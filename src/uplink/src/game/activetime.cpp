#ifdef WIN32
#include <windows.h>
#endif

#include "eclipse.h"

#include "game/activetime.h"

#include "mmgr.h"

static bool paused = false;
static int since = 0, lost = 0;


int ActiveTime::Now ()
{

	return ( paused ? since : (int) EclGetAccurateTime () ) - lost;

}

void ActiveTime::SetPaused ( bool newpaused )
{

	if ( newpaused == paused ) return;
	int const now = (int) EclGetAccurateTime ();
	if ( newpaused )	since = now;
	else				lost += now - since;
	paused = newpaused;

}
