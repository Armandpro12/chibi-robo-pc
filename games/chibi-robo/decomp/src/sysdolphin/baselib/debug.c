/* HSD debugging (sysdolphin/baselib/debug.c): the assertion handler and the panic, which reports where the game
 * stopped, gives a copy of the CPU state to the panic callback when one is set, then halts in the OS's panic.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only). No clang companion yet: the three functions stay disabled
 * (functions.tsv), an assertion or a panic never happens in the reference scenarios, and HSD_SaveContext is assembly
 * written by hand, which only the original compiler builds.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. __assert and HSD_Panic: names and logic of
 * cbr_decomp's debug.c (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src/sysdolphin/baselib, CC0
 * 1.0), adapted to this game's code (the context save is a function of the unit here, the callback a variable of
 * it); HSD_SaveContext: name of this project [hypothesis], written from the disassembly of both versions (identical,
 * the addresses aside). The unit's data (the saved context, the callback) are the game's: declared extern. */

#ifdef __MWERKS__
/* As every unit of the zone: registers saved through _savegpr_NN/_restgpr_NN, never stmw/lmw (decisions.md
 * 2026-12-15). The probe found no difference in this unit (notes/lot6.md). */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"

typedef struct OSContext OSContext;

#if GC_ORIGINAL_COMPILER
/* The unit's data: the CPU state saved for the panic callback, and the callback itself (none until the game sets
 * one). */
extern OSContext panic_context;
/* Called with CR1EQ cleared, as a call with variable arguments: the original declares no fixed parameter list. */
extern void (*panic_callback)(OSContext* context, ...);

void OSReport(const char* format, ...);
void OSPanic(const char* file, s32 line, const char* format, ...);
void OSFillFPUContext(OSContext* context);
#endif

#if GC_ORIGINAL_COMPILER
/* Saves the CPU state into panic_context, as the OS saves a thread's: r3 through SPRG0 first (the caller's r3 is
 * kept), every general register, the eight quantization registers (GQR0-7), CR, LR, CTR, XER, SRR0 and SRR1, marks
 * the floating-point registers as saved in the context's state, then lets OSFillFPUContext save them (a tail branch,
 * r3 = the context). Assembly in the original: it reads registers no C code can name. */
asm void HSD_SaveContext(void)
{
    nofralloc
    mtspr 272, r3
    lis r3, panic_context@ha
    addi r3, r3, panic_context@l
    stmw r0, 0(r3)
    mfspr r4, 272
    stw r4, 0xC(r3)
    mfspr r4, 912
    stw r4, 0x1A4(r3)
    mfspr r4, 913
    stw r4, 0x1A8(r3)
    mfspr r4, 914
    stw r4, 0x1AC(r3)
    mfspr r4, 915
    stw r4, 0x1B0(r3)
    mfspr r4, 916
    stw r4, 0x1B4(r3)
    mfspr r4, 917
    stw r4, 0x1B8(r3)
    mfspr r4, 918
    stw r4, 0x1BC(r3)
    mfspr r4, 919
    stw r4, 0x1C0(r3)
    mfcr r4
    stw r4, 0x80(r3)
    mflr r4
    stw r4, 0x84(r3)
    mfctr r4
    stw r4, 0x88(r3)
    mfxer r4
    stw r4, 0x8C(r3)
    mfspr r4, 26
    stw r4, 0x198(r3)
    mfspr r4, 27
    stw r4, 0x19C(r3)
    lhz r4, 0x1A2(r3)
    ori r4, r4, 1
    sth r4, 0x1A2(r3)
    b OSFillFPUContext
}
#endif

void HSD_SaveContext(void);
void HSD_Panic(const char* file, s32 line, const char* message);

/* A failed assertion: reports the text of its condition, then panics at its file and line. */
void __assert(const char* file, s32 line, const char* expression)
{
    OSReport(GC_TEXT(debug_assert_format, "assertion \"%s\" failed"), expression);
    HSD_Panic(file, line, GC_TEXT(debug_empty_message, ""));
}

/* Stops the game: with a panic callback set, reports the message and where, saves the CPU state and gives it to the
 * callback first; then the OS's panic (which halts). */
void HSD_Panic(const char* file, s32 line, const char* message)
{
    if (GC_FALLS_THROUGH(panic_callback != NULL)) {
        HSD_SaveContext();
        OSReport(GC_TEXT(debug_panic_format, "%s in %s on line %d.\n"), message, file, line);
        panic_callback(&panic_context);
    }
    OSPanic(file, line, message);
}
