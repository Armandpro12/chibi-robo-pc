// Files read from the disc or from an archive (game/system/cfile.cpp): CFile and the two classes of the unit derived
// from it, CFileArchive (an archive whose files the next reads take) and CFileA (a file kept in another heap).
//
// One header for two compilers (matching pilot P2, option A; runtime/core/decomp/gcsrc.h): under the console's
// original compiler these are the real C++ classes, whose vtables and type descriptors it makes itself; under clang
// (cfile_exports.cpp) the same declarations give a guest view of the objects, without `virtual`, the vtable pointer
// being the explicit field where the original compiler puts it (after the fields of CFile, at 0xE8).
// Class names: the game's type descriptors (RTTI). Method and field names: [hypothesis] except ReadEx (notes/decomp.md,
// cfile.cpp); SDK structure and function names: the Dolphin SDK's (dvd.h, arc.h). Written from the disassembly of
// both versions; no code or comment copied from any project.
#ifndef GAME_SYSTEM_CFILE_H
#define GAME_SYSTEM_CFILE_H

#include "decomp/gcsrc.h"

// DVD command block of the SDK (DVDCommandBlock, 0x30 bytes); this game keeps in `user_data` the address of the status
// word its read callback writes.
struct DVDCommandBlock {
    PTR(DVDCommandBlock) next;
    PTR(DVDCommandBlock) prev;
    BE(u32) command;
    BE(s32) state;
    BE(u32) offset;
    BE(u32) length;
    PTR(void) addr;
    BE(u32) current_transfer_size;
    BE(u32) transferred_size;
    PTR(void) disk_id;
    PTR(void) callback;
    PTR(GC_VOLATILE BE(s32)) user_data;
};

// An open disc file of the SDK (DVDFileInfo, 0x3C bytes).
struct DVDFileInfo {
    DVDCommandBlock cb;
    BE(u32) start_addr;
    BE(u32) length;
    PTR(void) callback;
};

// An archive opened in memory, and a file of it (ARCHandle, 0x1C bytes; ARCFileInfo, 0xC bytes), contents read by the
// ARC library only.
struct ARCHandle {
    BE(u32) words[7];
};
struct ARCFileInfo {
    PTR(ARCHandle) handle;
    BE(u32) start_offset;
    BE(u32) length;
};

// Header of an archive file (0x20 bytes): `file_start` is where its file data start, so the header and the file
// table fit in that many bytes.
struct ARCHeader {
    BE(u32) magic;
    BE(u32) fst_start;
    BE(u32) fst_size;
    BE(u32) file_start;
    BE(u32) reserved[4];
};

class CFileArchive;

// A file read in one go into a buffer of its own, from the disc or from the current archive (CFileArchive). ReadEx is
// the step of a read that is called again until it returns 1; `state` says where it is (0: done).
class CFile : public DVDFileInfo {
public:
    // The original compiler puts the vtable pointer where the first virtual function is declared: after these.
    BE(char) path[0x84];          // the file's path, as given to ReadAsync
    BE(s32) entry_num;            // disc or archive entry of the open file; negative when none is open
    BE(u32) offset;               // where the read starts in the file (or in auxiliary memory, `from_aram`)
    BE(u32) size;                 // bytes to read
    PTR(void) buffer;             // the read data (Alloc)
    GC_VOLATILE BE(s32) status;   // 1 while the read is under way, 0 once done, negative on an error
    PTR(CFileArchive) archive;    // the archive the file is read from, or null for the disc
    ARCFileInfo archive_file;     // the file in that archive
    BE(s32) state;                // step of ReadEx (0: done)
    GC_VTABLE_POINTER

    GC_VIRTUAL_DESTRUCTOR(CFile)
    GC_CONSTRUCTOR(CFile);
    GC_VIRTUAL(Alloc, 1) PTR(void) Alloc(u32 size);
    GC_VIRTUAL(Free, 2) void Free();
    GC_VIRTUAL(ReadAsync, 3) s32 ReadAsync(PTR(const char) path, u32 offset, u32 size, s32 from_aram);
    GC_VIRTUAL(ReadCheck, 4) s32 ReadCheck();
    GC_VIRTUAL(Read, 5) void Read(PTR(const char) path, u32 offset, u32 size);
    GC_VIRTUAL(Close, 6) void Close();
    GC_VIRTUAL(ReadEx, 7) s32 ReadEx(PTR(const char) path, u32 offset, u32 size);
    s32 ConvertPathToEntrynum(PTR(const char) path);
    s32 CloseHandle();
    // Helpers inlined where they are used (no function of their own in the original): close the open entry without
    // checking the result (CloseHandle checks it); open the file of `path` (its entry, or -3 not found, -4 cannot open);
    // start the transfer of the buffer.
    void CloseEntry();
    s32 OpenEntry();
    s32 StartTransfer(s32 from_aram);

};

// An archive: once read (ReadEx), it becomes the current archive, where the next files are looked up first.
class CFileArchive : public CFile {
public:
    ARCHandle handle;

    GC_VIRTUAL_DESTRUCTOR(CFileArchive)
    GC_VIRTUAL(ReadAsync, 3) s32 ReadAsync(PTR(const char) path, u32 offset, u32 size, s32 from_aram);
    GC_VIRTUAL(ReadCheck, 4) s32 ReadCheck();
    GC_VIRTUAL(ReadEx, 7) s32 ReadEx(PTR(const char) path, u32 offset, u32 size);
};

// A file whose buffer comes from the file heap (gFileHeap) instead of the game's allocator.
class CFileA : public CFile {
public:
    GC_VIRTUAL_DESTRUCTOR(CFileA)
    GC_VIRTUAL(Alloc, 1) PTR(void) Alloc(u32 size);
    GC_VIRTUAL(Free, 2) void Free();
};

#endif
