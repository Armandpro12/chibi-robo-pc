// The memory card (game/system/cmemcard.cpp): each request to the SDK is made again until the card is no longer busy,
// and its result is kept.
//
// One source for two compilers (runtime/core/decomp/gcsrc.h); clang compiles it through cmemcard_exports.cpp. Names of
// the classes and of the functions: what they were seen to do [hypothesis]; CARD...: the SDK's. Function order: the
// original's. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cmemcard.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
const char* CMemCard_GetResultName(CMemCard* self, s32 result);
s32 CMemCard_SetStatus(CMemCard* self, const void* status);
s32 CMemCard_GetStatus(CMemCard* self, void* status);
s32 CMemCard_GetFreeBlocks(CMemCard* self, s32* free_bytes, s32* free_files);
s32 CMemCard_Write(CMemCard* self, const void* source, s32 size, s32 offset);
s32 CMemCard_Read(CMemCard* self, void* destination, s32 size, s32 offset);
s32 CMemCard_Close(CMemCard* self);
s32 CMemCard_Open(CMemCard* self, const char* name);
s32 CMemCard_Create(CMemCard* self, const char* name, u32 size);
s32 CMemCard_Check(CMemCard* self);
s32 CMemCard_Unmount(CMemCard* self);
s32 CMemCard_Mount(CMemCard* self, s32 channel, void* detach_callback);
s32 CMemCard_ProbeOnce(CMemCard* self, s32 channel, s32* memory_size, s32* sector_size);
s32 CMemCard_Probe(CMemCard* self, s32 channel, s32* memory_size, s32* sector_size);
void CMemCard_Init(CMemCard* self);
void StartRecord_Init(StartRecord* self);

void DCInvalidateRange(void* start, u32 size);
void CARDInit();
s32 CARDProbeEx(s32 channel, s32* memory_size, s32* sector_size);
s32 CARDMount(s32 channel, void* work_area, void* detach_callback);
s32 CARDUnmount(s32 channel);
s32 CARDCheck(s32 channel);
s32 CARDFreeBlocks(s32 channel, s32* free_bytes, s32* free_files);
s32 CARDGetSectorSize(s32 channel, u32* size);
s32 CARDCreate(s32 channel, const char* name, u32 size, CARDFileInfo* file);
s32 CARDOpen(s32 channel, const char* name, CARDFileInfo* file);
s32 CARDClose(CARDFileInfo* file);
s32 CARDRead(CARDFileInfo* file, void* destination, s32 size, s32 offset);
s32 CARDWrite(CARDFileInfo* file, const void* source, s32 size, s32 offset);
s32 CARDGetStatus(s32 channel, s32 file_number, void* status);
s32 CARDSetStatus(s32 channel, s32 file_number, const void* status);
void StartRecord_BeforeInit(s32 mode);
}
#define RESULT_NAME(name, text) text
// Unsigned division (divwu): the PC traps on a zero divisor, the console does not (cmemcard_exports.cpp).
#define CMEMCARD_DIVWU(a, b) ((a) / (b))
#endif

// The name of a result, for a report.
PTR(const char) CMemCard_GetResultName(PTR(CMemCard) self, s32 result)
{
    switch (GC_PATH_SWITCH(result, result_name_path)) {
    case CARD_RESULT_UNLOCKED:
        return RESULT_NAME(cmemcard_card_result_unlocked, "CARD_RESULT_UNLOCKED");
    case CARD_RESULT_READY:
        return RESULT_NAME(cmemcard_card_result_ready, "CARD_RESULT_READY");
    case CARD_RESULT_BUSY:
        return RESULT_NAME(cmemcard_card_result_busy, "CARD_RESULT_BUSY");
    case CARD_RESULT_WRONGDEVICE:
        return RESULT_NAME(cmemcard_card_result_wrongdevice, "CARD_RESULT_WRONGDEVICE");
    case CARD_RESULT_NOCARD:
        return RESULT_NAME(cmemcard_card_result_nocard, "CARD_RESULT_NOCARD");
    case CARD_RESULT_NOFILE:
        return RESULT_NAME(cmemcard_card_result_nofile, "CARD_RESULT_NOFILE");
    case CARD_RESULT_IOERROR:
        return RESULT_NAME(cmemcard_card_result_ioerror, "CARD_RESULT_IOERROR");
    case CARD_RESULT_BROKEN:
        return RESULT_NAME(cmemcard_card_result_broken, "CARD_RESULT_BROKEN");
    case CARD_RESULT_EXIST:
        return RESULT_NAME(cmemcard_card_result_exist, "CARD_RESULT_EXIST");
    case CARD_RESULT_NOENT:
        return RESULT_NAME(cmemcard_card_result_noent, "CARD_RESULT_NOENT");
    case CARD_RESULT_INSSPACE:
        return RESULT_NAME(cmemcard_card_result_insspace, "CARD_RESULT_INSSPACE");
    case CARD_RESULT_NOPERM:
        return RESULT_NAME(cmemcard_card_result_noperm, "CARD_RESULT_NOPERM");
    case CARD_RESULT_LIMIT:
        return RESULT_NAME(cmemcard_card_result_limit, "CARD_RESULT_LIMIT");
    case CARD_RESULT_NAMETOOLONG:
        return RESULT_NAME(cmemcard_card_result_nametoolong, "CARD_RESULT_NAMETOOLONG");
    case CARD_RESULT_ENCODING:
        return RESULT_NAME(cmemcard_card_result_encoding, "CARD_RESULT_ENCODING");
    case CARD_RESULT_CANCELED:
        return RESULT_NAME(cmemcard_card_result_canceled, "CARD_RESULT_CANCELED");
    case CARD_RESULT_FATAL_ERROR:
        return RESULT_NAME(cmemcard_card_result_fatal_error, "CARD_RESULT_FATAL_ERROR");
    }
    return RESULT_NAME(cmemcard_illegal, "Illegal");
}

// Makes a request to the memory card until it is no longer busy; its result is kept in the object.
#define REQUEST(request)                                                                                               \
    while (GC_TAKEN((self->result = (request)) == CARD_RESULT_BUSY))                                                   \
        ;

// Changes what the card says about the open file.
s32 CMemCard_SetStatus(PTR(CMemCard) self, PTR(const void) status)
{
    REQUEST(CARDSetStatus(self->channel, self->file.fileNo, status))
    return self->result;
}

// Reads what the card says about the open file.
s32 CMemCard_GetStatus(PTR(CMemCard) self, PTR(void) status)
{
    REQUEST(CARDGetStatus(self->channel, self->file.fileNo, status))
    return self->result;
}

// Reads how many bytes and files the card still has room for; returns the number of free blocks, 0 after an error.
s32 CMemCard_GetFreeBlocks(PTR(CMemCard) self, PTR(BE(s32)) free_bytes, PTR(BE(s32)) free_files)
{
    GC_GUEST_LOCAL(BE(u32), sector_size);

    REQUEST(CARDFreeBlocks(self->channel, free_bytes, free_files))
    if (GC_FALLS_THROUGH(self->result != CARD_RESULT_READY))
        return 0;
    // As in the original: the result is compared, not kept, and a comparison is never -1. The request is made once, and
    // the result looked at next is still the one of the request above.
    s32 same_result;
    do
        same_result = CARDGetSectorSize(self->channel, GC_ADDRESS_OF(sector_size)) == self->result;
    while (GC_TAKEN(same_result == CARD_RESULT_BUSY));
    if (GC_FALLS_THROUGH(self->result != CARD_RESULT_READY))
        return 0;
    return CMEMCARD_DIVWU(*free_bytes, sector_size);
}

// Writes to the open file.
s32 CMemCard_Write(PTR(CMemCard) self, PTR(const void) source, s32 size, s32 offset)
{
    REQUEST(CARDWrite(GC_ADDRESS_OF(self->file), source, size, offset))
    return self->result;
}

// Reads from the open file. The CPU's cache then forgets what it held of the destination.
s32 CMemCard_Read(PTR(CMemCard) self, PTR(void) destination, s32 size, s32 offset)
{
    REQUEST(CARDRead(GC_ADDRESS_OF(self->file), destination, size, offset))
    DCInvalidateRange(destination, size);
    return self->result;
}

// Closes the open file.
s32 CMemCard_Close(PTR(CMemCard) self)
{
    REQUEST(CARDClose(GC_ADDRESS_OF(self->file)))
    return self->result;
}

// Opens a file by its name.
s32 CMemCard_Open(PTR(CMemCard) self, PTR(const char) name)
{
    REQUEST(CARDOpen(self->channel, name, GC_ADDRESS_OF(self->file)))
    return self->result;
}

// Creates a file, which becomes the open one.
s32 CMemCard_Create(PTR(CMemCard) self, PTR(const char) name, u32 size)
{
    REQUEST(CARDCreate(self->channel, name, size, GC_ADDRESS_OF(self->file)))
    return self->result;
}

// Checks the card's directory.
s32 CMemCard_Check(PTR(CMemCard) self)
{
    REQUEST(CARDCheck(self->channel))
    return self->result;
}

// Ends the use of the card.
s32 CMemCard_Unmount(PTR(CMemCard) self)
{
    REQUEST(CARDUnmount(self->channel))
    return self->result;
}

// Starts to use the card of a slot; `detach_callback` is called when it is taken out.
s32 CMemCard_Mount(PTR(CMemCard) self, s32 channel, PTR(void) detach_callback)
{
    self->channel = channel;
    REQUEST(CARDMount(self->channel, GC_ADDRESS_OF(self->work_area[0]), detach_callback))
    return self->result;
}

// Asks once what card is in a slot, and its sizes.
s32 CMemCard_ProbeOnce(PTR(CMemCard) self, s32 channel, PTR(BE(s32)) memory_size, PTR(BE(s32)) sector_size)
{
    return self->result = CARDProbeEx(channel, memory_size, sector_size);
}

// Asks what card is in a slot, and its sizes, until it answers.
s32 CMemCard_Probe(PTR(CMemCard) self, s32 channel, PTR(BE(s32)) memory_size, PTR(BE(s32)) sector_size)
{
    REQUEST(CARDProbeEx(channel, memory_size, sector_size))
    return self->result;
}

// Starts the SDK's memory card library.
void CMemCard_Init(PTR(CMemCard) self)
{
    CARDInit();
    self->result = CARD_RESULT_READY;
}

// Sets the first state of an object whose role is not known yet.
void StartRecord_Init(PTR(StartRecord) self)
{
    StartRecord_BeforeInit(1);
    self->word_0 = 0;
    self->word_84 = 1;
    self->word_a8 = 0;
    self->word_ac = -1;
}
