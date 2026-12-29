// Clang companion of msg2.cpp (the thread that works on the memory card): binds the unit's data to guest memory,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_msg2 {

// The vtables (the game's, in its memory) that the inline constructors store.
#define MSG2_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
MSG2_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
MSG2_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
MSG2_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
MSG2_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
MSG2_VTABLE(CThread_vtable, global_id::xobjs_vt_7_c_thread, 0x4)
#undef MSG2_VTABLE

#include "msg2.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(CThread, cleared_word) == 0x318 && offsetof(CThread, gc_vtable) == 0x320 &&
                  sizeof(CThread) == 0x328,
              "guest layout of CThread");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
// What __register_global_object keeps for each object: the next one in the list, its destructor, its address.
struct DestructorLink {
    BE(u32) next, destructor, object;
};
constexpr gc::global<CThread, global_id::msg2_card_thread> card_thread_global{};
#define card_thread (*card_thread_global)
constexpr gc::global<DestructorLink, global_id::msg2_card_thread_link> card_thread_link_global{};
#define card_thread_link (*card_thread_link_global)

// The destructor of the class (another unit's, not decompiled yet): only its address.
constexpr gc::guest_function<global_id::dt_7_c_thread_fv_function> destroy_thread{};
constexpr gc::guest_function<global_id::register_global_object> register_global_object_function{};
template <class T>
static void register_global_object(gc::ptr<T> object, u32 destructor, gc::ptr<DestructorLink> link) {
    gcsrc::call_guest<void>(register_global_object_function.address(), object, destructor, link);
}

#include "msg2.cpp"

#undef card_thread
#undef card_thread_link

} // namespace game_msg2

GC_DECOMP_EXPORT(card_thread_return_one, game_msg2::CardThread_ReturnOne, gc::abi::flag_none);
GC_DECOMP_EXPORT(sinit_msg2_cpp, game_msg2::construct_card_thread, gc::abi::flag_none);
