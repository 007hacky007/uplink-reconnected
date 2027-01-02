/*

  Analyser Link

	A click on a security system in the Connection Analyser starts the best
	Bypass against it. Without one it opens the best Disable, which waits
	for the player. It never starts a Killer

  */

#ifndef _included_analyserlink_h
#define _included_analyserlink_h

class Security;


class AnalyserLink
{

public:

	static bool Start ( Security *security, int index, char const *button );	// False: nothing was started

};


#endif
