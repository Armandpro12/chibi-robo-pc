// Wires, the robot's numbers (game/xobjeffect.cpp), the list of its items: small functions that act on them.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjeffect_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: [hypothesis], from what
// the functions were seen to do. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjeffect.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void Wire_SetDstAlpha(Wire* wire, s32 enabled, u8 alpha);
void Wire_SetEnd(Wire* wire, s32 end, const Vec* source);
void Wire_PlaceInCircle(Wire* wire, f32 x, f32 y, f32 z);
void ItemList_RemoveEmpty(ItemList* list);
s32 ItemList_Find(ItemList* list, s16 id);
void RobotStats_AddRank(RobotStats* stats, s32 difference);

// Functions of the C library and of the SDK.
f64 sin(f64 x);
f64 cos(f64 x);
void PSVECAdd(const Vec* a, const Vec* b, Vec* result);
}

#define VECTOR(x, y, z) CVec(x, y, z)
#define EIGHTH(x) ((x) / 8.0f) // half a turn is eight points
// Adds a vector, received by value: the original gives PSVECAdd the address of the copy.
#define ADD_VECTOR(vec, other) AddVector(vec, other)
static inline void AddVector(Vec* vec, Vec other)
{
    PSVECAdd(vec, &other, vec);
}
// The branches of loops the original compiler unrolled (marked by the companion).
#define SHIFTED_ITEMS_PATH(count) ((void)0)
#define UNROLLED_TURN_PATH(i) ((void)0)
#endif

#include "joint_inlines.h"

#define WIRE_FLAGS_DST_ALPHA 6 // its two bits are set and cleared together [hypothesis on the name]
#define WIRE_RADIUS 5.0f
#define WORST_RANK 1000000

// Chooses if the wire writes a fixed alpha, and gives it.
void Wire_SetDstAlpha(PTR(Wire) wire, s32 enabled, u8 alpha)
{
    if (GC_FALLS_THROUGH(enabled != 0)) {
        wire->flags |= WIRE_FLAGS_DST_ALPHA;
        wire->dst_alpha = alpha;
    } else {
        wire->flags &= ~WIRE_FLAGS_DST_ALPHA;
        wire->dst_alpha = alpha;
    }
}

// Ties one of the wire's two ends to a vector, whose place it takes; NULL: lets it go.
void Wire_SetEnd(PTR(Wire) wire, s32 end, PTR(const Vec) source)
{
    wire->end_sources[end] = source;
    if (GC_FALLS_THROUGH(source != NULL))
        wire->ends[end].CopyFrom(*source);
}

// Puts the wire's points on a circle 10 below a centre, at rest, and its ends at the centre and at the last point.
void Wire_PlaceInCircle(PTR(Wire) wire, f32 x, f32 y, f32 z)
{
    Vec centre = VECTOR(x, y, z);
    s32 i;

    for (i = 0; GC_TAKEN(i < wire->point_count); i++) {
        f32 sine;
        f32 cosine;
        f32 angle = EIGHTH(GC_FMULS(3.1415f, (f32)i));
        sine = GC_FRSP(sin(angle));
        cosine = GC_FRSP(cos(angle));
        wire->points[i].position.CopyFrom(
            VECTOR(GC_FMULS(WIRE_RADIUS, cosine), -10.0f, GC_FMULS(WIRE_RADIUS, sine)));
        ADD_VECTOR(GC_ADDRESS_OF(wire->points[i].position), centre);
        wire->points[i].previous_position.CopyFrom(wire->points[i].position);
        wire->points[i].velocity.CopyFrom(VECTOR(0.0f, 0.0f, 0.0f));
    }
    wire->ends[0].CopyFrom(centre);
    wire->ends[1].CopyFrom(wire->points[wire->point_count - 1].position);
    wire->word_88 = 0;
    wire->word_384 = 0;
    wire->word_38c = 0;
    wire->word_388 = 0;
    for (i = 0; i < WIRE_RECORD_COUNT; i++) // unrolled in the original: no branch
        wire->records[i].word_44 = 0;
    wire->word_390 = 0;
}

GC_CONSTRUCTOR_OF(WirePoint)
{
    GC_CONSTRUCT(CVec, position);
    GC_CONSTRUCT(CVec, previous_position);
    GC_CONSTRUCT(CVec, velocity);
}

// Takes an entry out of the list: those that follow move by one place.
static inline void RemoveItem(PTR(ItemList) list, s32 index)
{
    if (GC_FALLS_THROUGH(list->removes_empty != 0)) {
        s32 count = ITEM_LIST_COUNT - 1 - index;
        for (; index < ITEM_LIST_COUNT - 1; index++) {
            list->entries[index].id = list->entries[index + 1].id;
            list->entries[index].count = list->entries[index + 1].count;
        }
        SHIFTED_ITEMS_PATH(count);
        list->entries[index].id = -1;
        list->entries[index].count = 0;
    }
}

// Takes the items that are no longer there out of the list. The original never looks at the last entry, nor again at
// the one that took the place of a removed one.
void ItemList_RemoveEmpty(PTR(ItemList) list)
{
    for (s32 i = 0; KNOWN_FIRST_TURN_LOOP(i == 0, i < ITEM_LIST_COUNT - 1); i++) {
        if (GC_FALLS_THROUGH(list->entries[i].count <= 0))
            RemoveItem(list, i);
    }
}

// The place of an item in the list, -1 if the robot has none.
s32 ItemList_Find(PTR(ItemList) list, s16 id)
{
    for (s32 i = 0; i < ITEM_LIST_COUNT; i++) {
        PTR(const ItemEntry) entry = GC_ADDRESS_OF(list->entries[i]);
        if (GC_FALLS_THROUGH(id == entry->id) && GC_FALLS_THROUGH(entry->count > 0))
            return i;
        UNROLLED_TURN_PATH(i);
    }
    return -1;
}

// Moves the robot's rank, kept between the best one and the worst one.
void RobotStats_AddRank(PTR(RobotStats) stats, s32 difference)
{
    stats->rank += difference;
    if (GC_FALLS_THROUGH(stats->rank < 1))
        stats->rank = 1;
    if (GC_FALLS_THROUGH(stats->rank > WORST_RANK))
        stats->rank = WORST_RANK;
}
