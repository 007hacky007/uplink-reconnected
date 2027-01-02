#ifdef WIN32
#include <windows.h>
#endif

#include <string>

#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"
#include "game/data/data.h"

#include "interface/interface.h"
#include "interface/taskmanager/analyserlink.h"
#include "interface/taskmanager/securitydisable.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/taskmanager/uplinktask.h"

#include "world/world.h"
#include "world/player.h"
#include "world/computer/gateway.h"
#include "world/computer/security.h"
#include "world/computer/securitysystem.h"

#include "mmgr.h"


static char const *TitleOf ( int type )
{

	switch ( type ) {
		case SECURITY_TYPE_PROXY:				return "Proxy";
		case SECURITY_TYPE_FIREWALL:			return "Firewall";
		case SECURITY_TYPE_ENCRYPTION:			return "Encryption";
		case SECURITY_TYPE_SENTRY:				return "Sentry";
		case SECURITY_TYPE_BANDWIDTHMONITOR:	return "B.Monitor";
		case SECURITY_TYPE_MONITOR:				return "Monitor";
		default:								return NULL;
	}

}

bool AnalyserLink::Start ( Security *security, int index, char const *button )
{

	UplinkAssert ( security );

	if ( !game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->SYSActive ( SYSUPGRADE_ANALYSERLINK ) ) return false;

	SecuritySystem const *system = security->GetSystem ( index );
	if ( !system || !system->enabled || system->bypassed ) return false;

	char const *kind = TitleOf ( system->TYPE );
	std::string program = kind ? std::string ( kind ) + "_Bypass" : "";
	float version = kind ? TaskManager::BestVersion ( program.c_str () ) : 0.0f;
	bool const bypass = version > 0.0f;

	if ( kind && !bypass ) {
		program = std::string ( kind ) + "_Disable";
		version = TaskManager::BestVersion ( program.c_str () );
	}

	if ( version <= 0.0f ) {
		create_msgbox ( "Error", "You have no Bypass or Disable for this system." );
		return false;
	}

	TaskManager *tasks = game->GetInterface ()->GetTaskManager ();
	UplinkTask const *before = tasks->GetTargetProgram ();
	tasks->RunSoftware ( program.c_str (), version );
	UplinkTask *task = tasks->GetTargetProgram ();
	if ( !task || task == before ) return false;								// It has told why

	if ( bypass ) {
		tasks->SetProgramTarget ( security, button, index );
		return true;
	}

	// A Disable hits all systems of its kind and can start the trace, so the player starts it

	tasks->SetTargetProgram ( -1 );
	( (SecurityDisable *) task )->StandBelow ( EclGetButton ( button ) );
	return true;

}
