/* HSD rumble (sysdolphin/baselib/rumble.c): the pool of the rumble lists, the state of each controller port, and the
 * step of the lists that play.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * rumble_exports.cpp, which binds the data and the calls below to guest memory and guest
 * code. The unit's data are program data, defined for the
 * original compiler only; clang reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Function names from the project's supplement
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
static HSD_RumbleChannel rumble_lib_data_init = { 0, 0, 0, 0, 0, { 0, 0 }, NULL };

/* The state of the controller library (controller.c), and that of the rumble of each port. */
extern HSD_PadLibraryData pad_library_data;
extern HSD_RumbleChannel rumble_lib_data[PAD_CHANNELS];

/* Plays one step of a list: what it asks for goes into `*command`. Not zero once the list is over (this unit, not
 * decompiled yet). */
s32 HSD_PadRumbleInterpret1(HSD_PadRumbleNode* list, u8* command);

/* Function of the console's controller library. */
void PADControlMotor(s32 channel, u32 command);

/* The condition of a loop whose number of turns is known: the original tests it at the end of each turn only. */
#define KNOWN_TURNS(first_turn, condition) (condition)
/* The branches of the loop that chains the nodes, unrolled by 8 in the original (see the companion). */
#define CHAIN_NODES_PATH(links) ((void)0)
#endif

/* Plays one step of the rumble lists of each controller port, gives those that are over back to the pool, and sets the
 * port's motor when what the lists ask for changes. */
void HSD_PadRumbleInterpret(void)
{
    PTR(HSD_RumbleChannel) channel = GC_ADDRESS_OF(rumble_lib_data[0]);
    PTR(HSD_PadLibraryData) library = GC_ADDRESS_OF(pad_library_data);
    PTR(HSD_PadRumbleNode) list;
    PTR(HSD_PadRumbleNode) next;
    PTR(PTR(HSD_PadRumbleNode)) link;
    s32 i;

    for (i = 0; KNOWN_TURNS(i == 0, i < PAD_CHANNELS); i++, channel++) {
        channel->next_command = channel->default_command;
        for (list = channel->list; GC_TAKEN(list != NULL); list = next) { /* tested at the bottom only */
            next = list->next;
            if (GC_FALLS_THROUGH(HSD_PadRumbleInterpret1(list, GC_ADDRESS_OF(channel->next_command)) != 0)) {
                for (link = GC_ADDRESS_OF(channel->list); GC_TAKEN(*link != list);) /* tested at the bottom only */
                    link = GC_ADDRESS_OF((*link)->next);
                *link = list->next;
                channel->list_count--;
                list->next = library->rumble_list;
                library->rumble_list = list;
            }
        }
        if (GC_FALLS_THROUGH(channel->next_command != channel->motor_command)) {
            switch (GC_PATH_SWITCH(channel->next_command, command_path)) {
            case RUMBLE_STOP_HARD:
                PADControlMotor(i, PAD_MOTOR_STOP_HARD);
                break;
            case RUMBLE_STOP:
                PADControlMotor(i, PAD_MOTOR_STOP);
                break;
            case RUMBLE_ON:
                PADControlMotor(i, PAD_MOTOR_RUMBLE);
                break;
            }
            channel->motor_command = channel->next_command;
        }
    }
}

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
