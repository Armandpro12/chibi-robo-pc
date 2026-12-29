// clang companion of cfile.cpp (matching pilot P2, option A): compiles the unit's single source into the mixed
// executable.
//
// cfile.cpp is written once for two compilers (runtime/core/decomp/gcsrc.h). Here, and only here, its names are bound to
// the guest: the classes of cfile.h are guest views (vtable pointer at 0xE8, virtual calls through the guest vtable),
// the unit's data are the game's globals (addresses per version from the globals table, never in the code), the
// functions it calls are guest calls; then its functions are exported to the hooks, member functions through
// gcsrc::method_entry (the object first, as a pointer to CFile, the class that holds the vtable pointer).
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cfile {

#include "cfile.h"

static_assert(sizeof(DVDFileInfo) == 0x3C && offsetof(DVDFileInfo, length) == 0x34 &&
                  offsetof(DVDCommandBlock, user_data) == 0x2C,
              "guest layout of the SDK's DVDFileInfo");
static_assert(sizeof(ARCHandle) == 0x1C && sizeof(ARCFileInfo) == 0xC && sizeof(ARCHeader) == 0x20,
              "guest layout of the SDK's ARC structures");
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// The console's layout of the classes (cfile.h; the vtable pointer where the original compiler puts it).
static_assert(offsetof(CFile, path) == 0x3C && offsetof(CFile, entry_num) == 0xC0 && offsetof(CFile, status) == 0xD0 &&
                  offsetof(CFile, archive_file) == 0xD8 && offsetof(CFile, state) == 0xE4 &&
                  offsetof(CFile, gc_vtable) == 0xE8 && sizeof(CFile) == 0xEC,
              "guest layout of CFile");
static_assert(offsetof(CFileArchive, handle) == 0xEC && sizeof(CFileArchive) == 0x108 && sizeof(CFileA) == 0xEC,
              "guest layout of CFileArchive and CFileA");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data: the game's globals ----------------------------------------------------------------------------
constexpr gc::global<PTR(CFileArchive), global_id::cfile_current_archive> current_archive_global{};
constexpr gc::global<BE(s32), global_id::file_heap> file_heap_global{};
#define current_archive (*current_archive_global)
#define gFileHeap (*file_heap_global)

// The texts the unit passes (GC_TEXT in cfile.cpp): the game's copies.
// (The identifier is written out in each line: tools/build.py checks every global_id:: name a source uses.)
#define CFILE_TEXT(name, id, size) constexpr gc::global<gc::array<BE(char), size>, id> name{};
CFILE_TEXT(cfile_cannot_open_text, global_id::cfile_cannot_open_text, 0x15)
CFILE_TEXT(cfile_halt_text, global_id::cfile_halt_text, 0xD)
CFILE_TEXT(cfile_panic_format, global_id::cfile_panic_format, 0x5)
CFILE_TEXT(cfile_panic_prefix, global_id::cfile_panic_prefix, 0x1)
CFILE_TEXT(cfile_not_found_in_archive_text, global_id::cfile_not_found_in_archive_text, 0x1C)
CFILE_TEXT(cfile_not_found_text, global_id::cfile_not_found_text, 0x18)
CFILE_TEXT(cfile_no_memory_in_archive_text, global_id::cfile_no_memory_in_archive_text, 0x26)
CFILE_TEXT(cfile_no_memory_text, global_id::cfile_no_memory_text, 0x22)
CFILE_TEXT(cfile_cannot_read_in_archive_text, global_id::cfile_cannot_read_in_archive_text, 0x1E)
CFILE_TEXT(cfile_cannot_read_text, global_id::cfile_cannot_read_text, 0x1A)
// What the original compiler makes of __FILE__ and of ReadEx's __FUNCTION__.
CFILE_TEXT(cfile_file_name, global_id::cfile_file_name, 0xA)
CFILE_TEXT(cfile_read_ex_function_name, global_id::cfile_read_ex_function_name, 0x7)
#undef CFILE_TEXT

// --- guest functions called (arguments as gcsrc::guest_argument converts them) -------------------------------------
#define CFILE_GUEST(R, name, guest)                                                                                    \
    template <class... A> static R name(A... args) {                                                                   \
        return gcsrc::call_guest<R>(gc::guest_function<guest>{}.address(), args...);                                                          \
    }
CFILE_GUEST(void, OSReport, global_id::os_report)
CFILE_GUEST(void, DCInvalidateRange, global_id::dc_invalidate_range)
CFILE_GUEST(s32, DVDConvertPathToEntrynum, global_id::dvd_convert_path_to_entrynum)
CFILE_GUEST(s32, DVDFastOpen, global_id::dvd_fast_open)
CFILE_GUEST(s32, DVDClose, global_id::dvd_close)
CFILE_GUEST(s32, ARCInitHandle, global_id::arc_init_handle)
CFILE_GUEST(s32, ARCFastOpen, global_id::arc_fast_open)
CFILE_GUEST(s32, ARCConvertPathToEntrynum, global_id::arc_convert_path_to_entrynum)
CFILE_GUEST(u32, ARCGetStartOffset, global_id::arc_get_start_offset)
CFILE_GUEST(u32, ARCGetLength, global_id::arc_get_length)
CFILE_GUEST(s32, ARCClose, global_id::arc_close)
CFILE_GUEST(PTR(void), OSAllocFromHeap, global_id::os_alloc_from_heap)
CFILE_GUEST(void, OSFreeToHeap, global_id::os_free_to_heap)
CFILE_GUEST(void, strcpy, global_id::msl_strcpy)
CFILE_GUEST(PTR(void), HeapAllocNamed, global_id::heap_alloc_named)
CFILE_GUEST(void, HeapFreeBlock, global_id::heap_free_block)
#undef CFILE_GUEST

// The source passes sizeof (64 bits here); the original passes a word.
template <class D, class S> static void memcpy(D destination, S source, u32 size) {
    gcsrc::call_guest<void>(gc::guest_function<global_id::msl_memcpy>{}.address(), destination, source, size);
}

template <class... A> [[noreturn]] static void OSPanic(A... args) {
    gcsrc::call_guest_no_return(gc::guest_function<global_id::os_panic>{}.address(), args...);
}
#define CFILE_HALT(line)                                                                                               \
    OSReport(cfile_halt_text);                                                                                         \
    OSPanic(cfile_file_name, line, cfile_panic_format, cfile_panic_prefix, cfile_read_ex_function_name)

// The DevCom request's callback: the only one this unit passes is ReadDoneCallback, given by its guest address.
using DevComCallback = void (*)(s32 request, PTR(DVDFileInfo) info, PTR(void) unused, s32 cancelled);
static void ReadDoneCallback(s32 request, PTR(DVDFileInfo) info, PTR(void) unused, s32 cancelled);
constexpr gc::global<BE(u32), global_id::cfile_read_done_callback> read_done_callback{};
template <class D, class I>
static s32 HSD_DevComRequest(s32 entry_num, u32 source, D destination, u32 size, s32 type, s32 priority,
                             DevComCallback callback, I info) {
    if (callback != &ReadDoneCallback)
        gc::detail::fault("cfile.cpp: HSD_DevComRequest with another callback", 0u, 4u);
    return gcsrc::call_guest<s32>(gc::guest_function<global_id::hsd_dev_com_request>{}.address(), entry_num, source,
                                  destination, size, type, priority, read_done_callback.address(), info);
}

#include "cfile.cpp"

} // namespace game_cfile

using game_cfile::CFile;
using game_cfile::CFileA;
using game_cfile::CFileArchive;
using gcsrc::method_entry;

GC_DECOMP_EXPORT(cfile_archive_read_ex, method_entry<&CFileArchive::ReadEx>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(cfile_archive_read_check, method_entry<&CFileArchive::ReadCheck>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(cfile_archive_read_async, method_entry<&CFileArchive::ReadAsync>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(cfile_read_ex, method_entry<&CFile::ReadEx>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(cfile_close, method_entry<&CFile::Close>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(cfile_read, method_entry<&CFile::Read>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(cfile_read_check, method_entry<&CFile::ReadCheck>::call, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cfile_read_async, method_entry<&CFile::ReadAsync>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(cfile_convert_path_to_entrynum, method_entry<&CFile::ConvertPathToEntrynum>::call, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cfile_a_free, method_entry<&CFileA::Free>::call, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cfile_a_alloc, method_entry<&CFileA::Alloc>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(cfile_free, method_entry<&CFile::Free>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(cfile_alloc, method_entry<&CFile::Alloc>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(cfile_read_done_callback, game_cfile::ReadDoneCallback, gc::abi::flag_none);
GC_DECOMP_EXPORT(cfile_close_handle, method_entry<&CFile::CloseHandle>::call, gc::abi::flag_none);
