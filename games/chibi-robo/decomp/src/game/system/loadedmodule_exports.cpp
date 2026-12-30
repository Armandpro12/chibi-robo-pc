// Clang companion of loadedmodule.cpp (the report of a loaded module): binds the texts and the function the unit uses to
// guest memory and guest code, compiles the unit inside a namespace, then exports its function to the gateway (same
// pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_loadedmodule {

#include "loadedmodule.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(ModuleHeader, numSections) == 0xC && offsetof(ModuleHeader, prolog) == 0x34 &&
                  offsetof(ModuleHeader, fixSize) == 0x48,
              "guest layout of a module's header");
static_assert(offsetof(LoadedModule, module) == 0x138 && offsetof(LoadedModule, bss) == 0x13C,
              "guest layout of LoadedModule");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x18, global_id::loadedmodule_separator> loadedmodule_separator{};
constexpr text<0xd, global_id::loadedmodule_module_08x> loadedmodule_module_08x{};
constexpr text<0xd, global_id::loadedmodule_bss_08x> loadedmodule_bss_08x{};
constexpr text<0x16, global_id::loadedmodule_id_d> loadedmodule_id_d{};
constexpr text<0x16, global_id::loadedmodule_numsections_d> loadedmodule_numsections_d{};
constexpr text<0x19, global_id::loadedmodule_sectioninfooffset_08xh> loadedmodule_sectioninfooffset_08xh{};
constexpr text<0x19, global_id::loadedmodule_nameoffset_08xh> loadedmodule_nameoffset_08xh{};
constexpr text<0x16, global_id::loadedmodule_namesize_d> loadedmodule_namesize_d{};
constexpr text<0x16, global_id::loadedmodule_version_d> loadedmodule_version_d{};
constexpr text<0x16, global_id::loadedmodule_bsssize_d> loadedmodule_bsssize_d{};
constexpr text<0x19, global_id::loadedmodule_reloffset_08xh> loadedmodule_reloffset_08xh{};
constexpr text<0x19, global_id::loadedmodule_impoffset_08xh> loadedmodule_impoffset_08xh{};
constexpr text<0x19, global_id::loadedmodule_impsize_08xh> loadedmodule_impsize_08xh{};
constexpr text<0x19, global_id::loadedmodule_prolog_08xh> loadedmodule_prolog_08xh{};
constexpr text<0x19, global_id::loadedmodule_epilog_08xh> loadedmodule_epilog_08xh{};
constexpr text<0x19, global_id::loadedmodule_unresolved_08xh> loadedmodule_unresolved_08xh{};
constexpr text<0x19, global_id::loadedmodule_align_08xh> loadedmodule_align_08xh{};
constexpr text<0x19, global_id::loadedmodule_bssalign_08xh> loadedmodule_bssalign_08xh{};
constexpr text<0x19, global_id::loadedmodule_fixsize_08xh> loadedmodule_fixsize_08xh{};
constexpr text<0x2, global_id::loadedmodule_newline> loadedmodule_newline{};

// The SDK's report function (guest code), called with the source's arguments.
constexpr gc::guest_function<global_id::os_report> OSReport_function{};
template <class... A> static void OSReport(A... args) {
    return gcsrc::call_guest<void>(OSReport_function.address(), args...);
}

#include "loadedmodule.cpp"

} // namespace game_loadedmodule

GC_DECOMP_EXPORT(loaded_module_report, game_loadedmodule::LoadedModule_Report, gc::abi::flag_path_marked);
