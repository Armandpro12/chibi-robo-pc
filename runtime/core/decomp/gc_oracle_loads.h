/* CPU header of the recompiled code in the decompilation oracle's executable (DOLRECOMP_CPU_HEADER, set by
 * GcrtRecomp.cmake when GCRT_DECOMP_ORACLE is on; every other build includes cpu/gcrt_cpu_inline.h itself).
 *
 * Same accesses as cpu/gcrt_cpu_inline.h, plus one thing: a load that touches the watched part of RAM is told to the
 * oracle before it is done. While a recorded callee runs, the oracle watches the stack frame of the function it was
 * called by, to know which of its bytes the callee reads before writing them (gc_oracle.cpp, "First access"). Stores
 * need nothing here: DolRecomp's write journal has them all.
 *
 * What does not come through here, and what the oracle does about it: a native replacement reads guest memory from the
 * host (gc_oracle.cpp watched_host_call), a delegated instruction may read some (gc_oracle_load_unseen). */
#ifndef GC_ORACLE_LOADS_H
#define GC_ORACLE_LOADS_H

#include "cpu/cpu.h" /* external/DolRecomp/src/cpu/cpu.h */

#ifdef __cplusplus
extern "C" {
#endif

/* The watched bytes, as RAM offsets; `low` is 8 less than the first one (a load of 8 bytes may start before it).
 * size 0: nothing watched. */
typedef struct {
    u32 low, size;
} GcOracleLoadWatch;
extern GcOracleLoadWatch gc_oracle_load_watch;
void gc_oracle_load_seen(u32 address, u32 size);
void gc_oracle_load_unseen(void);

/* Defined by every file of recompiled code that includes this header, referenced by gc_oracle.cpp (which defines
 * GC_ORACLE_LOADS_DECLARATIONS): an oracle whose recompiled code was built without it does not link, instead of taking
 * every byte for one the callee never read. */
#if defined(GC_ORACLE_LOADS_DECLARATIONS)
extern int gc_oracle_loads_compiled_in;
#elif defined(_MSC_VER)
__declspec(selectany) int gc_oracle_loads_compiled_in = 1;
#else
__attribute__((weak)) int gc_oracle_loads_compiled_in = 1;
#endif

#ifdef __cplusplus
}
#endif

#if !defined(GC_ORACLE_LOADS_DECLARATIONS)
#include "cpu/gcrt_cpu_inline.h"

GCRT_FAST void gc_oracle_load(u32 address, u32 size) {
    if (!GCRT_LIKELY((address & 0x3FFFFFFFu) - gc_oracle_load_watch.low >= gc_oracle_load_watch.size))
        gc_oracle_load_seen(address, size);
}

GCRT_FAST u8 gc_oracle_read8(CPUState* cpu, u32 address) {
    gc_oracle_load(address, 1u);
    return gcrt_mem_read8(cpu, address);
}
GCRT_FAST u16 gc_oracle_read16(CPUState* cpu, u32 address) {
    gc_oracle_load(address, 2u);
    return gcrt_mem_read16(cpu, address);
}
GCRT_FAST u32 gc_oracle_read32(CPUState* cpu, u32 address) {
    gc_oracle_load(address, 4u);
    return gcrt_mem_read32(cpu, address);
}
GCRT_FAST u64 gc_oracle_read64(CPUState* cpu, u32 address) {
    gc_oracle_load(address, 8u);
    return gcrt_mem_read64(cpu, address);
}
/* psq_l: two elements (one with W set) of the size the quantization register gives (types 4 and 6: bytes, 5 and 7:
 * halves, any other: words). */
GCRT_FAST bool gc_oracle_psq_load(CPUState* cpu, u8 frD, u32 ea, bool w, u8 gqr_index, bool indexed, u32 cia) {
    const u32 type = (cpu->gqr[gqr_index & 7u] >> 16) & 7u;
    const u32 element = type < 4u ? 4u : (type & 1u) ? 2u : 1u;
    gc_oracle_load(ea, w ? element : 2u * element);
    return gcrt_psq_load_inline(cpu, frD, ea, w, gqr_index, indexed, cia);
}
GCRT_FAST void gc_oracle_fallback(CPUState* cpu, u32 raw, u32 cia) {
    /* mfspr, mtspr (opcode 31, 339 and 467) read no memory, but for a store to DMAL (923), which may start a copy of
     * RAM to the locked cache; any other delegated instruction might. */
    const u32 extended = (raw >> 1) & 0x3FFu, spr = ((raw >> 16) & 31u) | (((raw >> 11) & 31u) << 5);
    if (raw >> 26 != 31u || (extended != 339u && (extended != 467u || spr == 923u)))
        gc_oracle_load_unseen();
    ppc_fallback_instruction(cpu, raw, cia);
}
GCRT_FAST void gc_oracle_lswx(CPUState* cpu, u8 rD, u8 rA, u8 rB, u32 cia) {
    gc_oracle_load_unseen();
    ppc_lswx(cpu, rD, rA, rB, cia);
}

#undef mem_read8
#undef mem_read16
#undef mem_read32
#undef mem_read64
#undef ppc_psq_load_inline
#define mem_read8(cpu, addr) gc_oracle_read8((cpu), (addr))
#define mem_read16(cpu, addr) gc_oracle_read16((cpu), (addr))
#define mem_read32(cpu, addr) gc_oracle_read32((cpu), (addr))
#define mem_read64(cpu, addr) gc_oracle_read64((cpu), (addr))
#define ppc_psq_load_inline gc_oracle_psq_load
#define ppc_fallback_instruction gc_oracle_fallback
#define ppc_lswx gc_oracle_lswx
#endif /* GC_ORACLE_LOADS_DECLARATIONS */

#endif /* GC_ORACLE_LOADS_H */
