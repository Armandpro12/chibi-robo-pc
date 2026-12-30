// The inline constructors of XObj, of its bases and of its members (classes of game.h). The original compiler sees them
// in every unit that constructs an XObj: it then calls the constructors of the classes derived from XObj instead of
// inlining them, as the original does. Each unit makes a copy of the ones it calls and the linker keeps one, game.cpp's
// in the original [hypothesis on how: the only copy is in game.cpp's code]. Under clang, only game.cpp includes this
// file; the other units call the guest functions.
#ifndef GAME_XOBJ_CONSTRUCTORS_H
#define GAME_XOBJ_CONSTRUCTORS_H

#include "game.h"

inline GC_CONSTRUCTOR_OF(CObjVec)
{
    GC_CONSTRUCT(CVec, *this);
    GC_SET_VTABLE(CObjVec_vtable);
}

inline GC_CONSTRUCTOR_OF(CJObj)
{
    GC_SET_VTABLE(CJObj_vtable);
    GC_CONSTRUCT(CVec, translate);
    GC_CONSTRUCT(CVec, rotate);
    GC_CONSTRUCT(CVec, scale);
    jobj = NULL;
    translate.Set(0.0f, 0.0f, 0.0f);
    rotate.Set(0.0f, 0.0f, 0.0f);
    scale.Set(0.0f, 0.0f, 0.0f);
}

inline GC_CONSTRUCTOR_OF(CJArchive)
{
    GC_SET_VTABLE(CJArchive_vtable);
}

inline GC_CONSTRUCTOR_OF(CJAnim)
{
    GC_CONSTRUCT(CJArchive, *this);
    GC_SET_VTABLE(CJAnim_vtable);
}

inline GC_CONSTRUCTOR_OF(CStatus64)
{
    GC_SET_VTABLE(CStatus64_vtable);
    flags = 0;
}

inline GC_CONSTRUCTOR_OF(CoordInfo)
{
    GC_SET_VTABLE(CoordInfo_vtable);
    coord = 0;
}

inline GC_CONSTRUCTOR_OF(AttrInfo)
{
    GC_SET_VTABLE(AttrInfo_vtable);
    attribute = 0;
}

inline GC_CONSTRUCTOR_OF(CEvtData)
{
    GC_SET_VTABLE(CEvtData_vtable);
    first_word = 0;
    second_word = 0;
}

inline GC_CONSTRUCTOR_OF(CStack)
{
    GC_SET_VTABLE(CStack_vtable);
    storage = 0;
    size = 0;
    top = 0;
}

inline GC_CONSTRUCTOR_OF(CEvt)
{
    GC_SET_VTABLE(CEvt_vtable);
    GC_CONSTRUCT(CEvtData, data);
    GC_CONSTRUCT(CStack, stack_a);
    GC_CONSTRUCT(CStack, stack_b);
    GC_CONSTRUCT(CStack, stack_c);
}

inline GC_CONSTRUCTOR_OF(CAnmQueue)
{
    GC_SET_VTABLE(CAnmQueue_vtable);
}

inline GC_CONSTRUCTOR_OF(CXObj)
{
    GC_CONSTRUCT(CJObj, *this);
    GC_SET_VTABLE(CXObj_vtable);
    GC_CONSTRUCT(CJArchive, archive);
    GC_CONSTRUCT(CObjVec, group1_object_vec);
    GC_CONSTRUCT(CVec, group1_vec_a);
    GC_CONSTRUCT(CVec, group1_vec_b);
    GC_CONSTRUCT(CObjVec, group2_object_vec);
    GC_CONSTRUCT(CVec, group2_vec_a);
    GC_CONSTRUCT(CVec, group2_vec_b);
    GC_CONSTRUCT(CObjVec, group3_object_vec);
    GC_CONSTRUCT(CVec, group3_vec_a);
    GC_CONSTRUCT(CVec, group3_vec_b);
    group1_object_vec.Set(0.0f, 0.0f, 0.0f);
    group1_vec_a.Set(0.0f, 0.0f, 0.0f);
    group1_vec_b.Set(0.0f, 0.0f, 0.0f);
    group2_object_vec.Set(0.0f, 0.0f, 0.0f);
    group2_vec_a.Set(0.0f, 0.0f, 0.0f);
    group2_vec_b.Set(0.0f, 0.0f, 0.0f);
    group3_object_vec.Set(0.0f, 0.0f, 0.0f);
    group3_vec_a.Set(0.0f, 0.0f, 0.0f);
    group3_vec_b.Set(0.0f, 0.0f, 0.0f);
}

inline GC_CONSTRUCTOR_OF(CXObjIntp)
{
    GC_CONSTRUCT_CALL(CXObj, *this);
    GC_SET_VTABLE(CXObjIntp_vtable);
    GC_CONSTRUCT(CJObj, interpolated);
}

inline GC_CONSTRUCTOR_OF(XObj)
{
    GC_CONSTRUCT_CALL(CXObjIntp, *this);
    GC_SET_VTABLE(XObj_vtable);
    GC_CONSTRUCT(CStatus64, status);
    GC_CONSTRUCT(CoordInfo, coord_info);
    GC_CONSTRUCT(AttrInfo, attr_info);
    GC_CONSTRUCT(CVec, vec_a);
    GC_CONSTRUCT(CVec, vec_b);
    GC_CONSTRUCT(CEvt, evt);
    GC_CONSTRUCT(CAnmQueue, anm_queue);
    GC_CONSTRUCT(CJAnim, anim);
}

#endif
