// Clang companion of shadow.c (HSD shadows): binds the unit's texts and the functions it calls to guest memory and
// guest code, compiles shadow.c inside a namespace, then exports its function to the gateway (option A, decisions.md
// 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_shadow {

#include "shadow.h"

static_assert(offsetof(HSD_Shadow, texture) == 8 && offsetof(HSD_TObj, imagedesc) == 0x58 &&
                  offsetof(HSD_ImageDesc, width) == 4 && offsetof(HSD_ImageDesc, height) == 6,
              "field offsets read in the original code");

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x9, global_id::hsd_shadow_file_shadow_c> shadow_file_shadow_c{};
constexpr text<0x7, global_id::hsd_shadow_shadow> shadow_shadow{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// The GX functions, with the console's argument types.
constexpr gc::guest_function<global_id::gx_set_tex_copy_src> gx_set_tex_copy_src{};
static void GXSetTexCopySrc(u16 left, u16 top, u16 width, u16 height) {
    gcsrc::call_guest<void>(gx_set_tex_copy_src.address(), left, top, width, height);
}
constexpr gc::guest_function<global_id::gx_set_tex_copy_dst> gx_set_tex_copy_dst{};
static void GXSetTexCopyDst(u16 width, u16 height, s32 format, u8 mipmap) {
    gcsrc::call_guest<void>(gx_set_tex_copy_dst.address(), width, height, format, mipmap);
}

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

#include "shadow.c"

} // namespace hsd_shadow

GC_DECOMP_EXPORT(hsd_shadow_init, hsd_shadow::HSD_ShadowInit, gc::abi::flag_path_marked);
