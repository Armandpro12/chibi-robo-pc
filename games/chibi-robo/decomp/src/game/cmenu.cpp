// The base class of the menus (game/cmenu.cpp): its first state and its texture; the reset of the cursor; then two
// inline functions whose copies are in this unit, the place an object starts from and the constructor of a record with
// flags.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cmenu_exports.cpp, which binds the unit's data
// to guest memory.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: the classes
// from the game's type descriptors (RTTI) except StatusEntry [hypothesis], the functions from what they were seen to do
// [hypothesis]. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "main_game.h"
#include "cmenu.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CMenu_Reset(CMenu* self);
s32 CMenu_LoadTexture(CMenu* self);
CVec XObj_GetStartPosition(XObj* object);
void MenuCursor_Reset(XObj* self);

void XObj_Reset(XObj* object);
CTexObj* CTexObj_InitFromEntry(CTexObj* self, TextureEntry* entry, u32 color_table_id);
u16 GXGetTexObjWidth(const CTexObj* texture);
u16 GXGetTexObjHeight(const CTexObj* texture);
void PSMTXTrans(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSMTXScale(Mtx34* matrix, f32 x, f32 y, f32 z);

extern CGame MainGame;
}

// Zeros in the original too: the vector the position is copied from before its components are set.
extern Vec vec_zero_start_position;

// The function that returns a CVec: the original gives it the address of the result before its other argument.
#define CVecResult CVec
#define RESULT_PARAMETER
#define RETURN_CVEC(vec) return CVec(vec)
// The single quotient (fdivs), which gcsrc.h has no name for.
#define CMENU_FDIVS(a, b) ((a) / (b))
#else
#define CVecResult void
#define RESULT_PARAMETER PTR(CVec) result,
#define RETURN_CVEC(vec) result->gc_construct_CVec_from_vec(vec)
#define CMENU_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#endif

#include "display_texture.h"

#define TEXTURE_MENU 138 // the number of the texture in the display's file

static inline f32 FromHundredths(s32 value)
{
    return CMENU_FDIVS((f32)value, 100.0f);
}

static inline Vec GetCoordPosition(PTR(StartCoord) coord)
{
    Vec position = vec_zero_start_position;

    position.x = FromHundredths(coord->x);
    position.y = FromHundredths(coord->y);
    position.z = FromHundredths(coord->z);
    return position;
}

// Slot 2 of the vtable, shared by most of the menus: the state of a menu when it opens [hypothesis].
void CMenu_Reset(PTR(CMenu) self)
{
    self->word_0 = 0;
    self->float_4 = 0.0f;
    self->word_8 = 0;
    self->word_138 = 0;
    self->word_13c = 0;
    self->float_140 = 0.0f;
    self->float_144 = 1.0f;
}

// Slot 1 of the vtable, the same for every menu: makes the menu's texture, which the size the menu has on the screen
// scales. Returns 1.
s32 CMenu_LoadTexture(PTR(CMenu) self)
{
    COPY_TEXTURE(self->texture, DisplayTexture(TEXTURE_MENU));

    CTexObj& texture = self->texture;
    u16 image_width = GXGetTexObjWidth(GC_ADDRESS_OF(texture));
    self->texture_scale_x = CMENU_FDIVS(self->width, (f32)image_width);
    u16 image_height = GXGetTexObjHeight(GC_ADDRESS_OF(texture));
    self->texture_scale_y = CMENU_FDIVS(self->height, (f32)image_height);
    PSMTXTrans(GC_ADDRESS_OF(texture.matrices[0]), self->texture_x, self->texture_y, 0.0f);
    self->texture.reset_word = 1;
    PSMTXScale(GC_ADDRESS_OF(texture.matrices[1]), self->texture_scale_x, self->texture_scale_y, 1.0f);
    self->texture.reset_word = 1;
    return 1;
}

// Where the scene's file puts the object, whatever its present position.
CVecResult XObj_GetStartPosition(RESULT_PARAMETER PTR(XObj) object)
{
    RETURN_CVEC(GetCoordPosition(GC_PTR_CAST(StartCoord, object->coord_info.coord)));
}

// Slot 36 of the vtable (class MenuCursor): only what the base class does.
void MenuCursor_Reset(PTR(XObj) self)
{
    XObj_Reset(self);
}

// Called by address only, for each element of an array.
GC_CONSTRUCTOR_OF(StatusEntry)
{
    GC_CONSTRUCT(CStatus, status);
}
