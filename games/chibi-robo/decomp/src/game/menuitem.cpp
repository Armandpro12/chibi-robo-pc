// The class MenuItem of the game's menus (game/menuitem.cpp [hypothesis on the name and the bounds of the file]): its
// first values.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through menuitem_exports.cpp.
//
// The unit holds other functions, not decompiled yet. Names: the class from the game's type descriptors (RTTI), the
// function from what it was seen to do [hypothesis]. Written from the disassembly of both versions (identical code in
// US and PAL).
#include "decomp/gcsrc.h"
#include "menuitem.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void MenuItem_Init(MenuItem* self);
}
#endif

// Slot 0 of the vtable: in the middle of the screen, and closed [hypothesis on word_8].
void MenuItem_Init(PTR(MenuItem) self)
{
    InitMenuPlace(self);
    self->word_8 = 0;
}
