// The inline functions of sysdolphin's jobj.h that the units of the game's objects use, and the search of a joint by
// its path.
//
// The texts and the line numbers of the assertions are jobj.h's; the functions' names are doldecomp/melee's (names
// only), except FindJoint's [hypothesis]. Written from the disassembly of both versions. The vectors they fill and the
// paths they read are locals or fields: plain pointers. A clang companion defines the texts it uses (jobj_h_file,
// jobj_h_jobj, jobj_h_translate, jobj_h_rotate, jobj_h_scale) and __assert before the unit.
#ifndef GAME_JOINT_INLINES_H
#define GAME_JOINT_INLINES_H

// A unit of game/system/ includes "../game.h" before this header (see game.h for the reason).
#ifndef GAME_GAME_H
#include "game.h"
#endif

#if GC_ORIGINAL_COMPILER
#define COUNTED_LOOP(first_turn, condition) (condition)
#define KNOWN_FIRST_TURN_LOOP(first_turn, condition) (condition)
#else
// The condition of a loop the original tests before the first turn (falls through), then at the end of each one
// (taken).
#define COUNTED_LOOP(first_turn, condition) ((first_turn) ? GC_FALLS_THROUGH(condition) : GC_TAKEN(condition))
// The same, when the original compiler knows that there is a first turn: no test before it.
#define KNOWN_FIRST_TURN_LOOP(first_turn, condition) ((first_turn) || GC_TAKEN(condition))
#endif

static inline PTR(HSD_JObj) HSD_JObjGetChild(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        return NULL;
    return jobj->child;
}

static inline PTR(HSD_JObj) HSD_JObjGetNext(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        return NULL;
    return jobj->next;
}

// The joint at the end of a path of `depth` steps under `jobj`, NULL if there is none. A step goes down to the first
// child, then passes over as many of its sisters as the path says.
static inline PTR(HSD_JObj) FindJoint(PTR(HSD_JObj) jobj, s32 depth, const BE(s32)* path)
{
    s32 step;
    s32 sister;

    if (GC_FALLS_THROUGH(jobj == NULL))
        return NULL;
    for (step = 0; KNOWN_FIRST_TURN_LOOP(step == 0, step < depth); step++, path++) {
        jobj = HSD_JObjGetChild(jobj);
        for (sister = 0; COUNTED_LOOP(sister == 0, sister < *path); sister++) {
            jobj = HSD_JObjGetNext(jobj);
            if (GC_FALLS_THROUGH(jobj == NULL))
                return NULL;
        }
    }
    return jobj;
}

#ifdef JOINT_INLINES_READ
static inline void AssertJObj(PTR(HSD_JObj) jobj, s32 line)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        __assert(GC_TEXT(jobj_h_file, "jobj.h"), line, GC_TEXT(jobj_h_jobj, "jobj"));
}

static inline void HSD_JObjGetTranslation(PTR(HSD_JObj) jobj, Vec* translate)
{
    AssertJObj(jobj, 996);
    if (GC_FALLS_THROUGH(translate == NULL))
        __assert(GC_TEXT(jobj_h_file, "jobj.h"), 997, GC_TEXT(jobj_h_translate, "translate"));
    translate->x = jobj->translate.x;
    translate->y = jobj->translate.y;
    translate->z = jobj->translate.z;
}

static inline void HSD_JObjGetRotation(PTR(HSD_JObj) jobj, Quaternion* rotate)
{
    AssertJObj(jobj, 733);
    if (GC_FALLS_THROUGH(rotate == NULL))
        __assert(GC_TEXT(jobj_h_file, "jobj.h"), 734, GC_TEXT(jobj_h_rotate, "rotate"));
    rotate->x = jobj->rotate.x;
    rotate->y = jobj->rotate.y;
    rotate->z = jobj->rotate.z;
    rotate->w = jobj->rotate.w;
}

static inline void HSD_JObjGetScale(PTR(HSD_JObj) jobj, Vec* scale)
{
    AssertJObj(jobj, 849);
    if (GC_FALLS_THROUGH(scale == NULL))
        __assert(GC_TEXT(jobj_h_file, "jobj.h"), 850, GC_TEXT(jobj_h_scale, "scale"));
    scale->x = jobj->scale.x;
    scale->y = jobj->scale.y;
    scale->z = jobj->scale.z;
}

// Reads the joint's translation, rotation and scale into the object. The joint's rotation has four numbers: the last
// one goes over the vtable pointer that follows the three angles, as in the original.
inline void CJObj::ReadJoint()
{
    HSD_JObjGetTranslation(jobj, &translate);
    HSD_JObjGetRotation(jobj, (Quaternion*)&rotate);
    HSD_JObjGetScale(jobj, &scale);
}
#endif // JOINT_INLINES_READ

#endif // GAME_JOINT_INLINES_H
