// What the clang companions of the units of the game's objects share: the vtables that the inline constructors of
// game.h and xobjs.h store (the game's own, in its memory), and the path of the loops the original compiler unrolled.
// Included inside the companion's namespace, before the unit's header. Never seen by the original compiler.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CJObj_vtable, global_id::game_vt_5_c_jobj, 0x13)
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

// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define XOBJ_GUEST(result, name, id)                                                                                   \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }

// The bdnz of a loop of a constant count the original compiler unrolled, `turns` turns left of the unrolled loop.
[[maybe_unused]] static void unrolled_loop_path(u32 turns) {
    for (u32 turn = 1; turn <= turns; turn++)
        gc::path::taken(turn < turns);
}
#define UNROLLED_LOOP_PATH(turns) unrolled_loop_path(turns)
