#include "stdafx.h"

#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <math.h>
#include <string.h>

#include <algorithm>
#include <string>

#include "gucci.h"

#include "interface/remoteinterface/keyanimation.h"

#include "mmgr.h"

static int const RECEIVED = 600;							// The file is there
static int const VERIFIED = 1900;							// All characters have come to rest
static int const SLIPS = 2200;								// The last ring of an old key goes back
static int const COLUMNS = 8, ROWS = 6, WIDE = 8, HIGH = 11;	// The block
static float const SPEED [] = { 0.11f, -0.15f, 0.19f };		// Degrees in a millisecond
static float const GAP = 50.0f;								// Degrees


// Always the same for the same numbers

static unsigned int Noise ( unsigned int a, unsigned int b )
{

	unsigned int n = a * 374761393u + b * 668265263u;
	n = ( n ^ ( n >> 13 ) ) * 1274126177u;
	return n ^ ( n >> 16 );

}

static float Part ( int ms, int start, int end )			// 0 before, 1 after
{

	return std::max ( 0.0f, std::min ( 1.0f, (float) ( ms - start ) / ( end - start ) ) );

}

char const *KeyAnimation::Word ( int ending )
{

	static char const *const WORDS [] = { "ACCEPTED", "ENCRYPTED", "COMPRESSED", "DAMAGED", "OLD KEY", "WRONG SATELLITE", "NOT A KEY" };
	return WORDS [ending];

}

int KeyAnimation::RingStops ( int ring )
{

	return 2000 + ring * 150;

}

// Degrees from the top, where the gaps meet

static float Angle ( int ms, int ending, int ring, int rings )
{

	if ( ms < 0 ) return 120.0f * ring + 60.0f;

	if ( ending == KeyAnimation::ACCEPTED || ending == KeyAnimation::OLD || ending == KeyAnimation::FOREIGN ) {

		float const left = (float) std::max ( 0, KeyAnimation::RingStops ( ring ) - ( ending == KeyAnimation::OLD ? 100 : 0 ) - ms );
		float angle = -SPEED [ring] * ( left < 300 ? left * left / 600 : left - 150 );
		if ( ending == KeyAnimation::FOREIGN ) angle += 115.0f * ring;
		if ( ending == KeyAnimation::OLD && ring == rings - 1 ) angle -= 75.0f * Part ( ms, SLIPS, KeyAnimation::LENGTH - 50 );
		if ( ending == KeyAnimation::ACCEPTED && ms > KeyAnimation::LENGTH ) angle += 0.012f * ( ms - KeyAnimation::LENGTH );
		return angle;

	}

	// They become slower and do not catch

	float const time = ms < VERIFIED ? (float) ms : VERIFIED + 250.0f * ( 1.0f - expf ( -( ms - VERIFIED ) / 250.0f ) );
	return SPEED [ring] * time + 90.0f * ring + 40.0f;

}

static void Arc ( float x, float y, float radius, float angle )
{

	glBegin ( GL_LINE_STRIP );
	for ( int i = 0; i <= 60; ++i ) {
		float const at = ( angle + GAP / 2 + i * ( 360.0f - GAP ) / 60 ) * 0.01745329f;
		glVertex2f ( x + radius * sinf ( at ), y - radius * cosf ( at ) );
	}
	glEnd ();

}

static void Character ( float x, float y, char character )
{

	char const text [2] = { character, '\0' };
	GciDrawText ( (int) x, (int) y, text, HELVETICA_10 );

}

static char Hex ( unsigned int number )
{

	return "0123456789ABCDEF" [number % 16];

}

// Letters that come to rest one after the other

static std::string Decoding ( char const *text, int ms )
{

	std::string result = text;
	for ( size_t i = 0; i < result.size (); ++i )
		if ( ms < RECEIVED + (int) ( ( i + 1 ) * ( VERIFIED - RECEIVED ) / result.size () ) && result [i] != ' ' )
			result [i] = (char) ( 'A' + Noise ( (unsigned int) i, ms / 70 ) % 26 );
	return result;

}

void KeyAnimation::Draw ( int x, int y, int size, int ms, int ending, int rings, int from, char const *title, char const *satellite )
{

	float const midx = x + size / 2.0f, midy = y + size / 2.0f;
	bool const accepted = ending == ACCEPTED, fits = accepted || ending == OLD || ending == FOREIGN;
	float const end = ms < 0 ? 0.0f : Part ( ms, VERIFIED, SLIPS );							// The colour of the answer comes only once, and slowly
	float const red = accepted ? 0.35f + 0.55f * end : 0.25f + 0.75f * end;
	float const green = accepted ? 0.85f + 0.15f * end : 0.6f - 0.4f * end;
	float const blue = accepted ? 1.0f : 0.9f - 0.7f * end;

	glBegin ( GL_QUADS );
		glColor3f ( 0.01f, 0.03f, 0.09f );
		glVertex2i ( x, y );
		glVertex2i ( x + size, y );
		glColor3f ( 0.02f, 0.06f, 0.16f );
		glVertex2i ( x + size, y + size );
		glVertex2i ( x, y + size );
	glEnd ();

	glEnable ( GL_BLEND );
	glBlendFunc ( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );

	// The lock

	for ( int ring = 0; ring < rings; ++ring ) {
		float const radius = size * ( 0.45f - 0.07f * ring ), angle = Angle ( ms, ending, ring, rings );
		bool const rests = ms >= 0 && fits && ms >= RingStops ( ring );
		float const light = ms < 0 ? 0.35f : rests ? 1.0f : 0.7f;
		glLineWidth ( 2 );
		glColor4f ( red, green, blue, light );
		Arc ( midx, midy, radius, angle );
		glLineWidth ( 1 );
		glColor4f ( red, green, blue, light * 0.4f );
		Arc ( midx, midy, radius - 5, angle );
		glBegin ( GL_LINES );
		for ( int i = 0; i <= 12; ++i ) {
			float const at = ( angle + GAP / 2 + i * ( 360.0f - GAP ) / 12 ) * 0.01745329f;
			glVertex2f ( midx + radius * sinf ( at ), midy - radius * cosf ( at ) );
			glVertex2f ( midx + ( radius - 5 ) * sinf ( at ), midy - ( radius - 5 ) * cosf ( at ) );
		}
		glEnd ();
	}

	if ( ms < 0 ) {
		glDisable ( GL_BLEND );
		glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );
		return;
	}

	// The key

	int const count = COLUMNS * ROWS, letters = std::max ( 1, (int) strlen ( title ) );
	float const left = midx - COLUMNS * WIDE / 2.0f, top = midy - ROWS * HIGH / 2.0f + 9;
	float const falls = ending == OLD ? Part ( ms, SLIPS, LENGTH ) : ending == NOKEY ? Part ( ms, VERIFIED, LENGTH ) : 0.0f;
	for ( int i = 0; i < count && i < count * ms / RECEIVED; ++i ) {
		unsigned char const letter = (unsigned char) ( *title ? title [i / 2 % letters] : 0 );
		int const rest = RECEIVED + (int) ( Noise ( i, 7 ) % ( VERIFIED - RECEIVED ) );
		bool const still = ms >= rest && ( fits || ending == NOKEY );
		float cx = left + i % COLUMNS * WIDE, cy = top + i / COLUMNS * HIGH;
		if ( ending == OLD ) {
			cx += ( cx - midx ) * falls * 0.7f;
			cy += ( cy - midy ) * falls * 0.7f;
		}
		else if ( falls > 0.0f ) cy += falls * falls * size * ( 0.6f + Noise ( i, 3 ) % 100 / 100.0f );
		if ( cy > y + size - 3 ) continue;
		if ( still )	glColor4f ( 0.35f + 0.5f * end * ( accepted ? 1 : 0 ), 0.95f, 1.0f, 1.0f - 0.7f * falls );
		else			glColor4f ( 0.2f, 0.4f, 0.8f, 0.9f );
		Character ( cx, cy, Hex ( still ? ( i % 2 ? letter % 16 : letter / 16 ) : Noise ( i, ms / 60 + 1000 ) ) );
	}

	if ( ms < RECEIVED ) {

		// It comes as a stream, and a line follows where it is written

		for ( int i = 0; i < 18; ++i ) {
			float const way = ms / (float) RECEIVED * 1.5f - i * 0.03f;
			if ( way <= 0.0f || way >= 1.0f ) continue;
			glColor4f ( 0.4f, 0.9f, 1.0f, 1.0f - i * 0.045f );
			Character ( x + 3 + way * ( left - x - 3 ), y + from + way * way * ( top + ROWS * HIGH * ms / RECEIVED - y - from ), title [i % letters] ? title [i % letters] : '.' );
		}
		float const line = top - 9 + ROWS * HIGH * ms / (float) RECEIVED;
		glColor4f ( 0.4f, 0.9f, 1.0f, 0.8f );
		glBegin ( GL_LINES );
			glVertex2f ( left - 6, line );
			glVertex2f ( left + COLUMNS * WIDE + 4, line );
		glEnd ();

	}

	if ( accepted && ms > RingStops ( rings - 1 ) ) {

		// Through the open gaps, and a wave outwards

		float const beam = Part ( ms, RingStops ( rings - 1 ), LENGTH ), wave = Part ( ms, RingStops ( rings - 1 ), LENGTH + 400 );
		float const at = Angle ( ms, ending, 0, rings ) * 0.01745329f, inner = ROWS * HIGH / 2.0f + 2, outer = inner + beam * ( size * 0.49f - inner );
		glLineWidth ( 3 );
		glColor4f ( 0.9f, 1.0f, 1.0f, 0.75f );
		glBegin ( GL_LINES );
			glVertex2f ( midx + inner * sinf ( at ), midy - inner * cosf ( at ) );
			glVertex2f ( midx + outer * sinf ( at ), midy - outer * cosf ( at ) );
		glEnd ();
		glLineWidth ( 1 );
		if ( wave < 1.0f ) {
			glColor4f ( 0.6f, 1.0f, 1.0f, 0.7f * ( 1.0f - wave ) );
			glBegin ( GL_LINE_LOOP );
			for ( int i = 0; i < 64; ++i ) glVertex2f ( midx + size * ( 0.2f + 0.29f * wave ) * cosf ( i * 0.0981748f ), midy + size * ( 0.2f + 0.29f * wave ) * sinf ( i * 0.0981748f ) );
			glEnd ();
		}

	}

	// What is going on

	glColor4f ( 0.4f, 0.75f, 1.0f, 1.0f );
	if ( ms < VERIFIED ) GciDrawText ( x + 5, y + 12, ms < RECEIVED ? "RECEIVING KEY" : "VERIFYING", HELVETICA_10 );
	if ( ms >= RECEIVED ) {
		std::string const name = Decoding ( satellite, ms );
		GciDrawText ( x + 5, y + size - 5, name.c_str (), HELVETICA_10 );
	}

	float const word = Part ( ms, VERIFIED + 100, VERIFIED + 500 );
	if ( word > 0.0f ) {
		char const *const text = Word ( ending );
		int const font = GciTextWidth ( text, HELVETICA_18 ) <= size - 10 ? HELVETICA_18 : HELVETICA_12;
		glColor4f ( 0.01f, 0.03f, 0.09f, 0.85f * word );
		glBegin ( GL_QUADS );
			glVertex2f ( x + 1.0f, midy - 14 );
			glVertex2f ( x + size - 1.0f, midy - 14 );
			glVertex2f ( x + size - 1.0f, midy + 12 );
			glVertex2f ( x + 1.0f, midy + 12 );
		glEnd ();
		glColor4f ( red, green, blue, word );
		glBegin ( GL_LINES );
			glVertex2f ( x + 1.0f, midy - 14 );		glVertex2f ( x + size - 1.0f, midy - 14 );
			glVertex2f ( x + 1.0f, midy + 12 );		glVertex2f ( x + size - 1.0f, midy + 12 );
		glEnd ();
		GciDrawText ( (int) midx - GciTextWidth ( text, font ) / 2, (int) midy + 5, text, font );
	}

	glDisable ( GL_BLEND );
	glLineWidth ( 1 );
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}
