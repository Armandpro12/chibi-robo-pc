// Types of game/evt.cpp: what runs an event script, the queue of the events that wait, and the camera's memento.
//
// CCameraMemento is a name of the game's type descriptors (RTTI); the other names and every field name are
// [hypothesis]. Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_EVT_H
#define GAME_EVT_H

#include "globals.h"
#include "msg.h"
#include "xobjchr.h"

// What runs an event script: the script's data (CEvt of game.h), after the object it belongs to. The class of the
// original holds this first word too, so CEvt starts one word later in game.h than in the original [hypothesis].
struct EvtRunner {
    PTR(XObj) owner; // null: none, the runner is the game's own [hypothesis]
    CEvt evt;
};

// The events the game's own runner could not start, because it had one already: a ring of 128 places.
#define EVT_QUEUE_COUNT 128
struct EvtQueue {
    BE(s32) first; // the place of the next event to start
    BE(u32) events[EVT_QUEUE_COUNT]; // 0: a free place
    BE(u32) fields_not_used_here;
    PTR(XObj) objects[EVT_QUEUE_COUNT];
    BE(s16) first_numbers[EVT_QUEUE_COUNT];
    BE(s16) second_numbers[EVT_QUEUE_COUNT];
};

// Two rows of words the scripts share, only cleared here [hypothesis on what they are].
#define EVT_SHARED_WORD_COUNT 10
struct EvtSharedWords {
    BE(s32) first_row[EVT_SHARED_WORD_COUNT];
    BE(s32) second_row[EVT_SHARED_WORD_COUNT];
};

// Three vectors the camera had [hypothesis, from the class's name].
class CCameraMemento {
public:
    GC_VTABLE_POINTER
    GAME_DESTRUCTOR(CCameraMemento)
    CVec vec_a;
    CVec vec_b;
    CVec vec_c;

    GC_CONSTRUCTOR(CCameraMemento);
};

#endif
