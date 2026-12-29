// Clang companion of cptcldust.cpp (the dust particles): binds the unit's classes to guest memory and guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cptcldust {

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
GAME_VTABLE(CStatus_vtable, global_id::xobjs_vt_7_c_status, 0x3)
GAME_VTABLE(AnimSfx_vtable, global_id::xobjs_vt_7_anim_sfx, 0x7)
GAME_VTABLE(XObjFlags_vtable, global_id::xobjs_vt_9_x_obj_flags, 0x53)
GAME_VTABLE(XObjActor_vtable, global_id::xobjs_vt_9_x_obj_actor, 0x60)
GAME_VTABLE(XObjAttachment_vtable, global_id::xobjs_vt_14_x_obj_attachment, 0x56)
GAME_VTABLE(CPtclOne_vtable, global_id::xobjs_vt_8_c_ptcl_one, 0x6)
GAME_VTABLE(CThread_vtable, global_id::xobjs_vt_7_c_thread, 0x4)
GAME_VTABLE(CMsgQueue_vtable, global_id::xobjs_vt_9_c_msg_queue, 0x4)
GAME_VTABLE(XObjRead_vtable, global_id::xobjs_vt_8_x_obj_read, 0x8)
GAME_VTABLE(XObjReadAll_vtable, global_id::xobjs_vt_11_x_obj_read_all, 0x8)
GAME_VTABLE(XObjReadOne_vtable, global_id::xobjs_vt_11_x_obj_read_one, 0x8)
GAME_VTABLE(XObjReadAnm_vtable, global_id::xobjs_vt_11_x_obj_read_anm, 0x8)
#undef GAME_VTABLE

#include "cptcldust.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CPtclOne, word_48) == 0x48 && offsetof(CPtclOne, vec_a) == 4 &&
                  offsetof(CPtclOne, gc_vtable) == 0x4C && sizeof(ParticleSet) == 0xC,
              "guest layout of the particles");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "cptcldust.cpp"

} // namespace game_cptcldust

GC_DECOMP_EXPORT(c_ptcl_one_clear, game_cptcldust::CPtclOne_Clear, gc::abi::flag_none);
GC_DECOMP_EXPORT(particle_set_clear_all, game_cptcldust::ParticleSet_ClearAll, gc::abi::flag_path_marked);
