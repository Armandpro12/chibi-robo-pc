// The game's menus (game/menu.cpp): the most recent of three dates, the first state of the menu of the saves, the copy
// of a texture.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through menu_exports.cpp.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: the classes
// from the game's type descriptors (RTTI), the functions from what they were seen to do [hypothesis]. Written from the
// disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "menu.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
s32 Menu_IndexOfLatest(s64 first, s64 second, s64 third);
void MenuSave_Reset(MenuSave* self);
CTexObj* __as__7CTexObjFRC7CTexObj(CTexObj* self, const CTexObj* other);
}

// The bdnz of a copy the original compiler makes with a loop (marked by the companion).
#define COPY_LOOP_PATH(turns) ((void)0)
#endif

// Which of three dates is the latest: 0, 1 or 2. Two equal dates: the first one, except that the third one must be
// earlier than the second or equal to it to lose.
s32 Menu_IndexOfLatest(s64 first, s64 second, s64 third)
{
    if (GC_FALLS_THROUGH(first >= second)) {
        if (GC_FALLS_THROUGH(first >= third))
            return 0;
        return 2;
    }
    if (GC_FALLS_THROUGH(second >= third))
        return 1;
    return 2;
}

// Slot 2 of the vtable: the state of any menu when it opens [hypothesis], then the word of this one.
void MenuSave_Reset(PTR(MenuSave) self)
{
    self->word_0 = 0;
    self->float_4 = 0.0f;
    self->word_8 = 0;
    self->word_138 = 0;
    self->word_13c = 0;
    self->float_140 = 0.0f;
    self->float_144 = 1.0f;
    self->word_28c = -1;
}

// The assignment of a texture, which the original compiler makes on its own: every field but the vtable pointer.
PTR(CTexObj) __as__7CTexObjFRC7CTexObj(PTR(CTexObj) self, PTR(const CTexObj) other)
{
    *GC_PTR_CAST(TextureWords, GC_ADDRESS_OF(self->gx_texture[0])) =
        *GC_PTR_CAST(const TextureWords, GC_ADDRESS_OF(other->gx_texture[0]));
    self->image_header = other->image_header;
    self->color_table_header = other->color_table_header;
    *GC_PTR_CAST(TexturePair, GC_ADDRESS_OF(self->gx_color_table[0])) =
        *GC_PTR_CAST(const TexturePair, GC_ADDRESS_OF(other->gx_color_table[0]));
    self->gx_color_table[2] = other->gx_color_table[2];
    self->color_table_id = other->color_table_id;
    self->reset_word = other->reset_word;
    *GC_PTR_CAST(TextureMatrices, GC_ADDRESS_OF(self->matrices[0])) =
        *GC_PTR_CAST(const TextureMatrices, GC_ADDRESS_OF(other->matrices[0]));
    COPY_LOOP_PATH(24); // two words at each turn
    return self;
}
