// Clang companion of xobjs.cpp (the game objects derived from XObj): binds the unit's data and the functions it calls
// to guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same
// pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjs {

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
GAME_VTABLE(CStatus_vtable, global_id::xobjs_vt_7_c_status, 0x3)
GAME_VTABLE(AnimSfx_vtable, global_id::xobjs_vt_7_anim_sfx, 0x7)
GAME_VTABLE(XObjFree_vtable, global_id::xobjs_vt_8_x_obj_free, 0x52)
GAME_VTABLE(XObjHBox_vtable, global_id::xobjs_vt_8_x_obj_h_box, 0x52)
GAME_VTABLE(XObjDust_vtable, global_id::xobjs_vt_8_x_obj_dust, 0x53)
GAME_VTABLE(XObjFlags_vtable, global_id::xobjs_vt_9_x_obj_flags, 0x53)
GAME_VTABLE(XObjSpiderBoss_vtable, global_id::xobjs_vt_14_x_obj_spider_boss, 0x53)
GAME_VTABLE(XObjSpiderSmall_vtable, global_id::xobjs_vt_15_x_obj_spider_small, 0x53)
GAME_VTABLE(XObjSpider_vtable, global_id::xobjs_vt_10_x_obj_spider, 0x53)
GAME_VTABLE(XObjActorDeca_vtable, global_id::xobjs_vt_13_x_obj_actor_deca, 0x60)
GAME_VTABLE(XObjActor_vtable, global_id::xobjs_vt_9_x_obj_actor, 0x60)
GAME_VTABLE(XObjActorTao_vtable, global_id::xobjs_vt_12_x_obj_actor_tao, 0x61)
GAME_VTABLE(XObjActorPapa_vtable, global_id::xobjs_vt_13_x_obj_actor_papa, 0x60)
GAME_VTABLE(XObjActorMama_vtable, global_id::xobjs_vt_13_x_obj_actor_mama, 0x60)
GAME_VTABLE(XObjActorJenny_vtable, global_id::xobjs_vt_14_x_obj_actor_jenny, 0x60)
GAME_VTABLE(XObjActorToy_vtable, global_id::xobjs_vt_12_x_obj_actor_toy, 0x60)
GAME_VTABLE(XObjLeticker_vtable, global_id::xobjs_vt_12_x_obj_leticker, 0x56)
GAME_VTABLE(XObjItem_vtable, global_id::xobjs_vt_8_x_obj_item, 0x54)
GAME_VTABLE(XObjCoin_vtable, global_id::xobjs_vt_8_x_obj_coin, 0x53)
GAME_VTABLE(XObjSound_vtable, global_id::xobjs_vt_9_x_obj_sound, 0x54)
GAME_VTABLE(CPtclOne_vtable, global_id::xobjs_vt_8_c_ptcl_one, 0x6)
GAME_VTABLE(CPtclDust3_vtable, global_id::xobjs_vt_10_c_ptcl_dust3, 0x6)
GAME_VTABLE(CPtclDust2_vtable, global_id::xobjs_vt_10_c_ptcl_dust2, 0x6)
GAME_VTABLE(XObjOX_vtable, global_id::xobjs_vt_6_x_obj_ox, 0x55)
GAME_VTABLE(XObjAttachment_vtable, global_id::xobjs_vt_14_x_obj_attachment, 0x56)
GAME_VTABLE(XObjRadar_vtable, global_id::xobjs_vt_9_x_obj_radar, 0x55)
GAME_VTABLE(XObjPopper_vtable, global_id::xobjs_vt_10_x_obj_popper, 0x55)
GAME_VTABLE(XObjCopter_vtable, global_id::xobjs_vt_10_x_obj_copter, 0x55)
GAME_VTABLE(XObjWireEff_vtable, global_id::xobjs_vt_11_x_obj_wire_eff, 0x52)
GAME_VTABLE(CScrnColor_vtable, global_id::xobjs_vt_10_c_scrn_color, 0x3)
GAME_VTABLE(CTrigon_vtable, global_id::xobjs_vt_7_c_trigon, 0x3)
GAME_VTABLE(XObjCamera_vtable, global_id::xobjs_vt_10_x_obj_camera, 0x52)
GAME_VTABLE(CThread_vtable, global_id::xobjs_vt_7_c_thread, 0x4)
GAME_VTABLE(CMsgQueue_vtable, global_id::xobjs_vt_9_c_msg_queue, 0x4)
GAME_VTABLE(XObjRead_vtable, global_id::xobjs_vt_8_x_obj_read, 0x8)
GAME_VTABLE(XObjReadAll_vtable, global_id::xobjs_vt_11_x_obj_read_all, 0x8)
GAME_VTABLE(XObjReadOne_vtable, global_id::xobjs_vt_11_x_obj_read_one, 0x8)
GAME_VTABLE(XObjReadAnm_vtable, global_id::xobjs_vt_11_x_obj_read_anm, 0x8)
#undef GAME_VTABLE

#include "xobjs.h"

// The unit's global objects, each one after its record in the list of the objects to destroy.
struct DestructorLink {
    BE(u32) next, destructor, object;
};
struct ThreadObjects {
    BE(u8) fields_not_used_here[0x140];
    DestructorLink read_all_link;
    BE(u32) padding_a;
    XObjReadAll read_all;
    DestructorLink read_one_link;
    BE(u32) padding_b;
    XObjReadOne read_one;
    DestructorLink read_anm_link;
    BE(u32) padding_c;
    XObjReadAnm read_anm;
};

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: where the original's constructors store the vtable pointers, and the fields the unit reaches.
constexpr std::size_t spider_shift = VERSION == 1 ? 4 : 0; // the European version's additional word
static_assert(sizeof(CStatus) == 8 && offsetof(CStatus, gc_vtable) == 4 && offsetof(AnimSfx, gc_vtable) == 0 &&
                  sizeof(XObjSharedData) == 0x204,
              "guest layout of the members");
static_assert(offsetof(CVecPair, vec_a) + offsetof(CVec, gc_vtable) == 0x14 &&
                  offsetof(CVecPair, vec_b) + offsetof(CVec, gc_vtable) == 0x24,
              "guest layout of CVecPair");
static_assert(sizeof(XObj) == 0x980 && offsetof(XObjHBox, member) == 0x988 &&
                  offsetof(XObjFlags, shared_data) == 0x980 && offsetof(XObjHolder, object) == 0x10,
              "guest layout of XObj and of the objects around one");
static_assert(sizeof(SpiderVecs) == 0x3C && offsetof(SpiderVecs, status) == 0x30, "guest layout of SpiderVecs");
static_assert(offsetof(XObjSpiderBoss, status) == 0x9B4 && offsetof(XObjSpiderBoss, anim_sfx) == 0xAA4,
              "guest layout of XObjSpiderBoss");
static_assert(offsetof(XObjSpiderSmall, status) == 0x9B4 && offsetof(XObjSpiderSmall, vecs) == 0xA4C &&
                  offsetof(XObjSpiderSmall, anim_sfx) == 0xAD4,
              "guest layout of XObjSpiderSmall");
static_assert(offsetof(XObjSpider, status) == 0x9B0 && offsetof(XObjSpider, vecs_a) == 0xA8C + spider_shift &&
                  offsetof(XObjSpider, vecs_b) == 0xAC8 + spider_shift &&
                  offsetof(XObjSpider, anim_sfx) == 0xBB4 + spider_shift,
              "guest layout of XObjSpider");
static_assert(offsetof(XObjActor, status) == 0x998 && offsetof(XObjActor, anim_sfx) == 0xA98 &&
                  offsetof(XObjActorDeca, status_a) == 0xC90 && offsetof(XObjActorDeca, status_b) == 0xC98 &&
                  offsetof(XObjActorJenny, status_a) == 0xC90 && offsetof(XObjActorJenny, status_b) == 0xC98 &&
                  offsetof(XObjActorTao, actor_status) == 0xC8C && offsetof(XObjActorPapa, actor_status) == 0xC8C &&
                  offsetof(XObjActorMama, actor_status) == 0xC8C,
              "guest layout of the characters");
static_assert(offsetof(XObjActorToy, status_a) == 0xC84 && offsetof(XObjActorToy, object_a) == 0xC90 &&
                  offsetof(XObjActorToy, object_b) == 0x1610 &&
                  offsetof(XObjActorToy, vec) + offsetof(CVec, gc_vtable) == 0x1FA0 &&
                  offsetof(XObjActorToy, status_b) == 0x2098,
              "guest layout of XObjActorToy");
static_assert(offsetof(XObjLeticker, anim_sfx) == 0xA48 && offsetof(XObjSound, anim_sfx) == 0x98C &&
                  offsetof(XObjCamera, camera) + offsetof(CCamera, gc_vtable) == 0xB10,
              "guest layout of the other objects");
static_assert(offsetof(CPtclDust3, vec_a) == 4 && offsetof(CPtclDust3, vec_c) == 0x24 &&
                  offsetof(CPtclDust3, gc_vtable) == 0x4C && offsetof(CTrigon, gc_vtable) == 0x18 &&
                  offsetof(CScrnColor, gc_vtable) == 0x30,
              "guest layout of the particles and effects");
static_assert(offsetof(CInterpolationEaseInOutHolder, vec_a) == 4 &&
                  offsetof(CInterpolationEaseInOutHolder, interpolation) == 0x14 &&
                  offsetof(CInterpolationEaseInOutHolder, vec_b) == 0x34,
              "guest layout of CInterpolationEaseInOutHolder");
static_assert(offsetof(XObjRead, cleared_word) == 0x318 && offsetof(XObjRead, gc_vtable) == 0x320 &&
                  offsetof(XObjRead, queue) + offsetof(CMsgQueue, gc_vtable) == 0x34C &&
                  offsetof(CMsgQueue, messages) == 0x20 &&
                  offsetof(ThreadObjects, read_all) == 0x150 && offsetof(ThreadObjects, read_one_link) == 0x4E0 &&
                  offsetof(ThreadObjects, read_one) == 0x4F0 && offsetof(ThreadObjects, read_anm_link) == 0x880 &&
                  offsetof(ThreadObjects, read_anm) == 0x890 && sizeof(ThreadObjects) == 0xC20,
              "guest layout of the threads");
static_assert(offsetof(CObjArchive, file) + offsetof(CFile, buffer) == 0x110 && sizeof(CObjArchive) == 0x138,
              "guest layout of CObjArchive");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<XObjSharedData, global_id::xobjs_dust_shared_data> dust_shared_data_global{};
constexpr gc::global<XObjSharedData, global_id::xobjs_item_shared_data> item_shared_data_global{};
constexpr gc::global<XObjSharedData, global_id::xobjs_coin_shared_data> coin_shared_data_global{};
constexpr gc::global<ThreadObjects, global_id::xobjs_thread_objects> thread_objects_global{};
#define dust_shared_data (*dust_shared_data_global)
#define item_shared_data (*item_shared_data_global)
#define coin_shared_data (*coin_shared_data_global)
#define thread_objects (*thread_objects_global)
constexpr gc::global<BE(s32), global_id::file_heap> file_heap_global{};
#define gFileHeap (*file_heap_global)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// The constructor of another unit is a guest call.
constexpr gc::guest_function<global_id::ct_4_x_obj_fv> construct_x_obj{};
GC_CONSTRUCTOR_OF(XObj) {
    gcsrc::call_guest<void>(construct_x_obj.address(), gc::address_of(*this));
}

// The destructors the original compiler makes for the threads (in this unit, not decompiled yet): only their addresses.
constexpr gc::guest_function<global_id::dt_11_x_obj_read_all_fv_function> destroy_read_all{};
constexpr gc::guest_function<global_id::dt_11_x_obj_read_one_fv_function> destroy_read_one{};
constexpr gc::guest_function<global_id::dt_11_x_obj_read_anm_fv_function> destroy_read_anm{};
constexpr gc::guest_function<global_id::register_global_object> register_global_object_function{};
template <class T>
static void register_global_object(gc::ptr<T> object, u32 destructor, gc::ptr<DestructorLink> link) {
    gcsrc::call_guest<void>(register_global_object_function.address(), object, destructor, link);
}

// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
struct OSMessageQueue; // the SDK's
#define XOBJS_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
XOBJS_GUEST(PTR(void), OSAllocFromHeap, global_id::os_alloc_from_heap)
XOBJS_GUEST(void, OSInitMessageQueue, global_id::os_init_message_queue)
#undef XOBJS_GUEST

#include "xobjs.cpp"

#undef dust_shared_data
#undef item_shared_data
#undef coin_shared_data
#undef thread_objects
#undef gFileHeap

} // namespace game_xobjs

using namespace game_xobjs;
using gcsrc::constructor_entry;

GC_DECOMP_EXPORT(c_msg_queue_create, game_xobjs::CMsgQueue_Create, gc::abi::flag_none);
GC_DECOMP_EXPORT(cobj_archive_find_free, game_xobjs::CObjArchive_FindFree, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ct_8_x_obj_free_fv, constructor_entry<&XObjFree::gc_construct_XObjFree>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_8_x_obj_h_box_fv, constructor_entry<&XObjHBox::gc_construct_XObjHBox>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_14_x_obj_h_box_member_fv,
                 constructor_entry<&XObjHBoxMember::gc_construct_XObjHBoxMember>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_8_x_obj_dust_fv, constructor_entry<&XObjDust::gc_construct_XObjDust>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_9_x_obj_flags_fv, constructor_entry<&XObjFlags::gc_construct_XObjFlags>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_14_x_obj_spider_boss_fv,
                 constructor_entry<&XObjSpiderBoss::gc_construct_XObjSpiderBoss>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_15_x_obj_spider_small_fv,
                 constructor_entry<&XObjSpiderSmall::gc_construct_XObjSpiderSmall>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_10_x_obj_spider_fv,
                 constructor_entry<&XObjSpider::gc_construct_XObjSpider>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_8_c_vec_pair_fv, constructor_entry<&CVecPair::gc_construct_CVecPair>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_13_x_obj_actor_deca_fv,
                 constructor_entry<&XObjActorDeca::gc_construct_XObjActorDeca>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_9_x_obj_actor_fv, constructor_entry<&XObjActor::gc_construct_XObjActor>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_12_x_obj_actor_tao_fv,
                 constructor_entry<&XObjActorTao::gc_construct_XObjActorTao>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_13_x_obj_actor_papa_fv,
                 constructor_entry<&XObjActorPapa::gc_construct_XObjActorPapa>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_13_x_obj_actor_mama_fv,
                 constructor_entry<&XObjActorMama::gc_construct_XObjActorMama>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_14_x_obj_actor_jenny_fv,
                 constructor_entry<&XObjActorJenny::gc_construct_XObjActorJenny>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_12_x_obj_actor_toy_fv,
                 constructor_entry<&XObjActorToy::gc_construct_XObjActorToy>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_12_x_obj_leticker_fv,
                 constructor_entry<&XObjLeticker::gc_construct_XObjLeticker>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_8_x_obj_item_fv, constructor_entry<&XObjItem::gc_construct_XObjItem>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_8_x_obj_coin_fv, constructor_entry<&XObjCoin::gc_construct_XObjCoin>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_9_x_obj_sound_fv, constructor_entry<&XObjSound::gc_construct_XObjSound>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_10_c_ptcl_dust3_fv,
                 constructor_entry<&CPtclDust3::gc_construct_CPtclDust3>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_10_x_obj_holder_fv,
                 constructor_entry<&XObjHolder::gc_construct_XObjHolder>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_6_x_obj_ox_fv, constructor_entry<&XObjOX::gc_construct_XObjOX>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_14_x_obj_attachment_fv,
                 constructor_entry<&XObjAttachment::gc_construct_XObjAttachment>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_9_x_obj_radar_fv, constructor_entry<&XObjRadar::gc_construct_XObjRadar>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_10_x_obj_popper_fv,
                 constructor_entry<&XObjPopper::gc_construct_XObjPopper>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_10_x_obj_copter_fv,
                 constructor_entry<&XObjCopter::gc_construct_XObjCopter>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_11_x_obj_wire_eff_fv,
                 constructor_entry<&XObjWireEff::gc_construct_XObjWireEff>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_29_c_interpolation_ease_in_out_holder_fv,
                 constructor_entry<&CInterpolationEaseInOutHolder::gc_construct_CInterpolationEaseInOutHolder>::call,
                 gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_10_c_scrn_color_fv,
                 constructor_entry<&CScrnColor::gc_construct_CScrnColor>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_10_c_ptcl_dust2_fv,
                 constructor_entry<&CPtclDust2::gc_construct_CPtclDust2>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_7_c_trigon_fv, constructor_entry<&CTrigon::gc_construct_CTrigon>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_10_x_obj_camera_fv,
                 constructor_entry<&XObjCamera::gc_construct_XObjCamera>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(sinit_xobjs_cpp, game_xobjs::construct_threads, gc::abi::flag_none);
