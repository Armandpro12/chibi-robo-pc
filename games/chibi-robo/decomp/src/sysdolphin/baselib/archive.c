/* HSD archives (sysdolphin/baselib/archive.c): a file loaded in memory with its tables of relocations and of public and
 * external symbols.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * archive_exports.cpp, which binds the text and the calls below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from cbr_decomp's archive.c and
 * archive.h (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0), TeamOrre/xd-decomp's symbols
 * (CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules) [hypothesis]; HSD_ArchiveParse names itself in
 * its message. HSD_ArchiveGetPublic is named after cbr_decomp's HSD_ArchiveGetExtern, its counterpart for the external
 * symbols [hypothesis]. The code was written from the disassembly of both versions (identical in US and PAL, the
 * addresses aside). */

#ifdef __MWERKS__
/* As the other HSD C units (see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "archive.h"

#if GC_ORIGINAL_COMPILER
/* Functions of other libraries this unit calls. */
void* memset(void* destination, int value, u32 size);
void* memcpy(void* destination, const void* source, u32 size);
int strcmp(const char* left, const char* right);
void OSReport(char* format, ...);

/* The console address a pointer holds, as the number written into the relocated data. */
#define CONSOLE_ADDRESS(pointer) ((u32)(pointer))
#endif

/* Turns the offsets stored in the archive's data into pointers. Only inlined in the original [hypothesis on the
 * function]. */
static inline void relocate(PTR(HSD_Archive) archive)
{
    u32 i;

    for (i = 0; GC_TAKEN(i < archive->header.nb_reloc); i++) { /* tested at the bottom only */
        *GC_PTR_CAST(BE(u32), archive->data + archive->reloc_info[i].offset) += CONSOLE_ADDRESS(archive->data);
    }
}

/* Fills `archive` from the archive file `src` of `file_size` bytes: where each part of the file is, then the pointers
 * of its data, stored in the file as offsets. 0, or -1 without an archive or if the header does not give the file's
 * size (a file in the other byte order). */
s32 HSD_ArchiveParse(PTR(HSD_Archive) archive, PTR(BE(u8)) src, u32 file_size)
{
    u32 offset;

    if (GC_FALLS_THROUGH(archive == NULL))
        return -1;
    memset(archive, 0, sizeof(HSD_Archive));
    archive->flags |= ARCHIVE_PARSED;
    memcpy(archive, src, sizeof(HSD_ArchiveHeader));
    if (GC_FALLS_THROUGH(archive->header.file_size != file_size)) {
        OSReport(GC_TEXT(archive_hsd_archiveparse_byte_order_mismatch,
                         "HSD_ArchiveParse: byte-order mismatch! Please check data format\n"));
        return -1;
    }

    offset = sizeof(HSD_ArchiveHeader);
    if (GC_FALLS_THROUGH(archive->header.data_size != 0)) {
        archive->data = src + offset;
        offset += archive->header.data_size;
    }
    if (GC_FALLS_THROUGH(archive->header.nb_reloc != 0)) {
        archive->reloc_info = GC_PTR_CAST(HSD_ArchiveRelocationInfo, src + offset);
        offset += archive->header.nb_reloc * (u32)sizeof(HSD_ArchiveRelocationInfo);
    }
    if (GC_FALLS_THROUGH(archive->header.nb_public != 0)) {
        archive->public_info = GC_PTR_CAST(HSD_ArchivePublicInfo, src + offset);
        offset += archive->header.nb_public * (u32)sizeof(HSD_ArchivePublicInfo);
    }
    if (GC_FALLS_THROUGH(archive->header.nb_extern != 0)) {
        archive->extern_info = GC_PTR_CAST(HSD_ArchiveExternInfo, src + offset);
        offset += archive->header.nb_extern * (u32)sizeof(HSD_ArchiveExternInfo);
    }
    if (GC_FALLS_THROUGH(offset < archive->header.file_size))
        archive->symbols = GC_PTR_CAST(char, src + offset);

    archive->top_ptr = src;
    relocate(archive);
    return 0;
}

/* The name of the public symbol number `index`, or null if there is no such symbol. */
PTR(char) HSD_ArchiveGetPublic(PTR(HSD_Archive) archive, s32 index)
{
    if (GC_TAKEN(index < 0) || GC_FALLS_THROUGH(archive->header.nb_public <= (u32)index))
        return NULL;
    return archive->symbols + archive->public_info[index].symbol;
}

/* The data of the public symbol called `symbols`, or null if there is none. */
PTR(void) HSD_ArchiveGetPublicAddress(PTR(HSD_Archive) archive, PTR(char) symbols)
{
    u32 i;

    for (i = 0; GC_TAKEN(i < archive->header.nb_public); i++) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(strcmp(archive->symbols + archive->public_info[i].symbol, symbols) == 0))
            return archive->data + archive->public_info[i].offset;
    }
    return NULL;
}
