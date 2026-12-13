// HSD render state (sysdolphin): TEV stages in use, TEV colour registers and texture coordinate generators.
//
// Original unit: sysdolphin/baselib/tev.c [hypothesis: the functions sit after the tev.c source-file string in both
// versions]. The code was written from the disassembly of both versions (identical in US and PAL, the addresses of the
// globals aside). Names from cbr_decomp's tev.c (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src,
// CC0 1.0): HSD_StateInitTev clears the static current_tev, which HSD_StateGetNumTevStages returns;
// _HSD_StateInvalidateTevStage, _HSD_StateInvalidateTevRegister and _HSD_StateInvalidateTexCoordGen clear
// current_tev, the `c` word of the four TevReg records and num_tex_gens there, which is what these three do here
// [hypothesis on the identity]. doldecomp/melee's sysdolphin uses the same function names (names only, see the
// project rules). The C++ names drop the leading underscore of the last three (identifiers that start with an
// underscore and a capital are reserved in C++).
//
// Lot 2 (D2-7a): HSD_StateSetNumChans, HSD_StateSetNumTexGens, HSD_StateSetNumTevStages and
// _HSD_StateInvalidateColorChannel, the first decompiled functions that call guest code (the GX library, memcpy) by
// gc::abi::call_guest; names from the same sources (cbr_decomp's tev.c, CC0; doldecomp/melee names only)
// [hypothesis on the identity: order in the unit and the calls they make]. This game's HSD_StateSetNumChans also
// records the new count after the GX call, which cbr_decomp's version does not (read in both versions' code).
#include "decomp/gc_abi.h"
#include "decomp/gc_mem.h"
#include "decomp/gc_path.h"
#include "decomp_globals.h"

namespace hsd {

using gc::be;
using gc::s16;
using gc::s32;
using gc::u32;

// current_tev of tev.c: number of TEV stages assigned since the state was last reset [hypothesis on the meaning: from
// the names].
constexpr gc::global<be<s32>, global_id::hsd_state_current_tev> current_tev_stage{};

// num_tex_gens of tev.c: number of texture coordinate generators set [hypothesis on the meaning: from the names].
constexpr gc::global<be<s32>, global_id::hsd_state_num_tex_gens> texture_coordinate_generator_count{};

// One record of TevReg in tev.c: the value last set in a TEV colour register (a GXColorS10, four signed 16-bit
// components) and a word `c` that says whether it is valid [hypothesis on the meaning: from cbr_decomp's tev.c, which
// sets the register again only when `c` is non-zero]. 0xC bytes: the original clears the word at +8 of four records
// 0xC apart.
struct TevRegisterState {
    gc::array<be<s16>, 4> colour;
    be<s32> valid;
};
constexpr gc::global<gc::array<TevRegisterState, 4>, global_id::hsd_state_tev_registers> tev_registers{};

// prev_num_chans of tev.c: the colour channel count last given to the GX library, -1 once the channel state is
// invalidated (so that the next count is set again) [hypothesis on the meaning: from the names and these two uses].
constexpr gc::global<be<s32>, global_id::hsd_state_prev_num_chans> previous_channel_count{};

// prev_ch of tev.c: the colour channel settings last given to the GX library, 48 words, and invalid_prev_ch, the
// values that mark them all as unknown [hypothesis on the layout: from cbr_decomp's tev.c; this code copies the 0xC0
// bytes as a whole]. The values are the game's, read in its memory.
constexpr gc::global<gc::array<be<s32>, 48>, global_id::hsd_state_prev_ch> previous_channel_settings{};
constexpr gc::global<gc::array<be<s32>, 48>, global_id::hsd_state_invalid_prev_ch> invalid_channel_settings{};

// prev_amb_invalid and prev_mat_invalid of tev.c: two words each, set to 1 when the ambient and material colours last
// given to the GX library are no longer known [hypothesis on the meaning: from the names; the original stores 1 in
// both words of each].
struct ChannelColourInvalid {
    be<s32> first;  // [hypothesis] one flag per channel pair (cbr_decomp: unk0)
    be<s32> second; // [hypothesis] (cbr_decomp: unk4)
};
constexpr gc::global<ChannelColourInvalid, global_id::hsd_state_prev_amb_invalid> ambient_colour_invalid{};
constexpr gc::global<ChannelColourInvalid, global_id::hsd_state_prev_mat_invalid> material_colour_invalid{};

// Guest functions called (GX library and memcpy, replaced by native code or recompiled): addresses from the game's
// globals table (kind function), one per version.
constexpr gc::guest_function<global_id::gx_set_num_chans> gx_set_num_chans{};
constexpr gc::guest_function<global_id::gx_set_num_tex_gens> gx_set_num_tex_gens{};
constexpr gc::guest_function<global_id::gx_set_num_tev_stages> gx_set_num_tev_stages{};
constexpr gc::guest_function<global_id::msl_memcpy> memcpy_function{};

// Failed assertion of the C runtime (__assert(file, line, expression), never returns: [decomp.no_return] of
// game.toml), and its two string arguments in small data, shared by every assertion of this unit: the source file
// name and the asserted expression [hypothesis on the roles: cbr_decomp's tev.c writes __assert(__FILE__, line, "0")
// in these functions, and the two strings have the lengths of these]. The strings are the game's, read in its memory.
constexpr gc::guest_function<global_id::msl_assert> assert_function{};
constexpr gc::global<gc::array<be<gc::u8>, 6>, global_id::hsd_tev_assert_file> assert_file{};
constexpr gc::global<gc::array<be<gc::u8>, 2>, global_id::hsd_tev_assert_expression> assert_expression{};

// Values of the GX library's enumerations that these functions test (GXChannelID, GXTexCoordID, GXTevStageID of the
// Dolphin SDK; values as in cbr_decomp's include/Dolphin/GX/GXEnum.h, CC0, and as the original compares them).
enum GxChannel : s32 {
    gx_color0 = 0,
    gx_color1 = 1,
    gx_alpha0 = 2,
    gx_alpha1 = 3,
    gx_color0_alpha0 = 4,
    gx_color1_alpha1 = 5,
    gx_color_zero = 6, // first channel that is not counted: from here to below gx_color_null, an assertion
    gx_color_null = 0xFF,
};
enum GxTexCoord : s32 {
    gx_tex_coord0 = 0,
    gx_tex_coord2 = 2,
    gx_tex_coord4 = 4,
    gx_tex_coord5 = 5,
    gx_tex_coord7 = 7,
    gx_tex_coord_null = 0xFF,
};
constexpr u32 tev_stage_count = 16; // GX_TEVSTAGE0 to GX_TEVSTAGE15

// Stops the game on a failed assertion of this unit at `line` (the original's line numbers, in its code).
[[noreturn]] void fail_assertion(s32 line) {
    gc::abi::call_no_return(assert_function.address(), assert_file.address(), line, assert_expression.address());
}

// Resets the TEV stage count: no stage assigned.
void HSD_StateInitTev() {
    *current_tev_stage = 0;
}

// Number of TEV stages assigned since the last reset.
s32 HSD_StateGetNumTevStages() {
    return *current_tev_stage;
}

// Forgets the TEV stages assigned (the same store as HSD_StateInitTev, a separate function in the original).
void HSD_StateInvalidateTevStage() {
    *current_tev_stage = 0;
}

// Marks the four TEV colour registers as not set, in the original's order (registers 0 to 3).
void HSD_StateInvalidateTevRegister() {
    for (int index = 0; index < 4; ++index)
        (*tev_registers)[static_cast<std::size_t>(index)].valid = 0;
}

// Forgets the texture coordinate generators set.
void HSD_StateInvalidateTexCoordGen() {
    *texture_coordinate_generator_count = 0;
}

// Sets the number of colour channels in the GX library, unless it is already the count last set; then records it.
// GXSetNumChans takes a byte: the original passes the low 8 bits of the count (clrlwi).
void HSD_StateSetNumChans(s32 count) {
    if (gc::path::taken(*previous_channel_count == count)) // original: beq past the call when equal
        return;
    gc::abi::call_guest<void>(gx_set_num_chans.address(), static_cast<u32>(count) & 0xFFu);
    *previous_channel_count = count;
}

// Gives the GX library the number of texture coordinate generators registered since the last call (low 8 bits),
// then starts counting again from zero.
void HSD_StateSetNumTexGens() {
    gc::abi::call_guest<void>(gx_set_num_tex_gens.address(),
                              static_cast<u32>(static_cast<s32>(*texture_coordinate_generator_count)) & 0xFFu);
    *texture_coordinate_generator_count = 0;
}

// Gives the GX library the number of TEV stages assigned since the last call (low 8 bits), then starts counting
// again from zero.
void HSD_StateSetNumTevStages() {
    gc::abi::call_guest<void>(gx_set_num_tev_stages.address(),
                              static_cast<u32>(static_cast<s32>(*current_tev_stage)) & 0xFFu);
    *current_tev_stage = 0;
}

// Forgets every colour channel setting last given to the GX library, so that the next set-up sets them all again:
// copies the "unknown" values over the recorded ones (memcpy, 0xC0 bytes), marks the ambient and material colours
// unknown, and the channel count (-1). Stores in the original's order.
void HSD_StateInvalidateColorChannel() {
    gc::abi::call_guest<void>(memcpy_function.address(), previous_channel_settings.address(),
                              invalid_channel_settings.address(), u32{0xC0});
    ambient_colour_invalid->first = 1;
    ambient_colour_invalid->second = 1;
    material_colour_invalid->first = 1;
    material_colour_invalid->second = 1;
    *previous_channel_count = -1;
}

// The four conversions below (lot 2, D2-7b) make no call but a failed assertion, which never returns: in a normal game
// they run no guest code (decision on anomaly A21, issue #69: option (c)). Their comparisons follow the original's
// binary searches and jump tables, one marker per branch of the original, in its order.

// Number of colour channels a GX channel identifier stands for: 1 for colour 0, alpha 0 or both, 2 for colour 1,
// alpha 1 or both, 0 for the null channel. Any other identifier fails an assertion.
s32 HSD_Channel2Num(s32 channel) {
    if (gc::path::taken(channel == gx_color0_alpha0))
        return 1;
    if (gc::path::taken(channel > gx_color0_alpha0)) {
        if (gc::path::taken(channel == gx_color_null))
            return 0;
        if (gc::path::taken(channel > gx_color_null))
            fail_assertion(0x2D2);
        if (gc::path::taken(channel >= gx_color_zero))
            fail_assertion(0x2D2);
        return 2; // gx_color1_alpha1
    }
    if (gc::path::taken(channel == gx_color1))
        return 2;
    if (gc::path::taken(channel > gx_color1)) {
        if (gc::path::taken(channel >= gx_alpha1))
            return 2;
        return 1; // gx_alpha0
    }
    if (gc::path::taken(channel >= gx_color0))
        return 1;
    fail_assertion(0x2D2);
}

// Index (0 to 15) of a TEV stage identifier: the identifier itself, through the original's jump table, whose entry n
// returns n in both versions. An identifier above the last stage fails an assertion (unsigned comparison).
u32 HSD_TevStage2Index(u32 stage) {
    if (gc::path::taken(stage > tev_stage_count - 1))
        fail_assertion(0x307);
    return gc::path::jump_table(stage, tev_stage_count);
}

// Number of TEV stages up to and including a stage identifier (1 to 16): its index plus one, through the original's
// jump table, whose entry n returns n + 1 in both versions. An identifier above the last stage fails an assertion.
u32 HSD_TevStage2Num(u32 stage) {
    if (gc::path::taken(stage > tev_stage_count - 1))
        fail_assertion(0x35B);
    return gc::path::jump_table(stage, tev_stage_count) + 1;
}

// Number of texture coordinates up to and including a coordinate identifier: the identifier plus one for coordinates
// 0 to 7, 0 for the null coordinate. Any other identifier fails an assertion.
s32 HSD_TexCoordID2Num(s32 coord) {
    if (gc::path::taken(coord == gx_tex_coord5))
        return 6;
    if (gc::path::taken(coord > gx_tex_coord5)) {
        if (gc::path::taken(coord == gx_tex_coord_null))
            return 0;
        if (gc::path::taken(coord > gx_tex_coord_null))
            fail_assertion(0x434);
        if (gc::path::taken(coord == gx_tex_coord7))
            return 8;
        if (gc::path::taken(coord > gx_tex_coord7))
            fail_assertion(0x434);
        return 7; // GX_TEXCOORD6
    }
    if (gc::path::taken(coord == gx_tex_coord2))
        return 3;
    if (gc::path::taken(coord > gx_tex_coord2)) {
        if (gc::path::taken(coord >= gx_tex_coord4))
            return 5;
        return 4; // GX_TEXCOORD3
    }
    if (gc::path::taken(coord == gx_tex_coord0))
        return 1;
    if (gc::path::taken(coord >= gx_tex_coord0))
        return 2; // GX_TEXCOORD1
    fail_assertion(0x434);
}

// Records that texture coordinate `coord` is generated: the generator count becomes at least the number of
// coordinates up to it (signed comparison). HSD_TexCoordID2Num is decompiled too: a plain C++ call (gc::abi::call),
// no guest code.
void HSD_StateRegisterTexGen(s32 coord) {
    const s32 count = gc::abi::call<&HSD_TexCoordID2Num>(coord);
    if (gc::path::falls_through(count > *texture_coordinate_generator_count)) // original: ble past the store
        *texture_coordinate_generator_count = count;
}

// Assigns the next TEV stage: counts it and returns its stage identifier (through HSD_TevStage2Index, decompiled too:
// a plain C++ call, no guest code).
u32 HSD_StateAssignTev() {
    const s32 stage = *current_tev_stage;
    *current_tev_stage = stage + 1;
    return gc::abi::call<&HSD_TevStage2Index>(static_cast<u32>(stage));
}

} // namespace hsd

GC_DECOMP_EXPORT(hsd_state_init_tev, hsd::HSD_StateInitTev, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_get_num_tev_stages, hsd::HSD_StateGetNumTevStages, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_state_invalidate_tev_stage, hsd::HSD_StateInvalidateTevStage, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_invalidate_tev_register, hsd::HSD_StateInvalidateTevRegister, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_invalidate_tex_coord_gen, hsd::HSD_StateInvalidateTexCoordGen, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_set_num_chans, hsd::HSD_StateSetNumChans, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_set_num_tex_gens, hsd::HSD_StateSetNumTexGens, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_set_num_tev_stages, hsd::HSD_StateSetNumTevStages, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_invalidate_color_channel, hsd::HSD_StateInvalidateColorChannel, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_channel_to_num, hsd::HSD_Channel2Num, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tev_stage_to_index, hsd::HSD_TevStage2Index, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tev_stage_to_num, hsd::HSD_TevStage2Num, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tex_coord_id_to_num, hsd::HSD_TexCoordID2Num, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_register_tex_gen, hsd::HSD_StateRegisterTexGen, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_assign_tev, hsd::HSD_StateAssignTev, gc::abi::flag_none);
