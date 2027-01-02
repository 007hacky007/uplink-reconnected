#include "stdafx.h"

#include "app/version.h"

#define VERSION_SHOWN		"1.5"


char const *Reconnected::Version::Name ()
{

	return "Uplink: Reconnected " VERSION_SHOWN;

}

char const *Reconnected::Version::Subtitle ()
{

	return "Reconnected " VERSION_SHOWN;

}

char const *Reconnected::Version::Kind ()
{

	return "an unofficial mod";

}

char const *Reconnected::Version::Format ()
{

	return "0.2";

}
