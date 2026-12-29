/* HSD polygon objects (sysdolphin, pobj.c): types of the unit, shared by pobj.c and its clang companion
 * pobj_exports.cpp.
 *
 * Names from cbr_decomp's pobj.h and forward.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules); the
 * vertex attributes and formats have the names of the console's SDK. No code or comment copied. The class, vector and
 * list types are lobj.c's (lobj.h). Layouts read in this game's code (both versions): offsets checked by static
 * asserts in pobj_exports.cpp; a field no function of the unit reaches yet keeps its name from there [hypothesis]. */
#ifndef HSD_POBJ_H
#define HSD_POBJ_H

#include "decomp/gcsrc.h"
#include "lobj.h"

/* Objects of other units, reached only through their functions or by address. */
typedef struct HSD_Joint HSD_Joint;
typedef struct HSD_IDTable HSD_IDTable;

/* A joint (HSD_JObj of jobj.c): only its reference counts are used here. */
typedef struct HSD_JObj {
    HSD_Obj object;
} HSD_JObj;

/* How one attribute of a vertex is given (0x18 bytes). A list of them, ended by the attribute GX_VA_NULL, describes
 * the vertices of the display lists that use it. */
typedef struct HSD_VtxDescList {
    BE(s32) attr;      /* one of the GX_VA_* values */
    BE(s32) attr_type; /* GX_NONE, GX_DIRECT, GX_INDEX8 or GX_INDEX16 */
    BE(s32) comp_cnt;  /* which components are given; the meaning depends on the attribute */
    BE(s32) comp_type; /* format of the components; other values for a colour */
    BE(u8) frac;       /* fraction bits of the integer formats */
    BE(u16) stride;    /* bytes from one element of the array to the next */
    PTR(void) vertex;  /* the array the indices refer to */
} HSD_VtxDescList;

/* Attributes of a vertex (GXAttr of the SDK). */
enum {
    GX_VA_PNMTXIDX = 0,
    GX_VA_TEX0MTXIDX,
    GX_VA_TEX1MTXIDX,
    GX_VA_TEX2MTXIDX,
    GX_VA_TEX3MTXIDX,
    GX_VA_TEX4MTXIDX,
    GX_VA_TEX5MTXIDX,
    GX_VA_TEX6MTXIDX,
    GX_VA_TEX7MTXIDX,
    GX_VA_POS = 9,
    GX_VA_NRM = 10,
    GX_VA_CLR0 = 11,
    GX_VA_CLR1 = 12,
    GX_VA_TEX0 = 13,
    GX_VA_TEX1,
    GX_VA_TEX2,
    GX_VA_TEX3,
    GX_VA_TEX4,
    GX_VA_TEX5,
    GX_VA_TEX6,
    GX_VA_TEX7,
    GX_VA_NBT = 25, /* normal, binormal and tangent */
    GX_VA_NULL = 0xFF
};

/* How an attribute is given in a display list (GXAttrType). */
enum { GX_NONE = 0, GX_DIRECT = 1, GX_INDEX8 = 2, GX_INDEX16 = 3 };

/* Components given for a position, a normal, a texture coordinate (GXCompCnt). */
enum { GX_POS_XY = 0, GX_POS_XYZ = 1 };
enum { GX_NRM_XYZ = 0 };
enum { GX_TEX_S = 0, GX_TEX_ST = 1 };

/* Format of the components (GXCompType): of a colour, then of the other attributes. */
enum { GX_RGB565 = 0, GX_RGB8 = 1, GX_RGBX8 = 2, GX_RGBA4 = 3, GX_RGBA6 = 4, GX_RGBA8 = 5 };
enum { GX_U8 = 0, GX_S8 = 1, GX_U16 = 2, GX_S16 = 3, GX_F32 = 4 };

/* First byte of a drawing command of a display list: the primitive (0: no command, the padding at the end of the
 * list), then the vertex format in the low bits. The number of vertices follows, in two bytes. */
enum {
    GX_VAT_MASK = 0x07,
    GX_OPCODE_MASK = 0xF8,
    GX_QUADS = 0x80,
    GX_TRIANGLES = 0x90,
    GX_TRIANGLESTRIP = 0x98,
    GX_TRIANGLEFAN = 0xA0
};
enum { GX_DRAW_COMMAND_SIZE = 3 };

/* The sizes of the display lists are counted in blocks of 32 bytes. */
enum { DISPLAY_LIST_BLOCK_SIZE = 32 };

/* The shapes of a shape-animated polygon object (HSD_ShapeSet, 0x20 bytes): the arrays of positions and normals, and
 * for each shape the list of indices of its vertices in them. */
typedef struct HSD_ShapeSet {
    BE(u16) flags;
    BE(u16) nb_shape;
    BE(s32) nb_vertex_index;
    PTR(HSD_VtxDescList) vertex_desc;
    PTR(PTR(BE(u8))) vertex_idx_list; /* one list of indices for each shape */
    BE(s32) nb_normal_index;
    PTR(HSD_VtxDescList) normal_desc;
    PTR(PTR(BE(u8))) normal_idx_list;
    union {
        PTR(BE(f32)) weights; /* one blend weight for each shape: SHAPESET_ADDITIVE set */
        BE(f32) weight;       /* one blend weight: SHAPESET_ADDITIVE clear */
    } blend;
} HSD_ShapeSet;

/* A normal of a shape with its binormal and tangent, three components each. */
typedef struct ShapeVectors {
    BE(f32) v[9];
} ShapeVectors;

/* Flags of a shape set: its only blend weight is a place between two shapes [hypothesis on the name]; one blend weight
 * for each shape instead of one for all. */
enum { SHAPESET_AVERAGE = 1 << 0, SHAPESET_ADDITIVE = 1 << 1 };

/* An influence of a joint on the vertices of a skinned polygon object (HSD_Envelope, 0xC bytes), one link of a list. */
typedef struct HSD_Envelope {
    PTR(struct HSD_Envelope) next;
    PTR(HSD_JObj) jobj;
    BE(f32) weight;
} HSD_Envelope;

/* The same in the game's files: a list ended by a null joint. */
typedef struct HSD_EnvelopeDesc {
    PTR(HSD_Joint) joint;
    BE(f32) weight;
} HSD_EnvelopeDesc;

/* A polygon object (HSD_PObj, 0x1C bytes): display lists and the description of their vertices, one link of the list of
 * a display object. */
typedef struct HSD_PObj {
    HSD_Class parent;
    PTR(struct HSD_PObj) next;
    PTR(HSD_VtxDescList) verts;
    BE(u16) flags;     /* its kind in POBJ_TYPE_MASK, other flags below */
    BE(u16) n_display; /* size of the display lists, in blocks */
    PTR(BE(u8)) display;
    union {
        PTR(HSD_JObj) jobj;           /* POBJ_SKIN: a joint whose matrix is used as well, null if none */
        PTR(HSD_ShapeSet) shape_set;  /* POBJ_SHAPEANIM */
        PTR(HSD_SList) envelope_list; /* POBJ_ENVELOPE: each cell holds a list of HSD_Envelope */
    } u;
    PTR(HSD_AObj) aobj;
} HSD_PObj;

/* Kinds of polygon objects (flags & POBJ_TYPE_MASK). */
enum { POBJ_SKIN = 0x0000, POBJ_SHAPEANIM = 0x1000, POBJ_ENVELOPE = 0x2000, POBJ_TYPE_MASK = 0x3000 };

/* Which animations the ...ByFlags functions act on: the polygon objects' (beside MOBJ_ANIM and TOBJ_ANIM of mobj.h). */
enum { POBJ_ANIM = 0x8 };

/* Description of a polygon object in the game's files (HSD_PObjDesc). */
typedef struct HSD_PObjDesc {
    PTR(char) class_name;
    PTR(struct HSD_PObjDesc) next;
    PTR(HSD_VtxDescList) verts;
    BE(u16) flags;
    BE(u16) n_display;
    PTR(BE(u8)) display;
    union {
        PTR(HSD_Joint) joint;
        PTR(void) shape_set;
        PTR(PTR(HSD_EnvelopeDesc)) envelope_p; /* ended by a null list */
    } u;
} HSD_PObjDesc;

/* The animated properties of a polygon object (`type` of the update function): the blend weight of each shape, one
 * property each from this one on. */
enum { HSD_A_S_W0 = 2 };

/* Class of the polygon objects (HSD_PObjInfo, 0x4C bytes): the object class, then the polygon object's functions;
 * `update` is this game's addition after `load`, as in HSD_WObjInfo and HSD_LObjInfo. */
typedef struct HSD_PObjInfo {
    HSD_ClassInfo parent;
    GC_FUNCTION_POINTER(void, disp, (PTR(HSD_PObj) pobj, MtxPtr vmtx, MtxPtr pmtx, u32 rendermode));
    GC_FUNCTION_POINTER(void, setup_mtx, (PTR(HSD_PObj) pobj, MtxPtr vmtx, MtxPtr pmtx, u32 rendermode));
    GC_FUNCTION_POINTER(s32, load, (PTR(HSD_PObj) pobj, PTR(HSD_PObjDesc) desc));
    GC_FUNCTION_POINTER(void, update, (PTR(void) object, s32 type, PTR(HSD_ObjData) value));
} HSD_PObjInfo;

/* A matrix mark: the object whose matrix was last loaded, and how [hypothesis on the meaning]. */
typedef struct HSD_MtxMark {
    PTR(void) obj;
    BE(u32) mark;
} HSD_MtxMark;

#endif /* HSD_POBJ_H */
