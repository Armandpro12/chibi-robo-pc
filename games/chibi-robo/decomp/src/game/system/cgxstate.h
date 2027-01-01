// Types of game/system/cgxstate.cpp: settings of the graphics library kept with marks of what has changed since they
// were last given to it (colour channels, a combiner stage, pixel engine).
//
// The three classes have no name in the game's type descriptors: CGX... are [hypothesis]. Each starts with a
// description of the HSD library, whose names and layouts are those of sysdolphin/baselib/tev.h and state.h (the
// original compiler cannot include them from this folder). Written from the disassembly of both versions; the layouts
// are the same in US and PAL.
#ifndef GAME_SYSTEM_CGXSTATE_H
#define GAME_SYSTEM_CGXSTATE_H

#include "decomp/gcsrc.h"
// A unit of game/ includes "system/ccircle.h" before this header: see game.h.
#ifndef GAME_SYSTEM_CCIRCLE_H
#include "ccircle.h"
#endif

// A colour channel (0x30 bytes).
struct HSD_Chan {
    PTR(HSD_Chan) next;
    BE(s32) chan;
    BE(u32) flags;
    GXColor amb_color;
    GXColor mat_color;
    BE(u8) enable;
    BE(s32) amb_src;
    BE(s32) mat_src;
    BE(s32) light_mask;
    BE(s32) diff_fn;
    BE(s32) attn_fn;
    BE(u32) last_word; // cleared with the channel; role not known yet
};

// The settings of the colour channels.
struct CGXChannels {
    HSD_Chan description;
    BE(s32) changed;
};

// The colour/alpha combiner settings of a stage.
struct HSD_TevConf {
    BE(u32) clr_op;
    BE(u32) clr_a;
    BE(u32) clr_b;
    BE(u32) clr_c;
    BE(u32) clr_d;
    BE(u32) clr_scale;
    BE(u32) clr_bias;
    BE(u8) clr_clamp;
    BE(u32) clr_out_reg;
    BE(u32) alpha_op;
    BE(u32) alpha_a;
    BE(u32) alpha_b;
    BE(u32) alpha_c;
    BE(u32) alpha_d;
    BE(u32) alpha_scale;
    BE(u32) alpha_bias;
    BE(u8) alpha_clamp;
    BE(u32) alpha_out_reg;
    BE(u32) mode;
    BE(u32) ras_swap;
    BE(u32) tex_swap;
    BE(u32) kcsel;
    BE(u32) kasel;
};

// A combiner stage (0x74 bytes). Without flags, only a preset of the graphics library is used, whose number takes the
// place of the first setting.
struct HSD_TevDesc {
    PTR(HSD_TevDesc) next;
    BE(u32) flags;
    BE(u32) stage;
    BE(u32) coord;
    BE(u32) map;
    BE(u32) color;
    union {
        BE(u32) tevmode;
        HSD_TevConf tevconf;
    } u;
};

// The settings of a combiner stage and of the texture coordinate it reads.
struct CGXTev {
    HSD_TevDesc description;
    BE(s32) stage_changed;
    BE(s32) coord_count_changed;
    BE(s32) coord_changed;
    BE(u8) coord_count; // for GXSetNumTexGens
    BE(u32) coord;      // for GXSetTexCoordGen2, as the next three
    BE(u32) coord_function;
    BE(u32) coord_source;
    BE(u32) coord_matrix;
};

// What a stage reads: the first three settings of GXSetTevOrder.
struct TevOrder {
    BE(u32) coord;
    BE(u32) map;
    BE(u32) color;
};

// What a stage computes (as GXSetTevColorOp and GXSetTevAlphaOp get it), and from what (GXSetTevColorIn...).
struct TevOperation {
    BE(u32) op;
    BE(u32) bias;
    BE(u32) scale;
    BE(u8) clamp;
    BE(u32) out_reg;
};
struct TevInputs {
    BE(u32) a;
    BE(u32) b;
    BE(u32) c;
    BE(u32) d;
};

// The settings of the pixel engine (0xC bytes): blending, alpha and depth tests.
struct HSD_PEDesc {
    BE(u8) flags; // the PE_* values below
    BE(u8) ref0;
    BE(u8) ref1;
    BE(u8) dst_alpha;
    BE(u8) type;
    BE(u8) src_factor;
    BE(u8) dst_factor;
    BE(u8) logic_op;
    BE(u8) z_comp;
    BE(u8) alpha_comp0;
    BE(u8) alpha_op;
    BE(u8) alpha_comp1;
};
enum {
    PE_COLOR_UPDATE = 0x1,
    PE_ALPHA_UPDATE = 0x2,
    PE_DST_ALPHA = 0x4,
    PE_Z_BEFORE_TEXTURE = 0x8,
    PE_Z_COMPARE = 0x10,
    PE_Z_UPDATE = 0x20,
    PE_DITHER = 0x40
};

// The settings of the pixel engine and of the primitives.
struct CGXPixel {
    HSD_PEDesc description;
    BE(s32) description_changed;
    BE(s32) cull_mode_changed;
    BE(s32) line_width_changed;
    BE(s32) point_size_changed;
    BE(s32) cull_mode;
    BE(u8) line_width;
    BE(s32) line_texture_offset;
    BE(u8) point_size;
    BE(s32) point_texture_offset;
};

// What CGXPixel_Init receives, each one by value: the arguments of GXSetBlendMode, GXSetAlphaCompare, GXSetDstAlpha and
// GXSetZMode, then the size of the lines or of the points.
struct PixelBlend {
    BE(s32) type;
    BE(s32) source_factor;
    BE(s32) destination_factor;
    BE(s32) logic_operation;
};
struct PixelAlphaCompare {
    BE(s32) comparison0;
    BE(u8) reference0;
    BE(s32) operation;
    BE(s32) comparison1;
    BE(u8) reference1;
};
struct PixelDstAlpha {
    BE(u8) enable;
    BE(u8) alpha;
};
struct PixelZMode {
    BE(u8) compare;
    BE(s32) comparison;
    BE(u8) update;
};
struct PixelSize {
    BE(u8) size;
    BE(s32) texture_offset;
};

// A sprite: where it is, its texture and the centre of its square. It is the class CSprite of the game's type
// descriptors, which game.h describes with another texture in front of it.
struct TexturedSprite {
    PrimitiveTransform transform;
    PTR(const BE(u32)) vtable;
    PTR(CTexObj) texture; // null: nothing to draw
    BE(u8) fields_not_used_here[0x17C - 0x16C];
    Vec centre;
};

#endif
