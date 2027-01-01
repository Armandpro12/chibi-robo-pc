// The unit game/msg2.cpp: the saves on the memory card, and the thread that works on the card, constructed when the
// program starts.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through msg2_exports.cpp, which binds the unit's data to
// guest memory.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: CThread from the game's
// type descriptors (RTTI), OS... and CARD... the SDK's, the others from what the unit does [hypothesis]. Written from
// the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "msg2.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
s32 SaveSlot_IsValid(SaveSlot* slot);
s32 SaveManager_ReadSaveTo(SaveManager* self, SaveCopy* destination);
s32 SaveManager_ReadSave(SaveManager* self);
s32 SaveManager_OpenSave(SaveManager* self, const char* name, s32 creates);
s32 SaveManager_ProbeCard(SaveManager* self, s32 channel, s32* memory_size, s32* sector_size);
s32 SaveManager_GetSavedStage(SaveManager* self);
void SaveManager_PollThread(SaveManager* self);
s32 CardThread_ReturnOne(void);
void SaveManager_Init(SaveManager* self);

s32 Globals_CountNamedEntries(void);
const char* CMemCard_GetResultName(CMemCard* card, s32 result);
s32 CMemCard_GetStatus(CMemCard* card, void* status);
s32 CMemCard_Read(CMemCard* card, void* destination, s32 size, s32 offset);
s32 CMemCard_CloseOnce(CMemCard* card);
s32 CMemCard_Open(CMemCard* card, const char* name);
s32 CMemCard_Create(CMemCard* card, const char* name, u32 size);
s32 CMemCard_UnmountOnce(CMemCard* card);
s32 CMemCard_ProbeOnce(CMemCard* card, s32 channel, s32* memory_size, s32* sector_size);
void CMemCard_Init(CMemCard* card);
s32 OSIsThreadTerminated(CThread* thread);
s32 CARDSetFastMode(s32 enable);
void* memset(void* destination, int value, u32 size);
}

// Constructed when the program starts, and registered to be destroyed when it ends, by the function the compiler makes
// for the unit's global objects (__sinit_msg2_cpp).
CThread card_thread;

// The turns of a loop the original unrolls, for the clang companion.
#define UNROLLED_LOOP_PATH(turns) ((void)0)
#endif

#define SAVE_MAGIC 0x4D435150
#define SAVE_FIRST_VERSION 0x400
#define SAVE_VERSION_WITH_WORD_LIMIT 0x10100 // earlier saves may hold words over the limit
#define SAVE_WORD_LIMIT 99999
#define SAVE_SECOND_WORD_LIMIT 30
#define SAVE_RANK_LIMIT 1000000
#define SAVE_ENERGY_LIMIT 999.9f
// Stages that have a number but no entry in the table of names [hypothesis].
#define FIRST_UNNAMED_STAGE 100
#define END_OF_UNNAMED_STAGES 108

// Is a value out of its limits? The original leaves by the first test, or goes on by the second.
#define IS_OUTSIDE(value, lowest, highest) (GC_TAKEN((value) < (lowest)) || GC_FALLS_THROUGH((value) > (highest)))

// Is the file of a slot laid out like the saves this game writes?
static inline s32 SaveSlot_IsSaveFile(PTR(SaveSlot) slot)
{
    if (GC_FALLS_THROUGH(slot->status.length != SAVE_FILE_SIZE))
        return 0;
    if (GC_FALLS_THROUGH(slot->status.bannerFormat != 2))
        return 0;
    if (GC_FALLS_THROUGH(slot->status.iconAddr != 0x40))
        return 0;
    if (GC_FALLS_THROUGH(slot->status.iconFormat != 2))
        return 0;
    if (GC_FALLS_THROUGH(slot->status.iconSpeed != 3))
        return 0;
    if (GC_FALLS_THROUGH(slot->status.commentAddr != 0))
        return 0;
    if (GC_FALLS_THROUGH(slot->status.offsetBanner != 0x40))
        return 0;
    if (GC_FALLS_THROUGH(slot->status.offsetIcon[0] != 0x1840))
        return 0;
    if (GC_FALLS_THROUGH(slot->status.offsetData != 0x2040))
        return 0;
    return 1;
}

// Are the values of a save within their limits? In a save of an earlier version, two of them are first lowered to
// theirs.
static inline s32 SaveHeader_IsValid(PTR(SaveHeader) header)
{
    if (GC_FALLS_THROUGH(header->version < SAVE_FIRST_VERSION))
        return 0;
    if (!(GC_FALLS_THROUGH(header->stage >= 0) && GC_TAKEN(header->stage < Globals_CountNamedEntries())) &&
        (GC_TAKEN(header->stage < FIRST_UNNAMED_STAGE) || GC_FALLS_THROUGH(header->stage >= END_OF_UNNAMED_STAGES)))
        return 0;
    if (GC_FALLS_THROUGH(header->version < SAVE_VERSION_WITH_WORD_LIMIT)) {
        if (GC_FALLS_THROUGH(header->words[0] > SAVE_WORD_LIMIT))
            header->words[0] = SAVE_WORD_LIMIT;
        if (GC_FALLS_THROUGH(header->words[1] > SAVE_WORD_LIMIT))
            header->words[1] = SAVE_WORD_LIMIT;
    }
    if (IS_OUTSIDE(header->first_word, 0, SAVE_WORD_LIMIT))
        return 0;
    if (IS_OUTSIDE(header->second_word, 0, SAVE_SECOND_WORD_LIMIT))
        return 0;
    if (IS_OUTSIDE(header->rank, 0, SAVE_RANK_LIMIT))
        return 0;
    if (IS_OUTSIDE(header->energy, 0.0f, SAVE_ENERGY_LIMIT))
        return 0;
    if (IS_OUTSIDE(header->full_energy, 0.0f, SAVE_ENERGY_LIMIT))
        return 0;
    if (IS_OUTSIDE(header->words[0], 0, SAVE_WORD_LIMIT))
        return 0;
    if (IS_OUTSIDE(header->words[1], 0, SAVE_WORD_LIMIT))
        return 0;
    return 1;
}

// The sum of the bytes of a save's data.
static inline u32 SaveData_GetChecksum(PTR(SaveData) data)
{
    PTR(BE(u8)) byte = GC_ADDRESS_OF(data->bytes[0]);
    u32 sum = 0;
    s32 i;

    for (i = 0; i < SAVE_DATA_SIZE; i++)
        sum += *byte++;
    UNROLLED_LOOP_PATH(SAVE_DATA_SIZE / 16);
    return sum;
}

// After each request to the card: looks up the name of its result when reports are asked for. The report itself is not
// in this version of the game.
static inline void SaveManager_ReportResult(PTR(SaveManager) self)
{
    if (GC_FALLS_THROUGH(self->reports_results != 0))
        CMemCard_GetResultName(GC_ADDRESS_OF(self->card), self->card.result);
}

// Ends the use of the card after an error.
static inline void SaveManager_CloseCard(PTR(SaveManager) self)
{
    CMemCard_CloseOnce(GC_ADDRESS_OF(self->card));
    CMemCard_UnmountOnce(GC_ADDRESS_OF(self->card));
}

// Can the save file of a slot be used?
s32 SaveSlot_IsValid(PTR(SaveSlot) slot)
{
    if (GC_FALLS_THROUGH(!SaveSlot_IsSaveFile(slot)))
        return 0;
    return SaveHeader_IsValid(GC_ADDRESS_OF(slot->header)) != 0;
}

// Reads the open save file to a buffer: its first copy, or the second one when the first is damaged. Returns 1 when
// neither is good; the file is then closed.
s32 SaveManager_ReadSaveTo(PTR(SaveManager) self, PTR(SaveCopy) destination)
{
    s32 copy = 0;

    self->step = SAVE_STEP_READ;
    do {
        PTR(SaveData) data = GC_ADDRESS_OF(destination->data);
        u32 checksum;

        CMemCard_Read(GC_ADDRESS_OF(self->card), destination, SAVE_COPY_SIZE, copy * SAVE_COPY_SIZE);
        SaveManager_ReportResult(self);
        if (GC_FALLS_THROUGH(self->card.result != CARD_RESULT_READY)) {
            CMemCard_CloseOnce(GC_ADDRESS_OF(self->card));
            return 1;
        }

        if (GC_FALLS_THROUGH(data->header.magic != SAVE_MAGIC))
            self->card.result = CARD_RESULT_FATAL_ERROR;
        SaveManager_ReportResult(self);
        if (GC_FALLS_THROUGH(self->card.result != CARD_RESULT_READY)) {
            if (GC_FALLS_THROUGH(copy == SAVE_COPY_COUNT - 1)) {
                CMemCard_CloseOnce(GC_ADDRESS_OF(self->card));
                return 1;
            }
            continue;
        }

        checksum = SaveData_GetChecksum(data);
        if (GC_FALLS_THROUGH(checksum != destination->checksum))
            self->card.result = CARD_RESULT_FATAL_ERROR;
        SaveManager_ReportResult(self);
        if (GC_FALLS_THROUGH(self->card.result != CARD_RESULT_READY)) {
            if (GC_FALLS_THROUGH(copy == SAVE_COPY_COUNT - 1)) {
                CMemCard_CloseOnce(GC_ADDRESS_OF(self->card));
                return 1;
            }
            continue;
        }

        if (GC_TAKEN(SaveHeader_IsValid(GC_ADDRESS_OF(data->header)) != 0))
            break;
        if (GC_FALLS_THROUGH(copy == SAVE_COPY_COUNT - 1)) {
            self->card.result = CARD_RESULT_FATAL_ERROR;
            CMemCard_CloseOnce(GC_ADDRESS_OF(self->card));
            return 1;
        }
    } while (GC_TAKEN(++copy < SAVE_COPY_COUNT));
    return 0;
}

// Reads the open save file to the object's own buffer: its first copy, or the second one, to the same place, when the
// first is damaged. Returns 1 when neither is good; the use of the card is then over.
s32 SaveManager_ReadSave(PTR(SaveManager) self)
{
    s32 copy = 0;

    self->step = SAVE_STEP_READ;
    do {
        PTR(SaveCopy) save = GC_ADDRESS_OF(self->copies[0]);
        u32 checksum;

        CMemCard_Read(GC_ADDRESS_OF(self->card), save, SAVE_COPY_SIZE, copy * SAVE_COPY_SIZE);
        SaveManager_ReportResult(self);
        if (GC_FALLS_THROUGH(self->card.result != CARD_RESULT_READY)) {
            SaveManager_CloseCard(self);
            return 1;
        }

        if (GC_FALLS_THROUGH(save->data.header.magic != SAVE_MAGIC)) {
            if (GC_FALLS_THROUGH(copy == SAVE_COPY_COUNT - 1)) {
                self->card.result = CARD_RESULT_FATAL_ERROR;
                SaveManager_CloseCard(self);
                return 1;
            }
            continue;
        }

        checksum = SaveData_GetChecksum(GC_ADDRESS_OF(save->data));
        if (GC_FALLS_THROUGH(checksum != save->checksum)) {
            if (GC_FALLS_THROUGH(copy == SAVE_COPY_COUNT - 1)) {
                self->card.result = CARD_RESULT_FATAL_ERROR;
                SaveManager_CloseCard(self);
                return 1;
            }
            continue;
        }

        if (GC_TAKEN(SaveHeader_IsValid(GC_ADDRESS_OF(save->data.header)) != 0))
            break;
        if (GC_FALLS_THROUGH(copy == SAVE_COPY_COUNT - 1)) {
            self->card.result = CARD_RESULT_FATAL_ERROR;
            SaveManager_CloseCard(self);
            return 1;
        }
    } while (GC_TAKEN(++copy < SAVE_COPY_COUNT));
    return 0;
}

// Opens the save file of a name, after creating it if asked to and if it is not there, then reads its status. Returns 1
// after an error; the use of the card is then over.
s32 SaveManager_OpenSave(PTR(SaveManager) self, PTR(const char) name, s32 creates)
{
    if (GC_FALLS_THROUGH(creates != 0)) {
        self->step = SAVE_STEP_CREATE;
        CMemCard_Create(GC_ADDRESS_OF(self->card), name, SAVE_FILE_SIZE);
        SaveManager_ReportResult(self);
        if (GC_FALLS_THROUGH(self->card.result != CARD_RESULT_READY)) {
            switch (GC_PATH_SWITCH(self->card.result, create_error_path)) {
            case CARD_RESULT_EXIST:
                self->step = SAVE_STEP_OPEN;
                CMemCard_Open(GC_ADDRESS_OF(self->card), name);
                SaveManager_ReportResult(self);
                if (GC_FALLS_THROUGH(self->card.result != CARD_RESULT_READY)) {
                    CMemCard_UnmountOnce(GC_ADDRESS_OF(self->card));
                    return 1;
                }
                break;
            default:
                CMemCard_UnmountOnce(GC_ADDRESS_OF(self->card));
                return 1;
            }
        }
    } else {
        self->step = SAVE_STEP_OPEN;
        CMemCard_Open(GC_ADDRESS_OF(self->card), name);
        SaveManager_ReportResult(self);
        if (GC_FALLS_THROUGH(self->card.result != CARD_RESULT_READY)) {
            CMemCard_UnmountOnce(GC_ADDRESS_OF(self->card));
            return 1;
        }
    }

    self->step = SAVE_STEP_READ_STATUS;
    CMemCard_GetStatus(GC_ADDRESS_OF(self->card), GC_ADDRESS_OF(self->status));
    SaveManager_ReportResult(self);
    if (GC_FALLS_THROUGH(self->card.result != CARD_RESULT_READY)) {
        SaveManager_CloseCard(self);
        return 1;
    }
    if (GC_FALLS_THROUGH(creates == 0) && GC_FALLS_THROUGH(self->status.length != SAVE_FILE_SIZE)) {
        self->card.result = CARD_RESULT_FATAL_ERROR;
        SaveManager_CloseCard(self);
        return 1;
    }
    return 0;
}

// Asks once what card is in a slot of the console, and its sizes. The last three arguments go on as they came.
s32 SaveManager_ProbeCard(PTR(SaveManager) self, s32 channel, PTR(BE(s32)) memory_size, PTR(BE(s32)) sector_size)
{
    return CMemCard_ProbeOnce(GC_ADDRESS_OF(self->card), channel, memory_size, sector_size);
}

// The stage where the save that was read was made.
s32 SaveManager_GetSavedStage(PTR(SaveManager) self)
{
    return self->copies[0].data.header.stage;
}

// Notes that the thread that works on the card has ended.
void SaveManager_PollThread(PTR(SaveManager) self)
{
    if (GC_FALLS_THROUGH(self->thread_is_running != 0) &&
        GC_FALLS_THROUGH(OSIsThreadTerminated(GC_ADDRESS_OF(card_thread)) != 0))
        self->thread_is_running = 0;
}

// One of the first steps of the game's start [hypothesis], which has nothing to do here.
s32 CardThread_ReturnOne(void)
{
    return 1;
}

// Starts the memory card library; no work is in progress.
void SaveManager_Init(PTR(SaveManager) self)
{
    CMemCard_Init(GC_ADDRESS_OF(self->card));
    CARDSetFastMode(1);
    memset(GC_ADDRESS_OF(self->copies[0]), 0, SAVE_FILE_SIZE);
    self->step = SAVE_STEP_NONE;
    self->cleared_word = 0;
    self->thread_is_running = 0;
    self->cleared_word_b = 0;
    self->reports_results = 0;
}

#if !GC_ORIGINAL_COMPILER
static void construct_card_thread()
{
    GC_CONSTRUCT(CThread, card_thread);
    register_global_object(GC_ADDRESS_OF(card_thread), destroy_thread.address(), GC_ADDRESS_OF(card_thread_link));
}
#endif
