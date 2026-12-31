// Clang companion of globals.cpp (data files and constant tables): binds the unit's data and the functions it calls to
// guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same
// pattern as xobjs_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_globals {

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
GAME_VTABLE(CFile_vtable, global_id::game_vt_5_c_file, 0xA)
GAME_VTABLE(CFileA_vtable, global_id::globals_vt_6_c_file_a, 0xA)
GAME_VTABLE(CoordInfo_vtable, global_id::game_vt_9_coord_info, 0x3)
GAME_VTABLE(EnvInfo_vtable, global_id::globals_vt_7_env_info, 0x3)
GAME_VTABLE(CModule_vtable, global_id::globals_vt_7_c_module, 0x3)
GAME_VTABLE(Stage_vtable, global_id::globals_vt_5_stage, 0x3)
GAME_VTABLE(Globals_vtable, global_id::globals_vt_7_globals, 0x3)
#undef GAME_VTABLE

#include "globals.h"

// What __register_global_object keeps for each object: the next one in the list, its destructor, its address.
struct DestructorLink {
    BE(u32) words[3];
};
// The unit's variables from their start: only the links are used through it.
struct DestructorLinks {
    BE(u8) fields_not_used_here[0x140];
    DestructorLink stage_link;
    BE(u8) stage_object_bytes[0x440 - 0x14C];
    DestructorLink globals_link;
};

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(sizeof(CFile) == 0xEC && offsetof(CFile, entry_num) == 0xC0 && offsetof(CFile, buffer) == 0xCC &&
                  offsetof(CFile, archive) == 0xD4 && offsetof(CFile, state) == 0xE4,
              "guest layout of CFile");
static_assert(offsetof(Stage, word_80) == 0x80 && offsetof(Stage, file) == 0x84 && offsetof(Stage, env_info) == 0x170 &&
                  offsetof(Stage, coord_info) == 0x178 && offsetof(Stage, entry_offsets) == 0x180 &&
                  offsetof(Stage, word_184) == 0x184 && offsetof(Stage, word_188) == 0x188 &&
                  offsetof(Stage, word_19c) == 0x19C && offsetof(Stage, word_1a8) == 0x1A8 &&
                  offsetof(Stage, loaded_module_start) == 0x1AC &&
                  offsetof(LoadedModule, module) == 0x138 && offsetof(LoadedModule, bss) == 0x13C &&
                  offsetof(VideoState, clear_color) == 0x48 && offsetof(EnvData, background_color) == 0 &&
                  offsetof(Stage, module) == 0x1F8 && offsetof(CModule, word_ec) == 0xEC &&
                  offsetof(CModule, word_f0) == 0xF0 && offsetof(CModule, gc_vtable) == 0xF4 &&
                  offsetof(Stage, gc_vtable) == 0x2F0 && sizeof(Stage) == 0x2F4,
              "guest layout of Stage");
static_assert(offsetof(Globals, block_ec) == 0xEC && offsetof(Globals, block_f0) == 0xF0 &&
                  offsetof(Globals, block_f4) == 0xF4 && offsetof(Globals, block_f8) == 0xF8 &&
                  offsetof(Globals, gc_vtable) == 0xFC && sizeof(Globals) == 0x100,
              "guest layout of Globals");
static_assert(offsetof(SectionTable, section_08) == 8 && offsetof(SectionTable, section_10) == 0x10 &&
                  offsetof(SectionTable, section_18) == 0x18 && offsetof(SectionTable, section_2c) == 0x2C &&
                  offsetof(SectionTable, section_38) == 0x38 && offsetof(SectionTable, section_4c) == 0x4C &&
                  offsetof(BlockSizes, block_f8_size) == 0x14 && sizeof(Section38Entry) == 8 &&
                  sizeof(Section4CEntry) == 0xC && offsetof(Section4C, entries) == 8,
              "guest layout of the loaded blocks");
static_assert(sizeof(GameRecord38) == 0x38 && sizeof(GameInfo18) == 0x18 && sizeof(StageCoord) == 0x38 &&
                  sizeof(NamedEntry) == (VERSION == 1 ? 0x10 : 0xC) && offsetof(EnvData, slots) == 0xA &&
                  sizeof(ObjectPair) == 4 && offsetof(ObjectPairs, pairs) == 4,
              "guest layout of the tables");
static_assert(offsetof(CGame, objects) == 0x9860 && offsetof(XObj, status) == 0x228 &&
                  offsetof(DestructorLinks, stage_link) == 0x140 && offsetof(DestructorLinks, globals_link) == 0x440,
              "guest layout of the other data");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
constexpr gc::global<gc::array<PTR(PTR(const BE(char))), 7>, global_id::globals_text_tables> text_tables_global{};
constexpr gc::global<gc::array<GameRecord38, 0x22C8 / 0x38>, global_id::globals_records_a> records_a_global{};
constexpr gc::global<gc::array<GameRecord38, 0xA48 / 0x38>, global_id::globals_records_b> records_b_global{};
constexpr gc::global<gc::array<GameInfo18, 0x6CF0 / 0x18>, global_id::globals_infos> infos_global{};
constexpr gc::global<gc::array<GameInfo18, 0x360 / 0x18>, global_id::globals_infos_from_10000> infos_10000_global{};
constexpr gc::global<gc::array<BE(s32), 0x90 / 4>, global_id::globals_converted_numbers> converted_numbers_global{};
constexpr gc::global<gc::array<NamedEntry, 1>, global_id::globals_named_entries> named_entries_global{};
constexpr gc::global<ObjectPairs, global_id::globals_object_pairs> object_pairs_global{};
constexpr gc::global<Stage, global_id::globals_stage_object> stage_object_global{};
constexpr gc::global<Globals, global_id::globals_globals_object> globals_object_global{};
constexpr gc::global<DestructorLinks, global_id::globals_globals_bss_start> destructor_links_global{};
constexpr gc::global<VideoState, global_id::hsd_video_hsd_vi> hsd_vi_global{};
#define hsd_vi (*hsd_vi_global)
#define MainGame (*MainGame_global)
#define text_tables (*text_tables_global)
#define records_a (*records_a_global)
#define records_b (*records_b_global)
#define infos (*infos_global)
#define infos_from_10000 (*infos_10000_global)
#define converted_numbers (*converted_numbers_global)
#define named_entries (*named_entries_global)
#define object_pairs (*object_pairs_global)
#define stage_object (*stage_object_global)
#define globals_object (*globals_object_global)
#define destructor_links (*destructor_links_global)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// The destructors the original compiler makes for the two objects (in this unit, not decompiled yet): only their
// addresses.
constexpr gc::guest_function<global_id::dt_5_stage_fv_function> destroy_stage{};
constexpr gc::guest_function<global_id::dt_7_globals_fv_function> destroy_globals{};
constexpr gc::guest_function<global_id::register_global_object> register_global_object_function{};
template <class T>
static void register_global_object(gc::ptr<T> object, u32 destructor, gc::ptr<DestructorLink> link) {
    gcsrc::call_guest<void>(register_global_object_function.address(), object, destructor, link);
}

constexpr gc::guest_function<global_id::loaded_module_report> LoadedModule_Report_function{};
static void LoadedModule_Report(gc::ptr<LoadedModule> self) {
    gcsrc::call_guest<void>(LoadedModule_Report_function.address(), self);
}

// The condition of a loop the original tests before the first turn (falls through), then at the end of each one
// (taken).
#define COUNTED_LOOP(first_turn, condition) ((first_turn) ? GC_FALLS_THROUGH(condition) : GC_TAKEN(condition))
// CFileA's constructor: CFile's, then its own vtable pointer.
#define CONSTRUCT_FILE_A(file_a)                                                                                       \
    ((file_a).gc_construct_CFile(), (void)((file_a).gc_vtable = gc::ptr_cast<BE(u32)>(CFileA_vtable.address())))

#include "globals.cpp"

#undef COUNTED_LOOP
#undef CONSTRUCT_FILE_A
#undef hsd_vi
#undef MainGame
#undef text_tables
#undef records_a
#undef records_b
#undef infos
#undef infos_from_10000
#undef converted_numbers
#undef named_entries
#undef object_pairs
#undef stage_object
#undef globals_object
#undef destructor_links

} // namespace game_globals

GC_DECOMP_EXPORT(globals_get_text, game_globals::Globals_GetText, gc::abi::flag_none);
GC_DECOMP_EXPORT(globals_get_section4_c_value, game_globals::Globals_GetSection4CValue, gc::abi::flag_none);
GC_DECOMP_EXPORT(globals_get_section38_data, game_globals::Globals_GetSection38Data, gc::abi::flag_none);
GC_DECOMP_EXPORT(globals_get_section2_c_data, game_globals::Globals_GetSection2CData, gc::abi::flag_none);
GC_DECOMP_EXPORT(globals_resolve_offset, game_globals::Globals_ResolveOffset, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(globals_block_f8_contains, game_globals::Globals_BlockF8Contains, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(globals_get_block_f8_entry, game_globals::Globals_GetBlockF8Entry, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(globals_get_block_f4_entry, game_globals::Globals_GetBlockF4Entry, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_game_get14_or_zero, game_globals::CGame_Get14OrZero, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(globals_get_section18_value, game_globals::Globals_GetSection18Value, gc::abi::flag_none);
GC_DECOMP_EXPORT(globals_get_section10_value, game_globals::Globals_GetSection10Value, gc::abi::flag_none);
GC_DECOMP_EXPORT(globals_get_section08_value, game_globals::Globals_GetSection08Value, gc::abi::flag_none);
GC_DECOMP_EXPORT(globals_get_section00_value, game_globals::Globals_GetSection00Value, gc::abi::flag_none);
GC_DECOMP_EXPORT(globals_is_loaded, game_globals::Globals_IsLoaded, gc::abi::flag_none);
GC_DECOMP_EXPORT(globals_get_record_a, game_globals::Globals_GetRecordA, gc::abi::flag_none);
GC_DECOMP_EXPORT(globals_get_record_b, game_globals::Globals_GetRecordB, gc::abi::flag_none);
GC_DECOMP_EXPORT(globals_get_info_of_record, game_globals::Globals_GetInfoOfRecord, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(globals_get_slot_short, game_globals::Globals_GetSlotShort, gc::abi::flag_none);
GC_DECOMP_EXPORT(stage_get_word1_a8, game_globals::Stage_GetWord1A8, gc::abi::flag_none);
GC_DECOMP_EXPORT(stage_get_word1_a4, game_globals::Stage_GetWord1A4, gc::abi::flag_none);
GC_DECOMP_EXPORT(stage_get_word1_a0, game_globals::Stage_GetWord1A0, gc::abi::flag_none);
GC_DECOMP_EXPORT(stage_get_word19_c, game_globals::Stage_GetWord19C, gc::abi::flag_none);
GC_DECOMP_EXPORT(stage_get_word188, game_globals::Stage_GetWord188, gc::abi::flag_none);
GC_DECOMP_EXPORT(stage_get_word184, game_globals::Stage_GetWord184, gc::abi::flag_none);
GC_DECOMP_EXPORT(stage_get_entry180, game_globals::Stage_GetEntry180, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(stage_get_file_data, game_globals::Stage_GetFileData, gc::abi::flag_none);
GC_DECOMP_EXPORT(stage_get_coord_entry, game_globals::Stage_GetCoordEntry, gc::abi::flag_none);
GC_DECOMP_EXPORT(stage_get_env_info, game_globals::Stage_GetEnvInfo, gc::abi::flag_none);
GC_DECOMP_EXPORT(stage_is_loaded, game_globals::Stage_IsLoaded, gc::abi::flag_none);
GC_DECOMP_EXPORT(stage_set_background_color, game_globals::Stage_SetBackgroundColor, gc::abi::flag_none);
GC_DECOMP_EXPORT(globals_count_named_entries, game_globals::Globals_CountNamedEntries, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(sinit_globals_cpp, game_globals::construct_globals, gc::abi::flag_none);
GC_DECOMP_EXPORT(object_pairs_add, game_globals::ObjectPairs_Add, gc::abi::flag_path_marked);
