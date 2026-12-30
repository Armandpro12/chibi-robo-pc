/* HSD disc reading scheduler (sysdolphin/baselib/dvdsche.c): the streaming slots, which read the disc continuously next
 * to the ordinary reads. Only the two functions that set them up are written here.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * dvdsche_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own strings
 * are program data, defined for the original compiler only; clang reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. The names, given by effect, are this
 * project's [hypothesis]. The code was written from the disassembly of both versions (identical in US and PAL, the
 * addresses aside). Assertion lines are the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "dvdsche.h"

#if GC_ORIGINAL_COMPILER
/* The first texts of the unit, in the original's order: HSD_DVDScheSetSlotCallback reaches them by their distance. The
 * second, fourth and sixth are those of functions not written yet; each goes away with its function. */
static char assertion_text[] = "assertion %s failed.\n";
static char new_id_text[] = "newid != -1";
static char file_text[] = "dvdsche.c";
static char order_index_text[] = "orderix != -1";
static char slot_used_text[] = "hsd_DVDScheStreamingFlag & (1 << id)";
static char streaming_count_text[] = "hsd_DVDScheNStreaming";

/* Zero-initialised data of the unit. */
extern HSD_DVDScheSlot dvdsche_slots[DVDSCHE_SLOT_MAX];
extern s32 dvdsche_slot_count;
extern s32 dvdsche_slot_param;
extern u32 dvdsche_used_mask;

/* Functions of other libraries this unit calls. */
void OSReport(const char* format, ...);
void OSPanic(const char* file, s32 line, const char* format, ...);
s32 OSDisableInterrupts(void);
s32 OSRestoreInterrupts(s32 enabled);

/* Shift to the left as the console does it: 0 from 32 bits on. */
#define SHIFT_LEFT(value, count) ((value) << (count))
#endif

/* The unit's own assertion: a message, then the end of the game. */
#define DVDSCHE_ASSERT_FAILED(line, expression)                                                                        \
    OSReport(GC_TEXT(dvdsche_assertion_s_failed, assertion_text), expression);                                         \
    OSPanic(GC_TEXT(dvdsche_file_dvdsche_c, file_text), line, GC_TEXT(dvdsche_empty_text, ""))

/* Sets the number of streaming slots, and the parameter that goes with it [hypothesis: role unknown]. */
void HSD_DVDScheSetSlots(s32 count, s32 param)
{
    s32 enabled = OSDisableInterrupts();

    dvdsche_slot_count = count;
    dvdsche_slot_param = param;
    OSRestoreInterrupts(enabled);
}

/* Sets the function called for the streaming slot `id`, which must be in use. */
void HSD_DVDScheSetSlotCallback(s32 id, PTR(HSD_DVDScheSlotFunc) callback)
{
    s32 enabled;

    if (GC_TAKEN(id < 0) || GC_FALLS_THROUGH(id >= dvdsche_slot_count)) {
        DVDSCHE_ASSERT_FAILED(159, GC_TEXT(dvdsche_id_0_id_hsd_dvdschenstreamingmax,
                                           "id >= 0 && id < hsd_DVDScheNStreamingMax"));
    }
    if (GC_FALLS_THROUGH((dvdsche_used_mask & SHIFT_LEFT(1, id)) == 0)) {
        DVDSCHE_ASSERT_FAILED(161, GC_TEXT(dvdsche_hsd_dvdschestreamingflag_1_id, slot_used_text));
    }
    enabled = OSDisableInterrupts();
    dvdsche_slots[id].callback = callback;
    OSRestoreInterrupts(enabled);
}
