/* HSD particle system (sysdolphin/baselib/particle.c): the banks of particle programs, textures and shapes, the set-up
 * of the system, and helpers of the interpreter of particle programs.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * particle_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's strings
 * are program data, defined for the original compiler only; clang reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Function names from TeamOrre/xd-decomp's
 * symbols (CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules) [hypothesis];
 * psDeflectParticleVelocity, psReadCount, psGetNextParticle, psReadUnalignedFloat and the names of the data are this
 * project's [hypothesis]. The code was written from the disassembly of both versions (identical in US and PAL, the
 * addresses aside). The lines of the errors are the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "particle.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit, defined here, as in the original, so that the compiler addresses them from one
 * base: for each bank, the value given with it, its textures, its shapes and its programs; then the joints that
 * particles keep alive. */
static void* ps_bank_references[PS_BANK_COUNT];
static s32 ps_bank_texture_counts[PS_BANK_COUNT];
static HSD_ParticleTextureGroup** ps_bank_textures[PS_BANK_COUNT];
static HSD_ParticleForm** ps_bank_forms[PS_BANK_COUNT];
static s32 ps_bank_program_counts[PS_BANK_COUNT];
static s32* ps_bank_programs[PS_BANK_COUNT];
static HSD_JObj* ps_parent_jobjs[PS_PARENT_JOBJ_COUNT];

/* A word only cleared here [hypothesis: role not known], the highest number of particles in use, their number, and
 * where psReadUnalignedFloat gathers its bytes. */
extern u32 ps_unused_state;
extern u16 ps_particle_peak;
extern u16 ps_particle_count;
extern ParticleFloatBuffer ps_float_buffer;

/* Constants of the C library [hypothesis on the names]. */
extern int __float_nan[];
extern int __float_min[];
#define PARTICLE_NAN (*(f32*)__float_nan)
#define PARTICLE_FLT_MIN (*(f32*)__float_min)

/* Functions of other units and libraries this unit calls. */
s32 _psLinkInit(s32 count);
void HSD_JObjUnref(HSD_JObj* jobj);
f32 HSD_Randf(void);
void OSPanic(const char* file, s32 line, const char* format, ...);
f64 sin(f64 x);
f64 cos(f64 x);
f64 atan2(f64 y, f64 x);

/* Adds the address of the resource `base` to an offset stored in it, and reads the address that gives. */
#define RELOCATE(word, base) ((word) += (u32)(base))
#define POINTER_AT(type, word) ((type*)(word))
/* The word that holds a float in memory. */
#define FLOAT_WORD(x) (*(s32*)&(x))
/* A local the original leaves without a value for a bank of an unknown version. */
#define UNSET(type, name) type name
/* Path marks of the companion: the condition of a loop the original turned into a counted one (`first_turn`: it is
 * tested before the loop), a loop it unrolled by 8, and one of a constant count it unrolled without another branch. */
#define COUNTED_LOOP(first_turn, condition) (condition)
#define UNROLLED_BY_8_PATH(count) ((void)0)
#define UNROLLED_LOOP_PATH(turns) ((void)0)
#endif

/* Makes addresses of the offsets a bank of programs, its textures and its shapes (null if it has none) are stored
 * with, and gives the programs their number (PARTICLE_KIND_NUMBER_4). */
void psInitDataBankLocate(PTR(HSD_ParticleCommandBank) commands, PTR(HSD_ParticleTextureBank) textures,
                          PTR(HSD_ParticleFormBank) forms)
{
    s32 i;
    UNSET(s32, first);
    UNSET(s32, end);
    UNSET(PTR(BE(s32)), programs);
    PTR(PTR(HSD_ParticleTextureGroup)) groups;
    PTR(HSD_ParticleForm) form;
    PTR(BE(s32)) words;
    s32 count;
    u32 j;

    switch (GC_PATH_SWITCH(commands->version, version_path)) {
    case PARTICLE_BANK_V0:
        first = 0;
        end = GC_PTR_CAST(HSD_ParticleCommandBankV0, commands)->count;
        programs = GC_ADDRESS_OF(GC_PTR_CAST(HSD_ParticleCommandBankV0, commands)->programs[0]);
        UNROLLED_BY_8_PATH(end);
        for (i = 0; i < end; i++)
            RELOCATE(GC_PTR_CAST(HSD_ParticleCommandBankV0, commands)->programs[i], commands);
        break;
    case PARTICLE_BANK_V40:
    case PARTICLE_BANK_V41:
    case PARTICLE_BANK_V42:
    case PARTICLE_BANK_V43:
        first = commands->first;
        end = commands->count + first;
        programs = GC_ADDRESS_OF(commands->programs[0]) - first;
        for (i = 0; GC_TAKEN(i < commands->count); i++) {
            if (GC_FALLS_THROUGH(commands->programs[i] != 0))
                RELOCATE(commands->programs[i], commands);
        }
        break;
    }
    for (i = first; COUNTED_LOOP(i == first, i < end); i++) {
        if (GC_FALLS_THROUGH(POINTER_AT(HSD_ParticleProgram, programs[i]) != NULL)) {
            POINTER_AT(HSD_ParticleProgram, programs[i])->kind &= ~PARTICLE_KIND_NUMBER;
            POINTER_AT(HSD_ParticleProgram, programs[i])->kind |= PARTICLE_KIND_NUMBER_4;
        }
    }

    count = textures->group_count;
    groups = GC_ADDRESS_OF(textures->groups[0]);
    words = GC_PTR_CAST(BE(s32), textures);
    for (i = 1; COUNTED_LOOP(i == 1, i <= count); i++) {
        if (GC_FALLS_THROUGH(words[i] != 0))
            RELOCATE(words[i], textures);
    }
    for (i = 0; COUNTED_LOOP(i == 0, i < count); i++) {
        if (GC_FALLS_THROUGH(groups[i] != NULL)) {
            for (j = 0; GC_TAKEN(j < groups[i]->count); j++) {
                if (GC_FALLS_THROUGH(groups[i]->data[j] != 0))
                    RELOCATE(groups[i]->data[j], textures);
            }
            if (GC_TAKEN(groups[i]->format == GX_TF_C4) || GC_TAKEN(groups[i]->format == GX_TF_C8)
                || GC_FALLS_THROUGH(groups[i]->format == GX_TF_C14X2)) {
                if (GC_FALLS_THROUGH((groups[i]->flags & PARTICLE_TEXTURE_SHARED_PALETTE) != 0)) {
                    j = groups[i]->count;
                    if (GC_FALLS_THROUGH(groups[i]->data[j] != 0))
                        RELOCATE(groups[i]->data[j], textures);
                } else if (GC_FALLS_THROUGH(groups[i]->palette_count != 0)) {
                    for (j = groups[i]->count; GC_TAKEN(j < groups[i]->count + groups[i]->palette_count); j++) {
                        if (GC_FALLS_THROUGH(groups[i]->data[j] != 0))
                            RELOCATE(groups[i]->data[j], textures);
                    }
                } else {
                    for (j = groups[i]->count; GC_TAKEN(j < groups[i]->count * 2); j++) {
                        if (GC_FALLS_THROUGH(groups[i]->data[j] != 0))
                            RELOCATE(groups[i]->data[j], textures);
                    }
                }
            }
        }
    }

    if (GC_FALLS_THROUGH(forms != NULL)) {
        words = GC_PTR_CAST(BE(s32), forms);
        for (i = 1; COUNTED_LOOP(i == 1, i <= count); i++) {
            if (GC_FALLS_THROUGH(words[i] != 0)) {
                RELOCATE(words[i], forms);
                form = POINTER_AT(HSD_ParticleForm, words[i]);
                for (j = 0; GC_TAKEN(j < form->count); j++) {
                    if (GC_FALLS_THROUGH(form->data[j] != 0))
                        RELOCATE(form->data[j], forms);
                }
            }
        }
    }
}

/* NonMatching (CodeWarrior): the original swaps the registers of `first` and of the place in the tables. */
/* Registers the resources of the bank `bank` (nothing for a number out of the table): its programs, its textures, its
 * shapes (null if it has none) and `reference` [hypothesis: role not known]. */
void psInitDataBank(s32 bank, PTR(HSD_ParticleCommandBank) commands, PTR(HSD_ParticleTextureBank) textures,
                    PTR(void) reference, PTR(HSD_ParticleFormBank) forms)
{
    s32 first;

    if (GC_FALLS_THROUGH(bank < PS_BANK_COUNT)) {
        GC_CALL(psInitDataBankLocate)(commands, textures, forms);
        if (GC_FALLS_THROUGH(forms != NULL) && GC_FALLS_THROUGH(forms->group_count != textures->group_count))
            OSPanic(GC_TEXT(particle_file_particle_c, "particle.c"), 95,
                    GC_TEXT(particle_illigal_form_data_strange_number_of,
                            "illigal form data (strange number of group)\n"));
        ps_bank_references[bank] = reference;
        ps_bank_texture_counts[bank] = textures->group_count;
        ps_bank_textures[bank] = GC_ADDRESS_OF(textures->groups[0]);
        if (GC_FALLS_THROUGH(forms != NULL))
            ps_bank_forms[bank] = GC_ADDRESS_OF(forms->groups[0]);
        else
            ps_bank_forms[bank] = NULL;
        switch (GC_PATH_SWITCH(commands->version, version_path)) {
        case PARTICLE_BANK_V0:
            ps_bank_program_counts[bank] = GC_PTR_CAST(HSD_ParticleCommandBankV0, commands)->count;
            ps_bank_programs[bank] = GC_ADDRESS_OF(GC_PTR_CAST(HSD_ParticleCommandBankV0, commands)->programs[0]);
            break;
        case PARTICLE_BANK_V40:
        case PARTICLE_BANK_V41:
        case PARTICLE_BANK_V42:
        case PARTICLE_BANK_V43:
            first = commands->first;
            ps_bank_program_counts[bank] = commands->count + first;
            ps_bank_programs[bank] = GC_ADDRESS_OF(commands->programs[0]) - first;
            break;
        default:
            OSPanic(GC_TEXT(particle_file_particle_c, "particle.c"), 125,
                    GC_TEXT(particle_psinitdatabanks_unknown_version, "psInitDataBanks: unknown version\n"));
        }
    }
}

/* Sets up the particle system: `count` free particles, no bank, no joint kept alive. */
void psInitParticle(s32 count)
{
    s32 i;

    _psLinkInit(count);
    ps_particle_count = 0;
    ps_particle_peak = 0;
    for (i = 0; i < PS_BANK_COUNT; i++) {
        ps_bank_program_counts[i] = 0;
        ps_bank_texture_counts[i] = 0;
        ps_bank_programs[i] = NULL;
        ps_bank_textures[i] = NULL;
        ps_bank_forms[i] = NULL;
        ps_bank_references[i] = NULL;
    }
    UNROLLED_LOOP_PATH(8);
    ps_unused_state = 0;
    for (i = 0; i < PS_PARENT_JOBJ_COUNT; i++)
        ps_parent_jobjs[i] = NULL;
}

/* Gives back the reference `particle` holds to a joint, if it holds one. */
void psDeletePntJObjwithParticle(PTR(HSD_Particle) particle)
{
    u32 kind = particle->kind;

    if (GC_FALLS_THROUGH((kind & PARTICLE_HAS_PARENT_JOBJ) != 0)) {
        u32 i = kind >> PARTICLE_PARENT_JOBJ_SHIFT & PARTICLE_PARENT_JOBJ_MASK;

        if (GC_FALLS_THROUGH(ps_parent_jobjs[i] != NULL)) {
            HSD_JObjUnref(ps_parent_jobjs[i]);
            ps_parent_jobjs[i] = NULL;
        }
    }
}

/* Reads a float (big-endian, not aligned) from the program at `stream` into `*value`; returns the position after it. */
PTR(BE(u8)) psReadUnalignedFloat(PTR(BE(u8)) stream, PTR(BE(f32)) value)
{
    ps_float_buffer.bytes[0] = *stream++;
    ps_float_buffer.bytes[1] = *stream++;
    ps_float_buffer.bytes[2] = *stream++;
    ps_float_buffer.bytes[3] = *stream++;
    *value = ps_float_buffer.value;
    return stream;
}

/* Reads a count from the program at `stream` into `*count` and returns the position after it: one byte, or, when that
 * byte has its top bit set, two bytes holding a 15-bit big-endian value (the top bit of the first byte is dropped).
 * The first byte is written to `*count` and read back from it before the second one is read. */
PTR(BE(u8)) psReadCount(PTR(BE(u8)) stream, PTR(BE(u16)) count)
{
    *count = *stream++;
    if (GC_FALLS_THROUGH((*count & 0x80) != 0))
        *count = (*count << 8 & 0x7F00) + *stream++;
    return stream;
}

/* The class of a float, as the C library's fpclassify numbers it: 1 for a NaN, 2 infinite, 3 zero, 4 normal, 5
 * subnormal. */
static inline s32 class_of_float(f32 x)
{
    switch (GC_PATH_SWITCH(FLOAT_WORD(x) & 0x7F800000, exponent_path)) {
    case 0x7F800000:
        if (GC_FALLS_THROUGH((FLOAT_WORD(x) & 0x007FFFFF) != 0))
            return 1;
        else
            return 2;
    case 0:
        if (GC_FALLS_THROUGH((FLOAT_WORD(x) & 0x007FFFFF) != 0))
            return 5;
        else
            return 3;
    }
    return 4;
}

/* sqrt of a float, computed in line as the C library's header does: three Newton steps from the CPU's estimate of
 * 1 / sqrt(x), in double precision, then x times the result rounded to single precision. Below zero and for a NaN: the
 * C library's NaN. x itself when it is zero. */
static inline f32 square_root(f32 x)
{
    if (GC_FALLS_THROUGH(x > 0.0f)) {
        f64 estimate = MTX_FRSQRTE(x);

        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        return GC_FRSP(GC_FMUL(x, estimate));
    } else if (GC_FALLS_THROUGH(x < 0.0)) {
        return PARTICLE_NAN;
    } else if (GC_FALLS_THROUGH(class_of_float(x) == 1)) {
        return PARTICLE_NAN;
    }
    return x;
}

#define PARTICLE_HALF_PI 1.5707963705062866f

/* atan2 rounded to single precision, as the C library's header does. */
static inline f32 single_atan2(f32 y, f32 x)
{
    return GC_FRSP(atan2(y, x));
}

/* NonMatching (CodeWarrior): the original keeps the values in other registers, and copies the second angle once
 * more. */
/* Turns the velocity of `particle` by `angle` radians away from its direction, on a random side, and keeps its speed:
 * a vector of that length at `angle` from the z axis, around it by a random angle, then turned by the two rotations
 * (around x, then y) that take the z axis to the velocity. */
void psDeflectParticleVelocity(PTR(HSD_Particle) particle, f32 angle)
{
    f32 sin_x;
    f32 cos_x;
    f32 sin_y;
    f32 cos_y;
    f32 speed;
    f32 around;
    f32 side;
    f32 side_x;
    f32 side_y;
    f32 along;
    f32 rotation;
    f32 depth;
    f32 x = particle->velocity.x;
    f32 y = particle->velocity.y;
    f32 z = particle->velocity.z;

    /* The angles are straight up or down when their second coordinate is almost zero. */
    if (GC_FALLS_THROUGH(GC_FABS(z) < PARTICLE_FLT_MIN)) {
        if (GC_FALLS_THROUGH(y >= 0.0f))
            rotation = PARTICLE_HALF_PI;
        else
            rotation = -PARTICLE_HALF_PI;
    } else {
        rotation = single_atan2(y, z);
    }
    sin_x = GC_FRSP(sin(rotation));
    cos_x = GC_FRSP(cos(rotation));
    depth = MTX_FMADDS(y, sin_x, GC_FMULS(z, cos_x));
    if (GC_FALLS_THROUGH(GC_FABS(depth) < PARTICLE_FLT_MIN)) {
        if (GC_FALLS_THROUGH(x >= 0.0f))
            rotation = PARTICLE_HALF_PI;
        else
            rotation = -PARTICLE_HALF_PI;
    } else {
        rotation = single_atan2(x, depth);
    }
    sin_y = GC_FRSP(sin(rotation));
    cos_y = GC_FRSP(cos(rotation));
    speed = square_root(MTX_FMADDS(z, z, MTX_FMADDS(x, x, GC_FMULS(y, y))));

    around = GC_FRSP(GC_FMUL(2.0, GC_FMUL(3.141592653589793, HSD_Randf())));
    side = GC_FMULS(speed, GC_FRSP(sin(angle)));
    side_x = GC_FMULS(side, GC_FRSP(cos(around)));
    side_y = GC_FMULS(side, GC_FRSP(sin(around)));
    along = GC_FMULS(speed, GC_FRSP(cos(angle)));

    particle->velocity.x = MTX_FMADDS(side_x, cos_y, GC_FMULS(along, sin_y));
    particle->velocity.y = MTX_FMADDS(cos_y, GC_FMULS(along, sin_x),
                                      MTX_FMADDS(sin_y, GC_FMULS(-side_x, sin_x), GC_FMULS(side_y, cos_x)));
    particle->velocity.z = MTX_FMADDS(cos_y, GC_FMULS(along, cos_x),
                                      MTX_FMSUBS(sin_y, GC_FMULS(-side_x, cos_x), GC_FMULS(side_y, sin_x)));
}

/* The particle after `particle` in its list [hypothesis on the role: not checked against its callers]. */
PTR(HSD_Particle) psGetNextParticle(PTR(HSD_Particle) particle)
{
    return particle->next;
}
