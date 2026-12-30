/* HSD particle system (sysdolphin, particle.c): types of the unit, shared by particle.c and its clang companion
 * particle_exports.cpp.
 *
 * The names are this project's, from what the code does with each field [hypothesis]. Layout read in this game's code
 * (both versions): offsets checked by static asserts in particle_exports.cpp. The "banks" are resources of the game,
 * read from its files at run time; their addresses are stored as offsets from the start of the resource until
 * psInitDataBankLocate makes them addresses. */
#ifndef HSD_PARTICLE_H
#define HSD_PARTICLE_H

#include "decomp/gcsrc.h"
#include "jobj.h"
#include "mtx.h"
#include "psdisp.h"

/* Number of banks, and of joints particles can keep alive. */
#define PS_BANK_COUNT 64
#define PS_PARENT_JOBJ_COUNT 8

/* A program of particle commands; the unit only reaches its kind word (HSD_Particle.kind of its particles). */
typedef struct HSD_ParticleProgram {
    BE(u8) fields_not_used_here[8];
    BE(u32) kind;
} HSD_ParticleProgram;

/* A bank of programs of version PARTICLE_BANK_V40 to PARTICLE_BANK_V43: the programs `first` to `first + count - 1`. */
typedef struct HSD_ParticleCommandBank {
    BE(u16) version;
    BE(u8) fields_not_used_here[2];
    BE(s32) first;
    BE(s32) count;
    BE(s32) programs[1];
} HSD_ParticleCommandBank;

/* The same of version PARTICLE_BANK_V0: the programs 0 to `count - 1`. */
typedef struct HSD_ParticleCommandBankV0 {
    BE(u16) version;
    BE(u8) fields_not_used_here[2];
    BE(s32) count;
    BE(s32) programs[1];
} HSD_ParticleCommandBankV0;

enum { PARTICLE_BANK_V0 = 0, PARTICLE_BANK_V40 = 0x40, PARTICLE_BANK_V41, PARTICLE_BANK_V42, PARTICLE_BANK_V43 };

/* A group of textures of the same format: offsets of the images, then of the palettes. */
typedef struct HSD_ParticleTextureGroup {
    BE(u32) count;
    BE(u32) format;         /* GX texture format */
    BE(u8) fields_not_used_here[0xC];
    BE(u16) palette_count;  /* 0: one for each image */
    BE(u16) flags;
    BE(u32) data[1];
} HSD_ParticleTextureGroup;

/* HSD_ParticleTextureGroup.flags: one palette for all the images. */
enum { PARTICLE_TEXTURE_SHARED_PALETTE = 1 };
/* GX texture formats with a palette (Dolphin SDK GXEnum.h names). */
enum { GX_TF_C4 = 8, GX_TF_C8 = 9, GX_TF_C14X2 = 10 };

typedef struct HSD_ParticleTextureBank {
    BE(s32) group_count;
    PTR(HSD_ParticleTextureGroup) groups[1];
} HSD_ParticleTextureBank;

/* The shapes of a group of textures: their offsets. */
typedef struct HSD_ParticleForm {
    BE(u32) count;
    BE(u32) data[1];
} HSD_ParticleForm;

typedef struct HSD_ParticleFormBank {
    BE(s32) group_count;
    PTR(HSD_ParticleForm) groups[1];
} HSD_ParticleFormBank;

/* A float read byte by byte. */
typedef union ParticleFloatBuffer {
    BE(u8) bytes[4];
    BE(f32) value;
} ParticleFloatBuffer;

/* HSD_Particle.kind: the particle holds a reference to a joint of ps_parent_jobjs, whose number is in these bits. */
enum { PARTICLE_HAS_PARENT_JOBJ = 0x8000, PARTICLE_PARENT_JOBJ_SHIFT = 12, PARTICLE_PARENT_JOBJ_MASK = 7 };
/* HSD_ParticleProgram.kind: the bits psInitDataBankLocate clears, and the one it sets [hypothesis: a number from 0 to
 * 7, set to 4; the sort of pslist.c reads the same bits]. */
enum { PARTICLE_KIND_NUMBER = 0xE000000, PARTICLE_KIND_NUMBER_4 = 0x8000000 };

#endif /* HSD_PARTICLE_H */
