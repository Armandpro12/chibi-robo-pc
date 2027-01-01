// Clang companion of cpad.cpp (a controller as the game reads it): binds the unit's data to guest memory, compiles the
// unit inside a namespace, then exports its functions to the gateway (same pattern as wobj_exports.cpp). Never compiled
// by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cpad {

#include "cpad.h"

static_assert(sizeof(PadStatus) == 0x44 && offsetof(PadStatus, normal_stick_x) == 0x20 &&
                  offsetof(PadStatus, normal_analog_r) == 0x34 && offsetof(PadStatus, can_rumble) == 0x41,
              "guest layout of HSD_PadStatus");
static_assert(offsetof(CPadOne, held) == 4 && offsetof(CPadOne, last_held) == 0xC &&
                  offsetof(CPadOne, pressed) == 0x14 && offsetof(CPadOne, repeated) == 0x1C &&
                  offsetof(CPadOne, repeat_delay) == 0x24 && offsetof(CPadOne, stick_x) == 0x34 &&
                  offsetof(CPadOne, analog_l) == 0x44 && offsetof(CPadOne, can_rumble) == 0x4C &&
                  offsetof(CPadOne, gc_vtable) == 0x50 && sizeof(CPadOne) == 0x54,
              "guest layout of CPadOne");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<gc::array<BE(u32), REPEATED_DIRECTION_COUNT>, global_id::cpad_repeated_directions>
    repeated_directions_global{};
constexpr gc::global<gc::array<PadStatus, 4>, global_id::hsd_controller_hsd_pad_game_status> HSD_PadGameStatus_global{};
#define repeated_directions (*repeated_directions_global)
#define HSD_PadGameStatus (*HSD_PadGameStatus_global)
#define REPEATED_DIRECTIONS                                                                                            \
    {repeated_directions[0], repeated_directions[1], repeated_directions[2], repeated_directions[3]}

// The bdnz at the end of the turn `i` of the loop on the directions, unrolled by 2.
#define UNROLLED_TURN_PATH(i) ((void)((i) % 2 == 1 && GC_TAKEN((i) + 1 < REPEATED_DIRECTION_COUNT)))

#include "cpad.cpp"

#undef UNROLLED_TURN_PATH
#undef REPEATED_DIRECTIONS
#undef repeated_directions
#undef HSD_PadGameStatus

} // namespace game_cpad

GC_DECOMP_EXPORT(c_pad_one_update, game_cpad::CPadOne_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_pad_one_reset, game_cpad::CPadOne_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_pad_one_init, game_cpad::CPadOne_Init, gc::abi::flag_none);
