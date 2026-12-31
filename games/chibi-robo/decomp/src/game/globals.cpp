// The game's data files and constant tables (game/globals.cpp): where an entry of a table is, for the units that use
// it. Its objects, constructed when the program starts, are globals_object (class Globals) and stage_object (class
// Stage).
//
// One source for two compilers: the console's original compiler (matching) and clang (globals_exports.cpp). Class
// names: the game's type descriptors (RTTI); function names: [hypothesis], by what each function does. Methods are free
// functions. Written from the disassembly of both versions.
#include "globals.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
// Functions of the unit, under the names of the tables.
const char* Globals_GetText(s32 index);
u32 Globals_GetSection4CValue(s32 index);
u8* Globals_GetSection38Data(s32 index);
u8* Globals_GetSection2CData(s32 index);
u8* Globals_ResolveOffset(const LittleWord* place);
u8 Globals_BlockF8Contains(const LittleWord* place);
u8* Globals_GetBlockF8Entry(s32 index);
u8* Globals_GetBlockF4Entry(s32 number);
s32 CGame_Get14OrZero(void);
s32 Globals_GetSection18Value(s32 index);
s32 Globals_GetSection10Value(s32 index);
s32 Globals_GetSection08Value(s32 index);
s32 Globals_GetSection00Value(s32 index);
u8 Globals_IsLoaded(void);
GameRecord38* Globals_GetRecordA(s32 index);
GameRecord38* Globals_GetRecordB(s32 index);
GameInfo18* Globals_GetInfoOfRecord(RecordHolder* holder);
s16 Globals_GetSlotShort(s32 index);
u32 Stage_GetWord1A8(void);
u32 Stage_GetWord1A4(void);
u32 Stage_GetWord1A0(void);
u32 Stage_GetWord19C(void);
u32 Stage_GetWord188(void);
u32 Stage_GetWord184(void);
u8* Stage_GetEntry180(s32 index);
void* Stage_GetFileData(void);
StageCoord* Stage_GetCoordEntry(s32 index);
EnvInfo* Stage_GetEnvInfo(void);
u8 Stage_IsLoaded(void);
void Stage_SetBackgroundColor(void);
s32 Globals_CountNamedEntries(void);
void ObjectPairs_Add(CGame* game, s16 number, s16 object);

void LoadedModule_Report(LoadedModule* self);

extern CGame MainGame;
extern VideoState hsd_vi;
}

// Constant tables of the unit, not copied here: too large, or their fields are not known yet.
extern const char** text_tables[];
extern GameRecord38 records_a[];
extern GameRecord38 records_b[];
extern GameInfo18 infos[];
extern GameInfo18 infos_from_10000[];
extern s32 converted_numbers[];
extern NamedEntry named_entries[];
// Its variables.
extern ObjectPairs object_pairs;
extern Stage stage_object;
extern Globals globals_object;

// The condition of a loop the original turned into a counted one, tested before the first turn too.
#define COUNTED_LOOP(first_turn, condition) (condition)
// The original compiler makes CFileA's constructor on its own.
#define CONSTRUCT_FILE_A(file_a)
#endif

// The records and informations numbered from here are in tables of their own.
#define SECOND_TABLE_START 10000

// --- constructors ---------------------------------------------------------------------------------------------------

// The original compiler inlines them in the function that constructs the unit's two objects.
inline GC_CONSTRUCTOR_OF(CFile)
{
    GC_SET_VTABLE(CFile_vtable);
    archive = NULL;
    entry_num = -1;
    buffer = NULL;
    status = 0;
    state = 1;
}

inline GC_CONSTRUCTOR_OF(EnvInfo)
{
    GC_SET_VTABLE(EnvInfo_vtable);
    data = NULL;
}

inline GC_CONSTRUCTOR_OF(CoordInfo)
{
    GC_SET_VTABLE(CoordInfo_vtable);
    coord = NULL;
}

inline GC_CONSTRUCTOR_OF(CModule)
{
    GC_SET_VTABLE(CModule_vtable);
    CONSTRUCT_FILE_A(file);
    word_ec = 0;
    word_f0 = 0;
}

inline GC_CONSTRUCTOR_OF(Stage)
{
    GC_SET_VTABLE(Stage_vtable);
    GC_CONSTRUCT(CFile, file);
    GC_CONSTRUCT(EnvInfo, env_info);
    GC_CONSTRUCT(CoordInfo, coord_info);
    GC_CONSTRUCT(CModule, module);
    word_80 = 0;
}

inline GC_CONSTRUCTOR_OF(Globals)
{
    GC_SET_VTABLE(Globals_vtable);
    GC_CONSTRUCT(CFile, file);
}

// --- numbers of the files -------------------------------------------------------------------------------------------

static inline s32 ReadLittleWord(PTR(const LittleWord) word)
{
    return word->bytes[0] + (word->bytes[1] << 8) + (word->bytes[2] << 16) + (word->bytes[3] << 24);
}

// The address of a place of the block that starts at `base`.
static inline PTR(BE(u8)) AddressIn(PTR(void) base, PTR(const LittleWord) place)
{
    return GC_PTR_CAST(BE(u8), base) + ReadLittleWord(place);
}

// The same for a place that may be 0: none.
static inline PTR(BE(u8)) AddressInOrNull(PTR(void) base, PTR(const LittleWord) place)
{
    s32 offset = ReadLittleWord(place);

    if (GC_FALLS_THROUGH(offset == 0))
        return NULL;
    return GC_PTR_CAST(BE(u8), base) + offset;
}

// The same in the stage's file, whose address is read last.
static inline PTR(BE(u8)) AddressInStageOrNull(PTR(const LittleWord) place)
{
    s32 offset = ReadLittleWord(place);

    if (GC_FALLS_THROUGH(offset == 0))
        return NULL;
    return GC_PTR_CAST(BE(u8), stage_object.file.buffer) + offset;
}

// --- tables of the files --------------------------------------------------------------------------------------------

// A text in the game's language.
PTR(const BE(char)) Globals_GetText(s32 index)
{
    return text_tables[MainGame.language][index];
}

u32 Globals_GetSection4CValue(s32 index)
{
    PTR(SectionTable) table = globals_object.block_f0;
    PTR(Section4C) section = GC_PTR_CAST(Section4C, AddressIn(table, GC_ADDRESS_OF(table->section_4c)));
    PTR(Section4CEntry) entries = GC_ADDRESS_OF(section->entries[0]);

    return entries[index].value;
}

PTR(BE(u8)) Globals_GetSection38Data(s32 index)
{
    PTR(SectionTable) table = globals_object.block_f0;
    PTR(Section38Entry) entries = GC_PTR_CAST(Section38Entry, AddressIn(table, GC_ADDRESS_OF(table->section_38)));

    return AddressIn(table, GC_PTR_CAST(LittleWord, entries + index)); // the entry starts with its offset
}

PTR(BE(u8)) Globals_GetSection2CData(s32 index)
{
    PTR(SectionTable) table = globals_object.block_f0;

    return AddressIn(table, GC_PTR_CAST(LittleWord, AddressIn(table, GC_ADDRESS_OF(table->section_2c))) + index);
}

// Is this address inside the block at 0xF8?
static inline u8 IsInBlockF8(PTR(const LittleWord) place)
{
    PTR(LittleWord) block = globals_object.block_f8;

    return GC_FALLS_THROUGH(place >= block) &&
           GC_FALLS_THROUGH(place < GC_PTR_CAST(const LittleWord, AddressIn(block, GC_ADDRESS_OF(
                                        globals_object.block_ec->block_f8_size))));
}

static inline s32 BlockF8Contains(PTR(const LittleWord) place)
{
    return IsInBlockF8(place) != 0;
}

// The address of the place read at `place`: in the block at 0xF8 if `place` is there, else in the stage's file. NULL if
// the place is 0.
PTR(BE(u8)) Globals_ResolveOffset(PTR(const LittleWord) place)
{
    if (GC_FALLS_THROUGH(BlockF8Contains(place)))
        return AddressInOrNull(globals_object.block_f8, place);
    return AddressInStageOrNull(place);
}

u8 Globals_BlockF8Contains(PTR(const LittleWord) place)
{
    return BlockF8Contains(place);
}

PTR(BE(u8)) Globals_GetBlockF8Entry(s32 index)
{
    return AddressInOrNull(globals_object.block_f8, globals_object.block_f8 + index);
}

// The numbers from 10000 are converted first; a negative result means none.
PTR(BE(u8)) Globals_GetBlockF4Entry(s32 number)
{
    PTR(LittleWord) place;

    if (GC_FALLS_THROUGH(number >= SECOND_TABLE_START)) {
        number = converted_numbers[number - SECOND_TABLE_START];
        if (GC_FALLS_THROUGH(number < 0))
            return NULL;
    }
    place = globals_object.block_f4 + number;
    if (GC_FALLS_THROUGH(*GC_PTR_CAST(BE(u32), place) != 0))
        return AddressIn(globals_object.block_f4, place);
    return NULL;
}

s32 CGame_Get14OrZero(void)
{
    if (GC_FALLS_THROUGH((MainGame.flags & ((u64)0x80000 << 32)) != 0))
        return 0;
    return 14;
}

// A number of a section of 4-byte entries.
static inline s32 SectionValue(PTR(const LittleWord) section, s32 index)
{
    return ReadLittleWord(GC_PTR_CAST(LittleWord, AddressIn(globals_object.block_f0, section)) + index);
}

s32 Globals_GetSection18Value(s32 index)
{
    return SectionValue(GC_ADDRESS_OF(globals_object.block_f0->section_18), index);
}

s32 Globals_GetSection10Value(s32 index)
{
    return SectionValue(GC_ADDRESS_OF(globals_object.block_f0->section_10), index);
}

s32 Globals_GetSection08Value(s32 index)
{
    return SectionValue(GC_ADDRESS_OF(globals_object.block_f0->section_08), index);
}

s32 Globals_GetSection00Value(s32 index)
{
    return SectionValue(GC_ADDRESS_OF(globals_object.block_f0->section_00), index);
}

u8 Globals_IsLoaded(void)
{
    return globals_object.file.buffer != NULL;
}

// --- constant tables ------------------------------------------------------------------------------------------------

PTR(GameRecord38) Globals_GetRecordA(s32 index)
{
    return GC_ADDRESS_OF(records_a[index]);
}

PTR(GameRecord38) Globals_GetRecordB(s32 index)
{
    return GC_ADDRESS_OF(records_b[index]);
}

// The information of 0x18 bytes that goes with a record, by the record's number.
PTR(GameInfo18) Globals_GetInfoOfRecord(PTR(RecordHolder) holder)
{
    s32 number = holder->record->number;

    if (GC_FALLS_THROUGH(number >= SECOND_TABLE_START))
        return GC_ADDRESS_OF(infos_from_10000[number - SECOND_TABLE_START]);
    return GC_ADDRESS_OF(infos[number]);
}

// --- the current stage ----------------------------------------------------------------------------------------------

s16 Globals_GetSlotShort(s32 index)
{
    return stage_object.env_info.data->slots[index];
}

u32 Stage_GetWord1A8(void)
{
    return stage_object.word_1a8;
}

u32 Stage_GetWord1A4(void)
{
    return stage_object.word_1a4;
}

u32 Stage_GetWord1A0(void)
{
    return stage_object.word_1a0;
}

u32 Stage_GetWord19C(void)
{
    return stage_object.word_19c;
}

u32 Stage_GetWord188(void)
{
    return stage_object.word_188;
}

u32 Stage_GetWord184(void)
{
    return stage_object.word_184;
}

PTR(BE(u8)) Stage_GetEntry180(s32 index)
{
    return AddressInStageOrNull(stage_object.entry_offsets + index);
}

PTR(void) Stage_GetFileData(void)
{
    return stage_object.file.buffer;
}

PTR(StageCoord) Stage_GetCoordEntry(s32 index)
{
    return GC_PTR_CAST(StageCoord, stage_object.coord_info.coord) + index;
}

PTR(EnvInfo) Stage_GetEnvInfo(void)
{
    return GC_ADDRESS_OF(stage_object.env_info);
}

u8 Stage_IsLoaded(void)
{
    return stage_object.file.buffer != NULL;
}

static inline void SetClearColor(GXColor color)
{
    hsd_vi.clear_color.r = color.r;
    hsd_vi.clear_color.g = color.g;
    hsd_vi.clear_color.b = color.b;
    hsd_vi.clear_color.a = color.a;
}

// Gives the background the colour the stage asks for, then prints the header of the stage's module.
void Stage_SetBackgroundColor(void)
{
    SetClearColor(stage_object.env_info.data->background_color);
    LoadedModule_Report(GC_PTR_CAST(LoadedModule, GC_ADDRESS_OF(stage_object.loaded_module_start[0])));
}

s32 Globals_CountNamedEntries(void)
{
    s32 count = 0;

    while (GC_TAKEN(named_entries[count].name != NULL))
        count++;
    return count;
}

// Constructed when the program starts, and registered to be destroyed when it ends: under the original compiler, by the
// function it makes for the unit's global objects (__sinit_globals_cpp).
#if GC_ORIGINAL_COMPILER
// The variables of the unit before the stage, used by functions not decompiled yet [hypothesis on what they are]: they
// keep the place of the next ones.
u8 earlier_variables[0x140];
Stage stage_object;
Globals globals_object;
#else
static void construct_globals()
{
    GC_CONSTRUCT(Stage, stage_object);
    register_global_object(GC_ADDRESS_OF(stage_object), destroy_stage.address(),
                           GC_ADDRESS_OF(destructor_links.stage_link));
    GC_CONSTRUCT(Globals, globals_object);
    register_global_object(GC_ADDRESS_OF(globals_object), destroy_globals.address(),
                           GC_ADDRESS_OF(destructor_links.globals_link));
}
#endif

// --- objects by number ----------------------------------------------------------------------------------------------

// The object that goes with a number, if it is active (the lowest flag of its status), else NULL.
static inline PTR(XObj) FindActiveObject(s16 number)
{
    s32 i;

    for (i = 0; COUNTED_LOOP(i == 0, i < object_pairs.count); i++) {
        if (GC_FALLS_THROUGH(object_pairs.pairs[i].number == number)) {
            PTR(XObj) object = MainGame.objects[object_pairs.pairs[i].object];

            if (GC_FALLS_THROUGH(object != NULL) && GC_FALLS_THROUGH((object->status.flags & 1) != 0))
                return object;
            return NULL;
        }
    }
    return NULL;
}

// Adds a number and its object to the list, unless the number has an active object already.
void ObjectPairs_Add(PTR(CGame) game, s16 number, s16 object)
{
    if (GC_FALLS_THROUGH(FindActiveObject(number) == NULL)) {
        object_pairs.pairs[object_pairs.count].number = number;
        object_pairs.pairs[object_pairs.count].object = object;
        object_pairs.count++;
    }
}
