// Types of game/menustatus.cpp: MenuStatus, one of the game's menus.
//
// MenuStatus is a name of the game's type descriptors (RTTI). Written from the disassembly of both versions; the layout
// is the same in US and PAL.
#ifndef GAME_MENUSTATUS_H
#define GAME_MENUSTATUS_H

#include "cmenu.h"

// Only the part of the base class is known: the fields of its own are not described.
class MenuStatus : public CMenu {};

#endif
