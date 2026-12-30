// The places of the cameras of a scene (game/caminfo.cpp): reads them from the scene's data and gathers them in groups.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through caminfo_exports.cpp, which binds the functions
// the unit calls to guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: the classes
// CamInfo and CVec from the game's type descriptors (RTTI), the others and the functions' are [hypothesis]. Written
// from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "caminfo.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CamInfoSet_Build(CamInfoSet* set);

// Functions of other units and of the C library this unit calls.
CVec CVec_Add(const CVec& vec, Vec other);
CVec CVec_Subtract(const CVec& vec, Vec other);
CVec CVec_Divide(const CVec& vec, f32 divisor);
f64 atan2(f64 y, f64 x);
}

// Zero-initialised data of the unit: what the vectors GetPosition and GetTarget return start from.
extern Vec vec_zero_cam_target;
extern Vec vec_zero_cam_position;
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
