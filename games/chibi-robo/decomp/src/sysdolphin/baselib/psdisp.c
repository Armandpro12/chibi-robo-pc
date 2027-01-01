/* HSD particle display (sysdolphin/baselib/psdisp.c): the display of a particle that follows a transform (its place,
 * its movement, its axes and its angle on the screen), and the colours of particle drawing, given to the GX library
 * only when they change: the TEV colour registers, then the colour channel of the lit particles.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * psdisp_exports.cpp, which binds the data and the calls below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Function names from TeamOrre/xd-decomp's
 * symbols (CC0 1.0) [hypothesis: same size and order], but displayParticleWithAppSRT and displayParticleShape, named by
 * this project; the names of the data are this project's. The code was written
 * from the disassembly of both versions (identical in US and PAL, the addresses aside). */

#include "decomp/gcsrc.h"
#include "psappsrt.h"
#include "psdisp.h"

#if GC_ORIGINAL_COMPILER
/* The unit's matrices (.bss), set for a drawing pass: defined here, as in the original, so that the compiler addresses
 * them from one base. The matrix some transforms use before their translation; the one from the space of the particles
 * to the screen; the projection as GXGetProjectionv gives it, its type first (0: perspective); the matrix of the axes
 * of the images; the view matrix [hypothesis on the roles]. */
static Mtx34 psdisp_followed_mtx;
static Mtx34 psdisp_screen_mtx;
static f32 psdisp_projection[7];
static Mtx34 psdisp_axes_mtx;
static Mtx34 psdisp_view_mtx;

/* The number of the drawing pass, compared with the one of the matrix of each transform. */
u8 psdisp_pass = 0x7B;

/* Zero-initialised data of the unit: the colours last given to the GX library. */
extern GXColor psdisp_tev_color2;
extern GXColor psdisp_tev_color1;
extern GXColor psdisp_tev_color0;
extern GXColor psdisp_amb_color;
extern GXColor psdisp_mat_color;

/* Functions of other units and of the GX library this unit calls. */
void GXSetChanAmbColor(s32 chan, GXColor color);
void GXSetChanMatColor(s32 chan, GXColor color);
void GXSetTevColor(s32 reg, GXColor color);
HSD_LObj* HSD_LObjGetActiveByID(s32 id);
void HSD_MulColor(GXColor* a, GXColor* b, GXColor* result);
void HSD_MtxSRT(Mtx34* m, Vec3* scale, Vec3* rotation, Vec3* translation, Vec3* parent_scale);
void PSMTXCopy(Mtx34* source, Mtx34* result);
void PSMTXConcat(Mtx34* a, Mtx34* b, Mtx34* result);
void PSMTXScale(Mtx34* m, f32 x, f32 y, f32 z);
void PSMTXRotAxisRad(Mtx34* m, Vec3* axis, f32 angle);
void PSMTXMultVec(Mtx34* m, Vec3* source, Vec3* result);
f64 sin(f64 x);
f64 cos(f64 x);
f64 tan(f64 x);
f64 atan2(f64 y, f64 x);

/* A function of the unit that is not written yet: draws a particle from its place, its last movement and the two axes
 * of its image. */
void displayParticleShape(HSD_Particle* particle, u32 by_sides, f32 x, f32 y, f32 z, f32 move_x, f32 move_y,
                          f32 move_z, f32 first_x, f32 first_y, f32 first_z, f32 second_x, f32 second_y,
                          f32 second_z);

/* The C library's smallest normal float (its limits are words in memory). */
extern int __float_min[];
#define PSDISP_FLT_MIN (*(f32*)__float_min)
#endif

#define PSDISP_HALF_PI 1.5707963705062866f

/* A colour component at the part `place` / `length` of a fade (computed in 1/65536) from `from` to `to`. */
#define FADE(from, to, place, length) ((((from) << 16) + (((place) << 16) / (length)) * ((to) - (from))) >> 16)

/* Whether two colours differ, by all four components, or by red, green and blue only. Macros, for the order in which
 * the original reads them. */
#define COLORS_DIFFER(left, right)                                                                                     \
    (GC_TAKEN((left).r != (right).r) || GC_TAKEN((left).g != (right).g) || GC_TAKEN((left).b != (right).b) ||          \
     GC_FALLS_THROUGH((left).a != (right).a))
#define RGB_DIFFER(left, right)                                                                                        \
    (GC_TAKEN((left).r != (right).r) || GC_TAKEN((left).g != (right).g) || GC_FALLS_THROUGH((left).b != (right).b))

/* The product of a row of a matrix by a direction, then by a place (the last column added). */
#define ROW_TIMES_DIRECTION(row, x, y, z) MTX_FMADDS((row)[2], z, MTX_FMADDS((row)[0], x, GC_FMULS((row)[1], y)))
#define ROW_TIMES_PLACE(row, x, y, z) GC_FADDS((row)[3], ROW_TIMES_DIRECTION(row, x, y, z))

/* The place of a particle that orbits around its generator, in the space of the generator: on a cone or a cylinder
 * whose radius changes with the height, turned by the two tilts. Without a generator, its own position. Only inlined
 * in the original [hypothesis on the function]. */
static inline void get_orbit_place(PTR(HSD_Particle) particle, f32* x, f32* y, f32* z)
{
    PTR(HSD_Generator) generator = particle->generator;

    if (GC_FALLS_THROUGH(generator == NULL)) {
        *x = particle->position.x;
        *y = particle->position.y;
        *z = particle->position.z;
    } else {
        f32 first_sin = GC_FRSP(sin(particle->first_tilt));
        f32 second_sin = GC_FRSP(sin(particle->second_tilt));
        f32 first_cos = GC_FRSP(cos(particle->first_tilt));
        f32 second_cos = GC_FRSP(cos(particle->second_tilt));
        f32 height = GC_FSUBS(particle->velocity.z, generator->shape.numbers[0]);
        f32 angle = GC_FSUBS(particle->velocity.x, generator->first_number);
        f32 radius = generator->third_number;
        f32 slope;
        f32 across;
        f32 along;
        f32 back;

        if (GC_FALLS_THROUGH(radius < 0.0f))
            radius = -radius;
        slope = generator->fourth_number;
        if (GC_FALLS_THROUGH(slope < 0.0f))
            slope = -slope;
        radius = MTX_FMADDS(height, GC_FRSP(tan(slope)), radius);
        radius = GC_FMULS(radius, particle->velocity.y);
        across = GC_FMULS(radius, GC_FRSP(cos(angle)));
        along = GC_FMULS(radius, GC_FRSP(sin(angle)));
        back = -across;
        *x = GC_FADDS(generator->position.x, MTX_FMADDS(across, second_cos, GC_FMULS(height, second_sin)));
        *y = GC_FADDS(generator->position.y,
                      MTX_FMADDS(second_cos, GC_FMULS(height, first_sin),
                                 MTX_FMADDS(second_sin, GC_FMULS(back, first_sin), GC_FMULS(along, first_cos))));
        *z = GC_FADDS(generator->position.z,
                      MTX_FMADDS(second_cos, GC_FMULS(height, first_cos),
                                 MTX_FMSUBS(second_sin, GC_FMULS(back, first_cos), GC_FMULS(along, first_sin))));
    }
}

/* Applies to `place` the transform a particle follows: its matrix, or, when the followed matrix is used too, the
 * matrix without its translation (`turn`), the followed matrix, then the translation. Only inlined in the original
 * [hypothesis on the function]. */
static inline void apply_transform(PTR(HSD_Particle) particle, PTR(Mtx34) turn, PTR(Vec3) place)
{
    if (GC_FALLS_THROUGH(particle->appsrt->uses_followed_mtx != 0)) {
        PSMTXMultVec(turn, place, place);
        PSMTXMultVec(GC_ADDRESS_OF(psdisp_followed_mtx), place, place);
        place->x = GC_FADDS(place->x, particle->appsrt->translation.x);
        place->y = GC_FADDS(place->y, particle->appsrt->translation.y);
        place->z = GC_FADDS(place->z, particle->appsrt->translation.z);
    } else {
        PSMTXMultVec(GC_ADDRESS_OF(particle->appsrt->matrix), place, place);
    }
}

/* get_orbit_place, then the particle's transform. Only inlined in the original [hypothesis on the function]. */
static inline void get_transformed_orbit_place(PTR(HSD_Particle) particle, PTR(Mtx34) turn, PTR(Vec3) place)
{
    f32 x;
    f32 y;
    f32 z;

    get_orbit_place(particle, &x, &y, &z);
    place->x = x;
    place->y = y;
    place->z = z;
    apply_transform(particle, turn, place);
}

/* The product of the matrix `turn` by the direction (x, y, z), in place; `old_x` and `old_y` are copies of x and y. */
#define TURN_DIRECTION(turn, x, y, z, old_x, old_y)                                                                    \
    ((x) = MTX_FMADDS((turn).rows[0][2], z, MTX_FMADDS((turn).rows[0][0], x, GC_FMULS((turn).rows[0][1], y))),         \
     (y) = MTX_FMADDS((turn).rows[1][2], z, MTX_FMADDS((turn).rows[1][0], old_x, GC_FMULS((turn).rows[1][1], y))),     \
     (z) = MTX_FMADDS((turn).rows[2][2], z, MTX_FMADDS((turn).rows[2][0], old_x, GC_FMULS((turn).rows[2][1], old_y))))

/* NonMatching (CodeWarrior): the original has no `movement_shows`: a movement that does not count goes straight to the
 * line that takes the particle's own angle, which only a goto would write. */
/* Displays a particle that follows a transform: computes the matrix of the transform once for each drawing pass, the
 * place and the last movement of the particle through it, the two axes of its image (scaled by the transform and the
 * size of the particle, then turned by its angle on the screen), and draws it. With `by_sides`, the axes are the
 * sides of the image; otherwise they go from its middle to two of its corners [hypothesis on the name]. */
void displayParticleWithAppSRT(PTR(HSD_Particle) particle, u32 by_sides)
{
    GC_GUEST_LOCAL(Mtx34, turn); /* the matrix of the transform without its translation */
    GC_GUEST_LOCAL(Mtx34, scaled);
    GC_GUEST_LOCAL(Mtx34, spin);
    GC_GUEST_LOCAL(Vec3, place);
    GC_GUEST_LOCAL(Vec3, first_corner);
    GC_GUEST_LOCAL(Vec3, second_corner);
    GC_GUEST_LOCAL(Vec3, axis);
    f32 first_x;
    f32 second_x;
    f32 first_y;
    f32 second_y;
    f32 first_z;
    f32 second_z;
    f32 x;
    f32 y;
    f32 z;
    f32 move_x;
    f32 move_y;
    f32 move_z;
    f32 other_x;
    f32 other_y;
    f32 other_z;
    f32 depth;
    f32 scale;
    f32 other_depth;
    f32 other_scale;
    f32 across;
    f32 up;
    f32 angle;
    s32 movement_shows = 0;

    if (GC_FALLS_THROUGH(particle->appsrt->matrix_pass != psdisp_pass)) {
        if (GC_FALLS_THROUGH(particle->appsrt->flag != PS_APPSRT_MATRIX_KEPT))
            HSD_MtxSRT(GC_ADDRESS_OF(particle->appsrt->matrix), GC_ADDRESS_OF(particle->appsrt->scale),
                       GC_ADDRESS_OF(particle->appsrt->rotation), GC_ADDRESS_OF(particle->appsrt->translation), NULL);
        if (GC_FALLS_THROUGH(particle->appsrt->flag == PS_APPSRT_MATRIX_ONCE))
            particle->appsrt->flag = PS_APPSRT_MATRIX_KEPT;
    }
    particle->appsrt->matrix_pass = psdisp_pass;

    PSMTXCopy(GC_ADDRESS_OF(particle->appsrt->matrix), GC_ADDRESS_OF(turn));
    turn.rows[0][3] = GC_FSUBS(turn.rows[0][3], particle->appsrt->translation.x);
    turn.rows[1][3] = GC_FSUBS(turn.rows[1][3], particle->appsrt->translation.y);
    turn.rows[2][3] = GC_FSUBS(turn.rows[2][3], particle->appsrt->translation.z);

    place.x = particle->velocity.x;
    place.y = particle->velocity.y;
    place.z = particle->velocity.z;
    PSMTXMultVec(GC_ADDRESS_OF(turn), GC_ADDRESS_OF(place), GC_ADDRESS_OF(place));
    if (GC_FALLS_THROUGH(particle->appsrt->uses_followed_mtx != 0) &&
        GC_FALLS_THROUGH((particle->kind & PARTICLE_ORBITS) == 0))
        PSMTXMultVec(GC_ADDRESS_OF(psdisp_followed_mtx), GC_ADDRESS_OF(place), GC_ADDRESS_OF(place));
    move_x = place.x;
    move_y = place.y;
    move_z = place.z;

    place.x = particle->position.x;
    place.y = particle->position.y;
    place.z = particle->position.z;
    apply_transform(particle, GC_ADDRESS_OF(turn), GC_ADDRESS_OF(place));
    x = place.x;
    y = place.y;
    z = place.z;

    if (GC_FALLS_THROUGH(by_sides != 0)) {
        PSMTXScale(GC_ADDRESS_OF(scaled), particle->appsrt->scale.x, particle->appsrt->scale.y, 1.0f);
        PSMTXConcat(GC_ADDRESS_OF(psdisp_axes_mtx), GC_ADDRESS_OF(scaled), GC_ADDRESS_OF(scaled));
        first_x = GC_FMULS(scaled.rows[0][0], particle->size);
        second_x = GC_FMULS(-scaled.rows[0][1], particle->size);
        first_y = GC_FMULS(scaled.rows[1][0], particle->size);
        second_y = GC_FMULS(-scaled.rows[1][1], particle->size);
        first_z = GC_FMULS(scaled.rows[2][0], particle->size);
        second_z = GC_FMULS(-scaled.rows[2][1], particle->size);
    } else {
        first_corner.x = GC_FADDS(particle->appsrt->scale.x, psdisp_view_mtx.rows[0][3]);
        first_corner.y = GC_FADDS(particle->appsrt->scale.y, psdisp_view_mtx.rows[1][3]);
        first_corner.z = psdisp_view_mtx.rows[2][3];
        second_corner.x = GC_FADDS(particle->appsrt->scale.x, psdisp_view_mtx.rows[0][3]);
        second_corner.y = GC_FADDS(-particle->appsrt->scale.y, psdisp_view_mtx.rows[1][3]);
        second_corner.z = psdisp_view_mtx.rows[2][3];
        PSMTXMultVec(GC_ADDRESS_OF(psdisp_axes_mtx), GC_ADDRESS_OF(first_corner), GC_ADDRESS_OF(first_corner));
        first_x = GC_FMULS(first_corner.x, particle->size);
        first_y = GC_FMULS(first_corner.y, particle->size);
        first_z = GC_FMULS(first_corner.z, particle->size);
        PSMTXMultVec(GC_ADDRESS_OF(psdisp_axes_mtx), GC_ADDRESS_OF(second_corner), GC_ADDRESS_OF(second_corner));
        second_x = GC_FMULS(second_corner.x, particle->size);
        second_y = GC_FMULS(second_corner.y, particle->size);
        second_z = GC_FMULS(second_corner.z, particle->size);
    }

    /* The movement on the screen: the last one, or the way from the place on the orbit. In perspective, each end is
     * divided by its depth; an end without depth has no place on the screen, and the movement does not count. */
    if (GC_TAKEN((particle->kind & PARTICLE_ALONG_MOVEMENT) != 0) ||
        GC_FALLS_THROUGH((particle->kind & PARTICLE_TURNED_ALONG_MOVEMENT) != 0)) {
        if (GC_FALLS_THROUGH(0.0f == psdisp_projection[0])) {
            if (GC_FALLS_THROUGH((particle->kind & PARTICLE_ORBITS) != 0)) {
                get_transformed_orbit_place(particle, GC_ADDRESS_OF(turn), GC_ADDRESS_OF(place));
                other_x = place.x;
                other_y = place.y;
                other_z = place.z;
            } else {
                other_x = GC_FSUBS(x, move_x);
                other_y = GC_FSUBS(y, move_y);
                other_z = GC_FSUBS(z, move_z);
            }
            depth = ROW_TIMES_PLACE(psdisp_view_mtx.rows[2], x, y, z);
            if (GC_FALLS_THROUGH(0.0f != depth)) {
                scale = MTX_FDIVS(-1.0f, depth);
                other_depth = ROW_TIMES_PLACE(psdisp_view_mtx.rows[2], other_x, other_y, other_z);
                if (GC_FALLS_THROUGH(0.0f != other_depth)) {
                    other_scale = MTX_FDIVS(-1.0f, other_depth);
                    across = MTX_FMSUBS(scale, ROW_TIMES_PLACE(psdisp_screen_mtx.rows[0], x, y, z),
                                        GC_FMULS(other_scale, ROW_TIMES_PLACE(psdisp_screen_mtx.rows[0], other_x,
                                                                              other_y, other_z)));
                    up = MTX_FMSUBS(scale, ROW_TIMES_PLACE(psdisp_screen_mtx.rows[1], x, y, z),
                                    GC_FMULS(other_scale, ROW_TIMES_PLACE(psdisp_screen_mtx.rows[1], other_x,
                                                                          other_y, other_z)));
                    movement_shows = 1;
                }
            }
        } else {
            if (GC_FALLS_THROUGH((particle->kind & PARTICLE_ORBITS) != 0)) {
                get_transformed_orbit_place(particle, GC_ADDRESS_OF(turn), GC_ADDRESS_OF(place));
                other_x = GC_FSUBS(x, place.x);
                other_y = GC_FSUBS(y, place.y);
                other_z = GC_FSUBS(z, place.z);
                across = ROW_TIMES_DIRECTION(psdisp_screen_mtx.rows[0], other_x, other_y, other_z);
                up = ROW_TIMES_DIRECTION(psdisp_screen_mtx.rows[1], other_x, other_y, other_z);
            } else {
                across = ROW_TIMES_DIRECTION(psdisp_screen_mtx.rows[0], move_x, move_y, move_z);
                up = ROW_TIMES_DIRECTION(psdisp_screen_mtx.rows[1], move_x, move_y, move_z);
            }
            movement_shows = 1;
        }
    }

    if (movement_shows) { /* no test here in the original: its branches above come straight to one side or the other */
        if (GC_FALLS_THROUGH(GC_FABS(up) < PSDISP_FLT_MIN)) {
            if (GC_FALLS_THROUGH(across >= 0.0f))
                angle = PSDISP_HALF_PI;
            else
                angle = -PSDISP_HALF_PI;
        } else {
            angle = GC_FRSP(atan2(across, up));
        }
        if (GC_FALLS_THROUGH((particle->kind & PARTICLE_TURNED_ALONG_MOVEMENT) != 0))
            angle = GC_FADDS(angle, particle->rotation);
    } else {
        angle = particle->rotation;
    }
    if (GC_FALLS_THROUGH(GC_FABS(angle) > 0.01)) {
        f32 old_first_x = first_x;
        f32 old_first_y = first_y;
        f32 old_second_x = second_x;
        f32 old_second_y = second_y;

        axis.x = MTX_FMSUBS(first_y, second_z, GC_FMULS(first_z, second_y));
        axis.y = MTX_FMSUBS(first_z, second_x, GC_FMULS(first_x, second_z));
        axis.z = MTX_FMSUBS(first_x, second_y, GC_FMULS(first_y, second_x));
        PSMTXRotAxisRad(GC_ADDRESS_OF(spin), GC_ADDRESS_OF(axis), angle);
        TURN_DIRECTION(spin, first_x, first_y, first_z, old_first_x, old_first_y);
        TURN_DIRECTION(spin, second_x, second_y, second_z, old_second_x, old_second_y);
    }
    displayParticleShape(particle, by_sides, x, y, z, move_x, move_y, move_z, first_x, first_y, first_z, second_x,
                         second_y, second_z);
}

/* Computes the colours of a particle and gives them to the TEV colour registers: the primary colour, the secondary one
 * (black for a particle with one colour), and, for a lit particle, its material (its alpha then multiplied by the
 * primary one's for a particle with one colour). */
void setupTevReg(PTR(HSD_Particle) particle)
{
    GXColor primary;
    GXColor secondary;
    GXColor material;

    if (GC_FALLS_THROUGH(particle->primary_fade_length != 0)) {
        primary.r = FADE(particle->primary_fade_color.r, particle->primary.r,
                         particle->primary_fade_place, particle->primary_fade_length);
        primary.g = FADE(particle->primary_fade_color.g, particle->primary.g,
                         particle->primary_fade_place, particle->primary_fade_length);
        primary.b = FADE(particle->primary_fade_color.b, particle->primary.b,
                         particle->primary_fade_place, particle->primary_fade_length);
        primary.a = FADE(particle->primary_fade_color.a, particle->primary.a,
                         particle->primary_fade_place, particle->primary_fade_length);
    } else {
        primary = particle->primary;
    }

    if (GC_FALLS_THROUGH(particle->secondary_fade_length != 0)) {
        secondary.r = FADE(particle->secondary_fade_color.r, particle->secondary.r,
                           particle->secondary_fade_place, particle->secondary_fade_length);
        secondary.g = FADE(particle->secondary_fade_color.g, particle->secondary.g,
                           particle->secondary_fade_place, particle->secondary_fade_length);
        secondary.b = FADE(particle->secondary_fade_color.b, particle->secondary.b,
                           particle->secondary_fade_place, particle->secondary_fade_length);
        secondary.a = FADE(particle->secondary_fade_color.a, particle->secondary.a,
                           particle->secondary_fade_place, particle->secondary_fade_length);
    } else {
        secondary = particle->secondary;
    }

    if (GC_TAKEN((particle->kind & PARTICLE_TWO_COLORS) != 0) ||
        (GC_FALLS_THROUGH((particle->kind & PARTICLE_LIT) == 0) &&
         GC_FALLS_THROUGH((particle->kind & PARTICLE_NO_PRIMARY_REGISTER) == 0))) {
        if (COLORS_DIFFER(psdisp_tev_color0, primary)) {
            psdisp_tev_color0 = primary;
            GXSetTevColor(GX_TEVREG0, primary);
        }
        if (GC_FALLS_THROUGH((particle->kind & PARTICLE_TWO_COLORS) != 0)) {
            if (COLORS_DIFFER(psdisp_tev_color1, secondary)) {
                psdisp_tev_color1 = secondary;
                GXSetTevColor(GX_TEVREG1, secondary);
            }
        } else if (GC_TAKEN(psdisp_tev_color1.r != 0) || GC_TAKEN(psdisp_tev_color1.g != 0) ||
                   GC_TAKEN(psdisp_tev_color1.b != 0) || GC_FALLS_THROUGH(psdisp_tev_color1.a != 0)) {
            psdisp_tev_color1.r = psdisp_tev_color1.g = psdisp_tev_color1.b = psdisp_tev_color1.a = 0;
            GXSetTevColor(GX_TEVREG1, psdisp_tev_color1);
        }
    }

    if (GC_FALLS_THROUGH((particle->kind & PARTICLE_LIT) != 0)) {
        if (GC_FALLS_THROUGH(particle->material_fade_length != 0)) {
            material.r = material.g = material.b =
                FADE(particle->material_fade_shade.brightness, particle->material.brightness,
                     particle->material_fade_place, particle->material_fade_length);
            material.a = FADE(particle->material_fade_shade.alpha, particle->material.alpha,
                              particle->material_fade_place, particle->material_fade_length);
        } else {
            material.r = material.g = material.b = particle->material.brightness;
            material.a = particle->material.alpha;
        }
        if (GC_FALLS_THROUGH((particle->kind & PARTICLE_TWO_COLORS) != 0)) {
            if (COLORS_DIFFER(psdisp_tev_color2, material)) {
                psdisp_tev_color2 = material;
                GXSetTevColor(GX_TEVREG2, material);
            }
        } else {
            material.a = (material.a * primary.a) >> 8;
            if (COLORS_DIFFER(psdisp_tev_color2, material)) {
                psdisp_tev_color2 = material;
                GXSetTevColor(GX_TEVREG2, material);
            }
        }
    }
}

/* Gives a lit particle its colour channel: the material is the primary colour (white for a particle with two colours,
 * whose colours are in the TEV registers), and the ambient colour is the particle's (times the primary colour for a
 * particle with one colour) times the ambient light's, or black without an ambient light. The alpha of the white
 * material is never set: the original passes on what its stack holds there, and the comparison with the last colour
 * leaves the alpha out. */
void setupChanReg(PTR(HSD_Particle) particle)
{
    GC_GUEST_LOCAL(GXColor, material);
    GC_GUEST_LOCAL(GXColor, ambient);
    PTR(HSD_LObj) lobj;

    if (GC_FALLS_THROUGH((particle->kind & PARTICLE_LIT) != 0)) {
        if (GC_FALLS_THROUGH(particle->ambient_fade_length != 0)) {
            ambient.r = ambient.g = ambient.b =
                FADE(particle->ambient_fade_shade.brightness, particle->ambient.brightness,
                     particle->ambient_fade_place, particle->ambient_fade_length);
            ambient.a = FADE(particle->ambient_fade_shade.alpha, particle->ambient.alpha,
                             particle->ambient_fade_place, particle->ambient_fade_length);
        } else {
            ambient.r = ambient.g = ambient.b = particle->ambient.brightness;
            ambient.a = particle->ambient.alpha;
        }

        if (GC_FALLS_THROUGH((particle->kind & PARTICLE_TWO_COLORS) != 0)) {
            material.r = material.g = material.b = 0xFF;
        } else {
            if (GC_FALLS_THROUGH(particle->primary_fade_length != 0)) {
                material.r = FADE(particle->primary_fade_color.r, particle->primary.r,
                                  particle->primary_fade_place, particle->primary_fade_length);
                material.g = FADE(particle->primary_fade_color.g, particle->primary.g,
                                  particle->primary_fade_place, particle->primary_fade_length);
                material.b = FADE(particle->primary_fade_color.b, particle->primary.b,
                                  particle->primary_fade_place, particle->primary_fade_length);
                material.a = FADE(particle->primary_fade_color.a, particle->primary.a,
                                  particle->primary_fade_place, particle->primary_fade_length);
            } else {
                material = particle->primary;
            }
            ambient.r = (ambient.r * material.r) >> 8;
            ambient.g = (ambient.g * material.g) >> 8;
            ambient.b = (ambient.b * material.b) >> 8;
        }

        if (RGB_DIFFER(material, psdisp_mat_color)) {
            psdisp_mat_color = material;
            GXSetChanMatColor(GX_COLOR0, material);
        }
        lobj = HSD_LObjGetActiveByID(GX_LIGHT_AMBIENT);
        if (GC_FALLS_THROUGH(lobj != NULL))
            HSD_MulColor(GC_ADDRESS_OF(ambient), GC_ADDRESS_OF(lobj->color), GC_ADDRESS_OF(ambient));
        else
            ambient.r = ambient.g = ambient.b = 0;
        if (RGB_DIFFER(ambient, psdisp_amb_color)) {
            psdisp_amb_color = ambient;
            GXSetChanAmbColor(GX_COLOR0, ambient);
        }
    }
}
