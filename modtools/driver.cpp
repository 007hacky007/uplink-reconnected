/* Clicks and types in a test build of the game, see drive.py. */
#include <GL/gl.h>
#include <SDL/SDL.h>

#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <typeinfo>

// The first fields of the class in lib/eclipse/button.h
struct EclButton
{
	void *functions;
	int x, y, width, height, userinfo;
	char *caption;
	char *name;
};

EclButton *EclGetButton ( char const *name );
char *EclGetButtonAtCoord ( int x, int y );

class LanComputer;

class LanGenerator
{
public:
	static void GenerateLANCluster ( LanComputer *comp, int difficulty );
	static void SanityCheckLAN ( LanComputer *comp );
};

// Its constructor, the class in world/computer/lancomputer.h needs all of the game
void MakeLanComputer ( LanComputer *place, bool dirtychildren ) __asm__ ( "_ZN11LanComputerC1Eb" );

// Only what the tour calls. The real classes have more
class ComputerScreen;
class Computer { public: ComputerScreen *GetComputerScreen ( int index ) const; };
class VLocation { public: Computer *GetComputer () const; };
class RemoteInterfaceScreen { public: virtual ~RemoteInterfaceScreen (); };
class Connection
{
public:
	void Disconnect ();
	void Reset ();
	void AddVLocation ( char const *ip, size_t position );
	void Connect ();
	bool Connected () const;
	char *GetTarget () const;
};
class Person { public: Connection *GetConnection () const; VLocation *GetRemoteHost () const; };
class Player;	// begins with a Person
class World { public: Player *GetPlayer () const; };
class Date { public: void AdvanceDay ( int days ); };
class PlotGenerator
{
public:
	void Run_Scene ( int act, int scene );
	void RunAsideScene ( int plot, int act, int scene );
};
class RemoteInterface
{
public:
	void RunNewLocation ();
	void RunScreen ( int index, Computer *computer );
	void SetSecurity ( char const *name, int level );
	RemoteInterfaceScreen *GetInterfaceScreen () const;
};
class Interface { public: RemoteInterface *GetRemoteInterface () const; };
class Game { public: World *GetWorld () const; Interface *GetInterface () const; };
extern Game *game;
void SelfCheck ( char const *what ) __attribute__ (( weak ));	// The improved version has it

static int const WORLD_DATE = 808;		// Where the world has its calendar
static int const WORLD_PLOT = 952;		// and its plot
static int const LAN_ROOM = 4096;		// More than the class needs
static int const LAN_SYSTEMS = 1216;	// Where it counts its systems

extern "C" int __real_SDL_PollEvent ( SDL_Event *event );

struct Step { char const *verb; char const *word; int key; };

static Step const steps [] = {
/* STEPS */
	{ NULL, NULL, 0 }
};

static int const PATIENCE = 450;		// Tenths of a second a button may take. Programs in the game do one
										// tenth of work in a frame at most, so slow frames count as one only
static int const GRID = 6;

static Step const *step = steps;
static int phase = 0;
static int mousex = 0, mousey = 0;
static unsigned since = 0, tenth = 0;
static int tenths = 0;					// Since the step began
static bool started = false, frame = false, stuck = false;
static bool again = false;				// The next event belongs to the same frame
static bool shift = false;				// Held while the wheel turns

static std::map <std::string, EclButton *> InReach ()
{
	std::map <std::string, EclButton *> found;
	SDL_Surface *screen = SDL_GetVideoSurface ();
	for ( int y = 0; screen && y < screen->h; y += GRID )
		for ( int x = 0; x < screen->w; x += GRID )
		{
			char const *name = EclGetButtonAtCoord ( x, y );
			if ( name && !found.count ( name ) ) found [name] = EclGetButton ( name );
		}
	return found;
}

static bool Fits ( std::string const &text, std::string word )
{
	if ( word.empty () || word [word.size () - 1] != '*' ) return text == word;
	return !text.compare ( 0, word.size () - 1, word, 0, word.size () - 1 );
}

// A name, or a name and a caption: "hud_software * = File_Copier*"
static EclButton *Find ( std::string word )
{
	size_t middle = word.find ( " = " );
	std::string caption = middle == std::string::npos ? "*" : word.substr ( middle + 3 );
	word = word.substr ( 0, middle );
	if ( word [word.size () - 1] == '*' )
	{
		std::map <std::string, EclButton *> all = InReach ();
		for ( std::map <std::string, EclButton *>::iterator i = all.begin (); i != all.end (); ++i )
			if ( Fits ( i->first, word ) && Fits ( i->second->caption ? i->second->caption : "", caption ) ) return i->second;
		return NULL;
	}
	EclButton *button = EclGetButton ( word.c_str () );
	return button && Fits ( button->caption ? button->caption : "", caption ) ? button : NULL;
}

static void PrintButtons ()
{
	std::map <std::string, EclButton *> all = InReach ();
	for ( std::map <std::string, EclButton *>::iterator i = all.begin (); i != all.end (); ++i )
		printf ( "[%s]", i->first.c_str () );
	printf ( "\n" );
	fflush ( stdout );
}

static int Next ( int result )
{
	step++;
	phase = 0;
	since = SDL_GetTicks ();
	tenths = 0;
	if ( !step->verb ) { printf ( "Driver: done after %u s\n", SDL_GetTicks () / 1000 ); fflush ( stdout ); }
	return result;
}

static void Report ()
{
	printf ( "Driver: %s%s%s\n", step->verb, *step->word ? " " : "", step->word );
	fflush ( stdout );
}

static int Button ( SDL_Event *event, int type )
{
	event->type = type;
	event->button.button = SDL_BUTTON_LEFT;
	event->button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
	event->button.x = mousex;
	event->button.y = mousey;
	return 1;
}

static int Click ( SDL_Event *event, EclButton *button )
{
	switch ( phase )
	{
		case 0:
			mousex = button->x + button->width / 2;
			mousey = button->y + button->height / 2;
			event->type = SDL_MOUSEMOTION;
			event->motion.x = mousex;
			event->motion.y = mousey;
			phase = 1;
			return 1;
		case 1:
		{
			// It can have moved, or something can lie on it
			char const *hit = EclGetButtonAtCoord ( mousex, mousey );
			if ( !hit || strcmp ( hit, button->name ) ) { phase = 0; return 0; }
			Report ();
			phase = 2;
			return Button ( event, SDL_MOUSEBUTTONDOWN );
		}
		default:
			return Next ( Button ( event, SDL_MOUSEBUTTONUP ) );
	}
}

static int Move ( SDL_Event *event, int x, int y )
{
	mousex = x;
	mousey = y;
	event->type = SDL_MOUSEMOTION;
	event->motion.x = x;
	event->motion.y = y;
	return 1;
}

// A notch of the wheel is a button that goes down and up at once. The word is DIRECTION [COUNT] [shift]
static int Wheel ( SDL_Event *event, std::string const &word )
{
	int const digit = word.find_first_of ( "123456789" );
	int const count = digit == (int) std::string::npos ? 1 : atoi ( word.c_str () + digit );
	shift = word.find ( "shift" ) != std::string::npos;
	Button ( event, phase % 2 ? SDL_MOUSEBUTTONUP : SDL_MOUSEBUTTONDOWN );
	event->button.button = word.compare ( 0, 2, "up" ) == 0 ? SDL_BUTTON_WHEELUP : SDL_BUTTON_WHEELDOWN;
	again = ++phase < 2 * count;
	return again ? 1 : Next ( 1 );
}

static int Type ( SDL_Event *event, int character )
{
	event->type = phase % 2 ? SDL_KEYUP : SDL_KEYDOWN;
	event->key.keysym.sym = (SDLKey) character;
	event->key.keysym.mod = KMOD_NONE;
	event->key.keysym.unicode = character;
	phase++;
	return 1;
}

// The keys that are held go down, then the letter, then all go up. The newer SDL under the builds for
// players gives no control characters: with Ctrl it is the plain letter, with Alt what a Mac writes

static int Shortcut ( SDL_Event *event, char const *word )
{
	struct { char const *name; SDLKey key; int mod; } const all [] = {
		{ "ctrl", SDLK_LCTRL, KMOD_LCTRL }, { "alt", SDLK_LALT, KMOD_LALT }, { "shift", SDLK_LSHIFT, KMOD_LSHIFT } };
	SDLKey keys [4];
	int count = 0, mods = 0;
	for ( int i = 0; i < 3; i++ )
		if ( strstr ( word, all [i].name ) ) { keys [count++] = all [i].key; mods |= all [i].mod; }
	int letter = word [strlen ( word ) - 1];
	keys [count++] = (SDLKey) letter;

	bool down = phase < count;
	int index = down ? phase : 2 * count - 1 - phase;
	event->type = down ? SDL_KEYDOWN : SDL_KEYUP;
	event->key.keysym.sym = keys [index];
	event->key.keysym.mod = (SDLMod) ( index == count - 1 ? mods : KMOD_NONE );
	event->key.keysym.unicode = !down || index < count - 1 ? 0 : mods & KMOD_CTRL ? letter : 0xE5;
	phase++;
	return phase == 2 * count ? Next ( 1 ) : 1;
}

static void Networks ( int count )
{
	for ( int size = 0; size < 5; size++ )
	{
		size_t least = ~(size_t) 0, most = 0;
		for ( int i = 0; i < count; i++ )
		{
			char *place = (char *) calloc ( 1, LAN_ROOM );
			LanComputer *computer = (LanComputer *) place;
			MakeLanComputer ( computer, false );
			LanGenerator::GenerateLANCluster ( computer, size );
			LanGenerator::SanityCheckLAN ( computer );
			size_t systems = *(size_t *) ( place + LAN_SYSTEMS );
			if ( systems < least ) least = systems;
			if ( systems > most ) most = systems;
		}
		printf ( "Driver: networks size %d has systems %lu %lu\n", size, least, most );
	}
	fflush ( stdout );
}

static unsigned const LOOK = 700;		// Milliseconds the tour stays on a screen
static int const SCREENS = 64;			// More than any computer has

static bool Reached ( std::string const &address )
{
	Connection *connection = ( (Person *) game->GetWorld ()->GetPlayer () )->GetConnection ();
	return connection->Connected () && address == connection->GetTarget ();
}

static void Reach ( std::string const &address, std::string const &way, std::string const &name )
{
	Connection *connection = ( (Person *) game->GetWorld ()->GetPlayer () )->GetConnection ();
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	if ( connection->Connected () ) connection->Disconnect ();
	connection->Reset ();
	if ( way != address ) connection->AddVLocation ( way.substr ( address.size () + 1 ).c_str (), -1 );
	connection->AddVLocation ( address.c_str (), -1 );
	connection->Connect ();
	remote->RunNewLocation ();
	remote->SetSecurity ( name.c_str (), 1 );
}

// One screen for each call, then back to the own computer. The word is ADDRESS [THROUGH] [as NAME]
static bool Tour ( std::string word )
{
	static int shown, total;

	if ( phase && SDL_GetTicks () - since < LOOK ) return false;
	since = SDL_GetTicks ();

	size_t const as = word.find ( " as " );
	std::string const name = as == std::string::npos ? "neo" : word.substr ( as + 4 );
	std::string const way = word.substr ( 0, as );
	std::string const address = way.substr ( 0, way.find ( ' ' ) );
	Person *player = (Person *) game->GetWorld ()->GetPlayer ();
	Connection *connection = player->GetConnection ();
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();

	if ( phase == 0 )
	{
		Reach ( address, way, name );
		Computer *computer = player->GetRemoteHost ()->GetComputer ();
		shown = total = 0;
		for ( int i = 0; i < SCREENS; i++ ) if ( computer->GetComputerScreen ( i ) ) total++;
	}
	else
	{
		char const *screen = typeid ( *remote->GetInterfaceScreen () ).name ();
		while ( *screen >= '0' && *screen <= '9' ) screen++;
		printf ( "Driver: at %s %d %.*s ", address.c_str (), phase - 1, (int) ( strlen ( screen ) - strlen ( "Interface" ) ), screen );
		PrintButtons ();
		shown++;
	}

	// Some screens end the connection
	if ( phase && !Reached ( address ) ) Reach ( address, way, name );
	if ( Reached ( address ) )
	{
		Computer *computer = player->GetRemoteHost ()->GetComputer ();
		while ( phase < SCREENS && !computer->GetComputerScreen ( phase ) ) phase++;
		if ( phase < SCREENS )
		{
			remote->RunScreen ( phase++, NULL );
			return false;
		}
	}

	printf ( "Driver: tour %s showed %d of %d screens\n", address.c_str (), shown, total );
	fflush ( stdout );
	if ( connection->Connected () ) connection->Disconnect ();
	remote->RunNewLocation ();
	return true;
}

// The window as the player sees it, the first line of OpenGL is the lowest one
static void Picture ( std::string const &name )
{
	SDL_Surface *screen = SDL_GetVideoSurface ();
	std::string pixels ( screen->w * screen->h * 3, 0 );
	glReadBuffer ( GL_BACK );
	glPixelStorei ( GL_PACK_ALIGNMENT, 1 );
	glReadPixels ( 0, 0, screen->w, screen->h, GL_RGB, GL_UNSIGNED_BYTE, &pixels [0] );
	FILE *file = fopen ( ( "/out/" + name + ".ppm" ).c_str (), "wb" );
	if ( !file ) return;
	fprintf ( file, "P6 %d %d 255\n", screen->w, screen->h );
	for ( int y = screen->h - 1; y >= 0; y-- ) fwrite ( &pixels [y * screen->w * 3], 3, screen->w, file );
	fclose ( file );
}

extern "C" void __real_SDL_GL_SwapBuffers ();
static std::string wanted;	// The name of the next picture, taken just before the game shows it

extern "C" void __wrap_SDL_GL_SwapBuffers ()
{
	if ( !wanted.empty () ) Picture ( wanted );
	wanted.clear ();
	__real_SDL_GL_SwapBuffers ();
}

// The inner name of the own gateway is never shown to the player. Everything that is drawn comes by here
extern "C" void __real__Z11GciDrawTextiiPKci ( int x, int y, char const *text, int STYLE );
extern "C" void __wrap__Z11GciDrawTextiiPKci ( int x, int y, char const *text, int STYLE )
{
	static int told = 0;
	if ( text && told < 5 && strstr ( text, "127.0.0.1" ) )
	{
		printf ( "Driver: shows 127.0.0.1: %s\n", text );
		told++;
	}
	__real__Z11GciDrawTextiiPKci ( x, y, text, STYLE );
}

static int Do ( SDL_Event *event )
{
	std::string verb = step->verb;

	if ( verb == "move" || verb == "at" )
	{
		int x, y;
		if ( sscanf ( step->word, "%d %d", &x, &y ) == 2 )
		{
			Report ();
			return Next ( verb == "move" ? Move ( event, mousex + x, mousey + y ) : Move ( event, x, y ) );
		}
	}

	if ( verb == "press" || verb == "release" )
	{
		Report ();
		Button ( event, verb == "press" ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP );
		if ( !strcmp ( step->word, "right" ) ) event->button.button = SDL_BUTTON_RIGHT;
		return Next ( 1 );
	}

	if ( verb == "wheel" )
	{
		if ( phase == 0 ) Report ();
		return Wheel ( event, step->word );
	}

	if ( verb == "wait" || verb == "click" || verb == "gone" || verb == "text" || verb == "at" )
	{
		// A look takes long, so the game gets some time to go on after one in vain
		static unsigned vain = 0;
		if ( vain && SDL_GetTicks () - vain < 200 ) return 0;
		vain = 0;
		EclButton *button = verb == "click" && phase == 2 ? (EclButton *) 1 : Find ( step->word );
		if ( verb == "click" && button )
		{
			Step const *before = step;
			int result = Click ( event, button );
			if ( result || step != before ) return result;
		}
		else if ( verb == "at" && button )
		{
			Report ();
			return Next ( Move ( event, button->x + button->width / 2, button->y + button->height / 2 ) );
		}
		else if ( ( button != NULL ) != ( verb == "gone" ) )
		{
			if ( verb == "text" )
			{
				std::string caption = button->caption ? button->caption : "";
				for ( size_t end; ( end = caption.find ( '\n' ) ) != std::string::npos; ) caption.replace ( end, 1, " / " );
				printf ( "Driver: text %s = %s\n", step->word, caption.c_str () );
			}
			else Report ();
			return Next ( 0 );
		}
		if ( tenths > PATIENCE )
		{
			char const *hit = EclGetButtonAtCoord ( mousex, mousey );
			printf ( "Driver: stuck after %u s at %s %s, mouse at %d %d on [%s], buttons: ",
			         SDL_GetTicks () / 1000, step->verb, step->word, mousex, mousey, hit ? hit : "" );
			PrintButtons ();
			stuck = true;
			since = SDL_GetTicks ();
		}
		if ( verb != "click" || !button ) vain = SDL_GetTicks ();
		return 0;
	}

	if ( verb == "type" || verb == "key" )
	{
		int length = verb == "key" ? 1 : strlen ( step->word );
		if ( phase == 0 ) Report ();
		int result = Type ( event, verb == "key" ? step->key : (unsigned char) step->word [phase / 2] );
		return phase == length * 2 ? Next ( result ) : result;
	}

	if ( verb == "shortcut" )
	{
		if ( phase == 0 ) Report ();
		return Shortcut ( event, step->word );
	}

	if ( verb == "pause" )
	{
		if ( SDL_GetTicks () - since < (unsigned) atoi ( step->word ) ) return 0;
		Report ();
		return Next ( 0 );
	}

	if ( verb == "networks" )
	{
		Networks ( atoi ( step->word ) );
		return Next ( 0 );
	}

	if ( verb == "connect" )
	{
		Person *player = (Person *) game->GetWorld ()->GetPlayer ();
		Connection *connection = player->GetConnection ();
		if ( connection->Connected () ) connection->Disconnect ();
		connection->Reset ();
		for ( char const *place = step->word; place; place = strchr ( place, ' ' ) )
		{
			while ( *place == ' ' ) place++;
			connection->AddVLocation ( std::string ( place, strcspn ( place, " " ) ).c_str (), -1 );
		}
		connection->Connect ();
		game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
		Report ();
		return Next ( 0 );
	}

	if ( verb == "date" )
	{
		( (Date *) ( (char *) game->GetWorld () + WORLD_DATE ) )->AdvanceDay ( atoi ( step->word ) );
		Report ();
		return Next ( 0 );
	}

	if ( verb == "scene" )
	{
		int number [3];
		int const count = sscanf ( step->word, "%d %d %d", number, number + 1, number + 2 );
		PlotGenerator *plot = (PlotGenerator *) ( (char *) game->GetWorld () + WORLD_PLOT );
		Report ();	// First, to know which one it was
		if ( count == 3 ) plot->RunAsideScene ( number [0], number [1], number [2] );
		else plot->Run_Scene ( number [0], number [1] );
		return Next ( 0 );
	}

	if ( verb == "check" )
	{
		if ( SelfCheck ) SelfCheck ( step->word );
		else printf ( "Driver: no self-check in this version\n" );
		return Next ( 0 );
	}

	if ( verb == "picture" )
	{
		if ( phase++ == 0 ) wanted = step->word;
		if ( !wanted.empty () ) return 0;
		Report ();
		return Next ( 0 );
	}

	if ( verb == "tour" ) return Tour ( step->word ) ? Next ( 0 ) : 0;

	if ( verb == "buttons" )
	{
		printf ( "Driver: buttons " );
		PrintButtons ();
		return Next ( 0 );
	}

	Report ();	// quit
	event->type = SDL_QUIT;
	return Next ( 1 );
}

// One event of the driver for each frame of the game
extern "C" int __wrap_SDL_PollEvent ( SDL_Event *event )
{
	if ( __real_SDL_PollEvent ( event ) ) return 1;
	if ( !started )
	{
		printf ( "Driver: this build clicks by itself, it is a test\n" );
		fflush ( stdout );
		since = SDL_GetTicks ();
		started = true;
	}
	if ( SDL_GetTicks () - tenth >= 100 ) { tenth = SDL_GetTicks (); tenths++; }
	if ( stuck && SDL_GetTicks () - since > 10000 )	// Nobody has to wait for the time limit
	{
		event->type = SDL_QUIT;
		return 1;
	}
	shift = false;
	if ( !again ) frame = !frame;
	again = false;
	if ( frame || stuck || !step->verb ) return 0;
	memset ( event, 0, sizeof ( *event ) );
	return Do ( event );
}

// The virtual screen has one size. A smaller window, set in the options, makes better pictures
extern "C" SDL_Rect **__real_SDL_ListModes ( SDL_PixelFormat *format, Uint32 flags );

extern "C" SDL_Rect **__wrap_SDL_ListModes ( SDL_PixelFormat *format, Uint32 flags )
{
	static SDL_Rect small = { 0, 0, 1024, 640 };
	static SDL_Rect *modes [16];
	SDL_Rect **real = __real_SDL_ListModes ( format, flags );
	if ( !real || real == (SDL_Rect **) -1 ) return real;
	int count = 0;
	for ( ; real [count] && count < 14; count++ ) modes [count] = real [count];
	modes [count] = &small;
	modes [count + 1] = NULL;
	return modes;
}

extern "C" Uint8 __wrap_SDL_GetMouseState ( int *x, int *y )
{
	if ( x ) *x = mousex;
	if ( y ) *y = mousey;
	return 0;
}

extern "C" SDLMod __real_SDL_GetModState ();

extern "C" SDLMod __wrap_SDL_GetModState ()
{
	return shift ? KMOD_LSHIFT : __real_SDL_GetModState ();
}
