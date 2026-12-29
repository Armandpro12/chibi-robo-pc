// The events of the game (game/evt.cpp): how one is started or put in a queue, one of the commands of their scripts,
// and three small functions.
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
s32 EvtCommand_PushStackTop(EvtRunner* self);
void Evt_DoNothing(void);
void Evt_Start(EvtRunner* self, u32 event, XObj* object, s16 first_number, s16 second_number);
s32 Evt_ReturnOne(void);
}

extern EvtQueue evt_queue;

// The bdnz of a loop of a constant count the original compiler unrolled (marked by the companion).
#define UNROLLED_LOOP_PATH(turns) ((void)0)
// The address of an object, as the word game.h keeps it in.
#define ADDRESS_WORD(object) ((s32)(object))
#endif

static inline void PushWord(PTR(CStack) stack, s32 value)
{
    GC_PTR_CAST(BE(s32), stack->storage)[stack->top++] = value;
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

// Nothing runs any more. The game's own runner forgets the events that wait too.
static inline void StopEvent(PTR(EvtRunner) self)
{
    s32 i;

    self->evt.data.first_word = 0;
    self->evt.word_14 = 0;
    self->evt.word_18 = 0;
    self->evt.word_1c = 0;
    self->evt.stack_a.top = 0;
    self->evt.stack_b.top = 0;
    self->evt.stack_c.top = 0;
    if (GC_FALLS_THROUGH(self->owner == NULL)) {
        evt_queue.first = 0;
        for (i = 0; i < EVT_QUEUE_COUNT; i++)
            evt_queue.events[i] = 0;
        UNROLLED_LOOP_PATH(4);
    }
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

// Called by address only. The vectors are left as they are.
GC_CONSTRUCTOR_OF(CCameraMemento)
{
    GC_SET_VTABLE(CCameraMemento_vtable);
    GC_CONSTRUCT(CVec, vec_a);
    GC_CONSTRUCT(CVec, vec_b);
    GC_CONSTRUCT(CVec, vec_c);
}
