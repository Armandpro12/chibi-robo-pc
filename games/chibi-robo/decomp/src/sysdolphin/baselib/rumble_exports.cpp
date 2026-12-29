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
#undef rumble_lib_data_init
#undef pad_library_data
#undef rumble_lib_data

} // namespace hsd_rumble

GC_DECOMP_EXPORT(hsd_pad_rumble_init, hsd_rumble::HSD_PadRumbleInit, gc::abi::flag_path_marked);
