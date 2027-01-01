// The places of the cameras of a scene (game/caminfo.cpp): reads them from the scene's data and gathers them in groups;
// finds the area a point is in.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through caminfo_exports.cpp, which binds the functions
// the unit calls to guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: the classes
// CamInfo, CamAreaInfo and CVec from the game's type descriptors (RTTI), the others and the functions' are
// [hypothesis]. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "caminfo.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CamInfoSet_Build(CamInfoSet* set);
void CamInfoSet_UpdateArea(CamInfoSet* set);
s32 CamInfoSet_FindAreas(CamInfoSet* set, const Vec* point, s32* found);
s32 CamInfoSet_FindFlaggedArea(CamInfoSet* set, const Vec* point);
void CamInfoSet_UpdateDistance(CamInfoSet* set);

// Functions of other units and of the C library this unit calls.
CVec CVec_Add(const CVec& vec, Vec other);
CVec CVec_Subtract(const CVec& vec, Vec other);
CVec CVec_Divide(const CVec& vec, f32 divisor);
f64 atan2(f64 y, f64 x);
s32 Quad_ContainsXZ(const Vec* point, Vec a, Vec b, Vec c, Vec d);
CamAreaRecord* Stage_GetWord1A0(void);

extern CGame MainGame;
}

// Zero-initialised data of the unit: what the vectors GetTarget, GetPosition and GetCornerA to D return start from.
static Vec vec_zero_cam_target;
static Vec vec_zero_cam_position;
static Vec vec_zero_corner_a;
static Vec vec_zero_corner_b;
static Vec vec_zero_corner_c;
static Vec vec_zero_corner_d;
// The original copies the object, then destroys the first one; clang makes only one object.
#define COPIED_OBJECT_DESTROYED() ((void)0)
// The distance of one record; the original compiler leaves out the test of the destructor here.
#define READ_DISTANCE(info_record) CamInfo(info_record).GetDistance()
#endif

// The single quotient (fdivs), which gcsrc.h has no name for.
#if GC_ORIGINAL_COMPILER
#define CAMINFO_FDIVS(a, b) ((a) / (b))
#else
#define CAMINFO_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#endif

#define END_OF_RECORDS (-1)

static inline f32 FromHundredths(s32 value)
{
    return CAMINFO_FDIVS((f32)value, 100.0f);
}

// Reads one record. An object is made for each value read, then destroyed.
class CamInfo {
public:
#if GC_ORIGINAL_COMPILER
    GAME_DESTRUCTOR(CamInfo)
#else
    // The original's destructor tests the object's address, which is never zero.
    ~CamInfo() { (void)GC_FALLS_THROUGH(true); }
#endif
    CamInfo(PTR(CamInfoRecord) info_record) : record(info_record) {}

    bool IsEnd() { return record->group == END_OF_RECORDS; }
    Vec GetPosition()
    {
        Vec position = vec_zero_cam_position;
        position.x = FromHundredths(record->position_x);
        position.y = FromHundredths(record->position_y);
        position.z = FromHundredths(record->position_z);
        return position;
    }
    Vec GetTarget()
    {
        Vec target = vec_zero_cam_target;
        target.x = FromHundredths(record->target_x);
        target.y = FromHundredths(record->target_y);
        target.z = FromHundredths(record->target_z);
        return target;
    }
    f32 GetDistance() { return FromHundredths(record->distance); }

private:
    PTR(CamInfoRecord) record;
};

// Reads one area, as CamInfo reads a place.
class CamAreaInfo {
public:
#if GC_ORIGINAL_COMPILER
    GAME_DESTRUCTOR(CamAreaInfo)
#else
    ~CamAreaInfo() { (void)GC_FALLS_THROUGH(true); } // as CamInfo's
#endif
    CamAreaInfo(PTR(CamAreaRecord) area_record) : record(area_record) {}

    bool IsNotFollowed() { return (record->flags & CAM_AREA_FOLLOWED) == 0; }
    // Whether the point is above or under the quadrilateral, and between the two heights.
    s32 Contains(PTR(const Vec) point)
    {
        s32 in_quad = Quad_ContainsXZ(point, GetCornerA(), GetCornerB(), GetCornerC(), GetCornerD());
        s32 in_height = IsHeightInside(point) != 0;
        return GC_FALLS_THROUGH(in_quad != 0) && GC_FALLS_THROUGH(in_height != 0);
    }
    s32 GetKind()
    {
#if GC_ORIGINAL_COMPILER
        s32 kind;
#else
        s32 kind = CAM_AREA_OWN_DISTANCE; // clang cannot tell that the last test below is always true
#endif
        switch (GC_PATH_SWITCH(record->kind, area_kind_path)) {
        case CAM_AREA_OWN_DISTANCE:
            kind = CAM_AREA_OWN_DISTANCE;
            break;
        case CAM_AREA_USUAL_DISTANCE:
            kind = CAM_AREA_USUAL_DISTANCE;
            break;
        case -1:
        default: {
            f32 bottom = FromHundredths(record->bottom);
            if (GC_FALLS_THROUGH(bottom < -5.0f))
                kind = CAM_AREA_USUAL_DISTANCE;
            else if (GC_FALLS_THROUGH(bottom >= -5.0f)) // always true: the height is a number
                kind = CAM_AREA_OWN_DISTANCE;
            break;
        }
        }
        return kind;
    }

private:
    Vec GetCornerA()
    {
        Vec corner = vec_zero_corner_a;
        corner.x = FromHundredths(record->corners[0].x);
        corner.z = FromHundredths(record->corners[0].z);
        return corner;
    }
    Vec GetCornerB()
    {
        Vec corner = vec_zero_corner_b;
        corner.x = FromHundredths(record->corners[1].x);
        corner.z = FromHundredths(record->corners[1].z);
        return corner;
    }
    Vec GetCornerC()
    {
        Vec corner = vec_zero_corner_c;
        corner.x = FromHundredths(record->corners[2].x);
        corner.z = FromHundredths(record->corners[2].z);
        return corner;
    }
    Vec GetCornerD()
    {
        Vec corner = vec_zero_corner_d;
        corner.x = FromHundredths(record->corners[3].x);
        corner.z = FromHundredths(record->corners[3].z);
        return corner;
    }
    u8 IsHeightInside(PTR(const Vec) point)
    {
        u8 inside = 0;
        if (GC_FALLS_THROUGH(point->y <= FromHundredths(record->top)) &&
            GC_FALLS_THROUGH(point->y >= FromHundredths(record->bottom)))
            inside = 1;
        return inside;
    }

    PTR(CamAreaRecord) record;
};

// The original makes a CVec from the vector before it copies it.
#if GC_ORIGINAL_COMPILER
#define AS_CVEC(vec) CVec(static_cast<const Vec&>(vec))
#else
#define AS_CVEC(vec) (vec)
#endif

// The point at 1 / `divisor` of the way from `from` to `to`; a macro, since the original compiler does not inline a
// function that returns a CVec.
#define POINT_BETWEEN(from, to, divisor) CVec_Add((from), CVec_Divide(CVec_Subtract((to), (from)), (divisor)))

// Makes the points and the groups from the records, if there are any. The centre of three points is one third of the
// way from the middle of the first two to the last one. A group of four has the middle of its first and
// third points as its centre; beyond four, the points after the third one do not count.
void CamInfoSet_Build(PTR(CamInfoSet) set)
{
    if (GC_FALLS_THROUGH(set->records != NULL)) {
        PTR(CamPoint) point = set->points[0];
        for (s32 i = 0;; i++) {
            bool is_end = CamInfo(set->records + i).IsEnd();
            if (GC_TAKEN(is_end))
                break;
            point->position.CopyFrom(AS_CVEC(CamInfo(set->records + i).GetPosition()));
            point->target.CopyFrom(AS_CVEC(CamInfo(set->records + i).GetTarget()));
            f32 angle = GC_FRSP(atan2(GC_FSUBS(point->position.x, point->target.x),
                                      GC_FSUBS(point->position.z, point->target.z)));
            CVec angles;
            GC_CONSTRUCT(CVec, angles);
            angles.Set(0.0f, angle, 0.0f);
            point->angles.CopyFrom(angles);
            point->distance = CamInfo(set->records + i).GetDistance();
            point->index = i;
            point++;
        }

        s32 point_index = 0;
        PTR(CamInfoRecord) record = set->records;
        s32 group_index = 0;
        for (;;) {
            if (GC_TAKEN(record->group == END_OF_RECORDS))
                break;
            set->groups[group_index].points = set->points[point_index];
            set->groups[group_index].id = group_index;
            s32 count = 0;
            for (; GC_TAKEN(record->group == group_index); record++)
                count++;
            set->groups[group_index].count = count;
            point_index += count;
            group_index++;
        }
        set->group_count = group_index;

        for (s32 i = 0; GC_TAKEN(i < set->group_count); i++) {
            PTR(CamGroup) group = GC_ADDRESS_OF(set->groups[i]);
            switch (GC_PATH_SWITCH(group->count, point_count_path)) {
            case 0:
                break;
            case 1:
                group->centre.CopyFrom(AS_CVEC(group->points[0].target));
                break;
            case 2: {
                CVec centre;
                GC_CONSTRUCT(CVec, centre);
                PTR(CamPoint) points = group->points;
                centre.CopyFrom(POINT_BETWEEN(points[0].target, points[1].target, 2.0f));
                group->centre.CopyFrom(centre);
                break;
            }
            case 3: {
                CVec middle;
                GC_CONSTRUCT(CVec, middle);
                PTR(CamPoint) points = group->points;
                middle.CopyFrom(POINT_BETWEEN(points[0].target, points[1].target, 2.0f));
                group->centre.CopyFrom(POINT_BETWEEN(middle, points[2].target, 3.0f));
                break;
            }
            case 4: {
                CVec centre;
                GC_CONSTRUCT(CVec, centre);
                PTR(CamPoint) points = group->points;
                centre.CopyFrom(POINT_BETWEEN(points[0].target, points[2].target, 2.0f));
                group->centre.CopyFrom(centre);
                break;
            }
            default: {
                CVec middle;
                GC_CONSTRUCT(CVec, middle);
                PTR(CamPoint) points = group->points;
                middle.CopyFrom(POINT_BETWEEN(points[0].target, points[1].target, 2.0f));
                group->centre.CopyFrom(POINT_BETWEEN(middle, points[2].target, 3.0f));
                break;
            }
            }
        }
    }
}

// Finds the area the object is in among those the camera follows, and keeps the last one found.
void CamInfoSet_UpdateArea(PTR(CamInfoSet) set)
{
    s32 area = NO_AREA;

    set->previous_area = set->current_area;
    GC_GUEST_LOCAL(Vec, position);
    position = MainGame.object_bc->group1_object_vec;
    for (s32 i = 1; GC_TAKEN(i < set->followed_area_count); i++) {
        bool not_followed = CamAreaInfo(set->followed_areas + i).IsNotFollowed();
        if (GC_TAKEN(not_followed))
            continue;
        s32 inside = CamAreaInfo(set->followed_areas + i).Contains(GC_ADDRESS_OF(position));
        if (GC_FALLS_THROUGH(inside != 0)) {
            area = i;
            break;
        }
    }
    set->current_area = area;
    if (GC_FALLS_THROUGH(set->previous_area != set->current_area) && GC_FALLS_THROUGH(set->current_area != NO_AREA))
        set->last_area = set->current_area;
}

// Writes the numbers of the areas the point is in, among the first list, and returns how many there are.
s32 CamInfoSet_FindAreas(PTR(CamInfoSet) set, PTR(const Vec) point, PTR(BE(s32)) found)
{
    s32 count = 0;

    for (s32 i = 0; GC_TAKEN(i < set->area_count); i++) {
        s32 inside = CamAreaInfo(set->areas + i).Contains(point);
        if (GC_FALLS_THROUGH(inside != 0)) {
            *found = i;
            found++;
            count++;
        }
    }
    return count;
}

// The number of the first area the point is in, among those the camera follows; NO_AREA if there is none.
s32 CamInfoSet_FindFlaggedArea(PTR(CamInfoSet) set, PTR(const Vec) point)
{
    s32 area = NO_AREA;

    for (s32 i = 1; GC_TAKEN(i < set->followed_area_count); i++) {
        bool not_followed = CamAreaInfo(set->followed_areas + i).IsNotFollowed();
        if (GC_TAKEN(not_followed))
            continue;
        s32 inside = CamAreaInfo(set->followed_areas + i).Contains(point);
        if (GC_FALLS_THROUGH(inside != 0)) {
            area = i;
            break;
        }
    }
    return area;
}

static inline PTR(CamAreaRecord) GetStageAreaRecord(s32 number)
{
    return Stage_GetWord1A0() + number;
}

// The kind of an area of the stage; without area, the usual distance.
static inline s32 GetAreaKind(s32 number)
{
    if (GC_FALLS_THROUGH(number == NO_AREA))
        return CAM_AREA_USUAL_DISTANCE;
    CamAreaInfo area = CamAreaInfo(GetStageAreaRecord(number));
    COPIED_OBJECT_DESTROYED();
    return area.GetKind();
}

// When the object enters another area, sets the distance of the camera: the one of the area's first place, or the
// usual one.
void CamInfoSet_UpdateDistance(PTR(CamInfoSet) set)
{
    if (GC_FALLS_THROUGH(set->followed_areas != NULL) && GC_FALLS_THROUGH(set->records != NULL)) {
        GC_CALL(CamInfoSet_UpdateArea)(set);
        if (GC_FALLS_THROUGH(set->previous_area != set->current_area) &&
            GC_FALLS_THROUGH(set->current_area != NO_AREA)) {
            f32 distance;
            if (GC_FALLS_THROUGH(GetAreaKind(set->last_area) == CAM_AREA_OWN_DISTANCE))
                distance = READ_DISTANCE(set->records + set->groups[set->last_area].points->index);
            else
                distance = 30.5f;
            set->distance = distance;
        }
    }
}

// --- constructors ---------------------------------------------------------------------------------------------------

GC_CONSTRUCTOR_OF(CamPoint)
{
    GC_CONSTRUCT(CVec, position);
    GC_CONSTRUCT(CVec, target);
    GC_CONSTRUCT(CVec, angles);
}

GC_CONSTRUCTOR_OF(CamGroup)
{
    GC_CONSTRUCT(CVec, centre);
}
