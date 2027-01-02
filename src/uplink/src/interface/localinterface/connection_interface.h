/*

  Connection Interface

	Dials a number and manages the links of a connection.
	The dialler also shows on its own, while a script or a login dials.

  */

#ifndef _included_connectioninterface_h
#define _included_connectioninterface_h

// ============================================================================

#include "tosser.h"

#include "interface/localinterface/localinterfacescreen.h"

class Connection;


class ConnectionInterface : public LocalInterfaceScreen
{

protected:

	static char buttonnames [][12];

	int numrows;								// That fit into each of the two lists
	int nextscene;								// Script to run after dialling
	int lastupdate;
	int curnumber;								// -1 = not dialling

	int linkoffset;								// First link that is visible
	int selectedlink;							// -1 = none
	int connectionoffset;
	int selectedconnection;

	int filterlength;
	int filtertarget;							// 0 = links, else the connection

	char *infosup;
	char *linkfilter;
	char *connectionfilter;

	LList <char *> *fulllist;
	LList <char *> links;
	LList <char *> connectionlinks;

	Connection *connection;

	void UpdateDisplay ();

	void ApplyLinkFilter ( char const *filter );
	void ApplyConnectionFilter ( char const *filter );

	static void DirtyLinkList ( ConnectionInterface *screen );
	static void DirtyConnectionList ( ConnectionInterface *screen );

public:

	static char ip [24];

	void AddNumber ( char number );					// Also typed on the keyboard

	static void BorderDraw ( EclButton *button, bool highlighted, bool clicked );
	static void TitleDraw ( EclButton *button, bool highlighted, bool clicked );
	static void FilterDraw ( EclButton *button, bool highlighted, bool clicked );
	static void LinkDraw ( EclButton *button, bool highlighted, bool clicked );
	static void FilterHighlight ( EclButton *button );

	static void RandomRoute ( Connection *connection, LList <char *> const &links );		// InterNIC first, the target last, all the others between them

	static void DialNumber ( EclButton *button );
	static void UndoClick ( EclButton *button );
	static void ClearClick ( EclButton *button );
	static void DirectClick ( EclButton *button );
	static void BounceClick ( EclButton *button );

	static void BounceCloseClick ( EclButton *button );
	static void BounceConnectionClick ( EclButton *button );
	static void BounceSaveClick ( EclButton *button );
	static void BounceLoadClick ( EclButton *button );
	static void BounceClearClick ( EclButton *button );
	static void BounceRandomClick ( EclButton *button );

	static void LinkClick ( EclButton *button );
	static void LinkAddClick ( EclButton *button );
	static void LinkAddAllClick ( EclButton *button );
	static void ConnectionClick ( EclButton *button );
	static void ConnectionRemoveClick ( EclButton *button );
	static void ConnectionRemoveAllClick ( EclButton *button );

	static void linkFilterClick ( EclButton *button );
	static void connectionFilterClick ( EclButton *button );
	static void ScrollChange ( char const *scrollname, int newValue );

public:

	ConnectionInterface ();
	~ConnectionInterface ();					// Starts again if it was still dialling

	void Create ();
	void CreatePhoneDialler ( int x, int y, bool standalone );
	void CreateConnectionManager ();
	void Remove ();
	void Update ();
	bool IsVisible () const;

	int  ScreenID () const;
	bool UseRemoteSpace () const;

	void SetFullList ( LList <char *> *list );
	void SetConnection ( Connection *newconnection );

	bool UpdateSpecial ();						// For the dialler on its own, true = finished
	void StopDialling ();

	static void DialNumber ( int x, int y, char const *number, int scenario, char const *info = NULL );
	static void DialNumber ( char number );
	static void ResetIP ();

	void DialConnect ();
	void DialReconnect ();
	void DialAccountConnect ();

};

#endif
