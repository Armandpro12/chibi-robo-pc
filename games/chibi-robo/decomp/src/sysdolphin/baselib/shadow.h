/* HSD shadows (sysdolphin, shadow.c): types of the unit, shared by shadow.c and its clang companion
 * shadow_exports.cpp. The texture and image types are tobj.c's (tobj_c.h). Layouts read in this game's code (both
 * versions): offsets checked by static asserts in shadow_exports.cpp. */
#ifndef HSD_SHADOW_H
#define HSD_SHADOW_H

#include "decomp/gcsrc.h"
#include "tobj_c.h"

/* A shadow: the start of the record, up to the texture it is drawn into [hypothesis on the fields' roles: only the
 * texture is reached here, and the size of its image]. */
typedef struct HSD_Shadow {
    BE(u32) fields_before_texture[2];
    PTR(HSD_TObj) texture;
} HSD_Shadow;

/* GX_CTF_R8 of the GX library (GXEnum.h): a copy of the red component alone. */
enum { GX_CTF_R8 = 0x28 };

#endif /* HSD_SHADOW_H */
