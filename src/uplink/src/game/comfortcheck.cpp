/*

  Comfort check

	What a test build tells about the repairs and shortcuts of version 1.5.
	Builds for players leave it out

  */

#ifndef MOD_PORT

#include <unistd.h>
#include <sstream>

#include <GL/gl.h>

#include "stdafx.h"

#include "eclipse.h"

#include "game/checktools.h"


// ============================================================================


void ComfortCheck ( char const *what, char const *step );

void ComfortCheck ( char const *what, char const *step )
{

	std::string const name = what;
	if ( name == "ready" )			printf ( "Driver: check comfort ready\n" );
	else							printf ( "Driver: check comfort %s is unknown\n", what );
	fflush ( stdout );

}

#endif
