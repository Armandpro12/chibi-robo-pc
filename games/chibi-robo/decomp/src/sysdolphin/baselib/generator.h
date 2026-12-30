/* HSD particle generators (sysdolphin, generator.c): types of the unit, shared by generator.c, psappsrt.c and their
 * clang companions.
 *
 * The names of the fields are this project's, from what the code does with each one [hypothesis]. Layout read in this
 * game's code (both versions): offsets checked by static asserts in generator_exports.cpp. */
#ifndef HSD_GENERATOR_H
#define HSD_GENERATOR_H

#include "decomp/gcsrc.h"
#include "lobj.h" /* Vec3 */

struct HSD_psAppSRT; /* psappsrt.h */

/* The program of a generator, in a bank of programs (particle.h): the first values of the generator, then the commands
 * of its particles. */
typedef struct HSD_GeneratorProgram {
    BE(u16) type;             /* GENERATOR_SHAPE_MASK and other flags */
    BE(u16) texture_group;
    BE(u16) first_half_word;  /* [hypothesis: the roles of the two half words and of the six numbers are not known] */
    BE(u16) second_half_word;
    BE(u32) kind;             /* flags of its particles (HSD_Particle.kind) and of the generator, below */
    BE(f32) first_number;
    BE(f32) second_number;
    Vec3 velocity;
    BE(f32) third_number;
    BE(f32) fourth_number;
    BE(f32) rate;
    BE(f32) fifth_number;
    BE(f32) shape_numbers[3]; /* their meaning depends on the shape */
    BE(u8) commands[4];       /* and the following ones */
} HSD_GeneratorProgram;

/* Where a generator places its particles, by shape [hypothesis on the names, from the values given here]: around a
 * circle, between two angles; from three numbers; in a box, with its three axes and a bit for each side of negative
 * length; along the velocity, as a length and the two angles of its direction. */
typedef struct GeneratorArc {
    BE(f32) first_angle;
    BE(f32) last_angle;
    BE(f32) third_number; /* GENERATOR_ARC_WITH_NUMBER only */
} GeneratorArc;

typedef struct GeneratorBox {
    BE(f32) sides[3];
    BE(f32) axes[3][3];
    BE(u16) negative_sides;
} GeneratorBox;

typedef struct GeneratorDirection {
    BE(f32) speed;         /* length of the velocity */
    BE(f32) elevation;     /* angle of the velocity above the plane of x and z */
    BE(f32) first_number;
    BE(f32) azimuth;       /* angle of the velocity in that plane, from the x axis */
    BE(f32) second_number;
} GeneratorDirection;

typedef union GeneratorShape {
    GeneratorArc arc;
    BE(f32) numbers[3];
    GeneratorBox box;
    GeneratorDirection direction;
} GeneratorShape;

/* A source of particles (0x94 bytes, the size psInitGenerator allocates). */
typedef struct HSD_Generator {
    PTR(struct HSD_Generator) next;
    BE(u32) kind;                    /* flags of its particles, and its own below */
    BE(f32) rate;                    /* particles added to `pending` at each step [hypothesis] */
    BE(f32) pending;                 /* particles to create, with a fraction [hypothesis] */
    BE(u32) first_cleared_word;      /* [hypothesis: role not known] */
    BE(u16) first_half_word;         /* this one, the next and the six numbers: from the program */
    BE(u16) type;                    /* GENERATOR_SHAPE_MASK and other flags */
    BE(u8) bank;
    BE(u8) link_no;                  /* the list of particles its particles go to */
    BE(u8) texture_group;
    BE(u8) field_not_used_here;
    BE(u16) id;                      /* copied into the transform it creates [hypothesis: identifies the effect] */
    BE(u16) second_half_word;
    PTR(BE(u8)) commands;            /* commands of its particles */
    Vec3 position;
    Vec3 velocity;
    BE(f32) first_number;
    BE(f32) second_number;
    BE(f32) fifth_number;
    BE(f32) third_number;
    BE(f32) fourth_number;
    BE(u32) second_cleared_word;     /* [hypothesis: role not known] */
    PTR(struct HSD_psAppSRT) appsrt; /* the transform it follows, null if none */
    BE(u32) third_cleared_word;      /* [hypothesis: role not known] */
    BE(u8) fields_not_used_before_shape[4];
    GeneratorShape shape;
} HSD_Generator;

/* HSD_Generator.kind [hypothesis on the names, from the effect here]: its textures have flags
 * (HSD_ParticleTextureGroup.flags); its first particle comes at its first step rather than at a random time; it gets a
 * transform of its own. */
enum { GENERATOR_TEXTURE_HAS_FLAGS = 0x10, GENERATOR_STARTS_AT_ONCE = 0x100, GENERATOR_OWN_TRANSFORM = 0x20000 };
/* HSD_Generator.type: the shape, and a flag set with a transform of its own [hypothesis on the name]. */
enum { GENERATOR_SHAPE_MASK = 0xF, GENERATOR_TYPE_OWN_TRANSFORM = 0x800 };
/* The shapes [hypothesis on the names]; another one is given to the function of the game, if there is one. */
enum {
    GENERATOR_ARC_0 = 0,
    GENERATOR_NUMBERS = 1,
    GENERATOR_WITHOUT_NUMBERS = 2,
    GENERATOR_ARC_3 = 3,
    GENERATOR_ARC_4 = 4,
    GENERATOR_BOX = 5,
    GENERATOR_ARC_WITH_NUMBER_6 = 6,
    GENERATOR_ARC_WITH_NUMBER_7 = 7,
    GENERATOR_DIRECTION = 8
};
/* GeneratorBox.negative_sides. */
enum { GENERATOR_NEGATIVE_X = 1, GENERATOR_NEGATIVE_Y = 2, GENERATOR_NEGATIVE_Z = 4 };

#endif /* HSD_GENERATOR_H */
