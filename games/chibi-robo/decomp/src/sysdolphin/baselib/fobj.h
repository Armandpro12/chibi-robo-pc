/* HSD animation curves (sysdolphin, fobj.c): types of the unit, shared by fobj.c and its clang companion
 * fobj_exports.cpp. The name HSD_FObj is cbr_decomp's (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0). The pool of objects is objalloc.c's (objalloc.h). */
#ifndef HSD_FOBJ_H
#define HSD_FOBJ_H

#include "decomp/gcsrc.h"
#include "objalloc.h"

/* A curve of an animation: only its address is used by the functions written so far. */
typedef struct HSD_FObj HSD_FObj;

/* Function of the unit called before its definition. */
void HSD_FObjFree(PTR(HSD_FObj) fobj);

#endif /* HSD_FOBJ_H */
