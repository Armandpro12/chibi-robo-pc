// What the units that show the textures of the display's file share (menus): a texture asked for by its number, its
// copy, its size, its two matrices. All the names are [hypothesis]. Written from the disassembly of both versions,
// where the original compiler expands each of these functions at every place that uses it.
//
// Included after the unit's declarations: MainGame, CTexObj_InitFromEntry, GXGetTexObjWidth, GXGetTexObjHeight,
// PSMTXTrans and PSMTXScale are the unit's own (its companion's under clang).
#ifndef GAME_DISPLAY_TEXTURE_H
#define GAME_DISPLAY_TEXTURE_H

#include "main_game.h"

// A copy of a texture: every field but the vtable pointer, which the original leaves alone.
#if GC_ORIGINAL_COMPILER
// The assignment the original compiler adds to the class.
#define COPY_TEXTURE(texture, source) ((texture) = *(source))
#else
static void copy_texture(CTexObj& texture, gc::ptr<const CTexObj> source) {
    const CTexObj& from = *source;
    for (u32 i = 0; i < 8; i++)
        texture.gx_texture[i] = from.gx_texture[i];
    texture.image_header = from.image_header;
    texture.color_table_header = from.color_table_header;
    for (u32 i = 0; i < 3; i++)
        texture.gx_color_table[i] = from.gx_color_table[i];
    texture.color_table_id = from.color_table_id;
    texture.reset_word = from.reset_word;
    for (u32 i = 0; i < 4; i++)
        texture.matrices[i] = from.matrices[i];
    // the original copies the matrices two words at a time
    for (u32 turn = 1; turn <= sizeof(CTexObj::matrices) / 8; turn++)
        (void)GC_TAKEN(turn < sizeof(CTexObj::matrices) / 8);
}
#define COPY_TEXTURE(texture, source) copy_texture((texture), (source))
#endif

// Makes the texture `number` of the display's file; the next call uses the same object.
static inline PTR(CTexObj) DisplayTexture(s32 number)
{
    return CTexObj_InitFromEntry(GC_ADDRESS_OF(MainGame.display_textures.texture),
                                 GC_PTR_CAST(TextureTable, MainGame.display_textures.buffer)->entries + number, 0);
}

#define TEXTURE_WIDTH(texture) ((f32)GXGetTexObjWidth(GC_ADDRESS_OF(texture)))
#define TEXTURE_HEIGHT(texture) ((f32)GXGetTexObjHeight(GC_ADDRESS_OF(texture)))

// The part of the image a texture shows: where it starts, then its size, both as parts of the whole image.
static inline void SetTextureStart(CTexObj& texture, f32 x, f32 y)
{
    PSMTXTrans(GC_ADDRESS_OF(texture.matrices[0]), x, y, 0.0f);
    texture.reset_word = 1;
}

static inline void SetTextureScale(CTexObj& texture, f32 x, f32 y)
{
    PSMTXScale(GC_ADDRESS_OF(texture.matrices[1]), x, y, 1.0f);
    texture.reset_word = 1;
}

#endif
