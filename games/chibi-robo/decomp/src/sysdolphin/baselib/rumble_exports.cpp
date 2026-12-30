// Clang companion of rumble.c (HSD rumble): binds the unit's data and the functions it calls to guest memory and
// guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_rumble {

#include "rumble.h"

static_assert(sizeof(HSD_RumbleChannel) == 0xC && sizeof(HSD_PadRumbleNode) == 0x20 &&
                  offsetof(HSD_PadLibraryData, rumble_list_count) == 0x2C &&
                  offsetof(HSD_PadLibraryData, rumble_list) == 0x30,
              "guest layout of the rumble of a port, of a node and of the library's fields, read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_RumbleChannel, global_id::hsd_rumble_rumble_lib_data_init> rumble_lib_data_init_global{};
#define rumble_lib_data_init (*rumble_lib_data_init_global)
constexpr gc::global<HSD_PadLibraryData, global_id::hsd_video_state> pad_library_data_global{};
#define pad_library_data (*pad_library_data_global)
constexpr gc::global<gc::array<HSD_RumbleChannel, PAD_CHANNELS>, global_id::hsd_rumble_rumble_lib_data>
    rumble_lib_data_global{};
#define rumble_lib_data (*rumble_lib_data_global)

static_assert(offsetof(HSD_RumbleChannel, next_command) == 1 && offsetof(HSD_RumbleChannel, default_command) == 2 &&
                  offsetof(HSD_RumbleChannel, list_count) == 4 && offsetof(HSD_RumbleChannel, list) == 8,
              "field offsets of the rumble of a port read in the original code");

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define RUMBLE_GUEST(result, name, id)                                                                                \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
RUMBLE_GUEST(void, PADControlMotor, global_id::pad_control_motor)
RUMBLE_GUEST(s32, HSD_PadRumbleInterpret1, global_id::hsd_pad_rumble_interpret1)
#undef RUMBLE_GUEST

// --- the original's branches the source does not show ---------------------------------------------------------------
// A loop of a known number of turns: no test before the first one, taken at the end of each one but the last.
#define KNOWN_TURNS(first_turn, condition) ((first_turn) || GC_TAKEN(condition))
// The switch on the command of a port: RUMBLE_STOP, then above it past the last command, then below it
// RUMBLE_STOP_HARD.
static s32 command_path(s32 command) {
    if (GC_TAKEN(command == RUMBLE_STOP))
        return command;
    if (GC_TAKEN(command >= RUMBLE_STOP)) {
        GC_TAKEN(command >= RUMBLE_ON + 1);
        return command;
    }
    GC_TAKEN(command >= RUMBLE_STOP_HARD);
    return command;
}

// The branches of the loop that chains the nodes, unrolled by 8 in the original: no link to write, at most 8, then
// (more than 8) the turns of 8 (all but the last 1 to 8 links), then the remaining links one by one.
static void chain_nodes_path(s32 links) {
    if (!GC_FALLS_THROUGH(links > 0))
        return;
    s32 written = 0;
    if (!GC_TAKEN(links <= 8) && GC_FALLS_THROUGH(links - 8 > 0)) {
        for (; written < links - 8; written += 8)
            GC_TAKEN(written + 8 < links - 8);
    }
    if (GC_FALLS_THROUGH(written < links)) {
        for (; written < links; written++)
            GC_TAKEN(written + 1 < links);
    }
}
#define CHAIN_NODES_PATH(links) chain_nodes_path(links)

#include "rumble.c"

#undef CHAIN_NODES_PATH
#undef KNOWN_TURNS
#undef rumble_lib_data_init
#undef pad_library_data
#undef rumble_lib_data

} // namespace hsd_rumble

GC_DECOMP_EXPORT(hsd_pad_rumble_interpret, hsd_rumble::HSD_PadRumbleInterpret, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pad_rumble_init, hsd_rumble::HSD_PadRumbleInit, gc::abi::flag_path_marked);
