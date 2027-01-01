// A camera action that slides (game/ccameraactionscroll2.cpp): what it is given, and two tables.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through ccameraactionscroll2_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. The unit's name and bounds are
// [hypothesis]. Names: the class from the game's type descriptors (RTTI), the methods from what they were seen to do
// [hypothesis], a number at their end is the place in the vtable. Written from the disassembly of both versions
// (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "ccameraactionscroll2.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CCameraActionScroll2_SetRecord(CCameraActionScroll2* action, const Scroll2Record* record);
void CCameraActionScroll2_ClearTables(void);

void* memmove(void* destination, const void* source, u32 size);
}

// Zero-initialised data of the unit.
extern s32 scroll2_table_a[SCROLL2_TABLE_COUNT];
extern s32 scroll2_table_b[SCROLL2_TABLE_COUNT];
extern Scroll2Record* scroll2_record;

// The bdnz of a loop of a constant count the original compiler unrolled (marked by the companion).
#define UNROLLED_LOOP_PATH(turns) ((void)0)
#endif

// The action works with a copy of the record; without one, none is in use.
void CCameraActionScroll2_SetRecord(PTR(CCameraActionScroll2) action, PTR(const Scroll2Record) record)
{
    if (GC_FALLS_THROUGH(record == NULL)) {
        scroll2_record = NULL;
        return;
    }
    scroll2_record = GC_ADDRESS_OF(action->record);
    memmove(GC_ADDRESS_OF(action->record), record, (u32)sizeof(Scroll2Record));
}

// Empties both tables. No argument is read.
void CCameraActionScroll2_ClearTables(void)
{
    for (s32 i = 0; i < SCROLL2_TABLE_COUNT; i++) {
        scroll2_table_a[i] = -1;
        scroll2_table_b[i] = -1;
    }
    UNROLLED_LOOP_PATH(16);
}
