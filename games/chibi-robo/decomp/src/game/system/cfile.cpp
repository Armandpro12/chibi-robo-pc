// Files read from the disc or from an archive (game/system/cfile.cpp): CFile, CFileArchive, CFileA (cfile.h).
//
// One source for two compilers (matching pilot P2, option A, decisions.md 2026-12-13): the console's original compiler
// checks it gives the original code, vtables and type descriptors (tools/mwcc_match.py, local only), and clang
// compiles it into the mixed executable through cfile_exports.cpp, which binds the unit's data and the functions it
// calls to guest memory and guest code. The unit's data are never defined here: the texts are the GC_TEXT literals
// (the game's copies under clang), the current archive is the game's variable in its memory.
//
// Function order: the original's (games/chibi-robo/matching.toml). Names: see cfile.h. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cfile.h"

#if GC_ORIGINAL_COMPILER
// The archive the next reads look their files up in first (set by CFileArchive::ReadAsync).
static CFileArchive* current_archive;

// The file heap of the game (another unit's variable).
extern s32 gFileHeap;

// Functions of the SDK, of the C library and of other units this unit calls.
typedef void (*DevComCallback)(s32 request, PTR(DVDFileInfo) info, PTR(void) unused, s32 cancelled);
extern "C" {
void OSReport(const char* format, ...);
void OSPanic(const char* file, s32 line, const char* format, ...);
void DCInvalidateRange(void* address, u32 size);
s32 DVDConvertPathToEntrynum(const char* path);
s32 DVDFastOpen(s32 entry_num, DVDFileInfo* info);
s32 DVDClose(DVDFileInfo* info);
s32 ARCInitHandle(void* archive, ARCHandle* handle);
s32 ARCFastOpen(ARCHandle* handle, s32 entry_num, ARCFileInfo* file);
s32 ARCConvertPathToEntrynum(ARCHandle* handle, const char* path);
u32 ARCGetStartOffset(ARCFileInfo* file);
u32 ARCGetLength(ARCFileInfo* file);
s32 ARCClose(ARCFileInfo* file);
void* OSAllocFromHeap(s32 heap, u32 size);
void OSFreeToHeap(s32 heap, void* block);
char* strcpy(char* destination, const char* source);
void* memcpy(void* destination, const void* source, u32 size);
s32 HSD_DevComRequest(s32 entry_num, u32 source, void* destination, u32 size, s32 type, s32 priority,
                      DevComCallback callback, DVDFileInfo* info);
void* HeapAllocNamed(u32 size, const char* name);
void HeapFreeBlock(void* block, s32 mode);
}

// Stops the game after a read that cannot go on: a report, then a panic that names this source line and function.
#define CFILE_HALT(line)                                                                                               \
    OSReport(GC_TEXT(cfile_halt_text, "\n!!!HALT!!!\n"));                                                             \
    OSPanic(__FILE__, line, GC_TEXT(cfile_panic_format, "%s%s"), GC_TEXT(cfile_panic_prefix, ""), __FUNCTION__)
#endif

// Size of a read rounded up to the disc's 32-byte transfer unit.
#define CFILE_ROUND_UP_32(size) (((size) + 31) & ~31)

static void ReadDoneCallback(s32 request, PTR(DVDFileInfo) info, PTR(void) unused, s32 cancelled);

inline void CFile::CloseEntry()
{
    if (entry_num >= 0) {
        entry_num = -1;
        if (archive)
            ARCClose(&archive_file);
        else
            DVDClose(this);
    }
}

// One step of the read of an archive: its 0x20-byte header first, then its header and file table (`file_start`
// bytes), which it then opens (ReadCheck). Returns 1 once done or on an error, 0 while the read goes on.
s32 CFileArchive::ReadEx(PTR(const char) path, u32 offset, u32 size)
{
    switch (state) {
    case 0:
        return 1;
    case 1:
        if (GC_MEMBER_CALL(this, CFile::ReadAsync)(path, offset, 0x20, 0) >= 0)
            state = state + 1;
        else
            return 1;
    case 2: {
        // The header's read, checked as CFile::ReadCheck does.
        if (status == 0)
            DCInvalidateRange(buffer, this->size);
        s32 header_read = status;
        if (header_read == 0) {
            size = gc::ptr_cast<ARCHeader>(buffer)->file_start;
            GC_VIRTUAL_CALL(this, Close)();
            state = 3;
        } else if (header_read < 0) {
            return 1;
        } else {
            break;
        }
    }
    case 3:
        if (GC_VIRTUAL_CALL(this, ReadAsync)(path, offset, size, 0) >= 0)
            state = state + 1;
        else
            return 1;
    case 4: {
        s32 read = GC_VIRTUAL_CALL(this, ReadCheck)();
        if (read == 0) {
            state = 0;
            return 1;
        }
        if (read < 0)
            return 1;
        break;
    }
    }
    return 0;
}

// Status of the read; once the archive is read, opens it from its buffer (closes and frees the file if it cannot).
s32 CFileArchive::ReadCheck()
{
    if (status == 0)
        DCInvalidateRange(buffer, size);
    s32 read = status;
    if (read == 0 && !ARCInitHandle(buffer, &handle)) {
        OSReport(GC_TEXT(cfile_cannot_open_text, "cannot open - '%s'!\n"), path);
        CloseEntry();
        GC_VIRTUAL_CALL(this, Free)();
        read = -4;
        state = 1;
    }
    return read;
}

// Starts the read of the archive: the current archive is closed first and is not current any more; this one becomes
// current once its read has started.
s32 CFileArchive::ReadAsync(PTR(const char) path, u32 offset, u32 size, s32 from_aram)
{
    if (current_archive)
        GC_VIRTUAL_CALL(current_archive, Close)();
    current_archive = NULL;
    s32 result = GC_MEMBER_CALL(this, CFile::ReadAsync)(path, offset, size, from_aram);
    if (result >= 0)
        current_archive = gc::address_of(*this);
    return result;
}

// One step of the read: starts it (ReadAsync), then waits for it (ReadCheck). Returns 1 once done, 0 while the read
// goes on; a read that cannot start or fails stops the game.
s32 CFile::ReadEx(PTR(const char) path, u32 offset, u32 size)
{
    switch (state) {
    case 0:
        return 1;
    case 1:
        if (GC_VIRTUAL_CALL(this, ReadAsync)(path, offset, size, 0) >= 0) {
            state = state + 1;
        } else {
            CFILE_HALT(314);
        }
    case 2: {
        s32 read = GC_VIRTUAL_CALL(this, ReadCheck)();
        if (read == 0) {
            state = 0;
            return 1;
        }
        if (read < 0) {
            CFILE_HALT(323);
        }
        break;
    }
    }
    return 0;
}

// Closes the file and frees its buffer; the next ReadEx starts a new read.
void CFile::Close()
{
    CloseEntry();
    GC_VIRTUAL_CALL(this, Free)();
    state = 1;
}

// Reads the file, waiting until the read is over.
void CFile::Read(PTR(const char) path, u32 offset, u32 size)
{
    if (GC_VIRTUAL_CALL(this, ReadAsync)(path, offset, size, 0) >= 0) {
        while (GC_VIRTUAL_CALL(this, ReadCheck)() == 1) {
        }
    }
}

// Status of the read (1: under way, 0: done, negative: error); the buffer's cache lines are invalidated once done.
s32 CFile::ReadCheck()
{
    if (GC_FALLS_THROUGH(status == 0))
        DCInvalidateRange(buffer, size);
    return status;
}

inline s32 CFile::OpenEntry()
{
    if (archive) {
        entry_num = ARCConvertPathToEntrynum(&archive->handle, path);
        if (entry_num < 0)
            return -3;
        if (!ARCFastOpen(&archive->handle, entry_num, &archive_file))
            return -4;
        size = ARCGetLength(&archive_file);
    } else {
        entry_num = DVDConvertPathToEntrynum(path);
        if (entry_num < 0)
            return -3;
        if (!DVDFastOpen(entry_num, this))
            return -4;
        size = length;
    }
    return entry_num;
}

inline s32 CFile::StartTransfer(s32 from_aram)
{
    if (from_aram) {
        // From auxiliary memory: `offset` is the source address there; the archive's file info carries the status.
        PTR(DVDFileInfo) info;
        if (archive)
            info = archive;
        else
            info = gc::address_of(*this);
        status = 1;
        info->cb.user_data = gc::address_of(status);
        HSD_DevComRequest(0, offset, buffer, CFILE_ROUND_UP_32(size), 0x19, 1, ReadDoneCallback, info);
        return 0;
    } else {
        // From the disc: an archive's file is read from the archive's own disc file, at the file's place in it.
        u32 source = offset;
        u32 rounded = CFILE_ROUND_UP_32(size);
        s32 disc_entry;
        if (archive) {
            disc_entry = archive->entry_num;
            memcpy(this, archive, sizeof(DVDFileInfo));
            source += ARCGetStartOffset(&archive_file);
        } else {
            disc_entry = entry_num;
        }
        status = 1;
        cb.user_data = gc::address_of(status);
        HSD_DevComRequest(disc_entry, source, buffer, rounded, 0x21, 1, ReadDoneCallback, this);
        return 0;
    }
}

// Opens the file (in the current archive if it has it, else on the disc), allocates its buffer and starts reading
// `size` bytes (the whole file if 0) from `offset`. Returns the read's status (1), or a negative error: -3 file not
// found, -4 cannot open, -7 no memory.
s32 CFile::ReadAsync(PTR(const char) path, u32 offset, u32 size, s32 from_aram)
{
    strcpy(this->path, path);
    s32 in_archive;
    if (current_archive)
        in_archive = (u8)(ARCConvertPathToEntrynum(&current_archive->handle, this->path) >= 0);
    else
        in_archive = 0;
    if (in_archive)
        archive = current_archive;
    else
        archive = NULL;
    if (buffer)
        GC_VIRTUAL_CALL(this, Close)();
    this->offset = offset;

    s32 result = OpenEntry();
    if (result < 0) {
        if (archive)
            OSReport(GC_TEXT(cfile_not_found_in_archive_text, "file not found - '%s//%s'!\n"), archive->path,
                     this->path);
        else
            OSReport(GC_TEXT(cfile_not_found_text, "file not found - '%s'!\n"), this->path);
        return result;
    }

    if (size)
        this->size = size;
    buffer = GC_VIRTUAL_CALL(this, Alloc)(CFILE_ROUND_UP_32(this->size));
    if (!buffer) {
        if (archive)
            OSReport(GC_TEXT(cfile_no_memory_in_archive_text, "cannot allocate memory for '%s//%s'!\n"), archive->path,
                     this->path);
        else
            OSReport(GC_TEXT(cfile_no_memory_text, "cannot allocate memory for '%s'!\n"), this->path);
        return -7;
    }

    s32 request = StartTransfer(from_aram);
    if (request < 0) {
        if (archive)
            OSReport(GC_TEXT(cfile_cannot_read_in_archive_text, "cannot read file - '%s//%s'!\n"), archive->path,
                     this->path);
        else
            OSReport(GC_TEXT(cfile_cannot_read_text, "cannot read file - '%s'!\n"), this->path);
        return request;
    }
    return status;
}

// Entry of `path` in the current archive, else on the disc; negative if neither has it.
s32 CFile::ConvertPathToEntrynum(PTR(const char) path)
{
    s32 entry = -1;
    if (GC_FALLS_THROUGH(current_archive))
        entry = ARCConvertPathToEntrynum(&current_archive->handle, path);
    if (GC_FALLS_THROUGH(entry < 0))
        entry = DVDConvertPathToEntrynum(path);
    return entry;
}

void CFileA::Free()
{
    if (GC_FALLS_THROUGH(buffer)) {
        OSFreeToHeap(gFileHeap, buffer);
        buffer = NULL;
    }
}

PTR(void) CFileA::Alloc(u32 size)
{
    return OSAllocFromHeap(gFileHeap, size);
}

void CFile::Free()
{
    if (buffer) {
        HeapFreeBlock(buffer, 1);
        buffer = NULL;
    }
}

// The buffer comes from the game's allocator, which records the file's path with it.
PTR(void) CFile::Alloc(u32 size)
{
    return HeapAllocNamed(size, path);
}

// End of a read (DevCom callback): the status word of the file whose read it was, 0 or -2 if cancelled.
static void ReadDoneCallback(s32 request, PTR(DVDFileInfo) info, PTR(void) unused, s32 cancelled)
{
    PTR(GC_VOLATILE BE(s32)) status = info->cb.user_data;
    if (cancelled)
        *status = -2;
    else
        *status = 0;
}

// Closes the open entry, if any. Returns -5 if the close failed, else 0.
s32 CFile::CloseHandle()
{
    if (entry_num >= 0) {
        entry_num = -1;
        if (archive) {
            if (!ARCClose(&archive_file))
                return -5;
        } else {
            if (!DVDClose(this))
                return -5;
        }
    }
    return 0;
}
