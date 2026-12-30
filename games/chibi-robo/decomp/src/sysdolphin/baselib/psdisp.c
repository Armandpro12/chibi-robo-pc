/* HSD particle display (sysdolphin/baselib/psdisp.c): the colours of particle drawing, given to the GX library only
 * when they change: the TEV colour registers, then the colour channel of the lit particles.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * psdisp_exports.cpp, which binds the data and the calls below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Function names from TeamOrre/xd-decomp's
 * symbols (CC0 1.0) [hypothesis: same size and order]; the names of the data are this project's. The code was written
 * from the disassembly of both versions (identical in US and PAL, the addresses aside). */

#include "decomp/gcsrc.h"
#include "psdisp.h"

#if GC_ORIGINAL_COMPILER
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
#endif

/* A colour component at the part `place` / `length` of a fade (computed in 1/65536) from `from` to `to`. */
#define FADE(from, to, place, length) ((((from) << 16) + (((place) << 16) / (length)) * ((to) - (from))) >> 16)

/* Whether two colours differ, by all four components, or by red, green and blue only. Macros, for the order in which
 * the original reads them. */
#define COLORS_DIFFER(left, right)                                                                                     \
    (GC_TAKEN((left).r != (right).r) || GC_TAKEN((left).g != (right).g) || GC_TAKEN((left).b != (right).b) ||          \
     GC_FALLS_THROUGH((left).a != (right).a))
#define RGB_DIFFER(left, right)                                                                                        \
    (GC_TAKEN((left).r != (right).r) || GC_TAKEN((left).g != (right).g) || GC_FALLS_THROUGH((left).b != (right).b))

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
