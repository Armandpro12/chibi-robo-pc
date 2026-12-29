/* HSD shadows (sysdolphin/baselib/shadow.c): so far, the set-up of the copy of a shadow into its texture.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * shadow_exports.cpp, which binds the texts and the calls below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from the symbol supplement of this
 * project (doldecomp/melee's sysdolphin: names only, project rules). The code was written from the disassembly of both
 * versions (identical in US and PAL, the addresses aside). The assertion line is the original's, read in its code. */

#include "decomp/gcsrc.h"
#include "shadow.h"

#if GC_ORIGINAL_COMPILER
/* Functions of other libraries this unit calls. */
void GXSetTexCopySrc(u16 left, u16 top, u16 width, u16 height);
void GXSetTexCopyDst(u16 width, u16 height, s32 format, u8 mipmap);
void __assert(char* file, s32 line, char* expression);
#endif

/* Prepares the copy of the drawn shadow into its texture: the top left corner of the frame buffer, of the size of the
 * texture's image, copied as one component. */
void HSD_ShadowInit(PTR(HSD_Shadow) shadow)
{
    PTR(HSD_ImageDesc) image;

    if (GC_FALLS_THROUGH(shadow == NULL))
        __assert(GC_TEXT(shadow_file_shadow_c, "shadow.c"), 260, GC_TEXT(shadow_shadow, "shadow"));
    image = shadow->texture->imagedesc;
    GXSetTexCopySrc(0, 0, image->width, image->height);
    GXSetTexCopyDst(image->width, image->height, GX_CTF_R8, GX_FALSE);
}
