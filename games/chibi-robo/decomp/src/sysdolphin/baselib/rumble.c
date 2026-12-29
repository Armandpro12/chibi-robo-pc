/* HSD rumble (sysdolphin/baselib/rumble.c): the pool of the rumble lists and the state of each controller port.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * rumble_exports.cpp, which binds the data below to guest memory. The unit's data are program data, defined for the
 * original compiler only; clang reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Function name from the project's supplement
 * table; the names of the data are this project's [hypothesis]. The code was written from the disassembly of both
 * versions (identical in US and PAL, the addresses aside). */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "rumble.h"

#if GC_ORIGINAL_COMPILER
/* The state a controller port starts with. */
static HSD_RumbleChannel rumble_lib_data_init = { 0, 0, 0 };

/* The state of the controller library (controller.c), and that of the rumble of each port. */
extern HSD_PadLibraryData pad_library_data;
extern HSD_RumbleChannel rumble_lib_data[PAD_CHANNELS];

/* The branches of the loop that chains the nodes, unrolled by 8 in the original (see the companion). */
#define CHAIN_NODES_PATH(links) ((void)0)
#endif

/* Gives the library its pool of `list_count` rumble nodes, `list`, chains them, and clears the rumble of each
 * controller port. */
void HSD_PadRumbleInit(u16 list_count, PTR(HSD_PadRumbleNode) list)
{
    HSD_RumbleChannel cleared;
    s32 i;

    pad_library_data.rumble_list_count = list_count;
    pad_library_data.rumble_list = list;
    if (GC_FALLS_THROUGH(list_count != 0)) {
        CHAIN_NODES_PATH(list_count - 1);
        for (i = 0; i < list_count - 1; i++)
            pad_library_data.rumble_list[i].next = GC_ADDRESS_OF(pad_library_data.rumble_list[i + 1]);
        pad_library_data.rumble_list[i].next = NULL;
    }
    cleared = rumble_lib_data_init;
    for (i = 0; i < PAD_CHANNELS; i++)
        rumble_lib_data[i] = cleared;
}
