// Geometry of lines, triangles and quadrilaterals, and work on whole joint trees (game/system/cutil.cpp): blend two
// trees into a third one, copy a tree, put it back to its description, turn its angles into quaternions, find the
// first animation under a joint.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cutil_exports.cpp, which binds the unit's data
// and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions around these, not decompiled yet. Names: HSD_...
// functions are inline functions of the library's headers, known from their assertions or their effect (names of
// doldecomp/melee, names only), of which the original keeps copies here; the others say what the function was seen to
// do [hypothesis]. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cutil.h"

// A true or false result, on one byte; the gateway does not carry a bool.
#if GC_ORIGINAL_COMPILER
typedef bool guest_bool;
#else
typedef u8 guest_bool;
#endif

#if GC_ORIGINAL_COMPILER
extern "C" {
s32 Lines_IntersectXZ(const Vec* a_start, const Vec* a_end, const Vec* b_start, const Vec* b_end, Vec* crossing,
                      s32 segments);
void Triangle_GetEdgePerpendicular(const Vec* a, const Vec* b, const Vec* c, Vec* perpendicular);
s32 Triangle_ProjectAlongY(const Vec* a, const Vec* b, const Vec* c, const Vec* point, Vec* projection);
guest_bool Quad_ContainsXZ(const Vec* point, const Vec* a, const Vec* b, const Vec* c, const Vec* d);
guest_bool Triangle_ContainsXZ(const Vec* point, const Vec* a, const Vec* b, const Vec* c);
void Triangle_GetNormal(const Vec* a, const Vec* b, const Vec* c, Vec* normal);
void JObj_BlendTree(HSD_JObj* from, HSD_JObj* to, HSD_JObj* result, f32 ratio);
void JObj_Blend(HSD_JObj* from, HSD_JObj* to, HSD_JObj* result, f32 ratio);
void JObj_CopyTree(HSD_JObj* source, HSD_JObj* copy);
void JObj_CopyTransform(HSD_JObj* source, HSD_JObj* copy);
void JObj_ResetTree(HSD_Joint* description, HSD_JObj* jobj);
static inline void HSD_JObjSetMtxDirty(HSD_JObj* jobj);
static inline void JObj_Reset(HSD_Joint* description, HSD_JObj* jobj);
void JObj_UseQuaternionTree(HSD_JObj* jobj);
static inline void HSD_JObjSetRotation(HSD_JObj* jobj, Quaternion* rotate);
static inline void HSD_JObjGetRotation(HSD_JObj* jobj, Quaternion* rotate);
static inline void Quaternion_Copy(Quaternion* copy, Quaternion* source);
static inline void Vec_Copy(Vec* copy, Vec* source);
static inline void JObj_UseQuaternion(HSD_JObj* jobj);
HSD_AObj* JObj_FindPObjAnim(HSD_JObj* jobj);
static inline HSD_DObj* HSD_DObjGetNext(HSD_DObj* dobj);
static inline HSD_PObj* HSD_DObjGetPObj(HSD_DObj* dobj);
HSD_AObj* JObj_FindMObjAnim(HSD_JObj* jobj);
static inline HSD_MObj* HSD_DObjGetMObj(HSD_DObj* dobj);
HSD_AObj* JObj_FindJObjAnim(HSD_JObj* jobj);
u32 ARAM_GetFreeSize(void);

// Functions of the HSD library, of the SDK and of the C library this unit calls.
HSD_DObj* HSD_JObjGetDObj(HSD_JObj* jobj);
HSD_TObj* HSD_MObjGetTObj(HSD_MObj* mobj);
void HSD_JObjSetMtxDirtySub(HSD_JObj* jobj);
s32 EulerToQuat(Vec* angles, Quaternion* result);
s32 QuatSlerp(Quaternion* from, Quaternion* to, f32 ratio, Quaternion* result);
void PSVECAdd(const Vec* a, const Vec* b, Vec* sum);
void PSVECSubtract(const Vec* a, const Vec* b, Vec* difference);
void PSVECScale(const Vec* vec, Vec* scaled, f32 factor);
f32 PSVECDotProduct(const Vec* a, const Vec* b);
void PSVECCrossProduct(const Vec* a, const Vec* b, Vec* product);
u32 ARAlloc(u32 size);
u32 ARFree(u32* size);
u32 ARGetSize(void);
void __assert(const char* file, s32 line, const char* expression);
}

// Constants of the unit: the first values of vectors of its functions.
extern const Vec triangle_vertical = { 0.0f, -1.0f, 0.0f };
extern const Vec quad_vertical = { 0.0f, -1.0f, 0.0f };
extern const Vec vertical_line_start = { 0.0f, 1.0f, 0.0f };
extern const Vec vertical_line_end = { 0.0f, -1.0f, 0.0f };
#endif

// Operations gcsrc.h has no name for, each with one rounding: a * c + b (fmadds), a * c - b (fmsubs), b - a * c
// (fnmsubs), the single quotient (fdivs).
#if GC_ORIGINAL_COMPILER
#define UTIL_FMADDS(a, c, b) ((a) * (c) + (b))
#define UTIL_FMSUBS(a, c, b) ((a) * (c) - (b))
#define UTIL_FNMSUBS(a, c, b) ((b) - (a) * (c))
#define UTIL_FDIVS(a, b) ((a) / (b))
#else
#define UTIL_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define UTIL_FMSUBS(a, c, b) single_fmsubs((a), (c), (b))
#define UTIL_FNMSUBS(a, c, b) single_fnmsubs((a), (c), (b))
#define UTIL_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#endif

// The original compiler inlines the functions of the joint trees into themselves and into each other, down to a depth
// of its own; deeper, the original calls them. clang has to make the same calls. INLINABLE(limit): the function has a
// copy for each depth (0: the function itself) up to `limit`, where the original calls (0: it never does).
// INLINED(function, (arguments)): a call the original inlines above that depth. IN_OWN_COPY: for a test the original
// makes only in the function itself, as it knows the answer where it inlines it. RETURN_TEST: the last condition of an
// `if` that returns, by a jump over the return in the function itself, straight to the end where it is inlined.
#if GC_ORIGINAL_COMPILER
#define INLINABLE(limit)
#define INLINED(function, arguments) function arguments
#define INLINED_VEC_COPY(copy, source) Vec_Copy(copy, source)
#define IN_OWN_COPY 1
#define RETURN_TEST(condition) (condition)
#define LOCAL_ANGLES(name) Vec name
#define READ_ANGLES(jobj, angles) HSD_JObjGetRotation(jobj, GC_PTR_CAST(Quaternion, GC_ADDRESS_OF(angles)))
#define LOCAL_VEC(name, value) Vec name = value
#else
constexpr s32 inline_depth = 0;
constexpr s32 inline_limit = 0;
#define INLINABLE(limit) template <s32 inline_depth = 0, s32 inline_limit = (limit)>
#define INLINED(function, arguments)                                                                                   \
    [&] {                                                                                                              \
        if constexpr (inline_limit == 0 || inline_depth + 1 < inline_limit)                                            \
            return function<inline_depth + 1, inline_limit> arguments;                                                 \
        else                                                                                                           \
            return GC_CALL(function<>) arguments;                                                                      \
    }()
#define INLINED_VEC_COPY(copy, source)                                                                                 \
    [&] {                                                                                                              \
        if constexpr (inline_limit == 0 || inline_depth + 1 < inline_limit)                                            \
            (copy)->CopyFrom(*(source));                                                                               \
        else                                                                                                           \
            Vec_Copy(copy, source);                                                                                    \
    }()
#define IN_OWN_COPY (inline_depth == 0)
#define RETURN_TEST(condition) (inline_depth == 0 ? GC_FALLS_THROUGH(condition) : GC_TAKEN(condition))
// The three angles of a joint, read with the function that reads a quaternion: the fourth number goes over what follows
// the vector in the original's stack, which nothing reads before it is written again. Here it has a place.
struct AnglesAndOverflow : public Vec {
    BE(f32) overflow;
};
#define LOCAL_ANGLES(name) GC_GUEST_LOCAL(AnglesAndOverflow, name)
// Reads the angles of a joint into a vector that the original has right before the quaternion it computes next, at least
// where it inlines the function: the fourth number goes over the start of that quaternion, which is computed after.
#define READ_ANGLES(jobj, angles)                                                                                      \
    [&] {                                                                                                              \
        LOCAL_ANGLES(read);                                                                                            \
        INLINED(HSD_JObjGetRotation, (jobj, GC_PTR_CAST(Quaternion, GC_ADDRESS_OF(read))));                            \
        (angles).x = read.x;                                                                                           \
        (angles).y = read.y;                                                                                           \
        (angles).z = read.z;                                                                                           \
    }()
#define LOCAL_VEC(name, value)                                                                                         \
    GC_GUEST_LOCAL(Vec, name);                                                                                         \
    name = value
#endif

// The assertions of jobj.h.
#define ASSERT_JOBJ(jobj, line)                                                                                        \
    (GC_TAKEN(jobj) ? (void)0 : __assert(GC_TEXT(cutil_file_jobj_h, "jobj.h"), line, GC_TEXT(cutil_jobj, "jobj")))
#define ASSERT_ROTATE(rotate, line)                                                                                    \
    (GC_TAKEN(rotate) ? (void)0                                                                                        \
                      : __assert(GC_TEXT(cutil_file_jobj_h, "jobj.h"), line, GC_TEXT(cutil_rotate, "rotate")))

// --- geometry -------------------------------------------------------------------------------------------------------

// Where the lines a and b cross on the ground (x and z; y is set to 0). Returns 0 when they do not: parallel lines, or,
// if `segments` is 1, a crossing outside one of the two segments. A line along z is treated apart.
s32 Lines_IntersectXZ(PTR(const Vec) a_start, PTR(const Vec) a_end, PTR(const Vec) b_start, PTR(const Vec) b_end,
                      PTR(Vec) crossing, s32 segments)
{
    s32 crosses;
    f32 a_x = GC_FSUBS(a_end->x, a_start->x);
    f32 a_z = GC_FSUBS(a_end->z, a_start->z);
    f32 b_x = GC_FSUBS(b_end->x, b_start->x);
    f32 b_z = GC_FSUBS(b_end->z, b_start->z);
    f32 between_x = GC_FSUBS(b_start->x, a_start->x);
    f32 between_z = GC_FSUBS(b_start->z, a_start->z);
    // On which side of a line each end of the other segment is.
    f32 b_start_side = UTIL_FMSUBS(a_x, between_z, GC_FMULS(a_z, between_x));
    // From the start of a line to an end of the other one.
    f32 to_x = GC_FSUBS(b_end->x, a_start->x);
    f32 to_z = GC_FSUBS(b_end->z, a_start->z);
    f32 b_end_side = UTIL_FMSUBS(a_x, to_z, GC_FMULS(a_z, to_x));
    to_x = GC_FSUBS(a_start->x, b_start->x);
    to_z = GC_FSUBS(a_start->z, b_start->z);
    f32 a_start_side = UTIL_FMSUBS(b_x, to_z, GC_FMULS(b_z, to_x));
    to_x = GC_FSUBS(a_end->x, b_start->x);
    to_z = GC_FSUBS(a_end->z, b_start->z);
    f32 a_end_side = UTIL_FMSUBS(b_x, to_z, GC_FMULS(b_z, to_x));

    if (GC_FALLS_THROUGH(segments == 1))
        crosses = GC_FALLS_THROUGH(GC_FMULS(b_start_side, b_end_side) <= 0.0f) &&
                  GC_FALLS_THROUGH(GC_FMULS(a_start_side, a_end_side) <= 0.0f);
    else
        crosses = 1;

    if (GC_FALLS_THROUGH(crosses)) {
        // In these two cases the original's machine code reads everything before it writes crossing->x (its compiler
        // moves the reads); the same here, since all the callers give a vector of its own for the result.
        if (GC_FALLS_THROUGH(a_end->x == a_start->x)) {
            crossing->x = a_start->x;
            f32 rise = GC_FMULS(GC_FSUBS(a_start->x, b_start->x),
                                UTIL_FDIVS(GC_FSUBS(b_end->z, b_start->z), GC_FSUBS(b_end->x, b_start->x)));
            crossing->z = GC_FADDS(b_start->z, rise);
        } else if (GC_FALLS_THROUGH(b_end->x == b_start->x)) {
            crossing->x = b_start->x;
            f32 rise = GC_FMULS(GC_FSUBS(b_start->x, a_start->x),
                                UTIL_FDIVS(GC_FSUBS(a_end->z, a_start->z), GC_FSUBS(a_end->x, a_start->x)));
            crossing->z = GC_FADDS(a_start->z, rise);
        } else {
            f32 a_slope = UTIL_FDIVS(a_z, a_x);
            f32 b_slope = UTIL_FDIVS(b_z, b_x);
            if (GC_FALLS_THROUGH(a_slope == b_slope))
                return 0;
            f32 x = UTIL_FDIVS(UTIL_FNMSUBS(b_slope, between_x, between_z), GC_FSUBS(a_slope, b_slope));
            f32 z = GC_FMULS(x, a_slope);
            crossing->x = GC_FADDS(x, a_start->x);
            crossing->z = GC_FADDS(z, a_start->z);
        }
        crossing->y = 0.0f;
        return 1;
    }
    return 0;
}

// The vector of the plane of the triangle that is perpendicular to its edge from c to b.
void Triangle_GetEdgePerpendicular(PTR(const Vec) a, PTR(const Vec) b, PTR(const Vec) c, PTR(Vec) perpendicular)
{
    GC_GUEST_LOCAL(Vec, edge);
    GC_GUEST_LOCAL(Vec, other_edge);
    GC_GUEST_LOCAL(Vec, normal);

    PSVECSubtract(b, c, GC_ADDRESS_OF(edge));
    PSVECSubtract(b, a, GC_ADDRESS_OF(other_edge));
    PSVECCrossProduct(GC_ADDRESS_OF(other_edge), GC_ADDRESS_OF(edge), GC_ADDRESS_OF(normal));
    PSVECCrossProduct(GC_ADDRESS_OF(edge), GC_ADDRESS_OF(normal), perpendicular);
}

// The same work as Triangle_GetNormal below, inlined; the original shows its code, not this function [hypothesis].
static inline void CrossTwoEdges(PTR(const Vec) a, PTR(const Vec) b, PTR(const Vec) c, PTR(Vec) normal)
{
    GC_GUEST_LOCAL(Vec, edge_ab);
    GC_GUEST_LOCAL(Vec, edge_bc);

    PSVECSubtract(a, b, GC_ADDRESS_OF(edge_ab));
    PSVECSubtract(b, c, GC_ADDRESS_OF(edge_bc));
    PSVECCrossProduct(GC_ADDRESS_OF(edge_bc), GC_ADDRESS_OF(edge_ab), normal);
}

// An inline function of its own in the original [hypothesis].
static inline f32 AbsoluteValue(f32 value)
{
    if (GC_FALLS_THROUGH(value < 0.0f))
        return -value;
    return value;
}

// Where the line from `start` to `end` meets the plane that holds `plane_point`. Returns 1 when that is at one of the
// two ends, 2 when it is between them, else 3. An inline function of its own in the original [hypothesis].
static inline s32 CrossLineAndPlane(PTR(const Vec) start, PTR(const Vec) end, PTR(const Vec) plane_point,
                                    PTR(const Vec) normal, PTR(Vec) crossing)
{
    GC_GUEST_LOCAL(Vec, from_plane);
    GC_GUEST_LOCAL(Vec, line);

    PSVECSubtract(start, plane_point, GC_ADDRESS_OF(from_plane));
    PSVECSubtract(end, start, GC_ADDRESS_OF(line));
    f32 line_height = PSVECDotProduct(GC_ADDRESS_OF(line), normal);
    f32 start_height = PSVECDotProduct(GC_ADDRESS_OF(from_plane), normal);
    f32 along = GC_FMULS(-1.0f, UTIL_FDIVS(start_height, line_height));
    PSVECScale(GC_ADDRESS_OF(line), crossing, along);
    PSVECAdd(crossing, start, crossing);

    if (GC_TAKEN(AbsoluteValue(along) <= 0.00001f) ||
        GC_FALLS_THROUGH(AbsoluteValue(GC_FSUBS(1.0f, along)) <= 0.00001f))
        return 1;
    if (GC_FALLS_THROUGH(along > 0.0f) && GC_FALLS_THROUGH(along < 1.0f))
        return 2;
    return 3;
}

// Where the vertical line that goes through `point`, from 1 above the origin's height to 1 under it, meets the plane of
// the triangle. Returns the same as CrossLineAndPlane.
s32 Triangle_ProjectAlongY(PTR(const Vec) a, PTR(const Vec) b, PTR(const Vec) c, PTR(const Vec) point,
                           PTR(Vec) projection)
{
    GC_GUEST_LOCAL(Vec, normal);
    CrossTwoEdges(a, b, c, GC_ADDRESS_OF(normal));

    LOCAL_VEC(start, vertical_line_start);
    start.x = point->x;
    start.z = point->z;
    LOCAL_VEC(end, vertical_line_end);
    end.x = point->x;
    end.z = point->z;
    return CrossLineAndPlane(GC_ADDRESS_OF(start), GC_ADDRESS_OF(end), a, GC_ADDRESS_OF(normal), projection);
}

// The vector between two points, at the same height. An inline function of its own in the original [hypothesis].
static inline void SubtractOnGround(PTR(const Vec) a, PTR(const Vec) b, PTR(Vec) difference)
{
    difference->x = GC_FSUBS(a->x, b->x);
    difference->z = GC_FSUBS(a->z, b->z);
    difference->y = 0.0f;
}

// Whether `point` is inside the quadrilateral, seen from above: on the same side of its four edges, or on one of them.
// The corners have to be given in one of the two possible orders.
guest_bool Quad_ContainsXZ(PTR(const Vec) point, PTR(const Vec) a, PTR(const Vec) b, PTR(const Vec) c, PTR(const Vec) d)
{
    LOCAL_VEC(vertical, quad_vertical);
    GC_GUEST_LOCAL(Vec, edge);
    GC_GUEST_LOCAL(Vec, from_point);
    GC_GUEST_LOCAL(Vec, product);

    SubtractOnGround(a, b, GC_ADDRESS_OF(edge));
    SubtractOnGround(b, point, GC_ADDRESS_OF(from_point));
    PSVECCrossProduct(GC_ADDRESS_OF(from_point), GC_ADDRESS_OF(edge), GC_ADDRESS_OF(product));
    if (GC_FALLS_THROUGH(PSVECDotProduct(GC_ADDRESS_OF(vertical), GC_ADDRESS_OF(product)) > 0.0f))
        return 0;
    SubtractOnGround(b, c, GC_ADDRESS_OF(edge));
    SubtractOnGround(c, point, GC_ADDRESS_OF(from_point));
    PSVECCrossProduct(GC_ADDRESS_OF(from_point), GC_ADDRESS_OF(edge), GC_ADDRESS_OF(product));
    if (GC_FALLS_THROUGH(PSVECDotProduct(GC_ADDRESS_OF(vertical), GC_ADDRESS_OF(product)) > 0.0f))
        return 0;
    SubtractOnGround(c, d, GC_ADDRESS_OF(edge));
    SubtractOnGround(d, point, GC_ADDRESS_OF(from_point));
    PSVECCrossProduct(GC_ADDRESS_OF(from_point), GC_ADDRESS_OF(edge), GC_ADDRESS_OF(product));
    if (GC_FALLS_THROUGH(PSVECDotProduct(GC_ADDRESS_OF(vertical), GC_ADDRESS_OF(product)) > 0.0f))
        return 0;
    SubtractOnGround(d, a, GC_ADDRESS_OF(edge));
    SubtractOnGround(a, point, GC_ADDRESS_OF(from_point));
    PSVECCrossProduct(GC_ADDRESS_OF(from_point), GC_ADDRESS_OF(edge), GC_ADDRESS_OF(product));
    return !(PSVECDotProduct(GC_ADDRESS_OF(vertical), GC_ADDRESS_OF(product)) > 0.0f);
}

// The same for a triangle.
guest_bool Triangle_ContainsXZ(PTR(const Vec) point, PTR(const Vec) a, PTR(const Vec) b, PTR(const Vec) c)
{
    LOCAL_VEC(vertical, triangle_vertical);
    GC_GUEST_LOCAL(Vec, edge);
    GC_GUEST_LOCAL(Vec, from_point);
    GC_GUEST_LOCAL(Vec, product);

    SubtractOnGround(a, b, GC_ADDRESS_OF(edge));
    SubtractOnGround(b, point, GC_ADDRESS_OF(from_point));
    PSVECCrossProduct(GC_ADDRESS_OF(from_point), GC_ADDRESS_OF(edge), GC_ADDRESS_OF(product));
    if (GC_FALLS_THROUGH(PSVECDotProduct(GC_ADDRESS_OF(vertical), GC_ADDRESS_OF(product)) > 0.0f))
        return 0;
    SubtractOnGround(b, c, GC_ADDRESS_OF(edge));
    SubtractOnGround(c, point, GC_ADDRESS_OF(from_point));
    PSVECCrossProduct(GC_ADDRESS_OF(from_point), GC_ADDRESS_OF(edge), GC_ADDRESS_OF(product));
    if (GC_FALLS_THROUGH(PSVECDotProduct(GC_ADDRESS_OF(vertical), GC_ADDRESS_OF(product)) > 0.0f))
        return 0;
    SubtractOnGround(c, a, GC_ADDRESS_OF(edge));
    SubtractOnGround(a, point, GC_ADDRESS_OF(from_point));
    PSVECCrossProduct(GC_ADDRESS_OF(from_point), GC_ADDRESS_OF(edge), GC_ADDRESS_OF(product));
    return !(PSVECDotProduct(GC_ADDRESS_OF(vertical), GC_ADDRESS_OF(product)) > 0.0f);
}

// The vector perpendicular to the plane of the triangle; its length is not 1.
void Triangle_GetNormal(PTR(const Vec) a, PTR(const Vec) b, PTR(const Vec) c, PTR(Vec) normal)
{
    GC_GUEST_LOCAL(Vec, edge_ab);
    GC_GUEST_LOCAL(Vec, edge_bc);

    PSVECSubtract(a, b, GC_ADDRESS_OF(edge_ab));
    PSVECSubtract(b, c, GC_ADDRESS_OF(edge_bc));
    PSVECCrossProduct(GC_ADDRESS_OF(edge_bc), GC_ADDRESS_OF(edge_ab), normal);
}

// --- the joint, as the library's jobj.h reads and changes it --------------------------------------------------------

#if GC_ORIGINAL_COMPILER
static inline void Vec_Copy(Vec* copy, Vec* source)
{
    copy->CopyFrom(*source);
}
#endif

INLINABLE(0) static inline void Quaternion_Copy(PTR(Quaternion) copy, PTR(Quaternion) source)
{
    copy->x = source->x;
    copy->y = source->y;
    copy->z = source->z;
    copy->w = source->w;
}

static inline bool HSD_JObjMtxIsDirty(PTR(HSD_JObj) jobj)
{
    ASSERT_JOBJ(jobj, 605);
    return GC_FALLS_THROUGH(!(jobj->flags & JOBJ_USER_DEF_MTX)) && GC_FALLS_THROUGH(jobj->flags & JOBJ_MTX_DIRTY);
}

// Has the joint's matrix computed again, with those of the joints under it.
INLINABLE(0) static inline void HSD_JObjSetMtxDirty(PTR(HSD_JObj) jobj)
{
    if (GC_TAKEN(jobj == NULL) || RETURN_TEST(HSD_JObjMtxIsDirty(jobj)))
        return;
    HSD_JObjSetMtxDirtySub(jobj);
}

static inline void HSD_JObjGetTranslation(PTR(HSD_JObj) jobj, Vec* translate)
{
    ASSERT_JOBJ(jobj, 996);
    translate->x = jobj->translate.x;
    translate->y = jobj->translate.y;
    translate->z = jobj->translate.z;
}

static inline void HSD_JObjSetTranslate(PTR(HSD_JObj) jobj, Vec* translate)
{
    ASSERT_JOBJ(jobj, 937);
    jobj->translate.CopyFrom(*translate);
    if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_MTX_NOT_FROM_SRT)))
        INLINED(HSD_JObjSetMtxDirty, (jobj));
}

static inline void HSD_JObjGetScale(PTR(HSD_JObj) jobj, Vec* scale)
{
    ASSERT_JOBJ(jobj, 849);
    scale->x = jobj->scale.x;
    scale->y = jobj->scale.y;
    scale->z = jobj->scale.z;
}

static inline void HSD_JObjSetScale(PTR(HSD_JObj) jobj, Vec* scale)
{
    ASSERT_JOBJ(jobj, 790);
    jobj->scale.CopyFrom(*scale);
    if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_MTX_NOT_FROM_SRT)))
        INLINED(HSD_JObjSetMtxDirty, (jobj));
}

INLINABLE(0) static inline void HSD_JObjSetRotation(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    ASSERT_JOBJ(jobj, 656);
    if (IN_OWN_COPY)
        ASSERT_ROTATE(rotate, 657);
    INLINED(Quaternion_Copy, (GC_ADDRESS_OF(jobj->rotate), rotate));
    if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_MTX_NOT_FROM_SRT)))
        INLINED(HSD_JObjSetMtxDirty, (jobj));
}

INLINABLE(0) static inline void HSD_JObjGetRotation(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    ASSERT_JOBJ(jobj, 733);
    ASSERT_ROTATE(rotate, 734);
    INLINED(Quaternion_Copy, (rotate, GC_ADDRESS_OF(jobj->rotate)));
}

// The same into a local quaternion, whose address the original compiler does not test (another inline function
// [hypothesis]).
static inline void HSD_JObjGetRotationToLocal(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    ASSERT_JOBJ(jobj, 733);
    INLINED(Quaternion_Copy, (rotate, GC_ADDRESS_OF(jobj->rotate)));
}

// --- two joint trees into a third one -------------------------------------------------------------------------------

// Blends two joint trees of the same shape into a third one: JObj_Blend on each joint, down to the first tree that
// ends.
INLINABLE(5) void JObj_BlendTree(PTR(HSD_JObj) from, PTR(HSD_JObj) to, PTR(HSD_JObj) result, f32 ratio)
{
    PTR(HSD_JObj) from_child;
    PTR(HSD_JObj) to_child;
    PTR(HSD_JObj) result_child;

    if (GC_TAKEN(from == NULL) || GC_TAKEN(to == NULL) || RETURN_TEST(result == NULL))
        return;
    GC_CALL(JObj_Blend)(from, to, result, ratio);
    if (GC_TAKEN(from->flags & JOBJ_INSTANCE))
        return;
    from_child = from->child;
    to_child = to->child;
    result_child = result->child;
    while (GC_TAKEN(from_child != NULL)) {
        if (GC_TAKEN(from_child == NULL) || GC_TAKEN(to_child == NULL) || GC_TAKEN(result_child == NULL))
            break;
        INLINED(JObj_BlendTree, (from_child, to_child, result_child, ratio));
        from_child = from_child->next;
        to_child = to_child->next;
        result_child = result_child->next;
    }
}

// Inline function [hypothesis]: the original compiler does not fuse its product with the sum it goes into.
static inline f32 Square(f32 value)
{
    return GC_FMULS(value, value);
}

// Gives `result` a translation, a scale and a rotation between those of two joints (ratio 0: `from`, 1: `to`). The
// rotation goes the shorter way round, and is left as a quaternion.
void JObj_Blend(PTR(HSD_JObj) from, PTR(HSD_JObj) to, PTR(HSD_JObj) result, f32 ratio)
{
    LOCAL_ANGLES(vec);
    GC_GUEST_LOCAL(Quaternion, rotation);
    GC_GUEST_LOCAL(Quaternion, from_rotation);
    GC_GUEST_LOCAL(Quaternion, to_rotation);
    f32 rest = GC_FSUBS(1.0f, ratio);

    Vec from_translation;
    Vec to_translation;
    HSD_JObjGetTranslation(from, &from_translation);
    HSD_JObjGetTranslation(to, &to_translation);
    vec.x = UTIL_FMADDS(from_translation.x, rest, GC_FMULS(to_translation.x, ratio));
    vec.y = UTIL_FMADDS(from_translation.y, rest, GC_FMULS(to_translation.y, ratio));
    vec.z = UTIL_FMADDS(from_translation.z, rest, GC_FMULS(to_translation.z, ratio));
    HSD_JObjSetTranslate(result, &vec);

    Vec from_scale;
    Vec to_scale;
    HSD_JObjGetScale(from, &from_scale);
    HSD_JObjGetScale(to, &to_scale);
    vec.x = UTIL_FMADDS(from_scale.x, rest, GC_FMULS(to_scale.x, ratio));
    vec.y = UTIL_FMADDS(from_scale.y, rest, GC_FMULS(to_scale.y, ratio));
    vec.z = UTIL_FMADDS(from_scale.z, rest, GC_FMULS(to_scale.z, ratio));
    HSD_JObjSetScale(result, &vec);

    if (GC_FALLS_THROUGH(from->flags & JOBJ_USE_QUATERNION)) {
        HSD_JObjGetRotationToLocal(from, GC_ADDRESS_OF(from_rotation));
    } else {
        INLINED(HSD_JObjGetRotation, (from, GC_PTR_CAST(Quaternion, GC_ADDRESS_OF(vec))));
        EulerToQuat(GC_ADDRESS_OF(vec), GC_ADDRESS_OF(from_rotation));
    }
    if (GC_FALLS_THROUGH(to->flags & JOBJ_USE_QUATERNION)) {
        HSD_JObjGetRotationToLocal(to, GC_ADDRESS_OF(to_rotation));
    } else {
        INLINED(HSD_JObjGetRotation, (to, GC_PTR_CAST(Quaternion, GC_ADDRESS_OF(vec))));
        EulerToQuat(GC_ADDRESS_OF(vec), GC_ADDRESS_OF(to_rotation));
    }
    // A quaternion and its opposite are the same rotation: takes the one nearer to `from_rotation`.
    f32 difference = GC_FADDS(Square(GC_FSUBS(from_rotation.x, to_rotation.x)),
                              Square(GC_FSUBS(from_rotation.y, to_rotation.y)));
    difference = GC_FADDS(Square(GC_FSUBS(from_rotation.z, to_rotation.z)), difference);
    difference = GC_FADDS(Square(GC_FSUBS(from_rotation.w, to_rotation.w)), difference);
    f32 sum = GC_FADDS(Square(GC_FADDS(from_rotation.x, to_rotation.x)),
                       Square(GC_FADDS(from_rotation.y, to_rotation.y)));
    sum = GC_FADDS(Square(GC_FADDS(from_rotation.z, to_rotation.z)), sum);
    sum = GC_FADDS(Square(GC_FADDS(from_rotation.w, to_rotation.w)), sum);
    if (GC_FALLS_THROUGH(difference > sum)) {
        to_rotation.x = -to_rotation.x;
        to_rotation.y = -to_rotation.y;
        to_rotation.z = -to_rotation.z;
        to_rotation.w = -to_rotation.w;
    }
    QuatSlerp(GC_ADDRESS_OF(from_rotation), GC_ADDRESS_OF(to_rotation), ratio, GC_ADDRESS_OF(rotation));
    INLINED(HSD_JObjSetRotation, (result, GC_ADDRESS_OF(rotation)));
    result->flags |= JOBJ_USE_QUATERNION;
}

// --- a joint tree into another --------------------------------------------------------------------------------------

// Copies a joint tree into another one of the same shape: JObj_CopyTransform on each joint, down to the first tree that
// ends.
INLINABLE(1) void JObj_CopyTree(PTR(HSD_JObj) source, PTR(HSD_JObj) copy)
{
    PTR(HSD_JObj) source_child;
    PTR(HSD_JObj) copy_child;

    if (GC_TAKEN(source == NULL) || RETURN_TEST(copy == NULL))
        return;
    GC_CALL(JObj_CopyTransform)(source, copy);
    if (GC_TAKEN(source->flags & JOBJ_INSTANCE))
        return;
    source_child = source->child;
    copy_child = copy->child;
    while (GC_FALLS_THROUGH(source_child != NULL) && GC_TAKEN(copy_child != NULL)) {
        if (GC_TAKEN(source_child == NULL) || GC_TAKEN(copy_child == NULL))
            break;
        INLINED(JObj_CopyTree, (source_child, copy_child));
        source_child = source_child->next;
        copy_child = copy_child->next;
    }
}

// Copies the translation, the scale and the rotation of a joint into another. The rotation is given as a quaternion,
// but the flag that says so is not set on the other joint: the original does not either.
void JObj_CopyTransform(PTR(HSD_JObj) source, PTR(HSD_JObj) copy)
{
    LOCAL_ANGLES(vec);
    GC_GUEST_LOCAL(Quaternion, rotation);

    HSD_JObjGetTranslation(source, &vec);
    HSD_JObjSetTranslate(copy, &vec);
    HSD_JObjGetScale(source, &vec);
    HSD_JObjSetScale(copy, &vec);
    if (GC_FALLS_THROUGH(source->flags & JOBJ_USE_QUATERNION)) {
        HSD_JObjGetRotationToLocal(source, GC_ADDRESS_OF(rotation));
    } else {
        INLINED(HSD_JObjGetRotation, (source, GC_PTR_CAST(Quaternion, GC_ADDRESS_OF(vec))));
        EulerToQuat(GC_ADDRESS_OF(vec), GC_ADDRESS_OF(rotation));
    }
    INLINED(HSD_JObjSetRotation, (copy, GC_ADDRESS_OF(rotation)));
}

// --- a joint tree back to its description ---------------------------------------------------------------------------

// Gives a joint the rotation (angles), the scale and the translation of its description.
INLINABLE(0) static inline void JObj_Reset(PTR(HSD_Joint) description, PTR(HSD_JObj) jobj)
{
    if (GC_TAKEN(jobj == NULL) || RETURN_TEST(description == NULL))
        return;
    jobj->rotate.x = description->rotation.x;
    jobj->rotate.y = description->rotation.y;
    jobj->rotate.z = description->rotation.z;
    INLINED_VEC_COPY(GC_ADDRESS_OF(jobj->scale), GC_ADDRESS_OF(description->scale));
    INLINED_VEC_COPY(GC_ADDRESS_OF(jobj->translate), GC_ADDRESS_OF(description->position));
    if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_MTX_NOT_FROM_SRT)))
        INLINED(HSD_JObjSetMtxDirty, (jobj));
    jobj->flags &= ~JOBJ_USE_QUATERNION;
}

// JObj_Reset on each joint of a tree, down to the end of the tree or of its description.
INLINABLE(3) void JObj_ResetTree(PTR(HSD_Joint) description, PTR(HSD_JObj) jobj)
{
    PTR(HSD_JObj) child;
    PTR(HSD_Joint) child_description;

    if (GC_TAKEN(jobj == NULL) || RETURN_TEST(description == NULL))
        return;
    INLINED(JObj_Reset, (description, jobj));
    if (GC_TAKEN(jobj->flags & JOBJ_INSTANCE))
        return;
    child = jobj->child;
    child_description = description->child;
    while (GC_FALLS_THROUGH(child != NULL) && GC_TAKEN(child_description != NULL)) {
        if (GC_TAKEN(child == NULL) || GC_TAKEN(child_description == NULL))
            break;
        INLINED(JObj_ResetTree, (child_description, child));
        child = child->next;
        if (GC_FALLS_THROUGH(child_description != NULL))
            child_description = child_description->next;
        else
            child_description = NULL;
    }
}

// --- angles into quaternions ----------------------------------------------------------------------------------------

// Turns the rotation of a joint that holds angles into a quaternion.
INLINABLE(0) static inline void JObj_UseQuaternion(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_USE_QUATERNION))) {
        GC_GUEST_LOCAL(Vec, angles);
        GC_GUEST_LOCAL(Quaternion, rotation);

        READ_ANGLES(jobj, angles);
        EulerToQuat(GC_ADDRESS_OF(angles), GC_ADDRESS_OF(rotation));
        INLINED(HSD_JObjSetRotation, (jobj, GC_ADDRESS_OF(rotation)));
        jobj->flags |= JOBJ_USE_QUATERNION;
    }
}

// JObj_UseQuaternion on each joint of a tree.
INLINABLE(4) void JObj_UseQuaternionTree(PTR(HSD_JObj) jobj)
{
    PTR(HSD_JObj) child;

    INLINED(JObj_UseQuaternion, (jobj));
    if (GC_TAKEN(jobj->flags & JOBJ_INSTANCE))
        return;
    child = jobj->child;
    while (GC_TAKEN(child != NULL)) {
        INLINED(JObj_UseQuaternionTree, (child));
        child = child->next;
    }
}

// --- the first animation under a joint ------------------------------------------------------------------------------

// The next object of a joint, the polygons and the material of one (inline functions of dobj.h).
INLINABLE(0) static inline PTR(HSD_DObj) HSD_DObjGetNext(PTR(HSD_DObj) dobj)
{
    return GC_FALLS_THROUGH(dobj) ? dobj->next : NULL;
}

INLINABLE(0) static inline PTR(HSD_PObj) HSD_DObjGetPObj(PTR(HSD_DObj) dobj)
{
    return GC_FALLS_THROUGH(dobj) ? dobj->pobj : NULL;
}

INLINABLE(0) static inline PTR(HSD_MObj) HSD_DObjGetMObj(PTR(HSD_DObj) dobj)
{
    return GC_FALLS_THROUGH(dobj) ? dobj->mobj : NULL;
}

// The three searches below look at the joint, then under its next sister, then go down to its first child. They return
// the first animation found, or null: of the polygons of the joints' objects,
INLINABLE(6) PTR(HSD_AObj) JObj_FindPObjAnim(PTR(HSD_JObj) jobj)
{
    PTR(HSD_AObj) animation = NULL;

    while (GC_TAKEN(jobj != NULL)) {
        for (PTR(HSD_DObj) dobj = HSD_JObjGetDObj(jobj); GC_TAKEN(dobj); dobj = INLINED(HSD_DObjGetNext, (dobj))) {
            PTR(HSD_PObj) pobj = INLINED(HSD_DObjGetPObj, (dobj));
            if (GC_FALLS_THROUGH(pobj) && GC_FALLS_THROUGH(pobj->aobj))
                return pobj->aobj;
        }
        animation = INLINED(JObj_FindPObjAnim, (jobj->next));
        if (GC_TAKEN(animation != NULL))
            break;
        jobj = jobj->child;
    }
    return animation;
}

// of their materials, or of the first texture of a material,
INLINABLE(5) PTR(HSD_AObj) JObj_FindMObjAnim(PTR(HSD_JObj) jobj)
{
    PTR(HSD_AObj) animation = NULL;

    while (GC_TAKEN(jobj != NULL)) {
        for (PTR(HSD_DObj) dobj = HSD_JObjGetDObj(jobj); GC_TAKEN(dobj); dobj = INLINED(HSD_DObjGetNext, (dobj))) {
            PTR(HSD_MObj) mobj = INLINED(HSD_DObjGetMObj, (dobj));
            if (GC_FALLS_THROUGH(mobj)) {
                if (GC_FALLS_THROUGH(mobj->aobj))
                    return mobj->aobj;
                PTR(HSD_TObj) tobj = HSD_MObjGetTObj(mobj);
                if (GC_FALLS_THROUGH(tobj) && GC_FALLS_THROUGH(tobj->aobj))
                    return tobj->aobj;
            }
        }
        animation = INLINED(JObj_FindMObjAnim, (jobj->next));
        if (GC_TAKEN(animation != NULL))
            break;
        jobj = jobj->child;
    }
    return animation;
}

// or of the joints themselves.
INLINABLE(9) PTR(HSD_AObj) JObj_FindJObjAnim(PTR(HSD_JObj) jobj)
{
    PTR(HSD_AObj) animation = NULL;

    while (GC_TAKEN(jobj != NULL)) {
        animation = GC_PTR_CAST(AnimatedJoint, jobj)->aobj;
        if (GC_TAKEN(animation != NULL))
            break;
        animation = INLINED(JObj_FindJObjAnim, (jobj->next));
        if (GC_TAKEN(animation != NULL))
            break;
        jobj = jobj->child;
    }
    return animation;
}

// --- audio memory ---------------------------------------------------------------------------------------------------

// The bytes of the audio memory after its last allocated block, known from the place given to a new one.
u32 ARAM_GetFreeSize(void)
{
    u32 block = ARAlloc(0x20);
    ARFree(NULL);
    return ARGetSize() - block;
}
