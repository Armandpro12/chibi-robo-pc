/* HSD particle display (sysdolphin, psdisp.c): types of the unit, shared by psdisp.c and its clang companion
 * psdisp_exports.cpp.
 *
 * Particle field names: `next`, `kind` and `appsrt` from doldecomp/melee (names only, project rules), the others after
 * their use here. Layouts read in this game's code (both versions): offsets checked by static asserts in
 * psdisp_exports.cpp. */
#ifndef HSD_PSDISP_H
#define HSD_PSDISP_H

#include "decomp/gcsrc.h"
#include "lobj.h"

/* A brightness (the same for red, green and blue) and an alpha. */
typedef struct ParticleShade {
    BE(u8) brightness;
    BE(u8) alpha;
} ParticleShade;

struct HSD_psAppSRT; /* psappsrt.h */
struct HSD_Generator; /* generator.h */

/* A particle (0x9C bytes). Each of its colours is a mix of two values, `X` and `X_fade_color`:
 * X_fade_color + (X - X_fade_color) * X_fade_place / X_fade_length, or `X` alone when the length is 0. Which one is
 * the start of the fade is not known [hypothesis on the names]. */
typedef struct HSD_Particle {
    PTR(struct HSD_Particle) next;
    BE(u32) kind;                   /* flags, below */
    BE(u8) fields_before_colors[6];
    BE(u16) primary_fade_length;
    BE(u16) secondary_fade_length;
    GXColor primary;                /* TEV register 0; the colour of the lit material */
    GXColor secondary;              /* TEV register 1 */
    BE(u8) fields_not_used_here[3];
    BE(u8) link_no;                 /* the list of particles it is in */
    BE(u8) fields_before_velocity[0xE];
    Vec3 velocity;                  /* psDeflectParticleVelocity turns it; an orbit's numbers with PARTICLE_ORBITS */
    BE(f32) first_tilt;             /* the two angles of the axis of the orbit */
    BE(f32) second_tilt;
    Vec3 position;
    BE(f32) size;
    BE(f32) rotation;               /* angle on the screen */
    BE(u8) fields_after_rotation[6];
    BE(u16) material_fade_length;
    BE(u16) ambient_fade_length;
    BE(u8) fields_not_used_here_either[0xE];
    BE(u16) primary_fade_place;
    BE(u16) secondary_fade_place;
    GXColor primary_fade_color;
    GXColor secondary_fade_color;
    BE(u16) material_fade_place;
    BE(u16) ambient_fade_place;
    BE(u8) more_fields_not_used_here[4];
    ParticleShade material;         /* TEV register 2 of a lit particle */
    ParticleShade ambient;          /* ambient colour of a lit particle */
    ParticleShade material_fade_shade;
    ParticleShade ambient_fade_shade;
    BE(u8) fields_before_generator[4];
    PTR(struct HSD_Generator) generator; /* the one it orbits around, null if none */
    PTR(struct HSD_psAppSRT) appsrt; /* the transform it follows, null if none */
    BE(u8) fields_at_end[8];
} HSD_Particle;

/* HSD_Particle.kind [hypothesis on the names, from the effect here]: two colours (primary and secondary TEV registers);
 * the primary register is not used unless there are two colours; lit by the lights. */
enum {
    PARTICLE_ORBITS = 4, /* turns around its generator: `velocity` is an angle, a part of the radius and a height */
    PARTICLE_TWO_COLORS = 0x80,
    PARTICLE_NO_PRIMARY_REGISTER = 0x100000,
    PARTICLE_LIT = 0x80000000
};
/* The same: how a particle that follows a transform is turned on the screen: along its movement (the bit is also
 * PARTICLE_NO_PRIMARY_REGISTER), or along its movement and by its own angle; otherwise by its own angle. */
enum { PARTICLE_ALONG_MOVEMENT = 0x100000, PARTICLE_TURNED_ALONG_MOVEMENT = 0x200000 };

/* GX values (Dolphin SDK GXEnum.h names). */
enum { GX_COLOR0 = 0 };
enum { GX_TEVREG0 = 1, GX_TEVREG1 = 2, GX_TEVREG2 = 3 };

#endif /* HSD_PSDISP_H */
