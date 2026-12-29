// The reference-counted objects of the HSD library as the game's camera and light use them (clight.cpp, ccamera.cpp):
// the header of an object, the functions of its class they call, and one reference less. Same layouts and same names as
// sysdolphin/baselib/object.h and class.h, which the original compiler cannot include from this folder.
#ifndef GAME_SYSTEM_HSD_OBJECT_H
#define GAME_SYSTEM_HSD_OBJECT_H

#include "decomp/gcsrc.h"

struct HSD_Class;
struct HSD_ClassInfo {
    BE(u8) fields_not_used_here[0x30];
    GC_FUNCTION_POINTER(void, release, (PTR(HSD_Class) object));
    GC_FUNCTION_POINTER(void, destroy, (PTR(HSD_Class) object));
};

// Header of every object: its class.
struct HSD_Class {
    PTR(HSD_ClassInfo) class_info;
};

// Header of the reference-counted objects. HSD_OBJ_NOREF: a count that is not counted.
struct HSD_Obj {
    HSD_Class parent;
    BE(u16) ref_count;
    BE(u16) ref_count_individual;
};
enum { HSD_OBJ_NOREF = 0xFFFF };

// One reference less: says whether the object must be released (no reference left, or a count that is not counted).
static inline s32 HSD_ObjRefDec(PTR(HSD_Obj) object)
{
    s32 not_counted = object->ref_count == HSD_OBJ_NOREF;
    if (GC_FALLS_THROUGH(not_counted))
        return not_counted;
    return object->ref_count-- == 0;
}

// Releases an object and gives its memory back, through its class.
static inline void HSD_ObjDelete(PTR(HSD_Class) object)
{
    if (GC_FALLS_THROUGH(object != NULL)) {
        object->class_info->release(object);
        object->class_info->destroy(object);
    }
}

// Drops one reference to an object, deleting it when none is left.
static inline void HSD_ObjUnref(PTR(HSD_Obj) object)
{
    if (GC_FALLS_THROUGH(object != NULL) && GC_FALLS_THROUGH(HSD_ObjRefDec(object)))
        HSD_ObjDelete(GC_PTR_CAST(HSD_Class, object));
}

#endif
