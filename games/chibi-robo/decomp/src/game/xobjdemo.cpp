// The demo scenes' object (game/xobjdemo.cpp): its reset, the end of a memory card operation on the screen of the save
// file, and the unit's initialisation.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjdemo_exports.cpp, which binds the unit's
// data and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: XObjDemo
// from the game's type descriptors (RTTI), the other structures are [hypothesis]; Class_Method names say what the
// function was seen to do [hypothesis] (CardScreen_CheckRead receives a CardScreen, not an XObjDemo). Written from
// the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjdemo.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjDemo_Reset(XObjDemo* demo);
void CardScreen_CheckReadAll(CardScreen* screen, s32 frames);
void CardScreen_CheckRead(CardScreen* screen, s32 frames);
void __sinit_xobjdemo_cpp(void);

// Functions of other units and of the console's library.
void XObj_Reset(XObj* object);
s32 Menu_IndexOfLatest(s64 first, s64 second, s64 third);
s32 SaveSlot_IsValid(SaveSlot* slot);
void OSTicksToCalendarTime(s64 ticks, OSCalendarTime* calendar);
s64 OSCalendarTimeToTicks(OSCalendarTime* calendar);
}

// Ticks of the console's clock in a second: a quarter of the bus's frequency, which the console writes there when it
// starts.
#define TICKS_PER_SECOND (*(u32*)0x800000F8 / 4)

// The times of the slots; the original leaves those of the slots not in use to what the stack holds.
#define UNSET_TIMES(name) s64 name[SCREEN_SLOT_COUNT]

extern CGame MainGame;
extern SaveSlotSummary save_slot_summaries[3]; // zero-initialised data of the unit
extern DemoStateMethods demo_state_methods;
#endif

#define FRAMES_PER_MINUTE 3600
#define FRAMES_PER_HOUR 216000

#define SCREEN_SLOT_COUNT 3

// States of the card's screen [hypothesis].
#define SCREEN_SLOTS_READ 2
#define SCREEN_CHOICE 0xB
#define SCREEN_CARD_ERROR 0xE
#define SCREEN_CARD_UNREADABLE 0x13
#define SCREEN_CARD_REPLACED 0x14
#define SCREEN_SLOT_READ 0x18

// Results of the card library.
#define CARD_RESULT_WRONGDEVICE (-2)
#define CARD_RESULT_NOCARD (-3)
#define CARD_RESULT_IOERROR (-5)
#define CARD_RESULT_BROKEN (-6)
#define CARD_RESULT_ENCODING (-13)

// Puts the object back to its first state.
void XObjDemo_Reset(PTR(XObjDemo) demo)
{
    XObj_Reset(demo);
    demo->word_980 = 0;
    demo->word_984 = 0;
    demo->word_b1c = -1;
    demo->word_b20 = 0;
    demo->words_25e4[0] = -1;
    demo->words_25e4[1] = -1;
    demo->words_25e4[2] = -1;
    demo->words_25e4[3] = -1;
    demo->words_25e4[4] = -1;
    demo->words_25e4[5] = -1;
    demo->words_25e4[6] = -1;
    demo->words_25e4[7] = -1;
}

static inline void ChangeState(PTR(CardScreen) screen, s32 state)
{
    screen->previous_state = screen->state;
    screen->state = state;
    screen->state_step = 0;
}

// Keeps what the screen shows of a slot in use.
static inline void KeepSummary(PTR(SaveSlotSummary) summary, PTR(SaveSlot) slot)
{
    summary->in_use = 1;
    summary->word_90 = slot->word_90;
    summary->float_98 = slot->float_98;
    summary->float_9c = slot->float_9c;
    summary->word_a0 = slot->word_a0;
    summary->word_8c = slot->word_8c;
    summary->word_a4 = slot->word_a4;
    summary->word_94 = slot->word_94;
    summary->hours = slot->frames_played / FRAMES_PER_HOUR;
    summary->minutes = slot->frames_played / FRAMES_PER_MINUTE % 60;
    summary->word_7c = slot->word_7c;
    summary->word_80 = slot->word_80;
    if (GC_FALLS_THROUGH(slot->word_a8 > 0))
        summary->has_word_a8 = 1;
    else
        summary->has_word_a8 = 0;
}

// Looks at the card operation the screen waits for: once it has succeeded, keeps what the screen shows of the three
// slots and selects the one of the latest save; if it has failed, goes to the state that tells why.
void CardScreen_CheckReadAll(PTR(CardScreen) screen, s32 frames)
{
    PTR(MemoryCard) card = GC_ADDRESS_OF(MainGame.card);
    s32 card_state = card->state;
    screen->frames_left -= frames;
    if (GC_FALLS_THROUGH(screen->frames_left < 0))
        screen->frames_left = 0;

    switch (GC_PATH_SWITCH(card_state, card_state_path)) {
    case 0: {
        UNSET_TIMES(times);
        for (s32 i = 0; i < SCREEN_SLOT_COUNT; i++) {
            PTR(SaveSlot) slot = GC_ADDRESS_OF(card->slots[i]);
            if (GC_FALLS_THROUGH(slot->in_use)) {
                GC_GUEST_LOCAL(OSCalendarTime, calendar);
                OSTicksToCalendarTime((s64)slot->time * TICKS_PER_SECOND, GC_ADDRESS_OF(calendar));
                KeepSummary(GC_ADDRESS_OF(save_slot_summaries[i]), slot);
                times[i] = OSCalendarTimeToTicks(GC_ADDRESS_OF(calendar));
                if (GC_TAKEN(slot->word_4 != 0) || GC_FALLS_THROUGH(SaveSlot_IsValid(slot) == 0))
                    save_slot_summaries[i].word_40 = 1;
                else
                    save_slot_summaries[i].word_40 = 0;
            }
            (void)GC_TAKEN(i + 1 < SCREEN_SLOT_COUNT); // the loop's test, at its end in the original
        }
        screen->card_free_files = MainGame.card_free_files;
        screen->card_free_blocks = MainGame.card_free_blocks;
        ChangeState(screen, SCREEN_SLOTS_READ);
        if (GC_FALLS_THROUGH(screen->selects_latest == 0))
            screen->selected_slot = 0;
        else
            screen->selected_slot = Menu_IndexOfLatest(times[0], times[1], times[2]);
        screen->float_37e8 = 1.0f;
        break;
    }
    case 4:
        break;
    case 1:
    case 2:
    case 3:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15: {
        s32 card_result = MainGame.card.result;
        screen->card_result = card_result;
        switch (GC_PATH_SWITCH(card_result, card_result_path)) {
        case -128:
        case -14:
        case CARD_RESULT_ENCODING:
        case -12:
        case -11:
        case -10:
        case -9:
        case -8:
        case -7:
        case CARD_RESULT_BROKEN:
        case CARD_RESULT_IOERROR:
        case -4:
        case CARD_RESULT_NOCARD:
        case CARD_RESULT_WRONGDEVICE:
        case -1:
        case 0:
            if (GC_TAKEN(card_result == CARD_RESULT_BROKEN) || GC_FALLS_THROUGH(card_result == CARD_RESULT_ENCODING)) {
                ChangeState(screen, SCREEN_CHOICE);
                screen->word_37fc = 1;
            } else if (GC_FALLS_THROUGH(card_result == CARD_RESULT_IOERROR)) {
                ChangeState(screen, SCREEN_CARD_UNREADABLE);
                screen->byte_37e1 = 1;
            } else {
                ChangeState(screen, SCREEN_CARD_ERROR);
                screen->message_offset = -32.0f;
            }
            screen->float_37e8 = 1.0f;
            break;
        default:
            ChangeState(screen, SCREEN_CARD_ERROR);
            screen->float_37e8 = 1.0f;
            screen->message_offset = -32.0f;
            break;
        }
        break;
    }
    }
}

// Looks at the card operation the screen waits for: once it has succeeded, keeps what the screen shows of the selected
// slot; if it has failed, goes to the state that tells why.
void CardScreen_CheckRead(PTR(CardScreen) screen, s32 frames)
{
    PTR(MemoryCard) card = GC_ADDRESS_OF(MainGame.card);
    s32 card_state = card->state;
    screen->frames_left -= frames;
    if (GC_FALLS_THROUGH(screen->frames_left < 0))
        screen->frames_left = 0;

    switch (GC_PATH_SWITCH(card_state, card_state_path)) {
    case 0: {
        screen->card_free_files = MainGame.card_free_files;
        screen->card_free_blocks = MainGame.card_free_blocks;
        PTR(SaveSlot) slot = GC_ADDRESS_OF(card->slots[screen->selected_slot]);
        if (GC_FALLS_THROUGH(slot->in_use)) {
            save_slot_summaries[screen->selected_slot].in_use = 1;
            save_slot_summaries[screen->selected_slot].word_90 = slot->word_90;
            save_slot_summaries[screen->selected_slot].float_98 = slot->float_98;
            save_slot_summaries[screen->selected_slot].float_9c = slot->float_9c;
            save_slot_summaries[screen->selected_slot].word_a0 = slot->word_a0;
            save_slot_summaries[screen->selected_slot].word_8c = slot->word_8c;
            save_slot_summaries[screen->selected_slot].word_a4 = slot->word_a4;
            save_slot_summaries[screen->selected_slot].word_94 = slot->word_94;
            save_slot_summaries[screen->selected_slot].hours = slot->frames_played / FRAMES_PER_HOUR;
            save_slot_summaries[screen->selected_slot].minutes = slot->frames_played / FRAMES_PER_MINUTE % 60;
            save_slot_summaries[screen->selected_slot].word_7c = slot->word_7c;
            save_slot_summaries[screen->selected_slot].word_80 = slot->word_80;
            save_slot_summaries[screen->selected_slot].word_40 = 0;
            if (GC_FALLS_THROUGH(slot->word_a8 > 0))
                save_slot_summaries[screen->selected_slot].has_word_a8 = 1;
            else
                save_slot_summaries[screen->selected_slot].has_word_a8 = 0;
        }
        ChangeState(screen, SCREEN_SLOT_READ);
        break;
    }
    case 4:
        break;
    case 1:
    case 2:
    case 3:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15: {
        s32 card_result = MainGame.card.result;
        screen->card_result = card_result;
        switch (GC_PATH_SWITCH(card_result, card_result_path)) {
        case -128:
        case -14:
        case CARD_RESULT_ENCODING:
        case -12:
        case -11:
        case -10:
        case -9:
        case -8:
        case -7:
        case CARD_RESULT_BROKEN:
        case CARD_RESULT_IOERROR:
        case -4:
        case CARD_RESULT_NOCARD:
        case CARD_RESULT_WRONGDEVICE:
        case -1:
        case 0:
            if (GC_FALLS_THROUGH(card_state == 2) &&
                (GC_TAKEN(card_result == CARD_RESULT_BROKEN) ||
                 GC_FALLS_THROUGH(card_result == CARD_RESULT_ENCODING))) {
                ChangeState(screen, SCREEN_CHOICE);
                screen->word_37fc = 1;
                screen->byte_37e1 = 1;
            } else if (GC_TAKEN(card_result == CARD_RESULT_NOCARD) ||
                       GC_FALLS_THROUGH(card_result == CARD_RESULT_IOERROR)) {
                ChangeState(screen, SCREEN_CARD_REPLACED);
                screen->byte_37e1 = 1;
            } else {
                ChangeState(screen, SCREEN_CARD_ERROR);
                screen->message_offset = -32.0f;
            }
            screen->float_37e8 = 1.0f;
            break;
        default:
            ChangeState(screen, SCREEN_CARD_ERROR);
            screen->float_37e8 = 1.0f;
            screen->message_offset = -32.0f;
            break;
        }
        break;
    }
    }
}

// Runs before the game starts: copies the values of the states' methods to the table the object uses. The original,
// made by the compiler, has one copy for each word, not a loop.
void __sinit_xobjdemo_cpp(void)
{
    for (s32 i = 0; i < 26; i++) {
        demo_state_methods.methods[i].this_offset = demo_state_methods.values[i].this_offset;
        demo_state_methods.methods[i].vtable_offset = demo_state_methods.values[i].vtable_offset;
        demo_state_methods.methods[i].function = demo_state_methods.values[i].function;
    }
}
