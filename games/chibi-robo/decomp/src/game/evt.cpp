// The events of the game (game/evt.cpp): how one is started or put in a queue, four of the commands of their scripts,
// the object a script's number stands for, and three small functions.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through evt_exports.cpp, which binds the unit's data to
// guest memory.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: the class
// CCameraMemento from the game's type descriptors (RTTI), the functions from what they were seen to do [hypothesis].
// Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "evt.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
s32 EvtCommand_End(EvtRunner* self);
s32 EvtCommand_CallEntry(EvtRunner* self);
s32 EvtCommand_CallPlace(EvtRunner* self);
s32 EvtCommand_PushStackTop(EvtRunner* self);
void Evt_DoNothing(void);
void Evt_Start(EvtRunner* self, u32 event, XObj* object, s16 first_number, s16 second_number);
s32 Evt_ReturnOne(void);
void Evt_Reset(EvtRunner* self, s32 clears_shared_words, s32 clears_object_pairs);
XObj* CEvtData_FindObject(CEvtData* data, s16 number);

// The game's data files (game/globals.cpp).
u8* Globals_ResolveOffset(const LittleWord* place);
u8* Globals_GetBlockF8Entry(s32 index);
// Of game/xobjeffect.cpp.
void ItemList_RemoveEmpty(ItemList* list);
}

extern CGame MainGame;
extern EvtQueue evt_queue;
extern EvtSharedWords evt_shared_words;
extern ObjectPairs object_pairs;

// The bdnz of a loop of a constant count the original compiler unrolled (marked by the companion).
#define UNROLLED_LOOP_PATH(turns) ((void)0)
// The address of an object, as the word game.h keeps it in.
#define ADDRESS_WORD(object) ((s32)(object))
// The other way: what is at the address a word holds.
#define PLACE_OF_WORD(type, word) ((type*)(word))
#endif

#include "joint_inlines.h" // for COUNTED_LOOP

#define FIRST_PAIR_NUMBER 10000 // from this one, the numbers of objects are those of the list of pairs
#define SAME_OBJECT (-1)
#define OBJECT_STATUS_ACTIVE 1 // [hypothesis on the name]

static inline void PushWord(PTR(CStack) stack, s32 value)
{
    GC_PTR_CAST(BE(s32), stack->storage)[stack->top++] = value;
}

// A command of the event scripts [hypothesis]: the end of a script. The one that called it goes on; without one, the
// game's own runner starts the next event that waits. Returns 1 when nothing is left to run: the message window is told
// so if it was in use [hypothesis], and the robot's empty items go.
s32 EvtCommand_End(PTR(EvtRunner) self)
{
    PTR(XObjChr) robot;

    if (GC_FALLS_THROUGH(self->evt.stack_a.top > 0)) {
        self->evt.data.first_word = GC_PTR_CAST(BE(s32), self->evt.stack_a.storage)[--self->evt.stack_a.top];
        return 0;
    }
    if (GC_FALLS_THROUGH(self->owner == NULL)) {
        s32 place = evt_queue.first;
        u32 event = evt_queue.events[place];
        PTR(XObj) object = evt_queue.objects[place];
        s16 first_number = evt_queue.first_numbers[place];
        s16 second_number = evt_queue.second_numbers[place];

        evt_queue.events[place] = 0; // its place is free again
        evt_queue.first = (evt_queue.first + 1) % EVT_QUEUE_COUNT;
        if (GC_FALLS_THROUGH(event != 0)) {
            self->evt.data.first_word = event;
            self->evt.data.second_word = ADDRESS_WORD(object);
            self->evt.short_58 = first_number;
            self->evt.short_5a = second_number;
            return 0;
        }
    }
    self->evt.data.first_word = 0;
    if (GC_FALLS_THROUGH(self->evt.message_window != NULL) && GC_FALLS_THROUGH((s32)self->evt.word_54 != 0)) {
        self->evt.word_54 = 0;
        self->evt.message_window->word_445c0 = 1;
    }
    robot = GC_PTR_CAST(XObjChr, MainGame.object_bc);
    robot->items.removes_empty = 1;
    ItemList_RemoveEmpty(GC_ADDRESS_OF(robot->items));
    self->evt.data.first_word = 0;
    return 1;
}

// The next number of the script: 16 bits, the lowest byte first.
static inline s16 ReadScriptShort(PTR(EvtRunner) self)
{
    PTR(BE(u8)) place = PLACE_OF_WORD(BE(u8), self->evt.data.first_word);

    s16 value = place[0] + (place[1] << 8);

    self->evt.data.first_word = ADDRESS_WORD(place + 2);
    return value;
}

// Two commands of the event scripts [hypothesis]: keep the place that follows their argument, then go on with another
// script: the entry of a number, or the one at a place of the file.
s32 EvtCommand_CallEntry(PTR(EvtRunner) self)
{
    PushWord(GC_ADDRESS_OF(self->evt.stack_a), self->evt.data.first_word + 2);
    self->evt.data.first_word = ADDRESS_WORD(Globals_GetBlockF8Entry(ReadScriptShort(self)));
    return 0;
}

s32 EvtCommand_CallPlace(PTR(EvtRunner) self)
{
    PushWord(GC_ADDRESS_OF(self->evt.stack_a), self->evt.data.first_word + 4);
    self->evt.data.first_word =
        ADDRESS_WORD(Globals_ResolveOffset(PLACE_OF_WORD(const LittleWord, self->evt.data.first_word)));
    return 0;
}

// A command of the event scripts [hypothesis]: keeps where the top of the third stack is.
s32 EvtCommand_PushStackTop(PTR(EvtRunner) self)
{
    PushWord(GC_ADDRESS_OF(self->evt.stack_b), self->evt.stack_c.top);
    return 0;
}

void Evt_DoNothing(void)
{
}

// Puts an event in the first free place of the queue; it is lost when there is none.
static inline void QueueEvent(u32 event, PTR(XObj) object, s16 first_number, s16 second_number)
{
    s32 i;

    for (i = 0; i < EVT_QUEUE_COUNT; i++) {
        s32 place = (evt_queue.first + i) % EVT_QUEUE_COUNT;

        if (GC_FALLS_THROUGH(evt_queue.events[place] == 0)) {
            evt_queue.events[place] = event;
            evt_queue.objects[place] = object;
            evt_queue.first_numbers[place] = first_number;
            evt_queue.second_numbers[place] = second_number;
            return;
        }
        (void)GC_TAKEN(i + 1 < EVT_QUEUE_COUNT);
    }
}

static inline void ForgetScript(PTR(EvtRunner) self)
{
    self->evt.data.first_word = 0;
    self->evt.word_14 = 0;
    self->evt.word_18 = 0;
    self->evt.word_1c = 0;
    self->evt.stack_a.top = 0;
    self->evt.stack_b.top = 0;
    self->evt.stack_c.top = 0;
}

static inline void ForgetWaitingEvents(void)
{
    s32 i;

    evt_queue.first = 0;
    for (i = 0; i < EVT_QUEUE_COUNT; i++)
        evt_queue.events[i] = 0;
    UNROLLED_LOOP_PATH(4);
}

// Nothing runs any more. The game's own runner forgets the events that wait too.
static inline void StopEvent(PTR(EvtRunner) self)
{
    ForgetScript(self);
    if (GC_FALLS_THROUGH(self->owner == NULL))
        ForgetWaitingEvents();
}

// The object an event is started for: the runner's own, if it has one.
static inline PTR(XObj) ChooseObject(PTR(EvtRunner) self, PTR(XObj) object)
{
    if (GC_FALLS_THROUGH(self->owner != NULL))
        return self->owner;
    return object;
}

// Starts an event (the address of its script [hypothesis], 0: nothing to do) for an object, with two numbers. The
// game's own runner puts it in the queue when it runs one already; an object's runner drops the one it runs, and always
// works for its own object.
void Evt_Start(PTR(EvtRunner) self, u32 event, PTR(XObj) object, s16 first_number, s16 second_number)
{
    if (GC_TAKEN(event == 0))
        return;
    if (GC_FALLS_THROUGH((u32)self->evt.data.first_word != 0) && GC_FALLS_THROUGH(self->owner == NULL)) {
        QueueEvent(event, object, first_number, second_number);
        return;
    }
    StopEvent(self);
    self->evt.word_0c = 0;
    self->evt.word_10 = 0;
    self->evt.word_54 = 0;
    self->evt.short_58 = -1;
    self->evt.short_5a = -1;
    self->evt.data.first_word = event;
    self->evt.data.second_word = ADDRESS_WORD(ChooseObject(self, object));
    self->evt.short_58 = first_number;
    self->evt.short_5a = second_number;
}

s32 Evt_ReturnOne(void)
{
    return 1;
}

// Nothing runs any more; for the game's own runner, nothing waits either, and what the scripts share is cleared if the
// caller says so.
void Evt_Reset(PTR(EvtRunner) self, s32 clears_shared_words, s32 clears_object_pairs)
{
    ForgetScript(self);
    if (GC_FALLS_THROUGH(self->owner == NULL)) {
        if (GC_FALLS_THROUGH(clears_shared_words != 0)) {
            for (s32 i = 0; i < EVT_SHARED_WORD_COUNT; i++) { // unrolled in the original: no branch
                evt_shared_words.first_row[i] = 0;
                evt_shared_words.second_row[i] = 0;
            }
        }
        ForgetWaitingEvents();
        if (GC_FALLS_THROUGH(clears_object_pairs != 0))
            object_pairs.count = 0;
    }
    self->evt.word_0c = 0;
    self->evt.word_10 = 0;
    self->evt.word_54 = 0;
    self->evt.short_58 = -1;
    self->evt.short_5a = -1;
}

// The object the list of pairs gives for a number, if it is active.
static inline PTR(XObj) FindPairObject(s16 number)
{
    for (s32 i = 0; COUNTED_LOOP(i == 0, i < object_pairs.count); i++) {
        if (GC_FALLS_THROUGH(object_pairs.pairs[i].number == number)) {
            PTR(XObj) object = MainGame.objects[object_pairs.pairs[i].object];

            if (GC_FALLS_THROUGH(object != NULL) &&
                GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_ACTIVE) != 0))
                return object;
            return NULL;
        }
    }
    return NULL;
}

// The object a number of a script stands for: one of the list of pairs, one of the scene, or the event's own. Another
// negative number comes back as it is, in the place of an address: the caller knows what it means [hypothesis].
PTR(XObj) CEvtData_FindObject(PTR(CEvtData) data, s16 number)
{
    if (GC_FALLS_THROUGH(number >= FIRST_PAIR_NUMBER)) {
        PTR(XObj) object = FindPairObject(number);

        if (GC_TAKEN(object != NULL))
            return object;
        return NULL;
    }
    if (GC_FALLS_THROUGH(number >= 0))
        return MainGame.objects[number];
    if (GC_FALLS_THROUGH(number == SAME_OBJECT))
        return PLACE_OF_WORD(XObj, data->second_word);
    return PLACE_OF_WORD(XObj, number);
}

// Called by address only. The vectors are left as they are.
GC_CONSTRUCTOR_OF(CCameraMemento)
{
    GC_SET_VTABLE(CCameraMemento_vtable);
    GC_CONSTRUCT(CVec, vec_a);
    GC_CONSTRUCT(CVec, vec_b);
    GC_CONSTRUCT(CVec, vec_c);
}
