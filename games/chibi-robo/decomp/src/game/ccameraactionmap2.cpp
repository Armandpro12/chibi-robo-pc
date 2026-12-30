// The camera of a room (game/ccameraactionmap2.cpp): some of the methods of CCameraActionMap, and the unit's vectors.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through ccameraactionmap2_exports.cpp, which binds the
// unit's data and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names:
// CCameraActionMap from the game's type descriptors (RTTI); Class_Method names say what the function was seen to do
// [hypothesis], a number at their end is the place in the vtable, or the offset of the field. Written from the
// disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "ccameraactionmap2.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
s32 CCameraActionMap_ReturnEleven19(CCameraActionMap* action);
s32 CCameraActionMap_GetWord40(CCameraActionMap* action);
f32 CCameraActionMap_GetConstant20(CCameraActionMap* action);
void CCameraActionMap_ResetView(CCameraActionMap* action);
s32 CCameraActionMap_ChooseWallEnds(CCameraActionMap* action);
s32 CCameraActionMap_FindNearestPoint(CCameraActionMap* action, const Vec* position);
MapPoint* CCameraActionMap_GetNearestPoint(CCameraActionMap* action, const Vec* position);
void CCameraActionMap_SetVec48(CCameraActionMap* action, const Vec* vec);
void CCameraActionMap_SetVecD8(CCameraActionMap* action, const Vec* vec);
XObj* CGame_GetEntryBC(CGame* game, s32 index);

// Functions of the SDK this unit calls.
void PSVECSubtract(const Vec* a, const Vec* b, Vec* result);
void PSVECNormalize(const Vec* vec, Vec* result);
void PSVECCrossProduct(const Vec* a, const Vec* b, Vec* result);
f32 PSVECDistance(const Vec* a, const Vec* b);
}

extern CGame MainGame;
extern GameWork game_work;
#endif

// The single quotient (fdivs), which gcsrc.h has no name for.
#if GC_ORIGINAL_COMPILER
#define MAP_FDIVS(a, b) ((a) / (b))
#else
#define MAP_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#endif

// Declares the local CVec `name`, whose address may be given to other code: LOCAL_VEC_FROM copies the three components
// of a Vec, LOCAL_VEC_COPY is the copy constructor the original compiler adds (the components as words),
// LOCAL_PLAIN_VEC_COPY does the same for a local Vec. AS_CVEC: the original makes a CVec from the vector before it
// copies it.
#if GC_ORIGINAL_COMPILER
#define LOCAL_VEC_FROM(name, vec) CVec name(static_cast<const Vec&>(vec))
#define LOCAL_VEC_COPY(name, vec) CVec name(vec)
#define LOCAL_PLAIN_VEC_COPY(name, vec) Vec name = vec
#define AS_CVEC(vec) CVec(static_cast<const Vec&>(vec))
#else
#define LOCAL_VEC_FROM(name, vec)                                                                                      \
    GC_GUEST_LOCAL(CVec, name);                                                                                        \
    name.gc_construct_CVec_from_vec(vec)
#define LOCAL_VEC_COPY(name, vec)                                                                                      \
    GC_GUEST_LOCAL(CVec, name);                                                                                        \
    static_cast<Vec&>(name) = (vec);                                                                                   \
    GC_CONSTRUCT(CVec, name)
#define LOCAL_PLAIN_VEC_COPY(name, vec)                                                                                \
    GC_GUEST_LOCAL(Vec, name);                                                                                         \
    name = (vec)
#define AS_CVEC(vec) (vec)
#endif

#define NO_POINT (-1)

// --- values ---------------------------------------------------------------------------------------------------------

s32 CCameraActionMap_ReturnEleven19(PTR(CCameraActionMap) action)
{
    return 11;
}

s32 CCameraActionMap_GetWord40(PTR(CCameraActionMap) action)
{
    return action->word_40;
}

f32 CCameraActionMap_GetConstant20(PTR(CCameraActionMap) action)
{
    return 6.0f;
}

// --- view -----------------------------------------------------------------------------------------------------------

static inline f32 DistanceAtHeight(f32 x, f32 y, f32 z, PTR(const Vec) from)
{
    GC_GUEST_LOCAL(CVec, vec);
    GC_CONSTRUCT(CVec, vec);
    vec.Set(x, y, z);
    return PSVECDistance(GC_ADDRESS_OF(vec), from);
}

// Every copy of the view goes back to the action's own vectors. The original measures a second distance and does not
// use it.
void CCameraActionMap_ResetView(PTR(CCameraActionMap) action)
{
    action->vec_f88.CopyFrom(action->vec_a);
    action->vec_fa8.CopyFrom(action->vec_a);
    action->vec_f98.CopyFrom(action->vec_c);
    action->vec_fb8.CopyFrom(action->vec_c);
    action->vec_f78.CopyFrom(action->vec_a);
    action->vec_f68.CopyFrom(action->vec_f78);
    action->word_f28 = 0;
    action->distance = DistanceAtHeight(action->vec_f68.x, action->vec_b.y, action->vec_f68.z,
                                        GC_ADDRESS_OF(action->vec_b));
    DistanceAtHeight(action->vec_f68.x, action->vec_70.y, action->vec_f68.z, GC_ADDRESS_OF(action->vec_70));
}

// The two ends of the side of the wall the camera is behind of, on the ground, in the order that goes with the side of
// it the player's object is on [hypothesis]. Returns 0 when there is no wall, else 1.
s32 CCameraActionMap_ChooseWallEnds(PTR(CCameraActionMap) action)
{
    if (GC_FALLS_THROUGH(action->wall != NULL)) {
        s32 box_index = action->wall->box;
        s32 corner = action->wall->corner;
        LOCAL_VEC_FROM(normal, action->wall->normal);
        PTR(WallBox) box = game_work.wall_boxes + box_index;
        LOCAL_VEC_COPY(direction, MainGame.object_bc->group1_object_vec);
        direction.y = 0.0f;
        LOCAL_PLAIN_VEC_COPY(camera, action->vec_a);
        camera.y = 0.0f;
        PSVECSubtract(GC_ADDRESS_OF(direction), GC_ADDRESS_OF(camera), GC_ADDRESS_OF(direction));
        PSVECNormalize(GC_ADDRESS_OF(direction), GC_ADDRESS_OF(direction));
        PSVECCrossProduct(GC_ADDRESS_OF(normal), GC_ADDRESS_OF(direction), GC_ADDRESS_OF(normal));
        CVec side = normal;

        PTR(BE(s32)) corner_xz = GC_ADDRESS_OF(box->corners[0]); // two numbers for each corner
        corner_xz += corner;
        corner_xz += corner;
        f32 first_x = MAP_FDIVS((f32)corner_xz[0], 100.0f);
        f32 first_z = MAP_FDIVS((f32)corner_xz[1], 100.0f);
        if (GC_FALLS_THROUGH(corner == 3))
            corner_xz = GC_ADDRESS_OF(box->corners[0]);
        else
            corner_xz += 2;
        f32 second_x = MAP_FDIVS((f32)corner_xz[0], 100.0f);
        f32 second_z = MAP_FDIVS((f32)corner_xz[1], 100.0f);

        if (GC_FALLS_THROUGH(side.y > 0.0f)) {
            action->wall_ends[0].Set(first_x, 0.0f, first_z);
            action->wall_ends[1].Set(second_x, 0.0f, second_z);
            action->wall_way = 1;
        }
        if (GC_FALLS_THROUGH(side.y < 0.0f)) {
            action->wall_ends[0].Set(second_x, 0.0f, second_z);
            action->wall_ends[1].Set(first_x, 0.0f, first_z);
            action->wall_way = -1;
        }
        return 1;
    }
    return 0;
}

// --- points ---------------------------------------------------------------------------------------------------------

// The number of the point nearest to `position`, at less than 10000. -1: none, or less than two points to choose from.
s32 CCameraActionMap_FindNearestPoint(PTR(CCameraActionMap) action, PTR(const Vec) position)
{
    if (GC_FALLS_THROUGH(action->point_count > 1)) {
        s32 nearest = NO_POINT;
        f32 nearest_distance = 10000.0f;
        LOCAL_VEC_FROM(from, *position);
        for (s32 i = 0; GC_TAKEN(i < action->point_count); i++) {
            f32 distance = PSVECDistance(GC_ADDRESS_OF(from), GC_ADDRESS_OF(action->points[i].position));
            if (GC_FALLS_THROUGH(distance < nearest_distance)) {
                nearest_distance = distance;
                nearest = i;
            }
        }
        return nearest;
    }
    return NO_POINT;
}

// The same point's address, or NULL.
PTR(MapPoint) CCameraActionMap_GetNearestPoint(PTR(CCameraActionMap) action, PTR(const Vec) position)
{
    s32 nearest = CCameraActionMap_FindNearestPoint(action, position);
    if (GC_FALLS_THROUGH(nearest == NO_POINT))
        return NULL;
    return GC_ADDRESS_OF(action->points[nearest]);
}

// --- vectors, objects -----------------------------------------------------------------------------------------------

void CCameraActionMap_SetVec48(PTR(CCameraActionMap) action, PTR(const Vec) vec)
{
    action->vec_48.CopyFrom(AS_CVEC(*vec));
}

void CCameraActionMap_SetVecD8(PTR(CCameraActionMap) action, PTR(const Vec) vec)
{
    action->vec_d8.CopyFrom(AS_CVEC(*vec));
}

PTR(XObj) CGame_GetEntryBC(PTR(CGame) game, s32 index)
{
    return GC_PTR_CAST(XObj, GC_PTR_CAST(BE(u8), game->object_bc) + index * game->object_bc_stride);
}

// --- the unit's vectors ---------------------------------------------------------------------------------------------

// Constructed when the program starts, and registered to be destroyed when it ends: under the original compiler, by the
// function it makes for the unit's global objects (__sinit_ccameraactionmap2_cpp).
#if GC_ORIGINAL_COMPILER
CVec map2_vector_a;
CVec map2_vector_b;
CVec map2_vector_c;
CVec map2_vector_d;
CVec map2_vector_e;
CVec map2_vector_f;
CVec map2_vector_g;
#else
static void construct_vector(RegisteredVec& entry)
{
    GC_CONSTRUCT(CVec, entry.vector);
    register_global_object(GC_ADDRESS_OF(entry.vector), destroy_vector.address(), GC_ADDRESS_OF(entry.link));
}

static void construct_vectors()
{
    construct_vector(map2_vectors.vector_a);
    construct_vector(map2_vectors.vector_b);
    construct_vector(map2_vectors.vector_c);
    construct_vector(map2_vectors.vector_d);
    construct_vector(map2_vectors.vector_e);
    construct_vector(map2_vectors.vector_f);
    construct_vector(map2_vectors.vector_g);
}
#endif
