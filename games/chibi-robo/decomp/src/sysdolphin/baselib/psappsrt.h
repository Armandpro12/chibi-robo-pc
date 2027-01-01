/* HSD particle transforms (sysdolphin, psappsrt.c): types of the unit, shared by psappsrt.c and its clang companion
 * psappsrt_exports.cpp.
 *
 * Names HSD_psAppSRT, appsrt and used_count from doldecomp/melee (names only, project rules); the other fields are
 * named after the values psAddGeneratorAppSRT_begin gives them [hypothesis]. Layout read in this game's code
 * (both versions): offsets checked by static asserts in psappsrt_exports.cpp. */
#ifndef HSD_PSAPPSRT_H
#define HSD_PSAPPSRT_H

#include "decomp/gcsrc.h"
#include "generator.h"
#include "mtx.h"
#include "psdisp.h"

/* A transform (scale, rotation, translation) that particles and generators follow. The part this unit reaches ends at
 * 0x73; the caller of psInitAppSRT gives the size of the whole record. */
typedef struct HSD_psAppSRT {
    PTR(struct HSD_psAppSRT) next;   /* next free one */
    BE(u32) cleared_word;            /* [hypothesis: role not known] */
    Vec3 translation;
    Vec3 rotation;
    BE(u8) fields_not_used_here[4];
    Vec3 scale;
    BE(u8) flag;                     /* given to psAddGeneratorAppSRT_begin: a PS_APPSRT_* value, or another one */
    BE(u8) matrix_pass;              /* drawing pass `matrix` was last computed for [hypothesis on the name] */
    BE(u16) used_count;              /* particles and generators attached to it */
    Mtx34 matrix;                    /* made of the scale, the rotation and the translation */
    BE(u8) fields_not_used_here_either[8];
    BE(u32) second_cleared_word;     /* [hypothesis: role not known] */
    BE(u16) generator_id;            /* HSD_Generator.id of its first generator */
    BE(u8) uses_followed_mtx;        /* a matrix of the display (psdisp.c) comes before the translation [hypothesis] */
} HSD_psAppSRT;

/* HSD_psAppSRT.flag [hypothesis on the names]: the matrix is computed once, then kept; it is kept. Otherwise it is
 * computed at each drawing pass. */
enum { PS_APPSRT_MATRIX_ONCE = 1, PS_APPSRT_MATRIX_KEPT = 2 };

#endif /* HSD_PSAPPSRT_H */
