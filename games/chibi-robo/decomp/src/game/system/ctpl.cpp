// Files of textures (game/system/ctpl.cpp): CTpl, the initialization of a texture object, the allocation function of
// the texture files.
//
// One source for two compilers (runtime/core/decomp/gcsrc.h); clang compiles it through ctpl_exports.cpp. Class names:
// the game's type descriptors (RTTI); function names say what the functions do [hypothesis], except those of the SDK.
// Function order: the original's. Written from the disassembly of both versions.
#include "decomp/gcsrc.h"
#include "ctpl.h"

#if GC_ORIGINAL_COMPILER
// The file heap of the game (another unit's variable).
extern s32 gFileHeap;

extern "C" {
s32 CTpl_ReadCheck(CTpl* self);
CTexObj* CTexObj_Init(CTexObj* self, void* image, u16 width, u16 height, u32 format, u32 wrap_s, u32 wrap_t, u8 mipmap);
void* Tpl_AllocFromFileHeap(u32 size);

void* OSAllocFromHeap(s32 heap, u32 size);
void PSMTXIdentity(Mtx34* matrix);
void GXInitTexObj(void* texture, void* image, u16 width, u16 height, u32 format, u32 wrap_s, u32 wrap_t, u8 mipmap);
void GXInitTexObjLOD(void* texture, u32 min_filter, u32 mag_filter, f32 min_lod, f32 max_lod, f32 lod_bias,
                     u8 bias_clamp, u8 edge_lod, u32 max_anisotropy);
}

// The method of the base class, called without the vtable.
#define CFile_ReadCheck(file) GC_MEMBER_CALL(file, CFile::ReadCheck)()
// The address of what a pointer of the file designates: the distance it holds, from the start of the file.
#define FILE_ADDRESS(type, distance, start) ((type*)((char*)(distance) + (u32)(start)))
#endif

// Status of the read (slot 4, ReadCheck of CFile): once the file is read, also turns the distances it holds into
// addresses.
s32 CTpl_ReadCheck(PTR(CTpl) self)
{
    s32 status = CFile_ReadCheck(self);

    if (GC_FALLS_THROUGH(status == 0)) {
        PTR(TextureTable) table = GC_PTR_CAST(TextureTable, self->buffer);
        PTR(TextureEntry) entry;
        u32 i;

        table->entries = FILE_ADDRESS(TextureEntry, table->entries, table);
        for (i = 0; GC_TAKEN(i < table->count); i++) {
            entry = table->entries + i;
            if (GC_FALLS_THROUGH(entry->texture != NULL)) {
                entry->texture = FILE_ADDRESS(TextureHeader, entry->texture, table);
                if (GC_FALLS_THROUGH(entry->texture->relocated == 0)) {
                    entry->texture->data = FILE_ADDRESS(char, entry->texture->data, table);
                    entry->texture->relocated = 1;
                }
            }
            if (GC_FALLS_THROUGH(entry->color_table != NULL)) {
                entry->color_table = FILE_ADDRESS(ColorTableHeader, entry->color_table, table);
                if (GC_FALLS_THROUGH(entry->color_table->relocated == 0)) {
                    entry->color_table->data = FILE_ADDRESS(char, entry->color_table->data, table);
                    entry->color_table->relocated = 1;
                }
            }
        }
        self->ready = 1;
    }
    return status;
}

// Makes a texture object of an image, without mipmap levels nor filter, its four matrices at the identity. Returns the
// object.
PTR(CTexObj) CTexObj_Init(PTR(CTexObj) self, PTR(void) image, u16 width, u16 height, u32 format, u32 wrap_s, u32 wrap_t,
                          u8 mipmap)
{
    GXInitTexObj(self, image, width, height, format, wrap_s, wrap_t, mipmap);
    GXInitTexObjLOD(self, 0, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    self->reset_word = 0;
    PSMTXIdentity(&self->matrices[0]);
    PSMTXIdentity(&self->matrices[1]);
    PSMTXIdentity(&self->matrices[2]);
    PSMTXIdentity(&self->matrices[3]);
    return self;
}

// Allocates `size` bytes in the file heap; null if there is no room.
PTR(void) Tpl_AllocFromFileHeap(u32 size)
{
    return OSAllocFromHeap(gFileHeap, size);
}
