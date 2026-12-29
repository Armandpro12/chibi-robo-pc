/* HSD reference-counted objects (sysdolphin/baselib/object.c): their class, parent of the classes of the cameras,
 * lights, joints, textures and world positions.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * object_exports.cpp, which binds the data and the call below to guest memory and guest code. The unit's own data
 * (class record, strings) are program data, defined for the original compiler only; clang reads the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. The function's name is from
 * TeamOrre/xd-decomp's symbols (CC0 1.0), by its size and order [hypothesis]. The code was written from the
 * disassembly of both versions (identical in US and PAL, the addresses aside). */

#ifdef __MWERKS__
/* As the other HSD C units (see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "object_c.h"

#if GC_ORIGINAL_COMPILER
/* The class of the reference-counted objects: its info_init, every other field zero until ObjInfoInit fills them. */
void ObjInfoInit(void);
HSD_ClassInfo hsdObj = { { ObjInfoInit } };

/* The parent class, and the function that sets up a class (class.c). */
extern HSD_ClassInfo hsdClass;
void hsdInitClassInfo(HSD_ClassInfo* info, HSD_ClassInfo* parent, char* library_name, char* class_name, s32 info_size,
                      s32 obj_size);
#endif

/* Sets up the class of the reference-counted objects: a child of the base class, without functions of its own. */
void ObjInfoInit(void)
{
    hsdInitClassInfo(GC_ADDRESS_OF(hsdObj), GC_ADDRESS_OF(hsdClass),
                     GC_TEXT(object_library_name, "sysdolphin_base_library"), GC_TEXT(object_class_name, "hsd_obj"),
                     sizeof(HSD_ClassInfo), sizeof(HSD_Obj));
}
