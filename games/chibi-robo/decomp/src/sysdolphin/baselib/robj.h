/* HSD reference objects (sysdolphin, robj.c): types of the unit, shared by robj.c and its clang companion
 * robj_exports.cpp.
 *
 * Names from cbr_decomp's robj.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules).
 * Layouts read in this game's code (both versions): offsets checked by static asserts in robj_exports.cpp. */
#ifndef HSD_ROBJ_H
#define HSD_ROBJ_H

#include "decomp/gcsrc.h"
#include "objalloc.h"

/* Objects of other units, reached only through their functions. */
typedef struct HSD_AObj HSD_AObj;
typedef struct HSD_ObjData HSD_ObjData;
typedef struct HSD_JObj HSD_JObj;

/* A value a reference object reads in another object (0xC bytes, the size given to its pool) [hypothesis on the role,
 * from the name of its pool]: its fields are not read by the functions of this file. */
typedef struct HSD_Rvalue {
    BE(u32) fields_not_used_here[3];
} HSD_Rvalue;

/* What an expression is made of: how it is computed, and the values it reads [hypothesis on the first]. */
typedef struct HSD_RObjExpression {
    BE(u32) function_not_used_here;
    PTR(HSD_Rvalue) values;
    BE(u32) fields_not_used_here[2];
} HSD_RObjExpression;

/* The parameters of a bone of an inverse kinematics chain [hypothesis on the second]. */
typedef struct HSD_RObjIKHint {
    BE(f32) bone_length;
    BE(f32) second_number;
} HSD_RObjIKHint;

/* A constraint or reference attached to a joint or a world position (HSD_RObj, 0x1C bytes), one link of a list. */
typedef struct HSD_RObj {
    PTR(struct HSD_RObj) next;
    BE(u32) flags; /* the ROBJ_* fields below */
    union {        /* what the type refers to */
        HSD_RObjExpression expression; /* ROBJ_TYPE_EXPRESSION */
        PTR(HSD_JObj) jobj;            /* ROBJ_TYPE_JOBJ */
        BE(f32) limit;                 /* ROBJ_TYPE_LIMIT: in radians for an angle */
        HSD_RObjIKHint ik_hint;        /* ROBJ_TYPE_IKHINT */
    } u;
    PTR(HSD_AObj) aobj;
} HSD_RObj;

/* An expression in the game's files, reached only through its functions but for its list of values. */
typedef struct HSD_RvalueDesc HSD_RvalueDesc;
typedef struct HSD_RObjExpressionDesc {
    BE(u32) function_not_used_here;
    PTR(HSD_RvalueDesc) values;
} HSD_RObjExpressionDesc;

/* The description of a reference object in the game's files. */
typedef struct HSD_RObjDesc {
    PTR(struct HSD_RObjDesc) next;
    BE(u32) flags;
    union {
        PTR(HSD_RObjExpressionDesc) expression; /* ROBJ_TYPE_EXPRESSION, ROBJ_TYPE_CONVERTED_EXPRESSION */
        BE(u32) jobj_id;                        /* ROBJ_TYPE_JOBJ: identifier of the joint */
        BE(f32) limit;                          /* ROBJ_TYPE_LIMIT: in degrees for an angle */
        PTR(HSD_RObjIKHint) ik_hint;            /* ROBJ_TYPE_IKHINT */
    } u;
} HSD_RObjDesc;

/* Fields of a reference object's flags (names of robj.h) [hypothesis on the meaning of the top bit: has a type]. */
#define ROBJ_HAS_TYPE(flags) ((flags) >> 31)
#define ROBJ_TYPE_MASK 0x70000000
#define ROBJ_SUBTYPE_MASK 0x0FFFFFFF

/* Types of reference objects, in their place in the flags (jobj.h names three of them REFTYPE_JOBJ, REFTYPE_LIMIT and
 * REFTYPE_IKHINT) [hypothesis on the names]. The converted expression exists in the descriptions only: the object
 * loaded from it is a plain expression. */
enum {
    ROBJ_TYPE_EXPRESSION = 0,
    ROBJ_TYPE_JOBJ = 0x10000000,
    ROBJ_TYPE_LIMIT = 0x20000000,
    ROBJ_TYPE_CONVERTED_EXPRESSION = 0x30000000,
    ROBJ_TYPE_IKHINT = 0x40000000
};

/* The subtypes of a limit that limit an angle, the first and the last. */
enum { ROBJ_LIMIT_FIRST_ANGLE = 1, ROBJ_LIMIT_LAST_ANGLE = 6 };

/* Which animations the ...ByFlags functions act on: the reference objects' (beside MOBJ_ANIM and TOBJ_ANIM of mobj.h)
 * [hypothesis on the name]. */
enum { ROBJ_ANIM = 0x80 };

/* Function of the unit called before its definition. */
PTR(HSD_RObj) HSD_RObjAlloc(void);

#endif /* HSD_ROBJ_H */
