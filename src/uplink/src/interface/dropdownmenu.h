/*

    A list of choices that opens under a button

  */

#ifndef _included_dropdownmenu_h
#define _included_dropdownmenu_h

#include "eclipse.h"
#include "tosser.h"

#define SIZE_DROPDOWNMENU_NAME		64


class DropDownMenu
{

    friend class Interface;										// Removes what is left at the end

protected:

    struct DropDownMenuItem
    {
        char *caption;
        char *tooltip;
        void (*callback) ( char const *, int );					// Called instead of that of the menu

        DropDownMenuItem () : caption ( NULL ), tooltip ( NULL ), callback ( NULL ) {}
    };

    int x;
    int y;
    int width;
    int height;													// Of the open list

    LList <DropDownMenuItem *> menuitems;

    int currentindex;
    void (*callback) ( char const *, int );						// Name of the menu, index of the choice

    int maxlistsize;											// More than this and we need a scrollbar
    int topindex;												// First one that is visible in the list

    char name [SIZE_DROPDOWNMENU_NAME];

    bool interfacevisible;
    bool menuvisible;

    static LList <DropDownMenu *> dropdownmenus;

protected:

    void SetName ( char const *newname );

    void CreateMenu ();
    void RemoveMenu ();
    void UpdateMenu ();

    static void SelectionDraw   ( EclButton *button, bool highlighted, bool clicked );
    static void DropDownClick   ( EclButton *button );
    static void MenuOptionClick ( EclButton *button );
    static void ScrollChange    ( char const *scrollname, int newindex );

public:

    DropDownMenu ();
    ~DropDownMenu ();

    void SetDimensions ( int newx, int newy, int newwidth );
    void SetCurrentIndex ( int newindex );
    void SetMaxSizeListDisplay ( int newsize );					// Only while there is no interface
    void SetCallback ( void (*newcallback) ( char const *, int ) );

    int  GetCurrentIndex ();
    char *GetCurrentItemTitle ();								// NULL if nothing is chosen

    void AddMenuItem ( char const *caption, char const *tooltip, void (*newcallback) ( char const *, int ) = NULL );
    void RemoveMenuItem ( int index );
    void RemoveMenuItem ( char const *caption );
    void ClearMenuItems ();

    void showMenu ();

    void CreateInterface ();
    void RemoveInterface ();
    void UpdateInterface ();

    static DropDownMenu *CreateDropDownMenu ( char const *name, int x, int y, int width, int currentindex );
    static DropDownMenu *GetDropDownMenu ( char const *name );
    static void RemoveDropDownMenu ( char const *name );
    static void UpdateDropDownMenu ( char const *name );

    static void BackgroundDraw  ( EclButton *button, bool highlighted, bool clicked );

    static void hideUnclicked ( int x, int y );				// Closes those the mouse is not in

};


#endif
