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
void CCameraActionMap_SetAnglesFromTarget(CCameraActionMap* action);
s32 CCameraActionMap_FindArea(CCameraActionMap* action);
s32 FindBoxHits(CCameraActionMap* action, const Vec* from, const Vec* to, WallHit* hits, s32 followed);
void CCameraActionMap_ResetView(CCameraActionMap* action);
s32 CCameraActionMap_ChooseWallEnds(CCameraActionMap* action);
s32 CCameraActionMap_FindNearestPoint(CCameraActionMap* action, const Vec* position);
MapPoint* CCameraActionMap_GetNearestPoint(CCameraActionMap* action, const Vec* position);
void CCameraActionMap_SetVec48(CCameraActionMap* action, const Vec* vec);
void CCameraActionMap_SetVecD8(CCameraActionMap* action, const Vec* vec);
XObj* CGame_GetEntryBC(CGame* game, s32 index);

// Functions of other units.
s32 CamInfoSet_FindFlaggedArea(CamInfoSet* set, const Vec* point);
s32 Lines_IntersectXZ(const Vec* a_start, const Vec* a_end, const Vec* b_start, const Vec* b_end, Vec* crossing,
                      s32 segments);

// Functions of the C library and of the SDK this unit calls.
void* memset(void* destination, int value, u32 size);
f64 atan2(f64 y, f64 x);
void PSVECSubtract(const Vec* a, const Vec* b, Vec* result);
void PSVECNormalize(const Vec* vec, Vec* result);
void PSVECCrossProduct(const Vec* a, const Vec* b, Vec* result);
f32 PSVECDistance(const Vec* a, const Vec* b);
}

extern CGame MainGame;
extern GameWork game_work;
extern int __float_nan[]; // the C library's NaN

#define C_LIBRARY_NAN (*(f32*)__float_nan)
#define FLOAT_WORD(x) (*(s32*)&(x)) // the word that holds a float in memory
// A local vector that points down, from a template of the program's data.
#define DOWN_VECTOR(name) Vec name = {0.0f, -1.0f, 0.0f}
#endif

// Operations gcsrc.h has no name for: the single quotient (fdivs), a * c + b with one rounding (fmadds), b - a * c in
// double precision with one rounding (fnmsub), the estimate of 1 / sqrt(x) (frsqrte).
#if GC_ORIGINAL_COMPILER
#define MAP_FDIVS(a, b) ((a) / (b))
#define MAP_FMADDS(a, c, b) ((a) * (c) + (b))
#define MAP_FNMSUB(a, c, b) ((b) - (a) * (c))
#define MAP_FRSQRTE(x) __frsqrte(x)
#else
#define MAP_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define MAP_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define MAP_FNMSUB(a, c, b) ::gc::fp::fnmsub((a), (c), (b))
#define MAP_FRSQRTE(x) ::gc::fp::frsqrte(x)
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
#define HALF_PI 1.5707963705062866f
#define BOX_CORNER_COUNT 4

// The state of the game seen as the set of the camera's areas (caminfo.h): the same object.
#define CAMERA_AREAS GC_PTR_CAST(CamInfoSet, GC_ADDRESS_OF(game_work))

// --- inline functions of the headers --------------------------------------------------------------------------------

// The class of a float, as the C library's fpclassify numbers it: 1 for a NaN, 2 infinite, 3 zero, 4 normal, 5
// subnormal.
static inline s32 class_of_float(f32 x)
{
    switch (GC_PATH_SWITCH(FLOAT_WORD(x) & 0x7F800000, exponent_path)) {
    case 0x7F800000:
        if (GC_FALLS_THROUGH((FLOAT_WORD(x) & 0x007FFFFF) != 0))
            return 1;
        else
            return 2;
    case 0:
        if (GC_FALLS_THROUGH((FLOAT_WORD(x) & 0x007FFFFF) != 0))
            return 5;
        else
            return 3;
    }
    return 4;
}

// sqrt of a float as the C library's header computes it (see system/ccamera.cpp): three Newton steps from the estimate
// of 1 / sqrt(x), then x times the result.
static inline f32 square_root(f32 x)
{
    if (GC_FALLS_THROUGH(x > 0.0f)) {
        f64 estimate = MAP_FRSQRTE(x);

        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MAP_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MAP_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MAP_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        return GC_FRSP(GC_FMUL(x, estimate));
    } else if (GC_FALLS_THROUGH(x < 0.0)) {
        return C_LIBRARY_NAN;
    } else if (GC_FALLS_THROUGH(class_of_float(x) == 1)) {
        return C_LIBRARY_NAN;
    }
    return x;
}

static inline f32 FromHundredths(s32 value)
{
    return MAP_FDIVS((f32)value, 100.0f);
}

// Reads one area, as the class of the same name in caminfo.cpp: an object is made for each value read, then destroyed.
class CamAreaInfo {
public:
#if GC_ORIGINAL_COMPILER
    GAME_DESTRUCTOR(CamAreaInfo)
#else
    // The original's destructor tests the object's address, which is never zero.
    ~CamAreaInfo() { (void)GC_FALLS_THROUGH(true); }
#endif
    CamAreaInfo(PTR(CamAreaRecord) area_record) : record(area_record) {}

    bool IsNotFollowed() { return !(record->flags & CAM_AREA_FOLLOWED); }
    bool HasOwnDistance() { return record->kind == CAM_AREA_OWN_DISTANCE; }
    f32 GetTop() { return FromHundredths(record->top); }
    f32 GetBottom() { return FromHundredths(record->bottom); }

private:
    PTR(CamAreaRecord) record;
};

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

// --- angles ---------------------------------------------------------------------------------------------------------

// The action's third vector takes the angles of the line from its first vector to its second one: around the x axis,
// then around the y axis.
void CCameraActionMap_SetAnglesFromTarget(PTR(CCameraActionMap) action)
{
    f32 dx = GC_FSUBS(action->vec_b.x, action->vec_a.x);
    f32 dy = GC_FSUBS(action->vec_b.y, action->vec_a.y);
    f32 dz = GC_FSUBS(action->vec_b.z, action->vec_a.z);
    f32 on_ground = square_root(MAP_FMADDS(dx, dx, GC_FMULS(dz, dz)));
    f32 height = square_root(GC_FMULS(dy, dy));
    f32 from_vertical = GC_FRSP(atan2(on_ground, height));

    GC_GUEST_LOCAL(Vec, angles);
    if (GC_FALLS_THROUGH(dy < 0.0f))
        angles.x = GC_FSUBS(HALF_PI, from_vertical);
    else
        angles.x = GC_FSUBS(from_vertical, HALF_PI);
    angles.y = GC_FRSP(atan2(GC_FSUBS(action->vec_b.x, action->vec_a.x), GC_FSUBS(action->vec_b.z, action->vec_a.z)));
    angles.z = 0.0f;
    GC_VIRTUAL_CALL(action, SetVecCFrom)(GC_ADDRESS_OF(angles));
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

// --- areas ----------------------------------------------------------------------------------------------------------

static inline PTR(CamAreaRecord) GetFollowedArea(s32 number)
{
    return CAMERA_AREAS->followed_areas + number;
}

// The area a point is in, but for those with a distance of their own. The original reads the record before the first
// one when the point is in no area.
static inline s32 FindUsualArea(PTR(const Vec) point)
{
    s32 area = CamInfoSet_FindFlaggedArea(CAMERA_AREAS, point);
    bool own_distance = CamAreaInfo(GetFollowedArea(area)).HasOwnDistance();
    if (GC_FALLS_THROUGH(own_distance))
        area = NO_AREA;
    return area;
}

// Finds the walls between the camera, at the object's height, and the object it follows, then the area the camera is
// in: the camera's, else the object's, else the one of the first wall.
s32 CCameraActionMap_FindArea(PTR(CCameraActionMap) action)
{
    LOCAL_VEC_COPY(object, action->followed_object->group1_object_vec);
    LOCAL_VEC_COPY(camera, action->vec_a);
    camera.y = object.y;
    action->hit_count = GC_CALL(FindBoxHits)(action, GC_ADDRESS_OF(camera), GC_ADDRESS_OF(object),
                                             GC_ADDRESS_OF(action->hits[0]), 1);

    LOCAL_PLAIN_VEC_COPY(camera_point, camera);
    s32 camera_area = FindUsualArea(GC_ADDRESS_OF(camera_point));
    LOCAL_PLAIN_VEC_COPY(object_point, object);
    s32 object_area = FindUsualArea(GC_ADDRESS_OF(object_point));
    s32 wall_area = GC_FALLS_THROUGH(action->hit_count != 0) ? (s32)action->hits[0].box : NO_AREA;

    if (GC_FALLS_THROUGH(camera_area >= 0))
        action->area = camera_area;
    else if (GC_FALLS_THROUGH(object_area >= 0))
        action->area = object_area;
    else if (GC_FALLS_THROUGH(wall_area >= 0))
        action->area = wall_area;
    else
        action->area = NO_AREA;
    return action->area;
}

// Where a height is from the two of an area: 1 between them, -2 under, -1 above. 0 only if one of them is not a number.
static inline s32 PlaceOfHeight(f32 height, f32 bottom, f32 top)
{
    if (GC_FALLS_THROUGH(height >= bottom) && GC_FALLS_THROUGH(height <= top))
        return 1;
    if (GC_FALLS_THROUGH(height < bottom))
        return -2;
    if (GC_FALLS_THROUGH(height > top))
        return -1;
    return 0;
}

// A corner of an area, on the ground.
static inline void ReadCorner(PTR(Vec) place, PTR(CamAreaCorner) corner)
{
    place->x = FromHundredths(corner->x);
    place->y = 0.0f;
    place->z = FromHundredths(corner->z);
}

// Fills `hits` with the sides of the areas that the line from `from` to `to` crosses, seen from above; returns their
// number, or -1 without a place to write them. `followed`: 0 for all the areas, 1 for those the camera follows. The
// areas without the flag, those with a distance of their own and those above or under the two points are left out. The
// action is not used. Another value of `followed` leaves the list unset, as in the original (its only known caller
// gives 1).
s32 FindBoxHits(PTR(CCameraActionMap) action, PTR(const Vec) from, PTR(const Vec) to, PTR(WallHit) hits, s32 followed)
{
    PTR(CamAreaRecord) record;
    s32 record_count;
    PTR(CamAreaCorner) corner;

    if (GC_FALLS_THROUGH(hits == NULL))
        return -1;
    memset(hits, 0, sizeof(WallHit) * WALL_HIT_COUNT);
    if (GC_FALLS_THROUGH(followed == 0)) {
        record = CAMERA_AREAS->areas;
        record_count = CAMERA_AREAS->area_count;
    }
    if (GC_FALLS_THROUGH(followed == 1)) {
        record = CAMERA_AREAS->followed_areas;
        record_count = CAMERA_AREAS->followed_area_count;
    }

    PTR(WallHit) hit = hits;
    s32 hit_count = 0;
    for (s32 i = 0; GC_TAKEN(i < record_count); i++) {
        bool not_followed = CamAreaInfo(record).IsNotFollowed();
        if (GC_FALLS_THROUGH(not_followed)) {
            record++;
            continue;
        }
        bool own_distance = CamAreaInfo(record).HasOwnDistance();
        if (GC_FALLS_THROUGH(own_distance)) {
            record++;
            continue;
        }
        f32 top = CamAreaInfo(record).GetTop();
        f32 bottom = CamAreaInfo(record).GetBottom();
        if (GC_FALLS_THROUGH(PlaceOfHeight(from->y, bottom, top) < 0) &&
            GC_FALLS_THROUGH(PlaceOfHeight(to->y, bottom, top) < 0)) {
            record++;
            continue;
        }

        corner = GC_ADDRESS_OF(record->corners[0]);
        for (s32 side = 0; side < BOX_CORNER_COUNT; side++) {
            GC_GUEST_LOCAL(Vec, start);
            ReadCorner(GC_ADDRESS_OF(start), corner);
            corner++;
            if (GC_FALLS_THROUGH(side == BOX_CORNER_COUNT - 1))
                corner = GC_ADDRESS_OF(record->corners[0]);
            GC_GUEST_LOCAL(Vec, end);
            ReadCorner(GC_ADDRESS_OF(end), corner);

            LOCAL_PLAIN_VEC_COPY(line_start, *to);
            LOCAL_PLAIN_VEC_COPY(line_end, *from);
            GC_GUEST_LOCAL(Vec, crossing);
            if (GC_FALLS_THROUGH(Lines_IntersectXZ(GC_ADDRESS_OF(start), GC_ADDRESS_OF(end), GC_ADDRESS_OF(line_start),
                                                   GC_ADDRESS_OF(line_end), GC_ADDRESS_OF(crossing), 1) != 0)) {
                DOWN_VECTOR(down);
                f32 normal_x;
                f32 normal_y;
                f32 normal_z;
                {
                    GC_GUEST_LOCAL(Vec, axis);
                    axis.CopyFrom(down);
                    GC_GUEST_LOCAL(Vec, wall);
                    wall.Set(GC_FSUBS(start.x, end.x), 0.0f, GC_FSUBS(start.z, end.z));
                    GC_GUEST_LOCAL(CVec, normal);
                    GC_CONSTRUCT(CVec, normal);
                    PSVECCrossProduct(GC_ADDRESS_OF(axis), GC_ADDRESS_OF(wall), GC_ADDRESS_OF(normal));
                    PSVECNormalize(GC_ADDRESS_OF(normal), GC_ADDRESS_OF(normal));
                    normal_x = normal.x;
                    normal_y = normal.y;
                    normal_z = normal.z;
                }

                hit->position.CopyFrom(crossing);
                hit->corner = side;
                hit->box = i;
                hit->normal.Set(normal_x, normal_y, normal_z);
                hit++;
                hit_count++;
            }
            (void)GC_TAKEN(side + 1 < BOX_CORNER_COUNT); // the loop's test, at its end in the original
        }
        record++;
    }
    return hit_count;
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
