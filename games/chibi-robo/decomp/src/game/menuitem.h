// Types of game/menuitem.cpp: MenuItem, one of the game's menus.
//
// MenuItem is a name of the game's type descriptors (RTTI). Written from the disassembly of both versions; the layout
// is the same in US and PAL.
#ifndef GAME_MENUITEM_H
#define GAME_MENUITEM_H

#include "cmenu.h"

// Only the part of the base class is known: the fields of its own are not described.
class MenuItem : public CMenu {};

#endif
