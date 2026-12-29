// The base class of the menus (game/cmenu.cpp): its first state; then two inline functions whose copies are in this
// unit, the place an object starts from and the constructor of a record with flags.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cmenu_exports.cpp, which binds the unit's data
// to guest memory.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: the classes
// from the game's type descriptors (RTTI) except StatusEntry [hypothesis], the functions from what they were seen to do
// [hypothesis]. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cmenu.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CMenu_Reset(CMenu* self);
CVec XObj_GetStartPosition(XObj* object);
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

// Where the scene's file puts the object, whatever its present position.
CVecResult XObj_GetStartPosition(RESULT_PARAMETER PTR(XObj) object)
{
    RETURN_CVEC(GetCoordPosition(GC_PTR_CAST(StartCoord, object->coord_info.coord)));
}

// Called by address only, for each element of an array.
GC_CONSTRUCTOR_OF(StatusEntry)
{
    GC_CONSTRUCT(CStatus, status);
}
