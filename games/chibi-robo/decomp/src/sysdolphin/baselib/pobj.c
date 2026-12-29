/* HSD polygon objects (sysdolphin/baselib/pobj.c): display lists and the description of their vertices, for a rigid, a
 * skinned or a shape-animated part of a model: release, references to joints, blending and drawing of the shapes, shape
 * weights, count of the vertices, and the polygon object class.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * pobj_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (class record, strings) are program data, defined for the original compiler only; clang reads the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names, all [hypothesis] except
 * get_shape_vertex_xyz: TeamOrre/xd-decomp's symbols (CC0 1.0), the project's symbol supplement, cbr_decomp's pobj.c
 * (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0) for HSD_PObjClearMtxMark, mtx_mark and
 * PObjUpdateFunc, and doldecomp/melee's sysdolphin (names only, project rules). The code was written from the
 * disassembly of both versions (identical in US and PAL, the addresses aside). Assertion lines are the original's, read
 * in its code. Unlike most of the HSD C units, this one saves its registers with stmw/lmw. */

#include "decomp/gcsrc.h"
#include "pobj.h"

#if GC_ORIGINAL_COMPILER
/* The polygon object class: its info_init, every other field zero until PObjInfoInit fills them. */
void PObjInfoInit(void);
HSD_PObjInfo hsdPObj = { { { PObjInfoInit } } };

/* Zero-initialised data of the unit, and the parent class (class.c). */
extern HSD_ClassInfo hsdClass;
extern HSD_MtxMark mtx_mark[2];
extern Vec3* vertex_buffer; /* the blended positions, then the blended normals, and how many vectors each one holds */
extern Vec3* normal_buffer;
extern u32 vertex_buffer_size;
extern u32 normal_buffer_size;
extern HSD_VtxDescList* previous_vertex_desc;
extern HSD_VtxDescList* previous_vertex_desc_array;

/* Functions of the unit, not written yet or defined below, stored in the class. */
void PObjRelease(HSD_Class* object);
void PObjAmnesia(HSD_ClassInfo* info);
void PObjDisp(HSD_PObj* pobj, MtxPtr vmtx, MtxPtr pmtx, u32 rendermode);
void PObjSetupMtx(HSD_PObj* pobj, MtxPtr vmtx, MtxPtr pmtx, u32 rendermode);
s32 PObjLoad(HSD_PObj* pobj, HSD_PObjDesc* desc);
void PObjUpdateFunc(void* object, s32 type, HSD_ObjData* value);
/* Functions of the unit not written yet, called here: the normal number `normal` of a shape, as floats, with its
 * binormal and tangent (nine floats) or alone. */
void get_shape_nbt_xyz(HSD_ShapeSet* shape_set, s32 shape_id, s32 normal, ShapeVectors* vectors);
void get_shape_normal_xyz(HSD_ShapeSet* shape_set, s32 shape_id, s32 normal, Vec3* vector);

/* Functions of other units and libraries this unit calls. */
void* memcpy(void* destination, const void* source, u32 size);
void OSReport(const char* format, ...);
void GXClearVtxDesc(void);
void GXBegin(s32 primitive, s32 vertex_format, u16 vertex_count);
void HSD_AObjReqAnim(HSD_AObj* aobj, f32 frame);
void HSD_AObjRemove(HSD_AObj* aobj);
void HSD_JObjUnrefThis(HSD_JObj* jobj);
void* HSD_IDGetDataFromTable(HSD_IDTable* table, HSD_Joint* id, u8* success);
HSD_SList* HSD_SListRemove(HSD_SList* list);
void HSD_Free(void* block);
void* HSD_Alloc(u32 size);
void hsdInitClassInfo(HSD_ClassInfo* info, HSD_ClassInfo* parent, const char* library_name, const char* class_name,
                      s32 info_size, s32 obj_size);
void hsdFreeMemPiece(void* piece, s32 size);
void HSD_Panic(const char* file, s32 line, const char* message);
void __assert(const char* file, s32 line, const char* expression);

/* The GPU's command queue: a value stored there, in its own size, goes to the end of the queue. */
typedef union GXCommandQueue {
    u8 byte;
    u16 halfword;
    f32 real;
} GXCommandQueue;
#define GX_COMMAND_QUEUE (*(volatile GXCommandQueue*)0xCC008000)
#define GX_WRITE_U8(value) (GX_COMMAND_QUEUE.byte = (value))
#define GX_WRITE_U16(value) (GX_COMMAND_QUEUE.halfword = (value))
#define GX_WRITE_F32(value) (GX_COMMAND_QUEUE.real = (value))

/* Single-precision quotient (fdivs), and a * c + b with one rounding (fmadds). */
#define POBJ_FDIVS(a, b) ((a) / (b))
#define POBJ_FMADDS(a, c, b) ((a) * (c) + (b))
/* A local the original leaves without a value for a shape set without normals. */
#define UNSET(type, name) type name
/* Path mark of the companion: the end of turn `i` of a loop of `count` turns that the original unrolled by 3. */
#define UNROLLED_BY_3_PATH(i, count) ((void)0)
#endif

/* Function of the unit, called before its definition. */
void get_shape_vertex_xyz(PTR(HSD_ShapeSet) shape_set, s32 shape_id, s32 vertex, PTR(Vec3) position);
void interpretShapeAnimDisplayList(PTR(HSD_PObj) pobj, PTR(Vec3) vertices, PTR(Vec3) normals);

#define POBJ_FILE GC_TEXT(pobj_file_pobj_c, "pobj.c")

/* The SDK's inline functions that give the GPU one attribute of a vertex. */
static inline void GXMatrixIndex1x8(u8 index)
{
    GX_WRITE_U8(index);
}

static inline void GXPosition3f32(f32 x, f32 y, f32 z)
{
    GX_WRITE_F32(x);
    GX_WRITE_F32(y);
    GX_WRITE_F32(z);
}

static inline void GXNormal3f32(f32 x, f32 y, f32 z)
{
    GX_WRITE_F32(x);
    GX_WRITE_F32(y);
    GX_WRITE_F32(z);
}

static inline void GXColor1x8(u8 index)
{
    GX_WRITE_U8(index);
}

static inline void GXColor1x16(u16 index)
{
    GX_WRITE_U16(index);
}

static inline void GXColor1u16(u16 color)
{
    GX_WRITE_U16(color);
}

static inline void GXColor3u8(u8 r, u8 g, u8 b)
{
    GX_WRITE_U8(r);
    GX_WRITE_U8(g);
    GX_WRITE_U8(b);
}

static inline void GXColor4u8(u8 r, u8 g, u8 b, u8 a)
{
    GX_WRITE_U8(r);
    GX_WRITE_U8(g);
    GX_WRITE_U8(b);
    GX_WRITE_U8(a);
}

static inline void GXTexCoord1x8(u8 index)
{
    GX_WRITE_U8(index);
}

static inline void GXTexCoord1x16(u16 index)
{
    GX_WRITE_U16(index);
}

/* Sets up the polygon object class: a child of the root class, and its functions. */
void PObjInfoInit(void)
{
    hsdInitClassInfo(GC_ADDRESS_OF(hsdPObj.parent), GC_ADDRESS_OF(hsdClass),
                     GC_TEXT(pobj_library_name, "sysdolphin_base_library"), GC_TEXT(pobj_class_name, "hsd_pobj"),
                     sizeof(HSD_PObjInfo), sizeof(HSD_PObj));
    hsdPObj.parent.release = GC_GUEST_FUNCTION(pobj_release_function, PObjRelease);
    hsdPObj.parent.amnesia = GC_GUEST_FUNCTION(pobj_amnesia_function, PObjAmnesia);
    hsdPObj.disp = GC_GUEST_FUNCTION(pobj_disp_function, PObjDisp);
    hsdPObj.setup_mtx = GC_GUEST_FUNCTION(pobj_setup_mtx_function, PObjSetupMtx);
    hsdPObj.load = GC_GUEST_FUNCTION(pobj_load_function, PObjLoad);
    hsdPObj.update = GC_GUEST_FUNCTION(pobj_update_func_function, PObjUpdateFunc);
}

/* Gives back the memory of an influence. Only inlined in the original [hypothesis on the name]. */
static inline void HSD_EnvelopeFree(PTR(HSD_Envelope) env)
{
    if (GC_FALLS_THROUGH(env != NULL))
        hsdFreeMemPiece(env, sizeof(HSD_Envelope));
}

/* Gives back the memory of a shape set. Only inlined in the original [hypothesis on the name]. */
static inline void HSD_ShapeSetFree(PTR(HSD_ShapeSet) shape_set)
{
    if (GC_FALLS_THROUGH(shape_set != NULL))
        hsdFreeMemPiece(shape_set, sizeof(HSD_ShapeSet));
}

/* Releases the shape set of a shape-animated polygon object, with its array of blend weights. Only inlined in the
 * original [hypothesis on the name]. */
static inline void HSD_PObjReleaseShapeSet(PTR(HSD_PObj) pobj)
{
    PTR(HSD_ShapeSet) shape_set = pobj->u.shape_set;

    if (GC_FALLS_THROUGH(shape_set != NULL)) {
        if (GC_FALLS_THROUGH((shape_set->flags & SHAPESET_ADDITIVE) != 0))
            HSD_Free(shape_set->blend.weights);
        HSD_ShapeSetFree(shape_set);
    }
}

/* Releases a list of influences: the references to their joints, then their memory. Only inlined in the original
 * [hypothesis on the name]. */
static inline void HSD_EnvelopeRemoveAll(PTR(HSD_Envelope) env)
{
    PTR(HSD_Envelope) next;

    for (; GC_TAKEN(env != NULL); env = next) { /* tested at the bottom only */
        next = env->next;
        HSD_JObjUnrefThis(env->jobj);
        HSD_EnvelopeFree(env);
    }
}

/* Releases a polygon object (the polygon object class's `release`): its animation, what its kind holds (shape set,
 * lists of influences or joint), then what the parent class releases. */
void PObjRelease(PTR(HSD_Class) object)
{
    PTR(HSD_PObj) pobj = GC_PTR_CAST(HSD_PObj, object);
    PTR(HSD_SList) list;

    if (GC_FALLS_THROUGH(pobj->aobj != NULL))
        HSD_AObjRemove(pobj->aobj);
    switch (GC_PATH_SWITCH(pobj->flags & POBJ_TYPE_MASK, released_kind_path)) {
    case POBJ_SHAPEANIM:
        HSD_PObjReleaseShapeSet(pobj);
        break;
    case POBJ_ENVELOPE:
        list = pobj->u.envelope_list;
        while (GC_TAKEN(list != NULL)) { /* tested at the bottom only */
            HSD_EnvelopeRemoveAll(GC_PTR_CAST(HSD_Envelope, list->data));
            list = HSD_SListRemove(list);
        }
        break;
    case POBJ_SKIN:
        HSD_JObjUnrefThis(pobj->u.jobj);
        break;
    }
    hsdPObj.parent.head.parent->release(object);
}

/* Sets both matrix marks to (`obj`, `mark`). */
void HSD_PObjClearMtxMark(PTR(void) obj, u32 mark)
{
    mtx_mark[0].obj = obj;
    mtx_mark[0].mark = mark;
    mtx_mark[1].obj = obj;
    mtx_mark[1].mark = mark;
}

#if GC_ORIGINAL_COMPILER
/* Texts of functions of this unit that are not written yet, at their place among the unit's texts, which
 * HSD_PObjResolveRefsAll reaches by their distance. Each goes away with its function. */
static const char assert_shape_set_text[] = "pobj->u.shape_set";
static const char assert_envelope_text[] = "envelope";
static const char assert_envelope_jobj_text[] = "envelope->jobj";
static const char assert_envelopemtx_text[] = "jp->envelopemtx";
#endif

/* The buffer of normals, when each comes with its binormal and tangent. */
#define tangent_buffer (GC_PTR_CAST(ShapeVectors, normal_buffer))

/* The number of positions, and of normals, that the buffers of blended vectors hold. */
#define SHAPE_BUFFER_COUNT 2000

/* `value`, or 0 below it (no branch in the original), and the smaller of two integers. */
#define NOT_NEGATIVE(value) ((value) < 0 ? 0 : (value))
#define SMALLER(a, b) (GC_FALLS_THROUGH((a) < (b)) ? (a) : (b))
/* The same for floats, in double precision. */
#define FLOAT_NOT_NEGATIVE(value) (GC_FALLS_THROUGH(0.0 > (value)) ? 0.0 : (value))
#define FLOAT_AT_MOST_ONE(value) (GC_FALLS_THROUGH((value) < 1.0) ? (value) : 1.0)

/* The component between `from` and `to` at `place` (0 to 1). */
#define BLENDED(from, to, place) POBJ_FMADDS(place, GC_FSUBS(to, from), from)

/* The shape a weight that is a shape number with a fraction starts from, and the place of the weight between this shape
 * and the next (0 to 1). Only inlined in the original [hypothesis on the functions]. */
static inline s32 first_shape_of_weight(PTR(HSD_ShapeSet) shape_set, f32 weight)
{
    s32 whole = GC_FCTIWZ(weight);
    s32 last = shape_set->nb_shape - 1;

    return SMALLER(NOT_NEGATIVE(whole), last);
}

static inline f32 place_in_unit(f32 place)
{
    return GC_FRSP(FLOAT_AT_MOST_ONE(FLOAT_NOT_NEGATIVE(place)));
}

/* NonMatching (CodeWarrior): the same instructions, with the arguments and the counters in other registers. */
/* Draws a shape-animated polygon object: blends the positions and normals of its shapes into the buffers of the unit,
 * allocated at their first use (the normals' only for a shape set that has normals), then draws its display lists with
 * them. */
void drawShapeAnim(PTR(HSD_PObj) pobj)
{
    PTR(HSD_ShapeSet) shape_set = pobj->u.shape_set;
    UNSET(s32, with_tangents); /* the normals come with their binormals and tangents */
    s32 i;
    s32 c; /* component; the original compiler unrolled the loops on it */

    if (GC_FALLS_THROUGH(vertex_buffer_size == 0)) {
        vertex_buffer_size = SHAPE_BUFFER_COUNT;
        vertex_buffer = GC_PTR_CAST(Vec3, HSD_Alloc(SHAPE_BUFFER_COUNT * sizeof(Vec3)));
    }
    if (GC_FALLS_THROUGH(vertex_buffer_size < (u32)shape_set->nb_vertex_index))
        __assert(POBJ_FILE, 1410,
                 GC_TEXT(pobj_vertex_buffer_size_shape_set_nb, "vertex_buffer_size >= shape_set->nb_vertex_index"));
    if (GC_FALLS_THROUGH(shape_set->normal_desc != NULL) && GC_FALLS_THROUGH(normal_buffer_size == 0)) {
        normal_buffer_size = SHAPE_BUFFER_COUNT;
        normal_buffer = GC_PTR_CAST(Vec3, HSD_Alloc(SHAPE_BUFFER_COUNT * sizeof(Vec3)));
    }
    if (GC_FALLS_THROUGH(shape_set->normal_desc != NULL)) {
        if (GC_FALLS_THROUGH(shape_set->normal_desc->attr == GX_VA_NRM)) {
            if (GC_FALLS_THROUGH(normal_buffer_size < (u32)shape_set->nb_normal_index))
                __assert(POBJ_FILE, 1419,
                         GC_TEXT(pobj_normal_buffer_size_shape_set_nb,
                                 "normal_buffer_size >= shape_set->nb_normal_index"));
            with_tangents = 0;
        } else {
            if (GC_FALLS_THROUGH(normal_buffer_size < (u32)(shape_set->nb_normal_index * 3)))
                __assert(POBJ_FILE, 1422,
                         GC_TEXT(pobj_normal_buffer_size_shape_set_nb_2,
                                 "normal_buffer_size >= shape_set->nb_normal_index * 3"));
            with_tangents = 1;
        }
    }

    if (GC_FALLS_THROUGH((shape_set->flags & SHAPESET_AVERAGE) != 0)) {
        f32 weight = shape_set->blend.weight;
        s32 shape = first_shape_of_weight(shape_set, weight);
        f32 place = place_in_unit(GC_FSUBS(weight, (f32)shape));

        for (i = 0; GC_TAKEN(i < shape_set->nb_vertex_index); i++) { /* tested at the bottom only */
            GC_GUEST_LOCAL(Vec3, from);
            GC_GUEST_LOCAL(Vec3, to);

            GC_CALL(get_shape_vertex_xyz)(shape_set, shape, i, GC_ADDRESS_OF(from));
            GC_CALL(get_shape_vertex_xyz)(shape_set, SMALLER(shape + 1, shape_set->nb_shape - 1), i,
                                          GC_ADDRESS_OF(to));
            vertex_buffer[i].x = BLENDED(from.x, to.x, place);
            vertex_buffer[i].y = BLENDED(from.y, to.y, place);
            vertex_buffer[i].z = BLENDED(from.z, to.z, place);
        }
        if (GC_FALLS_THROUGH(shape_set->nb_normal_index != 0)) {
            if (GC_FALLS_THROUGH(with_tangents != 0)) {
                for (i = 0; GC_TAKEN(i < shape_set->nb_normal_index); i++) { /* tested at the bottom only */
                    GC_GUEST_LOCAL(ShapeVectors, from);
                    GC_GUEST_LOCAL(ShapeVectors, to);

                    get_shape_nbt_xyz(shape_set, shape, i, GC_ADDRESS_OF(from));
                    get_shape_nbt_xyz(shape_set, SMALLER(shape + 1, shape_set->nb_shape - 1), i, GC_ADDRESS_OF(to));
                    for (c = 0; c < 9; c++) {
                        tangent_buffer[i].v[c] = BLENDED(from.v[c], to.v[c], place);
                        UNROLLED_BY_3_PATH(c, 9);
                    }
                }
            } else {
                for (i = 0; GC_TAKEN(i < shape_set->nb_normal_index); i++) { /* tested at the bottom only */
                    GC_GUEST_LOCAL(Vec3, from);
                    GC_GUEST_LOCAL(Vec3, to);

                    get_shape_normal_xyz(shape_set, shape, i, GC_ADDRESS_OF(from));
                    get_shape_normal_xyz(shape_set, SMALLER(shape + 1, shape_set->nb_shape - 1), i,
                                         GC_ADDRESS_OF(to));
                    normal_buffer[i].x = BLENDED(from.x, to.x, place);
                    normal_buffer[i].y = BLENDED(from.y, to.y, place);
                    normal_buffer[i].z = BLENDED(from.z, to.z, place);
                }
            }
        }
    } else {
        /* Each shape after the first is a difference from it, added in proportion to its own weight (0 if below). */
        PTR(BE(f32)) weights = shape_set->blend.weights;
        s32 shape;

        for (i = 0; GC_TAKEN(i < shape_set->nb_vertex_index); i++) { /* tested at the bottom only */
            GC_CALL(get_shape_vertex_xyz)(shape_set, 0, i, vertex_buffer + i);
            for (shape = 0; GC_TAKEN(shape < shape_set->nb_shape); shape++) { /* tested at the bottom only */
                f32 weight = GC_FRSP(FLOAT_NOT_NEGATIVE((f32)weights[shape]));
                GC_GUEST_LOCAL(Vec3, difference);

                GC_CALL(get_shape_vertex_xyz)(shape_set, shape + 1, i, GC_ADDRESS_OF(difference));
                vertex_buffer[i].x = POBJ_FMADDS(difference.x, weight, vertex_buffer[i].x);
                vertex_buffer[i].y = POBJ_FMADDS(difference.y, weight, vertex_buffer[i].y);
                vertex_buffer[i].z = POBJ_FMADDS(difference.z, weight, vertex_buffer[i].z);
            }
        }
        if (GC_FALLS_THROUGH(shape_set->nb_normal_index != 0)) {
            if (GC_FALLS_THROUGH(with_tangents != 0)) {
                for (i = 0; GC_TAKEN(i < shape_set->nb_normal_index); i++) { /* tested at the bottom only */
                    get_shape_nbt_xyz(shape_set, 0, i, tangent_buffer + i);
                    for (shape = 0; GC_TAKEN(shape < shape_set->nb_shape); shape++) { /* tested at the bottom only */
                        f32 weight = GC_FRSP(FLOAT_NOT_NEGATIVE((f32)weights[shape]));
                        GC_GUEST_LOCAL(ShapeVectors, difference);

                        get_shape_nbt_xyz(shape_set, shape + 1, i, GC_ADDRESS_OF(difference));
                        for (c = 0; c < 9; c++)
                            tangent_buffer[i].v[c] = POBJ_FMADDS(weight, difference.v[c], tangent_buffer[i].v[c]);
                    }
                }
            } else {
                for (i = 0; GC_TAKEN(i < shape_set->nb_normal_index); i++) { /* tested at the bottom only */
                    get_shape_normal_xyz(shape_set, 0, i, normal_buffer + i);
                    for (shape = 0; GC_TAKEN(shape < shape_set->nb_shape); shape++) { /* tested at the bottom only */
                        f32 weight = GC_FRSP(FLOAT_NOT_NEGATIVE((f32)weights[shape]));
                        GC_GUEST_LOCAL(Vec3, difference);

                        get_shape_normal_xyz(shape_set, shape + 1, i, GC_ADDRESS_OF(difference));
                        normal_buffer[i].x = POBJ_FMADDS(difference.x, weight, normal_buffer[i].x);
                        normal_buffer[i].y = POBJ_FMADDS(difference.y, weight, normal_buffer[i].y);
                        normal_buffer[i].z = POBJ_FMADDS(difference.z, weight, normal_buffer[i].z);
                    }
                }
            }
        }
    }
    GC_GUEST_FUNCTION(interpret_shape_anim_display_list, interpretShapeAnimDisplayList)
    (pobj, vertex_buffer, normal_buffer);
}

/* Draws the display lists of a shape-animated polygon object with the blended positions and normals: the indices of the
 * lists refer to `vertices` and `normals` (three vectors for each index when the normals come with their binormals and
 * tangents), and the other attributes go to the GPU as they are in the lists. */
void interpretShapeAnimDisplayList(PTR(HSD_PObj) pobj, PTR(Vec3) vertices, PTR(Vec3) normals)
{
    PTR(BE(u8)) list; /* the command being read */
    s32 size;
    s32 done;

    done = 0;
    size = pobj->n_display * DISPLAY_LIST_BLOCK_SIZE;
    list = pobj->display;

    while (GC_TAKEN(done + GX_DRAW_COMMAND_SIZE < size)) { /* tested at the bottom only */
        u8 command = list[0];
        s32 count = (list[1] << 8) | list[2];
        s32 pos = GX_DRAW_COMMAND_SIZE; /* next byte to read, from the start of the command */
        s32 vertex;

        if (GC_TAKEN((command & GX_OPCODE_MASK) == 0))
            return;
        GXBegin(command & GX_OPCODE_MASK, command & GX_VAT_MASK, count);
        for (vertex = 0; GC_TAKEN(vertex < count); vertex++) { /* tested at the bottom only */
            s32 i;

            for (i = 0;; i++) {
                PTR(HSD_VtxDescList) desc = GC_ADDRESS_OF(pobj->verts[i]);
                u16 index; /* or the first byte of an attribute given directly */

                if (GC_TAKEN(desc->attr == GX_VA_NULL))
                    break;
                index = list[pos++];
                switch (GC_PATH_JUMP_TABLE(desc->attr, GX_VA_NBT + 1)) {
                case GX_VA_PNMTXIDX:
                case GX_VA_TEX0MTXIDX:
                case GX_VA_TEX1MTXIDX:
                case GX_VA_TEX2MTXIDX:
                case GX_VA_TEX3MTXIDX:
                case GX_VA_TEX4MTXIDX:
                case GX_VA_TEX5MTXIDX:
                case GX_VA_TEX6MTXIDX:
                case GX_VA_TEX7MTXIDX:
                    GXMatrixIndex1x8(index);
                    break;
                case GX_VA_POS: {
                    PTR(Vec3) position;

                    if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16))
                        index = (index << 8) | list[pos++];
                    position = GC_ADDRESS_OF(vertices[index]);
                    GXPosition3f32(position->x, position->y, position->z);
                    break;
                }
                case GX_VA_NRM: {
                    PTR(Vec3) normal;

                    if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16))
                        index = (index << 8) | list[pos++];
                    normal = GC_ADDRESS_OF(normals[index]);
                    GXNormal3f32(normal->x, normal->y, normal->z);
                    break;
                }
                case GX_VA_NBT: {
                    PTR(Vec3) nbt;

                    if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16))
                        index = (index << 8) | list[pos++];
                    index *= 3;
                    nbt = GC_ADDRESS_OF(normals[index]);
                    GXNormal3f32(nbt[0].x, nbt[0].y, nbt[0].z);
                    GXNormal3f32(nbt[1].x, nbt[1].y, nbt[1].z);
                    GXNormal3f32(nbt[2].x, nbt[2].y, nbt[2].z);
                    break;
                }
                case GX_VA_TEX0:
                case GX_VA_TEX1:
                case GX_VA_TEX2:
                case GX_VA_TEX3:
                case GX_VA_TEX4:
                case GX_VA_TEX5:
                case GX_VA_TEX6:
                case GX_VA_TEX7:
                    if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16))
                        GXTexCoord1x16((index << 8) | list[pos++]);
                    else
                        GXTexCoord1x8(index);
                    break;
                case GX_VA_CLR0:
                case GX_VA_CLR1:
                    if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16)) {
                        GXColor1x16((index << 8) | list[pos++]);
                    } else if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX8)) {
                        GXColor1x8(index);
                    } else {
                        switch (GC_PATH_SWITCH(desc->comp_type, color_format_path)) {
                        case GX_RGB565:
                        case GX_RGBA4:
                            GXColor1u16((index << 8) | list[pos++]);
                            break;
                        case GX_RGB8:
                        case GX_RGBA6:
                            GXColor3u8(index, list[pos], list[pos + 1]);
                            pos += 2;
                            break;
                        case GX_RGBX8:
                        case GX_RGBA8:
                            GXColor4u8(index, list[pos], list[pos + 1], list[pos + 2]);
                            pos += 3;
                            break;
                        }
                    }
                    break;
                default:
                    if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16))
                        pos++;
                    OSReport(GC_TEXT(pobj_attr_d_is_not_supported_by_sysdolphin,
                                     "attr(%d) is not supported by sysdolphin\n"),
                             desc->attr);
                    break;
                }
            }
        }
        done += pos;
        list += pos;
    }
}

#if GC_ORIGINAL_COMPILER
/* As assert_shape_set_text above. */
static const char assert_normal_attr_text[] = "shape_set->normal_desc->attr == GX_VA_NBT";
static const char assert_normal_comp_cnt_text[] = "shape_set->normal_desc->comp_cnt == GX_NRM_XYZ";
static const char panic_normal_type_text[] = "unexpected normal type.";
#endif

/* A component given as an integer, as a float: its value divided by the scale of its fraction bits. */
#define SCALED_COMPONENT(component, scale) POBJ_FDIVS((f32)(component), (f32)(scale))

/* The position, as floats, of the vertex number `vertex` of the shape `shape_id`, into `*position`. */
void get_shape_vertex_xyz(PTR(HSD_ShapeSet) shape_set, s32 shape_id, s32 vertex, PTR(Vec3) position)
{
    PTR(BE(u8)) idx_list = shape_set->vertex_idx_list[shape_id];
    PTR(BE(u8)) source;
    s32 index;

    if (GC_FALLS_THROUGH(shape_set->vertex_desc->attr_type == GX_INDEX16))
        index = (idx_list[vertex * 2] << 8) + idx_list[vertex * 2 + 1];
    else
        index = idx_list[vertex];
    if (GC_FALLS_THROUGH(shape_set->vertex_desc->comp_cnt != GX_POS_XYZ))
        __assert(POBJ_FILE, 1097,
                 GC_TEXT(pobj_shape_set_vertex_desc_comp_cnt_gx_pos, "shape_set->vertex_desc->comp_cnt == GX_POS_XYZ"));

    source = GC_PTR_CAST(BE(u8), shape_set->vertex_desc->vertex) + index * shape_set->vertex_desc->stride;
    if (GC_FALLS_THROUGH(shape_set->vertex_desc->comp_type == GX_F32)) {
        memcpy(position, source, sizeof(Vec3));
    } else {
        s32 scale = 1 << shape_set->vertex_desc->frac;

        switch (GC_PATH_SWITCH(shape_set->vertex_desc->comp_type, position_format_path)) {
        case GX_U8: {
            PTR(BE(u8)) xyz = source;

            position->x = SCALED_COMPONENT(xyz[0], scale);
            position->y = SCALED_COMPONENT(xyz[1], scale);
            position->z = SCALED_COMPONENT(xyz[2], scale);
            break;
        }
        case GX_S8: {
            PTR(BE(s8)) xyz = GC_PTR_CAST(BE(s8), source);

            position->x = SCALED_COMPONENT(xyz[0], scale);
            position->y = SCALED_COMPONENT(xyz[1], scale);
            position->z = SCALED_COMPONENT(xyz[2], scale);
            break;
        }
        case GX_U16: {
            PTR(BE(u16)) xyz = GC_PTR_CAST(BE(u16), source);

            position->x = SCALED_COMPONENT(xyz[0], scale);
            position->y = SCALED_COMPONENT(xyz[1], scale);
            position->z = SCALED_COMPONENT(xyz[2], scale);
            break;
        }
        case GX_S16: {
            PTR(BE(s16)) xyz = GC_PTR_CAST(BE(s16), source);

            position->x = SCALED_COMPONENT(xyz[0], scale);
            position->y = SCALED_COMPONENT(xyz[1], scale);
            position->z = SCALED_COMPONENT(xyz[2], scale);
            break;
        }
        default:
            HSD_Panic(POBJ_FILE, 1140, GC_TEXT(pobj_unexpected_vertex_type, "unexpected vertex type.\n"));
            break;
        }
    }
}

/* Forgets the vertex description given last to the GPU, so that the next polygon object gives its own again. */
void HSD_ClearVtxDesc(void)
{
    GXClearVtxDesc();
    previous_vertex_desc = NULL;
    previous_vertex_desc_array = NULL;
}

/* Adds the vertices and the triangles of one polygon object to the counts; nothing if one of its attributes has a
 * format it cannot have. Only inlined in the original [hypothesis on the name]. */
static inline void PObjCountVertices(PTR(HSD_PObj) pobj, s32* nb_vertices, s32* nb_triangles)
{
    PTR(HSD_VtxDescList) desc;
    PTR(BE(u8)) list;
    s32 vertex_size = 0;
    s32 component_size; /* of all the components for a colour; left as it is for an unknown colour format */
    s32 size;
    s32 pos;

    for (desc = pobj->verts; GC_TAKEN(desc->attr != GX_VA_NULL); desc++) { /* tested at the bottom only */
        switch (GC_PATH_SWITCH(desc->attr_type, attribute_type_path)) {
        case GX_INDEX8:
            vertex_size += 1;
            break;
        case GX_INDEX16:
            vertex_size += 2;
            break;
        case GX_DIRECT:
            if (GC_TAKEN(desc->attr == GX_VA_CLR0) || GC_FALLS_THROUGH(desc->attr == GX_VA_CLR1)) {
                switch (GC_PATH_SWITCH(desc->comp_type, color_format_path)) {
                case GX_RGB565:
                case GX_RGBA4:
                    component_size = 2;
                    break;
                case GX_RGB8:
                case GX_RGBA6:
                    component_size = 3;
                    break;
                case GX_RGBX8:
                case GX_RGBA8:
                    component_size = 4;
                    break;
                }
            } else {
                switch (GC_PATH_SWITCH(desc->comp_type, component_format_path)) {
                case GX_U8:
                case GX_S8:
                    component_size = 1;
                    break;
                case GX_U16:
                case GX_S16:
                    component_size = 2;
                    break;
                case GX_F32:
                    component_size = 4;
                    break;
                default:
                    return;
                }
            }
            switch (GC_PATH_SWITCH(desc->attr, direct_attribute_path)) {
            case GX_VA_PNMTXIDX:
                vertex_size += 1;
                break;
            case GX_VA_POS:
                if (GC_FALLS_THROUGH(desc->comp_cnt == GX_POS_XY))
                    vertex_size += component_size * 2;
                else
                    vertex_size += component_size * 3;
                break;
            case GX_VA_NRM:
                if (GC_FALLS_THROUGH(desc->comp_cnt == GX_NRM_XYZ))
                    vertex_size += component_size * 3;
                break;
            case GX_VA_CLR0:
            case GX_VA_CLR1:
                vertex_size += component_size;
                break;
            case GX_VA_TEX0:
            case GX_VA_TEX1:
            case GX_VA_TEX2:
            case GX_VA_TEX3:
            case GX_VA_TEX4:
            case GX_VA_TEX5:
            case GX_VA_TEX6:
            case GX_VA_TEX7:
                if (GC_FALLS_THROUGH(desc->comp_cnt == GX_TEX_S))
                    vertex_size += component_size;
                else
                    vertex_size += component_size * 2;
                break;
            default:
                return;
            }
            break;
        }
    }

    list = pobj->display;
    size = pobj->n_display * DISPLAY_LIST_BLOCK_SIZE;
    if (GC_TAKEN(list == NULL))
        return;
    for (pos = 0; GC_TAKEN(pos < size);) { /* tested at the bottom only */
        s32 primitive = list[pos++] & GX_OPCODE_MASK;

        if (GC_FALLS_THROUGH(primitive != 0)) {
            u32 count = ((u16)list[pos] << 8) + list[pos + 1];

            *nb_vertices += count;
            pos += count * vertex_size + 2;
            switch (GC_PATH_SWITCH(primitive, primitive_path)) {
            case GX_TRIANGLES:
                *nb_triangles += count / 3;
                break;
            case GX_TRIANGLESTRIP:
            case GX_TRIANGLEFAN:
                *nb_triangles += count - 2;
                break;
            case GX_QUADS:
                *nb_triangles += count / 2;
                break;
            }
        }
    }
}

/* NonMatching (CodeWarrior): the original keeps the counters in other registers. */
/* Counts the vertices and the triangles of the display lists of the polygon objects of the list, into `*nb_vertices`
 * and `*nb_triangles` (each may be null). */
void HSD_PObjCountVertices(PTR(HSD_PObj) pobj, PTR(BE(s32)) nb_vertices, PTR(BE(s32)) nb_triangles)
{
    s32 vertices = 0;
    s32 triangles = 0;

    for (; GC_TAKEN(pobj != NULL); pobj = pobj->next) /* tested at the bottom only */
        PObjCountVertices(pobj, &vertices, &triangles);
    if (GC_FALLS_THROUGH(nb_vertices != NULL))
        *nb_vertices = vertices;
    if (GC_FALLS_THROUGH(nb_triangles != NULL))
        *nb_triangles = triangles;
}

/* One more reference to a joint by an object that does not own it; the count must not come back to 0 (object.h's
 * inline function). */
static inline void HSD_JObjRefThis(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        jobj->object.ref_count_individual++;
        if (GC_FALLS_THROUGH(jobj->object.ref_count_individual == 0))
            __assert(GC_TEXT(pobj_file_object_h, "object.h"), 158,
                     GC_TEXT(pobj_hsd_obj_o_ref_count_individual_0, "HSD_OBJ(o)->ref_count_individual != 0"));
    }
}

/* Finds the joints of the influences of a skinned polygon object from its description: the joints loaded from the
 * descriptions the influences name (the references held before are released). Only inlined in the original
 * [hypothesis on the name]. */
static inline void HSD_PObjResolveEnvelopeRefs(PTR(HSD_PObj) pobj, PTR(HSD_PObjDesc) pobjdesc)
{
    PTR(HSD_EnvelopeDesc) desc;
    PTR(PTR(HSD_EnvelopeDesc)) desc_p;
    PTR(HSD_SList) list;
    PTR(HSD_Envelope) env;

    list = pobj->u.envelope_list;
    desc_p = pobjdesc->u.envelope_p;
    if (GC_TAKEN(list == NULL) || GC_FALLS_THROUGH(desc_p == NULL))
        return;
    while (GC_FALLS_THROUGH(list != NULL) && GC_TAKEN((desc = *desc_p) != NULL)) { /* tested at the bottom only */
        env = GC_PTR_CAST(HSD_Envelope, list->data);
        while (GC_FALLS_THROUGH(env != NULL) && GC_TAKEN(desc->joint != NULL)) { /* tested at the bottom only */
            HSD_JObjUnrefThis(env->jobj);
            env->jobj = GC_PTR_CAST(HSD_JObj, HSD_IDGetDataFromTable(NULL, desc->joint, NULL));
            if (GC_FALLS_THROUGH(env->jobj == NULL))
                __assert(POBJ_FILE, 719, GC_TEXT(pobj_env_jobj, "env->jobj"));
            HSD_JObjRefThis(env->jobj);
            env = env->next;
            desc++;
        }
        list = list->next;
        desc_p++;
    }
}

/* Finds the joints a polygon object refers to from its description. Only inlined in the original. */
static inline void HSD_PObjResolveRefs(PTR(HSD_PObj) pobj, PTR(HSD_PObjDesc) desc)
{
    if (GC_TAKEN(pobj == NULL) || GC_TAKEN(desc == NULL))
        return;
    switch (GC_PATH_SWITCH(pobj->flags & POBJ_TYPE_MASK, resolved_kind_path)) {
    case POBJ_ENVELOPE:
        HSD_PObjResolveEnvelopeRefs(pobj, desc);
        break;
    case POBJ_SKIN:
        HSD_JObjUnrefThis(pobj->u.jobj);
        pobj->u.jobj = NULL;
        if (GC_FALLS_THROUGH(desc->u.joint != NULL)) {
            pobj->u.jobj = GC_PTR_CAST(HSD_JObj, HSD_IDGetDataFromTable(NULL, desc->u.joint, NULL));
            if (GC_FALLS_THROUGH(pobj->u.jobj == NULL))
                __assert(POBJ_FILE, 746, GC_TEXT(pobj_pobj_u_jobj, "pobj->u.jobj"));
            HSD_JObjRefThis(pobj->u.jobj);
        }
        break;
    }
}

/* HSD_PObjResolveRefs on each polygon object of the list, with the matching link of the descriptions. */
void HSD_PObjResolveRefsAll(PTR(HSD_PObj) pobj, PTR(HSD_PObjDesc) desc)
{
    /* tested at the bottom only */
    for (; GC_FALLS_THROUGH(pobj != NULL) && GC_TAKEN(desc != NULL); pobj = pobj->next, desc = desc->next)
        HSD_PObjResolveRefs(pobj, desc);
}

/* Releases a polygon object and gives its memory back, through its class. Only inlined in the original. */
static inline void HSD_PObjRemove(PTR(HSD_PObj) pobj)
{
    if (GC_FALLS_THROUGH(pobj != NULL)) {
        pobj->parent.class_info->release(GC_PTR_CAST(HSD_Class, pobj));
        pobj->parent.class_info->destroy(GC_PTR_CAST(HSD_Class, pobj));
    }
}

/* HSD_PObjRemove on each polygon object of the list. */
void HSD_PObjRemoveAll(PTR(HSD_PObj) pobj)
{
    PTR(HSD_PObj) next;

    for (; GC_TAKEN(pobj != NULL); pobj = next) { /* tested at the bottom only */
        next = pobj->next;
        HSD_PObjRemove(pobj);
    }
}

/* Applies an animated value to a polygon object (the polygon object class's `update`): the blend weight of a shape, or
 * the only weight of a shape set that has one. Nothing for the other kinds. */
void PObjUpdateFunc(PTR(void) object, s32 type, PTR(HSD_ObjData) value)
{
    PTR(HSD_PObj) pobj = GC_PTR_CAST(HSD_PObj, object);
    PTR(HSD_ShapeSet) shape_set;

    if (GC_TAKEN(pobj == NULL))
        return;
    if (GC_TAKEN((pobj->flags & POBJ_TYPE_MASK) != POBJ_SHAPEANIM))
        return;
    shape_set = pobj->u.shape_set;
    if (GC_FALLS_THROUGH((shape_set->flags & SHAPESET_ADDITIVE) != 0))
        shape_set->blend.weights[type - HSD_A_S_W0] = value->fv;
    else
        shape_set->blend.weight = value->fv;
}

/* Starts the animation of a polygon object at `frame` if the flags name it. Only inlined in the original. */
static inline void HSD_PObjReqAnimByFlags(PTR(HSD_PObj) pobj, f32 frame, u32 flags)
{
    if (GC_TAKEN(pobj == NULL))
        return;
    if (GC_FALLS_THROUGH((flags & POBJ_ANIM) != 0))
        HSD_AObjReqAnim(pobj->aobj, frame);
}

/* HSD_PObjReqAnimByFlags on each polygon object of the list. */
void HSD_PObjReqAnimAllByFlags(PTR(HSD_PObj) pobj, f32 frame, u32 flags)
{
    PTR(HSD_PObj) link;

    if (GC_TAKEN(pobj == NULL))
        return;
    for (link = pobj; GC_TAKEN(link != NULL); link = link->next) /* tested at the bottom only */
        HSD_PObjReqAnimByFlags(link, frame, flags);
}

/* Removes the animation of a polygon object if the flags name it. Only inlined in the original. */
static inline void HSD_PObjRemoveAnimByFlags(PTR(HSD_PObj) pobj, u32 flags)
{
    if (GC_TAKEN(pobj == NULL))
        return;
    if (GC_FALLS_THROUGH((flags & POBJ_ANIM) != 0)) {
        HSD_AObjRemove(pobj->aobj);
        pobj->aobj = NULL;
    }
}

/* HSD_PObjRemoveAnimByFlags on each polygon object of the list. */
void HSD_PObjRemoveAnimAllByFlags(PTR(HSD_PObj) pobj, u32 flags)
{
    PTR(HSD_PObj) link;

    if (GC_TAKEN(pobj == NULL))
        return;
    for (link = pobj; GC_TAKEN(link != NULL); link = link->next) /* tested at the bottom only */
        HSD_PObjRemoveAnimByFlags(link, flags);
}

/* Clears the flags of `flags` in the polygon object's flags (only the low 16 bits count); nothing without one. */
void HSD_PObjClearFlags(PTR(HSD_PObj) pobj, u32 flags)
{
    if (GC_TAKEN(pobj == NULL))
        return;
    pobj->flags &= ~flags;
}

/* Sets the flags of `flags` in the polygon object's flags (only the low 16 bits count); nothing without one. */
void HSD_PObjSetFlags(PTR(HSD_PObj) pobj, u32 flags)
{
    if (GC_TAKEN(pobj == NULL))
        return;
    pobj->flags |= flags;
}
