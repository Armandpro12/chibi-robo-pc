/* HSD animation curves (sysdolphin, fobj.c): types of the unit, shared by fobj.c and its clang companion
 * fobj_exports.cpp. The name HSD_FObj is cbr_decomp's (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0). The pool of objects is objalloc.c's (objalloc.h). */
#ifndef HSD_FOBJ_H
#define HSD_FOBJ_H

#include "decomp/gcsrc.h"
#include "objalloc.h"

/* A curve of an animation (0x30 bytes, the size given to its pool): the encoded keys of one track and the place the
 * reading has reached, in a singly linked list. The fields jobj.h describes have the same names; the other names are
 * this project's [hypothesis]. */
typedef struct HSD_FObj {
    PTR(struct HSD_FObj) next;
    PTR(BE(u8)) ad;      /* read position in the keys */
    PTR(BE(u8)) ad_head; /* first key */
    BE(u32) length;      /* bytes of the keys */
    BE(u8) flags;        /* the FOBJ_* flags below */
    BE(u8) op;
    BE(u8) op_intrp;
    BE(u8) obj_type;     /* which property the curve animates: a track number of the animated object's kind */
    BE(u8) frac_value;   /* how the values and the slopes are encoded */
    BE(u8) frac_slope;
    BE(u16) key_count;   /* set to zero when the reading starts again [hypothesis on the meaning] */
    BE(s16) startframe;  /* added to the frame the animation starts at */
    BE(u16) key_length;  /* set to zero when the reading starts again [hypothesis on the meaning] */
    BE(f32) time;
    BE(f32) key_values[4]; /* the values and slopes of two keys [hypothesis on the meaning] */
} HSD_FObj;

/* Flags of a curve: the state of its reading in the lower half, and a flag cleared when it starts again [hypothesis on
 * its meaning]. */
enum { FOBJ_FLAGS_MASK = 0xF0, FOBJ_STATE_START = 1, FOBJ_LOADED = 0x40 };

/* A curve as the model's file describes it (0x14 bytes). */
typedef struct HSD_FObjDesc {
    PTR(struct HSD_FObjDesc) next;
    BE(u32) length;
    BE(f32) startframe;
    BE(u8) type;
    BE(u8) frac_value;
    BE(u8) frac_slope;
    BE(u8) padding;
    PTR(BE(u8)) ad;
} HSD_FObjDesc;

/* Functions of the unit called before their definition. */
PTR(HSD_FObj) HSD_FObjAlloc(void);
void HSD_FObjFree(PTR(HSD_FObj) fobj);

#endif /* HSD_FOBJ_H */
