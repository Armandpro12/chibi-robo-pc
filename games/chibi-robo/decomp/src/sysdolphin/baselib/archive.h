/* HSD archives (sysdolphin, archive.c): types of the unit, shared by archive.c and its clang companion
 * archive_exports.cpp.
 *
 * Names and layout from cbr_decomp's archive.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0); doldecomp/melee's sysdolphin uses the same names (names only,
 * project rules). Layouts read in this game's code (both versions): offsets checked by static asserts in
 * archive_exports.cpp. */
#ifndef HSD_ARCHIVE_H
#define HSD_ARCHIVE_H

#include "decomp/gcsrc.h"

/* Start of an archive file: its size, then the sizes of its parts, which follow in this order: the data, the
 * relocations, the public symbols, the external symbols, the symbols' names. */
typedef struct HSD_ArchiveHeader {
    BE(u32) file_size;
    BE(u32) data_size; /* in bytes; the next three are numbers of entries */
    BE(u32) nb_reloc;
    BE(u32) nb_public;
    BE(u32) nb_extern;
    BE(u8) version[4];
    BE(u32) pad[2];
} HSD_ArchiveHeader;

/* A word of the data that holds a pointer (its offset in the data): an offset in the data until it is relocated. */
typedef struct HSD_ArchiveRelocationInfo {
    BE(u32) offset;
} HSD_ArchiveRelocationInfo;

/* One public symbol: where its data is (offset in `data`) and where its name is (offset in `symbols`). */
typedef struct HSD_ArchivePublicInfo {
    BE(u32) offset;
    BE(u32) symbol;
} HSD_ArchivePublicInfo;

/* One external symbol: the same two offsets. */
typedef struct HSD_ArchiveExternInfo {
    BE(u32) offset;
    BE(u32) symbol;
} HSD_ArchiveExternInfo;

/* An archive in memory (0x44 bytes): a copy of the file's header, then where its parts are. */
typedef struct HSD_Archive {
    HSD_ArchiveHeader header;
    PTR(BE(u8)) data;
    PTR(HSD_ArchiveRelocationInfo) reloc_info;
    PTR(HSD_ArchivePublicInfo) public_info;
    PTR(HSD_ArchiveExternInfo) extern_info;
    PTR(char) symbols; /* names of the symbols, one after the other */
    PTR(struct HSD_Archive) next;
    PTR(char) name;
    BE(u32) flags;
    PTR(BE(u8)) top_ptr; /* the file */
} HSD_Archive;

/* Flag set when an archive is parsed [hypothesis on its name: no code of this unit reads it]. */
enum { ARCHIVE_PARSED = 1 << 0 };

#endif /* HSD_ARCHIVE_H */
