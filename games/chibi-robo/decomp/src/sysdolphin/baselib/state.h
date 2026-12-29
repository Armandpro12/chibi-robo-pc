/* HSD render state (sysdolphin, state.c): types of the unit, shared by state.c and its clang companion
 * state_exports.cpp.
 *
 * Names: colour, channel and TEV records from tev.h; light, material and pixel engine records named as in lobj.h and
 * mobj.h, which cannot be included with tev.h (each describes GXColor for itself), so that only the part this unit
 * reaches is described here. Layouts read in this game's code (both versions): offsets checked by static asserts in
 * state_exports.cpp. */
#ifndef HSD_STATE_H
#define HSD_STATE_H

#include "decomp/gcsrc.h"
#include "tev.h"

/* The kinds of state HSD_StateInvalidate forgets, one bit each. */
enum {
    HSD_STATE_PRIMITIVE = 0x1,
    HSD_STATE_VTX_ATTR = 0x2,
    HSD_STATE_COLOR_CHANNEL = 0x4,
    HSD_STATE_TEV_STAGE = 0x8,
    HSD_STATE_TEV_REGISTER = 0x10,
    HSD_STATE_TEX_COORD_GEN = 0x20,
    HSD_STATE_RENDER_MODE = 0x40
};

/* One kind of state and the function that forgets it; a null kind ends the table. */
typedef struct StateInvalidator {
    BE(s32) kind;
    GC_FUNCTION_POINTER(void, invalidate, (void));
} StateInvalidator;
enum { STATE_INVALIDATOR_COUNT = 8 };

/* The material colours last set, read by HSD_SetupChannelMode. */
typedef struct StateMaterial {
    GXColor ambient;
    GXColor diffuse;
    GXColor specular;
    BE(u8) alpha;
    BE(f32) shininess;
} StateMaterial;

/* The unit's channel settings (state.c names each one). */
enum { STATE_CHANNEL_COUNT = 6 };

/* A light (HSD_LObj of lobj.c), up to its colour. */
typedef struct HSD_LObj {
    BE(u32) object_header[2];
    BE(u16) flags;
    BE(u16) priority;
    PTR(struct HSD_LObj) next;
    GXColor color;
} HSD_LObj;
enum { LOBJ_DIFFUSE = 0x4, LOBJ_ALPHA = 0x10 };
enum { GX_LIGHT_AMBIENT = 0x100 };

/* Pixel engine settings of a material (HSD_PEDesc, 0xC bytes): blending, alpha and depth tests. */
typedef struct HSD_PEDesc {
    BE(u8) flags;
    BE(u8) ref0;
    BE(u8) ref1;
    BE(u8) dst_alpha;
    BE(u8) type;
    BE(u8) src_factor;
    BE(u8) dst_factor;
    BE(u8) logic_op;
    BE(u8) z_comp;
    BE(u8) alpha_comp0;
    BE(u8) alpha_op;
    BE(u8) alpha_comp1;
} HSD_PEDesc;

/* HSD_PEDesc.flags: what the pixel engine writes and tests. Named after the GX setting each one drives. */
enum {
    PE_COLOR_UPDATE = 0x1,
    PE_ALPHA_UPDATE = 0x2,
    PE_DST_ALPHA = 0x4,
    PE_Z_BEFORE_TEXTURE = 0x8,
    PE_Z_COMPARE = 0x10,
    PE_Z_UPDATE = 0x20,
    PE_DITHER = 0x40
};

/* Render mode flags of a material (mobj.h, dobj.h); RENDER_Z_ALWAYS is named after its effect [hypothesis on the
 * original's name]. */
enum {
    RENDER_DIFFUSE_BITS = 3,
    RENDER_DIFFUSE_MAT = 1,
    RENDER_DIFFUSE_VTX = 2,
    RENDER_DIFFUSE = 0x4,
    RENDER_SPECULAR = 0x8,
    RENDER_ALPHA_SHIFT = 13,
    RENDER_ALPHA_BITS = 0x6000,
    RENDER_ALPHA_VTX = 0x4000,
    RENDER_Z_ALWAYS = 0x8000000,
    RENDER_NO_ZUPDATE = 0x20000000,
    RENDER_XLU = 0x40000000
};

/* GX values (Dolphin SDK GXEnum.h names). */
#define GX_FALSE ((u8)0)
#define GX_TRUE ((u8)1)
enum { GX_LEQUAL = 3, GX_GREATER = 4, GX_ALWAYS = 7 };
enum { GX_AOP_AND = 0 };
enum { GX_BM_NONE = 0, GX_BM_BLEND = 1 };
enum { GX_BL_SRCALPHA = 4, GX_BL_INVSRCALPHA = 5 };
enum { GX_LO_SET = 15 };
enum { GX_SRC_VTX = 1 };
enum { GX_DF_NONE = 0, GX_DF_CLAMP = 2 };
enum { GX_AF_SPEC = 0, GX_AF_SPOT = 1, GX_AF_NONE = 2 };
enum { GX_PASSCLR = 4, GX_TEXMAP_NULL = 0xFF };

/* Functions of the unit called before their definition. */
void _HSD_StateInvalidatePrimitive(void);
void _HSD_StateInvalidateVtxAttr(void);
void _HSD_StateInvalidateRenderMode(void);
void HSD_SetupPEMode(u32 rendermode, PTR(HSD_PEDesc) pe);
void HSD_SetupChannelMode(u32 rendermode);

#endif /* HSD_STATE_H */
