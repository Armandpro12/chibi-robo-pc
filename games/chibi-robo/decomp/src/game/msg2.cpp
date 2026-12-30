// The end of the unit game/msg2.cpp: the thread that works on the memory card, constructed when the program starts.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through msg2_exports.cpp, which binds the unit's data to
// guest memory.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the function and the object from what the unit does [hypothesis]. Written from the
// disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "msg2.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
s32 CardThread_ReturnOne(void);
}

// Constructed when the program starts, and registered to be destroyed when it ends, by the function the compiler makes
// for the unit's global objects (__sinit_msg2_cpp).
CThread card_thread;
#endif

// One of the first steps of the game's start [hypothesis], which has nothing to do here.
s32 CardThread_ReturnOne(void)
{
    return 1;
}

#if !GC_ORIGINAL_COMPILER
static void construct_card_thread()
{
    GC_CONSTRUCT(CThread, card_thread);
    register_global_object(GC_ADDRESS_OF(card_thread), destroy_thread.address(), GC_ADDRESS_OF(card_thread_link));
}
#endif
