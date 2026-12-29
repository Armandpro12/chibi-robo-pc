// Clang companion of archive.c (HSD archives): binds the unit's text and the functions it calls to guest memory and
// guest code, compiles archive.c inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_archive {

#include "archive.h"

static_assert(sizeof(HSD_ArchiveHeader) == 0x20 && sizeof(HSD_Archive) == 0x44,
              "sizes the original gives to memcpy and memset");
static_assert(offsetof(HSD_ArchiveHeader, data_size) == 4 && offsetof(HSD_ArchiveHeader, nb_reloc) == 8 &&
                  offsetof(HSD_ArchiveHeader, nb_public) == 0xC && offsetof(HSD_ArchiveHeader, nb_extern) == 0x10,
              "field offsets of the header read in the original code");
static_assert(offsetof(HSD_Archive, data) == 0x20 && offsetof(HSD_Archive, reloc_info) == 0x24 &&
                  offsetof(HSD_Archive, public_info) == 0x28 && offsetof(HSD_Archive, extern_info) == 0x2C &&
                  offsetof(HSD_Archive, symbols) == 0x30 && offsetof(HSD_Archive, flags) == 0x3C &&
                  offsetof(HSD_Archive, top_ptr) == 0x40,
              "field offsets of HSD_Archive read in the original code");
static_assert(sizeof(HSD_ArchiveRelocationInfo) == 4 && sizeof(HSD_ArchivePublicInfo) == 8 &&
                  sizeof(HSD_ArchiveExternInfo) == 8 && offsetof(HSD_ArchivePublicInfo, symbol) == 4,
              "layout of the tables read in the original code");

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x41, global_id::hsd_archive_hsd_archiveparse_byte_order_mismatch>
    archive_hsd_archiveparse_byte_order_mismatch{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define ARCHIVE_GUEST(result, name, id)                                                                               \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
ARCHIVE_GUEST(void, OSReport, global_id::os_report)
ARCHIVE_GUEST(s32, strcmp, global_id::strcmp)
#undef ARCHIVE_GUEST

// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}
constexpr gc::guest_function<global_id::msl_memcpy> msl_memcpy{};
template <class D, class S> static void memcpy(D destination, S source, u32 size) {
    gcsrc::call_guest<void>(msl_memcpy.address(), destination, source, size);
}

#define CONSOLE_ADDRESS(pointer) (gc::guest_address(pointer))

#include "archive.c"

#undef CONSOLE_ADDRESS

} // namespace hsd_archive

GC_DECOMP_EXPORT(hsd_archive_parse, hsd_archive::HSD_ArchiveParse, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_archive_get_public, hsd_archive::HSD_ArchiveGetPublic, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_archive_get_public_address, hsd_archive::HSD_ArchiveGetPublicAddress, gc::abi::flag_path_marked);
