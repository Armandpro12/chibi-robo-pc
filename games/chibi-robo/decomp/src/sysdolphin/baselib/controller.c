/* HSD controllers (sysdolphin/baselib/controller.c): the type of the queue of controller states, and whether the
 * console's reset switch asked for a reset.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * controller_exports.cpp, which binds the data and the calls below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Both names are this project's, from the
 * effect of the function [hypothesis]; HSD_VIIsResetRequested was first placed in video.c, before the bounds of the
 * units were known. The code was written from the disassembly of both versions (identical in US and PAL, the addresses
 * aside). */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "controller.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the state of the library. */
extern HSD_PadLibraryData pad_library_data;

/* Functions of other libraries this unit calls. */
s32 OSDisableInterrupts(void);
s32 OSRestoreInterrupts(s32 enabled);
#endif

/* Sets the type of the queue of controller states. */
void HSD_PadSetQueueType(s32 type)
{
    s32 enabled = OSDisableInterrupts();

    pad_library_data.queue_type = type;
    OSRestoreInterrupts(enabled);
}

/* 1 once the reset switch has been pressed and released, 0 before (computed without a branch). */
s32 HSD_VIIsResetRequested(void)
{
    return pad_library_data.reset_requested != 0;
}
