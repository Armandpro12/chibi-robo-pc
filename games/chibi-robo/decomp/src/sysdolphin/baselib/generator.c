/* HSD particle generators (sysdolphin/baselib/generator.c): the pool of the generators, and their creation from
 * the programs of a bank.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * generator_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's
 * strings and constants are program data, defined for the original compiler only; clang reads the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Function names from TeamOrre/xd-decomp's
 * symbols (CC0 1.0) [hypothesis]; the names of the data are this project's [hypothesis]. The code was written from the
 * disassembly of both versions (identical in US and PAL, the addresses aside). */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "generator.h"
#include "particle.h"
#include "psappsrt.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the highest number of generators in use and their number, the generators in use,
 * the free ones, and five words the functions written so far only clear [hypothesis: their roles are not known]. */
extern u16 ps_generator_peak;
extern u16 ps_generator_count;
extern u32 ps_generator_cleared_word0;
extern u32 ps_generator_cleared_word1;
extern HSD_Generator* ps_generator_used;
extern HSD_Generator* ps_generator_free;
extern u32 ps_generator_cleared_word2;
extern u32 ps_generator_cleared_word3;
extern u32 ps_generator_cleared_word4;

/* Functions of other units and libraries this unit calls. */
void* HSD_Alloc(u32 size);
void* memset(void* destination, int value, u32 size);
f64 atan2(f64 y, f64 x);
f32 HSD_Randf(void);
HSD_psAppSRT* psAddGeneratorAppSRT_begin(HSD_Generator* generator, u8 flag);

/* The number given to the last generator. Its first value is the original's. */
extern u16 ps_generator_last_id;

/* Tables of the banks (particle.c): the groups of textures of each bank, the number of its programs, and these. */
extern HSD_ParticleTextureGroup** ps_bank_textures[PS_BANK_COUNT];
extern s32 ps_bank_program_counts[PS_BANK_COUNT];
extern HSD_GeneratorProgram** ps_bank_programs[PS_BANK_COUNT];

/* Constants of the C library [hypothesis on the names]. */
extern int __float_nan[];
extern int __float_min[];
extern int __float_epsilon[];
#define GENERATOR_NAN (*(f32*)__float_nan)
#define GENERATOR_FLT_MIN (*(f32*)__float_min)
#define GENERATOR_FLT_EPSILON (*(f32*)__float_epsilon)

/* The word that holds a float in memory. */
#define FLOAT_WORD(x) (*(s32*)&(x))
/* What two words of the unit are, when they are not zero [hypothesis]: ps_generator_cleared_word1, the address of a
 * pointer to the generator the new ones are put after; ps_generator_cleared_word3, a function called with a new
 * generator of a shape the unit does not know. */
#define GENERATOR_PLACE(word) ((HSD_Generator**)(word))
#define CALL_WITH_GENERATOR(word, generator) (((void (*)(HSD_Generator*))(word))(generator))
/* The address of a generator, as a word, and that of the commands of a program. */
#define ADDRESS_OF_GENERATOR(generator) ((u32)(generator))
#define PROGRAM_COMMANDS(program) ((program)->commands)
#endif

/* The number of lists of particles, and the lowest number of a generator. */
#define PS_LINK_COUNT 8
#define GENERATOR_FIRST_ID 0x100

/* Allocates `count` free generators and clears the state of the unit. When memory runs out, stops there: the counts
 * and the other words are not cleared (and the original clears the memory before it tests the pointer). */
void psInitGenerator(s32 count)
{
    s32 i;

    ps_generator_used = NULL;
    ps_generator_free = NULL;
    for (i = count - 1; GC_TAKEN(i >= 0); i--) {
        PTR(HSD_Generator) generator = GC_PTR_CAST(HSD_Generator, HSD_Alloc(sizeof(HSD_Generator)));

        memset(generator, 0, sizeof(HSD_Generator));
        if (GC_TAKEN(generator == NULL))
            return;
        generator->next = ps_generator_free;
        ps_generator_free = generator;
    }
    ps_generator_count = 0;
    ps_generator_peak = 0;
    ps_generator_cleared_word0 = 0;
    ps_generator_cleared_word2 = 0;
    ps_generator_cleared_word4 = 0;
    ps_generator_cleared_word3 = 0;
    ps_generator_cleared_word1 = 0;
}

/* Takes a free generator, puts it in the list of those in use (after the one the game chose, or after the first) and
 * gives it a new number, 0x100 at least. Null when none is free. Only inlined in the original [hypothesis on the
 * function]. */
static inline PTR(HSD_Generator) take_generator(void)
{
    PTR(HSD_Generator) generator = ps_generator_free;

    if (GC_FALLS_THROUGH(generator == NULL))
        return NULL;
    ps_generator_count++;
    if (GC_FALLS_THROUGH(ps_generator_count > ps_generator_peak))
        ps_generator_peak = ps_generator_count;
    ps_generator_free = generator->next;
    if (GC_TAKEN(ps_generator_cleared_word1 == 0) ||
        GC_FALLS_THROUGH(*GENERATOR_PLACE(ps_generator_cleared_word1) == NULL)) {
        if (GC_FALLS_THROUGH(ps_generator_used == NULL)) {
            generator->next = NULL;
            ps_generator_used = generator;
        } else {
            generator->next = ps_generator_used->next;
            ps_generator_used->next = generator;
        }
    } else {
        generator->next = (*GENERATOR_PLACE(ps_generator_cleared_word1))->next;
        (*GENERATOR_PLACE(ps_generator_cleared_word1))->next = generator;
    }
    ps_generator_last_id++;
    if (GC_FALLS_THROUGH(ps_generator_last_id < GENERATOR_FIRST_ID))
        ps_generator_last_id = GENERATOR_FIRST_ID;
    generator->id = ps_generator_last_id;
    generator->appsrt = NULL;
    generator->third_cleared_word = 0;
    return generator;
}

/* The class of a float, as the C library's fpclassify numbers it: 1 for a NaN, 2 infinite, 3 zero, 4 normal, 5
 * subnormal (the same as in particle.c: a header of the C library). */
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

/* sqrt of a float, computed in line as the C library's header does (see particle.c). */
static inline f32 square_root(f32 x)
{
    if (GC_FALLS_THROUGH(x > 0.0f)) {
        f64 estimate = MTX_FRSQRTE(x);

        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        return GC_FRSP(GC_FMUL(x, estimate));
    } else if (GC_FALLS_THROUGH(x < 0.0)) {
        return GENERATOR_NAN;
    } else if (GC_FALLS_THROUGH(class_of_float(x) == 1)) {
        return GENERATOR_NAN;
    }
    return x;
}

#define GENERATOR_HALF_PI 1.5707963705062866f
#define GENERATOR_TWO_PI 6.2831854820251465f

/* The program the generator is made from: the original reads its address again for each field. */
#define PROGRAM (ps_bank_programs[bank][index])

/* Creates a generator from the program `index` of the bank `bank`, whose particles go to the list `link_no`. Null when
 * there is no such list, bank or program, or no free generator. */
PTR(HSD_Generator) psCreateGeneratorFromBank(s32 link_no, s32 bank, s32 index)
{
    PTR(HSD_Generator) generator;

    if (GC_FALLS_THROUGH(bank >= PS_BANK_COUNT))
        return NULL;
    if (GC_FALLS_THROUGH(link_no >= PS_LINK_COUNT))
        return NULL;
    if (GC_FALLS_THROUGH(index >= ps_bank_program_counts[bank]))
        return NULL;
    if (GC_FALLS_THROUGH(PROGRAM == NULL))
        return NULL;

    generator = take_generator();
    if (GC_FALLS_THROUGH(generator != NULL)) {
        generator->type = PROGRAM->type;
        generator->bank = bank;
        generator->link_no = link_no;
        generator->kind = PROGRAM->kind;
        generator->texture_group = PROGRAM->texture_group;
        generator->second_half_word = PROGRAM->second_half_word;
        generator->first_half_word = PROGRAM->first_half_word;
        generator->position.x = generator->position.y = generator->position.z = 0.0f;
        generator->velocity.x = PROGRAM->velocity.x;
        generator->velocity.y = PROGRAM->velocity.y;
        generator->velocity.z = PROGRAM->velocity.z;
        generator->first_number = PROGRAM->first_number;
        generator->second_number = PROGRAM->second_number;
        generator->fifth_number = PROGRAM->fifth_number;
        generator->commands = PROGRAM_COMMANDS(PROGRAM);
        generator->third_number = PROGRAM->third_number;
        generator->fourth_number = PROGRAM->fourth_number;
        generator->rate = PROGRAM->rate;

        if (GC_FALLS_THROUGH((generator->kind & GENERATOR_STARTS_AT_ONCE) != 0)) {
            if (GC_FALLS_THROUGH(generator->rate < 0.0f))
                generator->pending =
                    GC_FALLS_THROUGH(GC_FADDS(1.0f, generator->rate) > GENERATOR_FLT_EPSILON) ? 1.0f : 0.0f;
            else
                generator->pending = GC_FSUBS(1.0f, GENERATOR_FLT_EPSILON);
        } else {
            if (GC_FALLS_THROUGH(generator->rate < 0.0f))
                generator->pending = 0.0f;
            else
                generator->pending = HSD_Randf();
        }
        if (GC_FALLS_THROUGH(ps_bank_textures[bank][generator->texture_group] != NULL) &&
            GC_FALLS_THROUGH(ps_bank_textures[bank][generator->texture_group]->flags != 0))
            generator->kind |= GENERATOR_TEXTURE_HAS_FLAGS;
        generator->first_cleared_word = 0;
        generator->second_cleared_word = 0;

        switch (GC_PATH_JUMP_TABLE(generator->type & GENERATOR_SHAPE_MASK, GENERATOR_DIRECTION + 1)) {
        case GENERATOR_ARC_0:
        case GENERATOR_ARC_3:
        case GENERATOR_ARC_4:
            /* Two angles of zero stand for the whole turn. */
            if (GC_FALLS_THROUGH(0.0f == PROGRAM->shape_numbers[0]) &&
                GC_FALLS_THROUGH(0.0f == PROGRAM->shape_numbers[1])) {
                generator->shape.arc.first_angle = 0.0f;
                generator->shape.arc.last_angle = GENERATOR_TWO_PI;
            } else {
                generator->shape.arc.first_angle = PROGRAM->shape_numbers[0];
                generator->shape.arc.last_angle = PROGRAM->shape_numbers[1];
            }
            break;
        case GENERATOR_NUMBERS:
            generator->shape.numbers[0] = PROGRAM->shape_numbers[0];
            generator->shape.numbers[1] = PROGRAM->shape_numbers[1];
            generator->shape.numbers[2] = PROGRAM->shape_numbers[2];
            break;
        case GENERATOR_WITHOUT_NUMBERS:
            break;
        case GENERATOR_ARC_WITH_NUMBER_6:
        case GENERATOR_ARC_WITH_NUMBER_7:
            if (GC_FALLS_THROUGH(0.0f == PROGRAM->shape_numbers[0]) &&
                GC_FALLS_THROUGH(0.0f == PROGRAM->shape_numbers[1])) {
                generator->shape.arc.first_angle = 0.0f;
                generator->shape.arc.last_angle = GENERATOR_TWO_PI;
            } else {
                generator->shape.arc.first_angle = PROGRAM->shape_numbers[0];
                generator->shape.arc.last_angle = PROGRAM->shape_numbers[1];
            }
            generator->shape.arc.third_number = PROGRAM->shape_numbers[2];
            break;
        case GENERATOR_BOX:
            generator->shape.box.axes[0][0] = generator->shape.box.sides[0] = PROGRAM->shape_numbers[0];
            generator->shape.box.axes[1][1] = generator->shape.box.sides[1] = PROGRAM->shape_numbers[1];
            generator->shape.box.axes[2][2] = generator->shape.box.sides[2] = PROGRAM->shape_numbers[2];
            generator->shape.box.axes[0][1] = generator->shape.box.axes[0][2] = generator->shape.box.axes[1][0] =
                generator->shape.box.axes[1][2] = generator->shape.box.axes[2][0] = generator->shape.box.axes[2][1] =
                    0.0f;
            generator->shape.box.negative_sides = 0;
            if (GC_FALLS_THROUGH(PROGRAM->shape_numbers[0] < 0.0f))
                generator->shape.box.negative_sides |= GENERATOR_NEGATIVE_X;
            if (GC_FALLS_THROUGH(PROGRAM->shape_numbers[1] < 0.0f))
                generator->shape.box.negative_sides |= GENERATOR_NEGATIVE_Y;
            if (GC_FALLS_THROUGH(PROGRAM->shape_numbers[2] < 0.0f))
                generator->shape.box.negative_sides |= GENERATOR_NEGATIVE_Z;
            break;
        case GENERATOR_DIRECTION: {
            f32 across; /* length of the velocity in the plane of x and z */

            generator->shape.direction.speed =
                square_root(GC_FADDS(GC_FADDS(GC_FMULS(generator->velocity.x, generator->velocity.x),
                                              GC_FMULS(generator->velocity.y, generator->velocity.y)),
                                     GC_FMULS(generator->velocity.z, generator->velocity.z)));
            across = square_root(GC_FADDS(GC_FMULS(generator->velocity.x, generator->velocity.x),
                                          GC_FMULS(generator->velocity.z, generator->velocity.z)));
            if (GC_FALLS_THROUGH(across < GENERATOR_FLT_MIN)) {
                if (GC_FALLS_THROUGH(generator->velocity.y >= 0.0f))
                    generator->shape.direction.elevation = GENERATOR_HALF_PI;
                else
                    generator->shape.direction.elevation = -GENERATOR_HALF_PI;
            } else {
                generator->shape.direction.elevation = GC_FRSP(atan2(generator->velocity.y, across));
            }
            if (GC_FALLS_THROUGH(GC_FABS(generator->velocity.x) < GENERATOR_FLT_MIN)) {
                if (GC_FALLS_THROUGH(generator->velocity.z >= 0.0f))
                    generator->shape.direction.azimuth = GENERATOR_HALF_PI;
                else
                    generator->shape.direction.azimuth = -GENERATOR_HALF_PI;
            } else {
                generator->shape.direction.azimuth = GC_FRSP(atan2(generator->velocity.z, generator->velocity.x));
            }
            generator->shape.direction.first_number = PROGRAM->shape_numbers[0];
            if (GC_FALLS_THROUGH(generator->shape.direction.first_number < 0.0f)) {
                generator->shape.direction.first_number = -generator->shape.direction.first_number;
                generator->shape.direction.speed = -generator->shape.direction.speed;
            }
            generator->shape.direction.second_number = PROGRAM->shape_numbers[1];
            break;
        }
        default:
            if (GC_FALLS_THROUGH(ps_generator_cleared_word3 != 0))
                CALL_WITH_GENERATOR(ps_generator_cleared_word3, generator);
            break;
        }

        if (GC_FALLS_THROUGH((generator->kind & GENERATOR_OWN_TRANSFORM) != 0)) {
            generator->type |= GENERATOR_TYPE_OWN_TRANSFORM;
            psAddGeneratorAppSRT_begin(generator, 0);
            if (GC_FALLS_THROUGH(generator->appsrt != NULL)) {
                generator->appsrt->second_cleared_byte = 1;
                generator->appsrt->cleared_word = ADDRESS_OF_GENERATOR(generator);
            }
        }
    }
    return generator;
}
