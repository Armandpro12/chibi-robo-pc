// Clang companion of evt.cpp (the events of the game): binds the unit's data to guest memory, compiles the unit
// inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp). Never compiled by
// the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_evt {

// The vtables (the game's, in its memory) that the inline constructors store.
#define EVT_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
EVT_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
EVT_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
EVT_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
EVT_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
EVT_VTABLE(CCameraMemento_vtable, global_id::evt_vt_14_c_camera_memento, 0x3)
#undef EVT_VTABLE

#include "evt.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(EvtRunner, evt) == 4 && offsetof(CEvtData, second_word) == 4 && offsetof(CEvt, word_0c) == 0xC &&
                  offsetof(CEvt, word_1c) == 0x1C && offsetof(CEvt, stack_a) == 0x20 &&
                  offsetof(CEvt, stack_b) == 0x30 && offsetof(CEvt, stack_c) == 0x40 && offsetof(CStack, top) == 4 &&
                  offsetof(CEvt, word_54) == 0x54 && offsetof(CEvt, short_58) == 0x58 &&
                  offsetof(CEvt, short_5a) == 0x5A && offsetof(CEvt, gc_vtable) == 0x60,
              "guest layout of EvtRunner");
static_assert(offsetof(EvtQueue, events) == 4 && offsetof(EvtQueue, objects) == 0x208 &&
                  offsetof(EvtQueue, first_numbers) == 0x408 && offsetof(EvtQueue, second_numbers) == 0x508 &&
                  sizeof(EvtQueue) == 0x608,
              "guest layout of EvtQueue");
static_assert(offsetof(CCameraMemento, gc_vtable) == 0 && offsetof(CCameraMemento, vec_a) == 4 &&
                  offsetof(CCameraMemento, vec_c) == 0x24 && sizeof(CCameraMemento) == 0x34,
              "guest layout of CCameraMemento");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<EvtQueue, global_id::evt_evt_queue> evt_queue_global{};
#define evt_queue (*evt_queue_global)

// The bdnz of a loop of a constant count: taken at each of its `turns` turns but the last one.
static void unrolled_loop_path(u32 turns) {
    for (u32 turn = 1; turn <= turns; turn++)
        (void)GC_TAKEN(turn < turns);
}
#define UNROLLED_LOOP_PATH(turns) unrolled_loop_path(turns)

#define ADDRESS_WORD(object) static_cast<s32>(gc::guest_address(object))

#include "evt.cpp"

#undef evt_queue
#undef ADDRESS_WORD
#undef UNROLLED_LOOP_PATH

} // namespace game_evt

GC_DECOMP_EXPORT(evt_command_push_stack_top, game_evt::EvtCommand_PushStackTop, gc::abi::flag_none);
GC_DECOMP_EXPORT(evt_do_nothing, game_evt::Evt_DoNothing, gc::abi::flag_none);
GC_DECOMP_EXPORT(evt_start, game_evt::Evt_Start, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(evt_return_one, game_evt::Evt_ReturnOne, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_14_c_camera_memento_fv,
                 gcsrc::constructor_entry<&game_evt::CCameraMemento::gc_construct_CCameraMemento>::call,
                 gc::abi::flag_none);
