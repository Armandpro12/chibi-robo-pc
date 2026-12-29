// The game's second C++ unit (game/xobjs.cpp): constructors of the game objects derived from XObj, of a few particles
// and effects, and of the three threads constructed when the program starts (xobjs.h).
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjs_exports.cpp, which binds the unit's data
// and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. A constructor's
// steps (GC_CONSTRUCT, GC_SET_VTABLE) are the ones the original compiler adds on its own, in its order. Those of
// XObjFlags, XObjActor and XObjAttachment, the bases of several classes, are inline in xobjs.h. Names: classes
// from the game's type descriptors (RTTI), except the ones xobjs.h marks [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL, except the offsets of XObjSpider).
#include "decomp/gcsrc.h"
#include "xobjs.h"

#if GC_ORIGINAL_COMPILER
// The original compiler calls the constructors of XObjFlags, XObjActor and XObjAttachment, as the original does, only
// when it sees XObj's; without it, it inlines them. Under clang, XObj's is a guest call (xobjs_exports.cpp).
#include "xobj_constructors.h"

// Zero-initialised data of the unit.
extern XObjSharedData dust_shared_data;
extern XObjSharedData item_shared_data;
extern XObjSharedData coin_shared_data;

extern s32 gFileHeap; // the heap of the files (system/cfile.cpp)

struct OSMessageQueue; // the SDK's, reached only through its functions

extern "C" {
void CMsgQueue_Create(CMsgQueue* queue, s32 count);
CObjArchive* CObjArchive_FindFree(CObjArchive* archives);

// Functions of the SDK this unit calls.
void* OSAllocFromHeap(s32 heap, u32 size);
void OSInitMessageQueue(OSMessageQueue* queue, void* messages, s32 count);
}
#endif

// How many archives of objects the game holds [hypothesis on what the table is].
#define OBJECT_ARCHIVE_COUNT 0x400

// --- queue of messages, archives ------------------------------------------------------------------------------------

// Gives the queue the memory of its messages (one word each), from the heap of the files, and starts it empty.
void CMsgQueue_Create(PTR(CMsgQueue) queue, s32 count)
{
    queue->messages = OSAllocFromHeap(gFileHeap, count * 4);
    OSInitMessageQueue(GC_PTR_CAST(OSMessageQueue, queue), queue->messages, count);
}

// The first archive of the table without a buffer, or null when they are all in use.
PTR(CObjArchive) CObjArchive_FindFree(PTR(CObjArchive) archives)
{
    for (s32 i = 0; i < OBJECT_ARCHIVE_COUNT; i++) {
        if (GC_FALLS_THROUGH(archives[i].file.buffer == NULL))
            return GC_ADDRESS_OF(archives[i]);
        (void)GC_TAKEN(i + 1 < OBJECT_ARCHIVE_COUNT); // the original counts the turns down in CTR (bdnz)
    }
    return NULL;
}

// --- objects of the game --------------------------------------------------------------------------------------------

GC_CONSTRUCTOR_OF(XObjFree)
{
    GC_CONSTRUCT(XObj, *this);
    GC_SET_VTABLE(XObjFree_vtable);
}

GC_CONSTRUCTOR_OF(XObjHBox)
{
    GC_CONSTRUCT(XObj, *this);
    GC_SET_VTABLE(XObjHBox_vtable);
    GC_CONSTRUCT_CALL(XObjHBoxMember, member);
}

GC_CONSTRUCTOR_OF(XObjHBoxMember)
{
    GC_CONSTRUCT(XObj, object);
}

GC_CONSTRUCTOR_OF(XObjDust)
{
    GC_CONSTRUCT_CALL(XObjFlags, *this);
    GC_SET_VTABLE(XObjDust_vtable);
    shared_data = GC_ADDRESS_OF(dust_shared_data);
}

GC_CONSTRUCTOR_OF(XObjSpiderBoss)
{
    GC_CONSTRUCT(XObj, *this);
    GC_SET_VTABLE(XObjSpiderBoss_vtable);
    GC_CONSTRUCT(CStatus, status);
    GC_CONSTRUCT(AnimSfx, anim_sfx);
}

GC_CONSTRUCTOR_OF(XObjSpiderSmall)
{
    GC_CONSTRUCT(XObj, *this);
    GC_SET_VTABLE(XObjSpiderSmall_vtable);
    GC_CONSTRUCT(CStatus, status);
    GC_CONSTRUCT(SpiderVecs, vecs);
    GC_CONSTRUCT(AnimSfx, anim_sfx);
}

GC_CONSTRUCTOR_OF(XObjSpider)
{
    GC_CONSTRUCT(XObj, *this);
    GC_SET_VTABLE(XObjSpider_vtable);
    GC_CONSTRUCT(CStatus, status);
    GC_CONSTRUCT(SpiderVecs, vecs_a);
    GC_CONSTRUCT(SpiderVecs, vecs_b);
    GC_CONSTRUCT(AnimSfx, anim_sfx);
}

GC_CONSTRUCTOR_OF(CVecPair)
{
    GC_CONSTRUCT(CVec, vec_a);
    GC_CONSTRUCT(CVec, vec_b);
}

GC_CONSTRUCTOR_OF(XObjActorDeca)
{
    GC_CONSTRUCT_CALL(XObjActor, *this);
    GC_SET_VTABLE(XObjActorDeca_vtable);
    GC_CONSTRUCT(CStatus, status_a);
    GC_CONSTRUCT(CStatus, status_b);
}

GC_CONSTRUCTOR_OF(XObjActorTao)
{
    GC_CONSTRUCT_CALL(XObjActor, *this);
    GC_SET_VTABLE(XObjActorTao_vtable);
    GC_CONSTRUCT(CStatus, actor_status);
}

GC_CONSTRUCTOR_OF(XObjActorPapa)
{
    GC_CONSTRUCT_CALL(XObjActor, *this);
    GC_SET_VTABLE(XObjActorPapa_vtable);
    GC_CONSTRUCT(CStatus, actor_status);
}

GC_CONSTRUCTOR_OF(XObjActorMama)
{
    GC_CONSTRUCT_CALL(XObjActor, *this);
    GC_SET_VTABLE(XObjActorMama_vtable);
    GC_CONSTRUCT(CStatus, actor_status);
}

GC_CONSTRUCTOR_OF(XObjActorJenny)
{
    GC_CONSTRUCT_CALL(XObjActor, *this);
    GC_SET_VTABLE(XObjActorJenny_vtable);
    GC_CONSTRUCT(CStatus, status_a);
    GC_CONSTRUCT(CStatus, status_b);
}

GC_CONSTRUCTOR_OF(XObjActorToy)
{
    GC_CONSTRUCT_CALL(XObjActor, *this);
    GC_SET_VTABLE(XObjActorToy_vtable);
    GC_CONSTRUCT(CStatus, status_a);
    GC_CONSTRUCT(XObj, object_a);
    GC_CONSTRUCT(XObj, object_b);
    GC_CONSTRUCT(CVec, vec);
    GC_CONSTRUCT(CStatus, status_b);
}

GC_CONSTRUCTOR_OF(XObjLeticker)
{
    GC_CONSTRUCT(XObj, *this);
    GC_SET_VTABLE(XObjLeticker_vtable);
    GC_CONSTRUCT(AnimSfx, anim_sfx);
}

GC_CONSTRUCTOR_OF(XObjItem)
{
    GC_CONSTRUCT_CALL(XObjFlags, *this);
    GC_SET_VTABLE(XObjItem_vtable);
    shared_data = GC_ADDRESS_OF(item_shared_data);
}

GC_CONSTRUCTOR_OF(XObjCoin)
{
    GC_CONSTRUCT_CALL(XObjFlags, *this);
    GC_SET_VTABLE(XObjCoin_vtable);
    shared_data = GC_ADDRESS_OF(coin_shared_data);
}

GC_CONSTRUCTOR_OF(XObjSound)
{
    GC_CONSTRUCT(XObj, *this);
    GC_SET_VTABLE(XObjSound_vtable);
    GC_CONSTRUCT(AnimSfx, anim_sfx);
}

GC_CONSTRUCTOR_OF(CPtclDust3)
{
    GC_CONSTRUCT(CPtclOne, *this);
    GC_SET_VTABLE(CPtclDust3_vtable);
}

GC_CONSTRUCTOR_OF(XObjHolder)
{
    GC_CONSTRUCT(XObj, object);
}

GC_CONSTRUCTOR_OF(XObjOX)
{
    GC_CONSTRUCT_CALL(XObjAttachment, *this);
    GC_SET_VTABLE(XObjOX_vtable);
}

GC_CONSTRUCTOR_OF(XObjRadar)
{
    GC_CONSTRUCT_CALL(XObjAttachment, *this);
    GC_SET_VTABLE(XObjRadar_vtable);
}

GC_CONSTRUCTOR_OF(XObjPopper)
{
    GC_CONSTRUCT_CALL(XObjAttachment, *this);
    GC_SET_VTABLE(XObjPopper_vtable);
}

GC_CONSTRUCTOR_OF(XObjCopter)
{
    GC_CONSTRUCT_CALL(XObjAttachment, *this);
    GC_SET_VTABLE(XObjCopter_vtable);
}

GC_CONSTRUCTOR_OF(XObjWireEff)
{
    GC_CONSTRUCT(XObj, *this);
    GC_SET_VTABLE(XObjWireEff_vtable);
}

// --- effects, particles, camera -------------------------------------------------------------------------------------

GC_CONSTRUCTOR_OF(CInterpolationEaseInOutHolder)
{
    GC_CONSTRUCT(CVec, vec_a);
    GC_CONSTRUCT(CInterpolationEaseInOut, interpolation);
    GC_CONSTRUCT(CVec, vec_b);
}

GC_CONSTRUCTOR_OF(CScrnColor)
{
    GC_SET_VTABLE(CScrnColor_vtable);
    value_a.Clear();
    value_b.Clear();
    value_c.Clear();
}

GC_CONSTRUCTOR_OF(CPtclDust2)
{
    GC_CONSTRUCT(CPtclOne, *this);
    GC_SET_VTABLE(CPtclDust2_vtable);
}

GC_CONSTRUCTOR_OF(CTrigon)
{
    GC_SET_VTABLE(CTrigon_vtable);
    first_word = 0;
}

GC_CONSTRUCTOR_OF(XObjCamera)
{
    GC_CONSTRUCT(XObj, *this);
    GC_SET_VTABLE(XObjCamera_vtable);
    GC_CONSTRUCT(CCamera, camera);
}

// --- threads --------------------------------------------------------------------------------------------------------

// Constructed when the program starts, and registered to be destroyed when it ends: under the original compiler, by the
// function it makes for the unit's global objects (__sinit_xobjs_cpp).
#if GC_ORIGINAL_COMPILER
XObjReadAll read_all_thread;
XObjReadOne read_one_thread;
XObjReadAnm read_anm_thread;
#else
static void construct_threads()
{
    GC_CONSTRUCT(XObjReadAll, thread_objects.read_all);
    register_global_object(GC_ADDRESS_OF(thread_objects.read_all), destroy_read_all.address(),
                           GC_ADDRESS_OF(thread_objects.read_all_link));
    GC_CONSTRUCT(XObjReadOne, thread_objects.read_one);
    register_global_object(GC_ADDRESS_OF(thread_objects.read_one), destroy_read_one.address(),
                           GC_ADDRESS_OF(thread_objects.read_one_link));
    GC_CONSTRUCT(XObjReadAnm, thread_objects.read_anm);
    register_global_object(GC_ADDRESS_OF(thread_objects.read_anm), destroy_read_anm.address(),
                           GC_ADDRESS_OF(thread_objects.read_anm_link));
}
#endif
