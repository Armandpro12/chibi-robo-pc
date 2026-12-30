/* HSD joint drawing (sysdolphin/baselib/displayfunc.c): so far, the matrix of the joints that face the viewer around
 * their vertical axis, the matrix that places any joint in the space of the view, and the lists of the translucent
 * joints: their pool, their sort by depth, their end and their settings.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * displayfunc_exports.cpp, which binds the data to guest memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. The names of HSD_ZListInitAllocData,
 * mkHBillBoardMtx, HSD_JObjMakePositionMtx, zlist_sort, _HSD_ZListSort and _HSD_ZListClear are from the project's
 * symbol supplement (games/chibi-robo/symbols/supplement.tsv) [hypothesis]. HSD_ZListSetSortModes is named by its
 * effect and the two mkBillBoardMtxType functions by their type [hypothesis]; mkBillBoardMtx is from the supplement
 * too; HSD_JObjSetSPtclCallback is from TeamOrre/xd-decomp's symbols (CC0 1.0) and doldecomp/melee's sysdolphin (names
 * only, project rules) [hypothesis]. The code was written from the disassembly of both versions (identical in US and
 * PAL, the addresses aside). */

#ifdef __MWERKS__
/* As the other HSD C units (see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "displayfunc.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the pool of the lists' entries, the lists (all the entries, those with
 * alpha-tested edges, the translucent ones) with the length of the last two, and the settings. */
extern HSD_ObjAllocData zlist_alloc_data;
extern void* sptcl_callback;
extern s32 zsort_listing;
extern s32 zsort_sorting;
extern HSD_ZList* zlist_top;
extern HSD_ZList* zlist_texedge;
extern s32 zlist_texedge_count;
extern HSD_ZList* zlist_xlu;
extern s32 zlist_xlu_count;

/* Where the next entry of each list goes, with their initial values. */
HSD_ZList** zlist_top_tail = &zlist_top;
HSD_ZList** zlist_texedge_tail = &zlist_texedge;
HSD_ZList** zlist_xlu_tail = &zlist_xlu;

/* The axis of the view's depth. */
static const Vec3 billboard_view_axis = { 0.0f, 0.0f, 1.0f };

/* Functions of other units and libraries this unit calls. */
void PSMTXCopy(Mtx34* source, Mtx34* result);
void PSMTXConcat(Mtx34* a, Mtx34* b, Mtx34* result);
void PSVECScale(Vec3* source, Vec3* result, f32 scale);
f32 PSVECMag(Vec3* v);
void PSVECCrossProduct(Vec3* a, Vec3* b, Vec3* result);
void HSD_MtxFree(Mtx34* mtx);
void HSD_ObjFree(HSD_ObjAllocData* data, void* object);
void HSD_ObjAllocInit(HSD_ObjAllocData* data, u32 size, u32 alignment);
void HSD_Panic(const char* file, s32 line, const char* message);

/* The matrices of the other types of billboard, with the parameters of mkHBillBoardMtx (this unit, not decompiled
 * yet). */
void mkBillBoardMtxType1(HSD_JObj* jobj, Mtx34* mtx, Mtx34* result);
void mkBillBoardMtx(HSD_JObj* jobj, Mtx34* mtx, Mtx34* result);
void mkBillBoardMtxType4(HSD_JObj* jobj, Mtx34* mtx, Mtx34* result);

/* The place in an entry of the link `field` of one of the lists. */
#define ZLIST_LINK_OFFSET(field) ((s32) & ((HSD_ZList*)0)->field)
/* Marks the branches of the walk to the middle of a list, which the original unrolls by 8 (clang companion). */
#define LIST_MIDDLE_PATH(half) ((void)0)
#endif

/* The link of the entry `entry` at the place `link_offset` (ZLIST_LINK_OFFSET). */
#define ZLIST_LINK(entry, link_offset)                                                                                 \
    (*GC_PTR_CAST(PTR(HSD_ZList), GC_PTR_CAST(BE(u8), entry) + (link_offset)))

/* The offset that keeps a division away from zero, also the length under which an axis counts as null. */
#define BILLBOARD_FLT_EPSILON 1.1920929e-07f

/* Prepares the pool of the lists' entries. */
void HSD_ZListInitAllocData(void)
{
    HSD_ObjAllocInit(GC_ADDRESS_OF(zlist_alloc_data), sizeof(HSD_ZList), 4);
}

/* The column `column` of a matrix: the image of an axis, or the translation. Only inlined in the original. */
static inline void get_column(PTR(Mtx34) m, s32 column, PTR(Vec3) result)
{
    result->x = m->rows[0][column];
    result->y = m->rows[1][column];
    result->z = m->rows[2][column];
}

/* sqrt of a float, as mtx.c computes it (see its SquareRoot): x itself when it is not above zero. */
static inline f32 SquareRoot(f32 x)
{
    volatile f32 root;
    f64 estimate;

    if (GC_FALLS_THROUGH(x > 0.0f)) {
        estimate = MTX_FRSQRTE(x);
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        root = GC_FRSP(GC_FMUL(x, estimate));
        return root;
    }
    return x;
}

/* The length of the column `column` of a matrix: its scale along that axis. */
#define COLUMN_LENGTH(m, column)                                                                                       \
    SquareRoot(GC_FADDS(GC_FMULS((m)->rows[2][column], (m)->rows[2][column]),                                          \
                        GC_FADDS(GC_FMULS((m)->rows[1][column], (m)->rows[1][column]),                                 \
                                 GC_FMULS((m)->rows[0][column], (m)->rows[0][column]))))

/* `number` divided by the length of `v`, which may be null. */
#define OVER_LENGTH(number, v) MTX_FDIVS(number, GC_FADDS(BILLBOARD_FLT_EPSILON, PSVECMag(GC_ADDRESS_OF(v))))

/* The matrix `*result` of a joint that turns around its own y axis to face the viewer, from its matrix `*mtx` in the
 * space of the view: the y axis, the position and the length of the other two axes are kept. The z axis is turned to
 * the eye or along the view's (JOBJ_BILLBOARD_FACES_EYE). A plain copy when the y axis itself points that way. */
void mkHBillBoardMtx(PTR(HSD_JObj) jobj, PTR(Mtx34) mtx, PTR(Mtx34) result)
{
    GC_GUEST_LOCAL(Vec3, position);
    GC_GUEST_LOCAL(Vec3, x_axis);
    GC_GUEST_LOCAL(Vec3, y_axis);
    GC_GUEST_LOCAL(Vec3, z_axis);
    GC_GUEST_LOCAL(Vec3, unit_y);
    f32 scale_x;
    f32 scale_z;
    f32 length;

    get_column(mtx, 3, GC_ADDRESS_OF(position));
    get_column(mtx, 1, GC_ADDRESS_OF(y_axis));
    PSVECScale(GC_ADDRESS_OF(y_axis), GC_ADDRESS_OF(unit_y), OVER_LENGTH(1.0f, y_axis));
    scale_x = COLUMN_LENGTH(mtx, 0);
    scale_z = COLUMN_LENGTH(mtx, 2);

    if (GC_FALLS_THROUGH((jobj->flags & JOBJ_BILLBOARD_FACES_EYE) != 0)) {
        PSVECScale(GC_ADDRESS_OF(position), GC_ADDRESS_OF(z_axis), OVER_LENGTH(-1.0f, position));
        PSVECCrossProduct(GC_ADDRESS_OF(unit_y), GC_ADDRESS_OF(z_axis), GC_ADDRESS_OF(x_axis));
    } else {
        GC_GUEST_LOCAL(Vec3, view_axis);

        view_axis = billboard_view_axis;
        PSVECCrossProduct(GC_ADDRESS_OF(unit_y), GC_ADDRESS_OF(view_axis), GC_ADDRESS_OF(x_axis));
    }

    length = PSVECMag(GC_ADDRESS_OF(x_axis));
    if (!GC_TAKEN(length < BILLBOARD_FLT_EPSILON)) {
        scale_x = MTX_FDIVS(scale_x, length);
        PSVECCrossProduct(GC_ADDRESS_OF(x_axis), GC_ADDRESS_OF(unit_y), GC_ADDRESS_OF(z_axis));
        scale_z = OVER_LENGTH(scale_z, z_axis);
        result->rows[0][0] = GC_FMULS(scale_x, x_axis.x);
        result->rows[1][0] = GC_FMULS(scale_x, x_axis.y);
        result->rows[2][0] = GC_FMULS(scale_x, x_axis.z);
        result->rows[0][1] = y_axis.x;
        result->rows[1][1] = y_axis.y;
        result->rows[2][1] = y_axis.z;
        result->rows[0][2] = GC_FMULS(scale_z, z_axis.x);
        result->rows[1][2] = GC_FMULS(scale_z, z_axis.y);
        result->rows[2][2] = GC_FMULS(scale_z, z_axis.z);
        result->rows[0][3] = position.x;
        result->rows[1][3] = position.y;
        result->rows[2][3] = position.z;
    } else {
        PSMTXCopy(mtx, result);
    }
}

/* The matrix `*pmtx` that places a joint in the space of the view (the joint class's `make_pmtx`): the view's `*vmtx`
 * times the joint's own, turned to the viewer if the joint is a billboard. */
void HSD_JObjMakePositionMtx(PTR(HSD_JObj) jobj, PTR(Mtx34) vmtx, PTR(Mtx34) pmtx)
{
    if (GC_FALLS_THROUGH((jobj->flags & JOBJ_BILLBOARD_MASK) != 0)) {
        GC_GUEST_LOCAL(Mtx34, mtx);

        PSMTXConcat(vmtx, GC_ADDRESS_OF(jobj->mtx), GC_ADDRESS_OF(mtx));
        switch (GC_PATH_SWITCH(jobj->flags & JOBJ_BILLBOARD_MASK, billboard_type_path)) {
        case JOBJ_BILLBOARD_TYPE1:
            mkBillBoardMtxType1(jobj, GC_ADDRESS_OF(mtx), pmtx);
            break;
        case JOBJ_BILLBOARD_VERTICAL_AXIS:
            GC_CALL(mkHBillBoardMtx)(jobj, GC_ADDRESS_OF(mtx), pmtx);
            break;
        case JOBJ_BILLBOARD_TYPE3:
            mkBillBoardMtx(jobj, GC_ADDRESS_OF(mtx), pmtx);
            break;
        case JOBJ_BILLBOARD_TYPE4:
            mkBillBoardMtxType4(jobj, GC_ADDRESS_OF(mtx), pmtx);
            break;
        default:
            HSD_Panic(GC_TEXT(displayfunc_file_displayfunc_c, "displayfunc.c"), 368,
                      GC_TEXT(displayfunc_unkown_type_of_billboard, "unkown type of billboard.\n"));
            break;
        }
    } else {
        PSMTXConcat(vmtx, GC_ADDRESS_OF(jobj->mtx), pmtx);
    }
}

/* Sorts the `count` entries of a list linked at the place `link_offset`, by increasing depth number: each half is
 * sorted, then the two are merged. Returns the new first entry. */
PTR(HSD_ZList) zlist_sort(PTR(HSD_ZList) list, s32 count, s32 link_offset)
{
    PTR(HSD_ZList) first;
    PTR(HSD_ZList) second;
    PTR(HSD_ZList)* link;
    s32 half;
    s32 rest;
    s32 i;

    if (GC_FALLS_THROUGH(count <= 1)) {
        if (GC_FALLS_THROUGH(list != NULL))
            ZLIST_LINK(list, link_offset) = NULL;
        return list;
    }

    half = count / 2;
    rest = count - half;
    second = list;
    for (i = 0; i < half; i++)
        second = ZLIST_LINK(second, link_offset);
    LIST_MIDDLE_PATH(half);
    first = GC_CALL(zlist_sort)(list, half, link_offset);
    second = GC_CALL(zlist_sort)(second, rest, link_offset);

    list = NULL;
    link = &list;
    while (GC_FALLS_THROUGH(first != NULL) && GC_TAKEN(second != NULL)) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(first->pmtx.rows[2][3] <= second->pmtx.rows[2][3])) {
            *link = first;
            first = ZLIST_LINK(first, link_offset);
        } else {
            *link = second;
            second = ZLIST_LINK(second, link_offset);
        }
        link = &ZLIST_LINK(*link, link_offset);
    }
    if (GC_FALLS_THROUGH(first != NULL))
        *link = first;
    else if (GC_FALLS_THROUGH(second != NULL))
        *link = second;
    return list;
}

/* Sorts by depth the entries with alpha-tested edges, then the translucent ones, if the setting asks for it. */
void _HSD_ZListSort(void)
{
    if (GC_FALLS_THROUGH(zsort_sorting != 0)) {
        zlist_texedge = GC_CALL(zlist_sort)(zlist_texedge, zlist_texedge_count, ZLIST_LINK_OFFSET(next_texedge));
        zlist_xlu = GC_CALL(zlist_sort)(zlist_xlu, zlist_xlu_count, ZLIST_LINK_OFFSET(next_xlu));
    }
}

/* Gives back every entry with the matrix it owns, and empties the three lists. */
void _HSD_ZListClear(void)
{
    PTR(HSD_ZList) entry;
    PTR(HSD_ZList) next;

    for (entry = zlist_top; GC_TAKEN(entry != NULL); entry = next) { /* tested at the bottom only */
        next = entry->next;
        if (GC_FALLS_THROUGH(entry->vmtx != NULL))
            HSD_MtxFree(entry->vmtx);
        HSD_ObjFree(GC_ADDRESS_OF(zlist_alloc_data), entry);
    }
    zlist_top = NULL;
    zlist_top_tail = GC_ADDRESS_OF(zlist_top);
    zlist_texedge = NULL;
    zlist_texedge_tail = GC_ADDRESS_OF(zlist_texedge);
    zlist_texedge_count = 0;
    zlist_xlu = NULL;
    zlist_xlu_tail = GC_ADDRESS_OF(zlist_xlu);
    zlist_xlu_count = 0;
}

/* Chooses how the translucent objects are sorted by depth: whether they are put in a list, and whether that list is
 * sorted [hypothesis on the two meanings: from the functions that read them]. */
void HSD_ZListSetSortModes(s32 listing, s32 sorting)
{
    zsort_listing = listing;
    zsort_sorting = sorting;
}

/* Sets the function that draws the particles of a joint [hypothesis on its role: from its name; not called here]. */
void HSD_JObjSetSPtclCallback(PTR(void) callback)
{
    sptcl_callback = callback;
}
