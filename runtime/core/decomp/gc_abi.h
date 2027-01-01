// gc_abi.h: gateway between recompiled guest code and decompiled C++ functions (generic, no game here).
//
// A decompiled function is an ordinary C++ function whose parameters and result are types of gc_mem.h (fixed-width
// integers, enumerations, f32/f64, gc::ptr<T>) or a guest structure returned by value. The gateway lets the three
// kinds of calls of a mixed executable reach it:
//   * recompiled -> decompiled: the function is registered with gcrt_hle_register at its guest address (address taken
//     from the game's table for the version that runs; the address is compiled with an HLE hook, so direct `bl`
//     calls reach it as well as the indirect ones that go through the chassis). gc::abi::entry<F> reads the arguments
//     from the guest registers following the PowerPC EABI, calls F, writes the result and returns to LR;
//   * decompiled -> recompiled: gc::abi::call_guest<R>(address, args...) sets the argument registers and runs the
//     guest function in a nested run of the chassis until it returns (runtime/core/hle: gcrt_guest_call_prepared);
//   * decompiled -> decompiled: gc::abi::call<&Fn>(args...), a plain C++ call of Fn (in an oracle build, while the
//     caller is being compared, the call goes through the oracle instead: recorded calls replayed, gc_oracle.cpp).
//     When the target is only known at run time (function pointer or virtual function read from guest memory),
//     gc::abi::call_address<R>(address, args...) calls the decompiled C++ function directly if the registry has one
//     at that address with the same C++ type, otherwise call_guest. Decompiled code never calls another decompiled
//     function by a bare C++ call: the oracle would not see that call.
//
// PowerPC EABI followed here (SVR4 PowerPC supplement and the EABI; cross-checked on game code, notes/decomp.md D1.1):
//   * integer, enumeration and pointer arguments: r3..r10, in order; 64-bit integers: an odd/even pair (r3:r4,
//     r5:r6, r7:r8, r9:r10; high word in the lower register), skipping one register if needed;
//   * f32/f64 arguments: f1..f8, in order, counted separately from the integer registers;
//   * result: integer in r3 (sign- or zero-extended to 32 bits), 64-bit integer in r3:r4 (high word in r3), f32 in f1
//     with ps0 = ps1 (like write_single_result of DolRecomp's cpu.c), f64 in f1 (ps1 untouched); a structure is
//     written to the memory a hidden pointer in r3 designates, and the arguments then start at r4;
//   * bool (its guest representation is not checked: use u8) and the gc::be<T> wrapper (pass T) are refused at compile
//     time;
//   * arguments that find no register left go on the stack, in the order of the parameters, from 8(r1) at the call (the
//     entry r1 of the callee; 0(r1) is the back chain, 4(r1) the callee's LR save word). An argument in a register
//     has no room there. An integer of at most 32 bits, a pointer (an aggregate by value: the address of its copy) or
//     an f32 takes one word; an integer shorter than 32 bits is extended to the whole word, as in a register; an f64
//     takes two, on an 8-byte boundary [verified: the callees and call sites of the game's own code, both versions].
//     The SVR4 supplement ("Parameter Passing") gives an f32 on the stack 8 bytes, as a double: this compiler does not.
//     What no function of the game shows is refused at compile time, although the original compiler has a rule for it
//     (seen with a probe): a 64-bit integer together with stack arguments, an 8- or 16-bit integer on the stack other
//     than u8, an f64 there after an odd number of words or with an f32 or in a function's own parameters, stack
//     arguments of a function with a hidden result or with variable arguments, more than 8 words.
//     The types decide the layout: a call passes the types of the callee's parameters (f64, never f32, for the
//     variable arguments of a variadic callee: the two differ on the stack, not in a register);
//   * variable arguments (`...` in the original): read by a decompiled function from a last parameter of type
//     gc::abi::variable_arguments (gcsrc.h GC_VARIADIC), the entry's copy of r3..r10, f1..f8, CR bit 6 and r1 (see
//     there). A call from decompiled code sets CR bit 6 when it passes a floating-point argument in f1..f8 and clears
//     it otherwise, as the EABI asks of the caller of a variadic function (the callee's prologue saves f1..f8 only
//     when it is set); CR1, which holds that bit, is volatile, so a callee that is not variadic never reads it.
//
// Guest time (cycle clock). With the cycle clock (GCRT_CLOCK_CYCLES, ticks = guest cycles / 12), guest time is the
// cycles the recompiled code is charged for; a decompiled function costs none, so timed events (end of a load, audio)
// would come earlier than with its original. The cycle clock is not only the bench's: it is the DEFAULT clock of normal
// play too. The platform layer's default pacing (GCRT_PACING=throttle, platform.cpp) switches the CPU to the cycle clock
// and paces it on real time; the A/B bench runs the same clock without pacing (--clock cycles). Only another pacing
// (GCRT_PACING=host), without --clock cycles, keeps the real-time clock. The gateway therefore charges each call of a
// decompiled function the EXCLUSIVE guest cost of its original (its own cycles, without those of the functions it
// calls), measured by the oracle (registration::guest_cost_256ths, 1/256 cycle per call, with the remainder carried
// from call to call: no per-call rounding loss; a mean cost quantized to 1/256 cycle still leaves a linear bias of at
// most 1/512 cycle per call, none for a whole number of cycles). The callees are charged where they run: a recompiled
// one by the chassis, a decompiled one by its own entry (through call_guest) or by gc::abi::call / call_address (plain
// C++ calls). With the real-time clock nothing is charged: the cycle counter is not time there. GCRT_DECOMP_GUEST_COST=0
// (read in every build, production and oracle) charges nothing: its only effect is on the cycle counter, for the
// diagnostic of a timing difference. GCRT_DECOMP_CROSSCHECK (diagnostic, off by default) counts the cross-checked calls
// twice: the chassis charges the recompiled original that crosscheck runs, on top of charge_guest_cost. To be removed
// with the cycle clock coupling at D3.
// Cost by path (gc_path.h): when the original's cost depends on its path, the build gives its registration a graph of
// the original's conditional branches (registration::path, tools/decomp_path_cost.py) and the decompiled code marks
// the outcome of each of them (gc::path::taken / falls_through): each call then charges the exact cycles of the
// original's path instead of the table's mean (kept as the fallback of a path error, counted in the exit report).
// Calls into guest code (issue #68): the original's cycles before a call are charged before the callee runs, as the
// recompiled game charges them at the callee's first block boundary, so that the events due during the callee see the
// same clock. Before each nested run of guest code from decompiled code, the gateway charges (1) the cycles still
// pending in the generated block that reached the decompiled function (`downcount`, charged at its entry) and (2) for
// each decompiled function on the C++ stack, its original's cycles from its entry up to the call instruction along the
// path walked so far (gc_path.h "Calls made before the end"); the end of each call charges only the rest, so the total
// is unchanged. The build refuses, in a production build, a function whose original has call sites without the graph
// that gives these prefixes (tools/build.py): a mean cost has no prefix. To be removed with the cycle clock at D3.
//
// Rules (stage document, notes/decomp.md D1.1): decompiled code never names an address; the gateway is only built in
// guest-memory mode and leaves the executable with the recompiled code (stage D3). No function with C linkage returns
// a gc::ptr<T> or gc::be<T> (the Microsoft x64 ABI returns them through a hidden pointer): the C entry points below
// return u32 or nothing.
#ifndef GC_ABI_H
#define GC_ABI_H

#include "decomp/gc_mem.h"
#include "decomp/gc_path.h"

#if defined(GC_NATIVE_MEMORY)
#error "gc_abi.h is the gateway of the guest-memory mode; it is not built with native memory (stage D4)"
#endif

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <type_traits>

struct GcrtCpu; // runtime/core/cpu/gcrt_cpu.h (C)

namespace gc::abi {

// View of the guest registers of the running CPU (filled by gc_abi.cpp, which knows the CPU state).
struct registers {
    u32* gpr; // r0..r31
    f64* fpr; // f0..f31 (ps0)
    f64* ps1; // f0..f31 (ps1)
    u32* lr;
    u32* pc;
    u32* cr;
};
registers registers_of(GcrtCpu* g) noexcept;

// CR bit 6 (bit 0 = the most significant one, as crbD counts): set by the caller of a variadic function when it passes
// floating-point arguments in f1..f8 (PowerPC EABI; the game's callers use creqv 6,6,6 / crxor 6,6,6 before such a
// call, and the callee's prologue tests it with bc 4,6 before stfd f1..f8).
inline constexpr u32 cr_bit6 = 0x80000000u >> 6;

// The variable arguments of a call (the `...` of the original), as the caller left them at the entry of the decompiled
// function: copied by the gateway before the function runs, since its own guest calls overwrite the registers. Read
// through the game's va_arg (gcsrc.h GC_VA_START / GC_VA_ARG), which keeps the original's register save area and
// va_list record in guest memory. Only the entry of a call from guest code fills it (gc::abi::entry): a decompiled
// function with variable arguments is not called by plain C++ (call<Fn>, call_address refuse it at compile time).
struct variable_arguments {
    std::array<u32, 8> gpr{}; // r3..r10 (those of the named arguments included, as the original's prologue saves all)
    std::array<u64, 8> fpr{}; // f1..f8, raw bits of the double each register holds
    u8 named_gprs = 0;        // registers r3.. taken by the named arguments (EABI: the va_list record's first count)
    u8 named_fprs = 0;        // registers f1.. taken by the named arguments
    bool fprs_passed = false; // CR bit 6 at the entry: f1..f8 hold arguments (else the original does not save them)
    // Guest address of the variable arguments that did not fit in registers: entry r1 + 8 (no named argument is there:
    // refused at compile time, function_traits).
    u32 stack_area = 0;
};

// Properties of a decompiled function that the gateway needs to know.
enum : u32 {
    flag_none = 0,
    // No write to guest memory and no call: the function may be run twice without changing the game (diagnostic
    // GCRT_DECOMP_CROSSCHECK, which compares it with its recompiled original on real calls).
    flag_reads_only = 1u << 0,
    // The function marks the outcome of each of its original's conditional branches (gc::path::taken /
    // falls_through, gc_path.h): when the build gives its registration a graph (path-dependent original), each call
    // is charged the cycles of the original's path. Without this flag the graph is not used (the mean is charged,
    // and install says so).
    flag_path_marked = 1u << 1,
};
// Words of stack arguments, in bits 8..11 of export_record::flags (those of the C++ parameters, set by make_export) and
// of registration::flags (those the original reads, tools/decomp_functions.py stack_words_read): install refuses a
// function whose C++ parameters leave out words the original reads. stack_words_unknown: a variadic function (the
// original takes the address of that area, the C++ function ends with variable_arguments).
inline constexpr u32 flag_stack_words_shift = 8;
inline constexpr u32 max_stack_words = 8, stack_words_unknown = 15;
constexpr u32 stack_words_of(u32 flags) noexcept {
    return (flags >> flag_stack_words_shift) & 0xFu;
}

using entry_fn = bool (*)(GcrtCpu* g, u32 address);

// Guest cost of one decompiled function (see "Guest time" above), state of the gateway: what each call charges to the
// cycle clock, in 1/256 cycle (set by install from registration::guest_cost_256ths; 0 under GCRT_DECOMP_GUEST_COST=0),
// and the fraction of a cycle not charged yet (carried to the next call: N calls charge N x per_call_256ths / 256 to
// within one cycle in all; per_call_256ths itself differs from a mean cost by at most 1/512 cycle).
// `registered`: set by install when the function is in this build's registration table. gc::abi::call<Fn> to a function
// that is not (its row disabled while its source file is built for another row) charges no guest cost, and an oracle
// build would see a call to address 0: call<Fn> warns once per function (`unregistered_warned`).
// `path`: graph of the original's conditional branches (registration::path; nullptr: constant cost, or costs off), and
// the walks that did not end on a return of the original (`path_errors`: the mean `per_call_256ths` was charged).
// `address`: the function's guest address in this version (install), which its callers' call sites target.
// `paired_fprs`: not a cost, kept here because each call of the function already carries this state (paired_scope).
struct guest_cost_state {
    u32 per_call_256ths = 0;
    u32 remainder_256ths = 0;
    bool registered = false;
    bool unregistered_warned = false;
    const path_graph* path = nullptr;
    u64 path_walks = 0;
    u64 path_errors = 0;
    u32 address = 0;
    u32 paired_fprs = 0; // registration::paired_fprs, set by install
};

// One decompiled function, defined next to it by GC_DECOMP_EXPORT.
struct export_record {
    const char* name;
    entry_fn entry;        // called by the HLE dispatcher (recompiled -> decompiled)
    void (*direct)();      // the C++ function itself, type erased (decompiled -> decompiled through call_address)
    const void* signature; // address unique to the C++ type of the function
    u32 flags;
    u64* calls;            // calls received through the gateway
    u8 result_kind;        // detail::result_kind of the result (cross-check)
    guest_cost_state* cost; // guest cost of the function (one per C++ function: detail::guest_cost<Fn>)
};

// Properties of the recompiled ORIGINAL at a registered address (scan of its code by the build, tools/build.py).
enum : u32 {
    registration_none = 0,
    // The original holds a floating-point instruction. While MSR[FP] = 0 the console's OS gives the FPU lazily: the
    // first floating-point instruction of a thread raises "FPU unavailable", and the OS handler saves the floating-
    // point registers of the thread that owned the FPU, loads those of the running thread and sets MSR[FP] = 1
    // (DolRecomp emits ppc_fp_available_inline before every such instruction; the native OS handles the exception).
    // The decompiled version does not raise it: it would read the floating-point registers of another thread, and
    // leave the FPU to the wrong thread. So, while MSR[FP] = 0, the entry declines and the original runs, exception
    // included; once the handler has set MSR[FP] = 1, the next call (and, for an original whose first instruction is
    // a floating-point one, the same call, resumed at that instruction) reaches the decompiled version again.
    registration_uses_fpu = 1u << 0,
};

// Address of a decompiled function in the version that runs (table generated by the build, never written by hand).
struct registration {
    u32 address;
    const export_record* record;
    u32 flags; // registration_*
    // Guest cycles the gateway adds to the cycle clock for each call, in 1/256 cycle (decomp/guest_cost.tsv of the
    // game, measured by the oracle: the mean exclusive cycles of the recompiled original, see "Guest time" above).
    // 0: nothing charged.
    u32 guest_cost_256ths;
    // Graph of the original's conditional branches when its cost depends on its path (gc_path.h; generated by the
    // build from the original's code and DolRecomp's cost groups, tools/decomp_path_cost.py): each call is charged the
    // cycles of the path the decompiled code marks, guest_cost_256ths only after a path error. nullptr: constant cost.
    const path_graph* path = nullptr;
    // Bit n (14..31): the original's prologue saves fN as a pair (psq_st next to stfd) and its epilogue loads both
    // halves back (tools/decomp_functions.py paired_saves). See detail::paired_scope.
    u32 paired_fprs = 0;
};

// Registers every function of `table` (gcrt_hle_register) and prepares the gateway (guest memory of gc_mem.h, report
// at exit, cross-check). `table` must outlive the run.
void install(GcrtCpu* g, const registration* table, unsigned count);
// Decompiled function registered at `address`, nullptr if none.
const export_record* find(u32 address) noexcept;
// Calls received by each registered function, one line each ("DECOMP name address calls=N ..."), and the totals.
void report(std::FILE* out);

namespace detail {

template <class T> struct is_ptr : std::false_type {};
template <class T> struct is_ptr<gc::ptr<T>> : std::true_type {};
template <class T> struct is_be : std::false_type {};
template <class T> struct is_be<gc::be<T>> : std::true_type {};

template <class T>
inline constexpr bool is_fpr_v = std::is_same_v<T, f32> || std::is_same_v<T, f64>;
template <class T>
inline constexpr bool is_pair_v = std::is_integral_v<T> && sizeof(T) == 8;
template <class T>
inline constexpr bool is_word_v = (std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= 4) ||
                                  (std::is_enum_v<T> && sizeof(T) <= 4) || is_ptr<T>::value;
template <class T>
inline constexpr bool is_value_v = is_fpr_v<T> || is_pair_v<T> || is_word_v<T>;
// Structure returned through a hidden pointer: a guest class (gc_mem.h rules) that is neither ptr nor be.
template <class T>
inline constexpr bool is_hidden_struct_v = std::is_class_v<T> && !is_ptr<T>::value && !is_be<T>::value;

template <class T> constexpr void check_argument() {
    static_assert(!std::is_same_v<T, bool>, "gc_abi: no bool argument (guest representation not checked): use u8");
    static_assert(!is_be<T>::value, "gc_abi: pass the value (T), not gc::be<T>");
    static_assert(!std::is_reference_v<T> && !std::is_pointer_v<T>,
                  "gc_abi: guest objects are passed as gc::ptr<T>, never as host pointers or references");
    static_assert(is_value_v<T> || std::is_same_v<T, variable_arguments>,
                  "gc_abi: argument type not supported by the gateway (integer, enum, f32, f64, gc::ptr)");
}

// slot_variadic: the variable arguments (variable_arguments, last parameter only): `reg` and `fpr` are the first
// integer and floating-point registers after the named arguments.
// slot_stack: on the stack, `reg` words after the first one (stack_argument_address).
enum slot_kind : u8 { slot_word, slot_pair, slot_fpr, slot_variadic, slot_stack };
struct slot {
    u8 kind;
    u8 reg;
    u8 fpr = 0;
};

// An integer or enumeration shorter than 32 bits that no function of the game takes on the stack (only u8 is seen).
template <class T> constexpr bool unseen_on_stack() {
    if constexpr (is_ptr<T>::value || is_fpr_v<T>)
        return false;
    else if constexpr (std::is_enum_v<T>)
        return unseen_on_stack<std::underlying_type_t<T>>();
    else
        return sizeof(T) < 4 && !(sizeof(T) == 1 && std::is_unsigned_v<T>);
}

// Register of each argument, the first integer register being `first_gpr` (3, or 4 after a hidden result pointer), or
// its place on the stack once the registers of its kind are used up.
template <class... A> struct allocation {
    struct result_type {
        std::array<slot, sizeof...(A) == 0 ? 1 : sizeof...(A)> slots{};
        unsigned next_gpr = 0;
        unsigned next_fpr = 0;
        unsigned stack_words = 0;
        // What the arguments hold, for the cases refused (check_stack_arguments).
        bool pair = false, stack_f32 = false, stack_f64 = false, stack_f64_gap = false, stack_narrow = false;
    };
    static constexpr result_type compute(unsigned first_gpr) {
        result_type out{};
        unsigned gpr = first_gpr, fpr = 1, i = 0;
        (
            [&] {
                if constexpr (std::is_same_v<A, variable_arguments>) {
                    out.slots[i++] = slot{slot_variadic, static_cast<u8>(gpr), static_cast<u8>(fpr)};
                } else if constexpr (is_fpr_v<A>) {
                    if (fpr <= 8u) {
                        out.slots[i++] = slot{slot_fpr, static_cast<u8>(fpr++)};
                    } else {
                        out.slots[i++] = slot{slot_stack, static_cast<u8>(out.stack_words)};
                        (std::is_same_v<A, f32> ? out.stack_f32 : out.stack_f64) = true;
                        out.stack_f64_gap |= std::is_same_v<A, f64> && (out.stack_words & 1u) != 0;
                        out.stack_words += sizeof(A) / 4u;
                    }
                } else if constexpr (is_pair_v<A>) {
                    out.pair = true;
                    if ((gpr & 1u) == 0)
                        gpr++; // 64-bit integers start in an odd register
                    if (gpr <= 9u) {
                        out.slots[i++] = slot{slot_pair, static_cast<u8>(gpr)};
                        gpr += 2;
                    } else {
                        out.slots[i++] = slot{slot_stack, static_cast<u8>(out.stack_words)};
                        out.stack_words += 2; // refused below
                    }
                } else if (gpr <= 10u) {
                    out.slots[i++] = slot{slot_word, static_cast<u8>(gpr++)};
                } else {
                    out.slots[i++] = slot{slot_stack, static_cast<u8>(out.stack_words++)};
                    out.stack_narrow |= unseen_on_stack<A>();
                }
            }(),
            ...);
        out.next_gpr = gpr;
        out.next_fpr = fpr;
        return out;
    }
};

// The stack arguments refused at compile time, in a function's parameters and in a call (ABI notes at the top).
template <unsigned FirstGpr, class... A> consteval void check_stack_arguments() {
    constexpr auto alloc = allocation<A...>::compute(FirstGpr);
    static_assert(alloc.stack_words <= max_stack_words, "gc_abi: more than 8 words of stack arguments");
    static_assert(!alloc.stack_words || !alloc.pair,
                  "gc_abi: a 64-bit integer together with stack arguments (no function of the game shows it)");
    static_assert(!alloc.stack_narrow,
                  "gc_abi: s8, s16 or u16 on the stack (no function of the game shows it, only u8)");
    static_assert(!alloc.stack_f64_gap && !(alloc.stack_f64 && alloc.stack_f32),
                  "gc_abi: f64 on the stack after an odd number of words or with an f32 (no function of the game "
                  "shows it)");
}

// Guest address of word `index` of the stack arguments of a call made with the stack pointer `r1`.
constexpr u32 stack_argument_address(u32 r1, u32 index) noexcept {
    return r1 + 8u + 4u * index;
}

template <class T> T read_value(const registers& r, slot s) noexcept {
    if constexpr (std::is_same_v<T, variable_arguments>) {
        variable_arguments v;
        for (unsigned i = 0; i < 8; i++) {
            v.gpr[i] = r.gpr[3 + i];
            static_assert(sizeof(f64) == sizeof(u64));
            std::memcpy(&v.fpr[i], &r.fpr[1 + i], sizeof(u64));
        }
        v.named_gprs = static_cast<u8>(s.reg - 3u);
        v.named_fprs = static_cast<u8>(s.fpr - 1u);
        v.fprs_passed = (*r.cr & cr_bit6) != 0;
        v.stack_area = r.gpr[1] + 8u;
        return v;
    } else if constexpr (std::is_same_v<T, f32>) {
        // A single-precision argument is held as a double rounded to single (lfs, frsp, single operations).
        return static_cast<f32>(r.fpr[s.reg]);
    } else if constexpr (std::is_same_v<T, f64>) {
        return r.fpr[s.reg];
    } else if constexpr (is_pair_v<T>) {
        return static_cast<T>((static_cast<u64>(r.gpr[s.reg]) << 32) | r.gpr[s.reg + 1]);
    } else if constexpr (is_ptr<T>::value) {
        return ptr_from_guest_address<typename T::element_type>(r.gpr[s.reg]);
    } else if constexpr (std::is_enum_v<T>) {
        return static_cast<T>(static_cast<std::underlying_type_t<T>>(r.gpr[s.reg]));
    } else {
        return static_cast<T>(r.gpr[s.reg]); // low bits, whatever the caller left above them
    }
}

template <class T> void write_value(const registers& r, slot s, const T& v) noexcept {
    if constexpr (std::is_same_v<T, f32>) {
        r.fpr[s.reg] = static_cast<f64>(v);
        r.ps1[s.reg] = static_cast<f64>(v);
    } else if constexpr (std::is_same_v<T, f64>) {
        r.fpr[s.reg] = v;
    } else if constexpr (is_pair_v<T>) {
        const u64 bits = static_cast<u64>(v);
        r.gpr[s.reg] = static_cast<u32>(bits >> 32);
        r.gpr[s.reg + 1] = static_cast<u32>(bits);
    } else if constexpr (is_ptr<T>::value) {
        r.gpr[s.reg] = guest_address(v);
    } else if constexpr (std::is_enum_v<T>) {
        write_value(r, s, static_cast<std::underlying_type_t<T>>(v));
    } else if constexpr (std::is_signed_v<T>) {
        r.gpr[s.reg] = static_cast<u32>(static_cast<s32>(v)); // sign-extended
    } else {
        r.gpr[s.reg] = static_cast<u32>(v); // zero-extended
    }
}

// A stack argument at `address`: the bits of an f32 or an f64, otherwise the word a register would hold.
template <class T> T read_stack(u32 address) noexcept {
    static_assert(!std::is_same_v<T, f64>, "gc_abi: f64 stack parameter (no function of the game shows it, only calls "
                                           "do)");
    static_assert(is_value_v<T>, "gc_abi: a stack parameter is an integer, an enum, an f32 or a gc::ptr");
    u32 word = load(*ptr_from_guest_address<gc::be<u32>>(address));
    if constexpr (std::is_same_v<T, f32>) {
        return std::bit_cast<f32>(word);
    } else {
        registers one{};
        one.gpr = &word;
        return read_value<T>(one, slot{slot_word, 0});
    }
}
template <class T> void write_stack(u32 address, const T& v) noexcept {
    u32 words[2] = {};
    if constexpr (std::is_same_v<T, f32>) {
        words[0] = std::bit_cast<u32>(v);
    } else if constexpr (std::is_same_v<T, f64>) {
        words[0] = static_cast<u32>(std::bit_cast<u64>(v) >> 32);
        words[1] = static_cast<u32>(std::bit_cast<u64>(v));
    } else {
        registers one{};
        one.gpr = words;
        write_value<T>(one, slot{slot_word, 0}, v);
    }
    for (u32 i = 0; i < (sizeof(T) > 4 ? 2u : 1u); i++)
        store(*ptr_from_guest_address<gc::be<u32>>(address + 4u * i), words[i]);
}

// What the result occupies (cross-check: registers to compare).
enum result_kind : u8 { result_none, result_word, result_pair, result_f32, result_f64, result_memory };
template <class R> constexpr u8 result_kind_of() {
    if constexpr (std::is_void_v<R>)
        return result_none;
    else if constexpr (std::is_same_v<R, f32>)
        return result_f32;
    else if constexpr (std::is_same_v<R, f64>)
        return result_f64;
    else if constexpr (is_pair_v<R>)
        return result_pair;
    else if constexpr (is_hidden_struct_v<R>)
        return result_memory;
    else
        return result_word;
}

template <class R> constexpr void check_result() {
    static_assert(!std::is_same_v<R, bool>, "gc_abi: no bool result (guest representation not checked): use u8");
    static_assert(!is_be<R>::value, "gc_abi: return the value (T), not gc::be<T>");
    static_assert(!std::is_reference_v<R> && !std::is_pointer_v<R>, "gc_abi: return gc::ptr<T>, not a host pointer");
    if constexpr (!std::is_void_v<R>)
        static_assert(is_value_v<R> || is_hidden_struct_v<R>, "gc_abi: result type not supported by the gateway");
}

// Lazy FPU (gc_abi.cpp). The OS gives a thread its floating-point registers back only when one of its floating-point
// instructions raises "FPU unavailable" (MSR[FP] = 0 after an interrupt whose handler used the FPU, delivered during
// a guest call). Decompiled code executes no guest instruction: before it reads or writes a guest floating-point
// register while MSR[FP] = 0 (a floating-point argument or result), the gateway raises that exception's effect itself,
// as the original's own floating-point instruction would have; otherwise it would read the registers of another
// context, or write arguments the callee's exception then overwrites. No effect with MSR[FP] = 1.
void claim_fpu_if_off() noexcept;
// Guest cycles these claims have charged since the start (the OS's switch is guest code): the oracle takes them out of
// the cost it measures (gc_oracle_branch.h claim_cycles).
u64 fpu_claim_cycles() noexcept;

template <auto Fn> struct function_traits;
template <class R, class... A, R (*Fn)(A...)> struct function_traits<Fn> {
    using result = R;
    using pointer = R (*)(A...);
    static constexpr bool hidden_result = is_hidden_struct_v<R>;
    static constexpr auto alloc = allocation<A...>::compute(hidden_result ? 4u : 3u);
    // variable_arguments: the last parameter only, once (nothing follows `...` in the original).
    static constexpr unsigned variadic_count = ((std::is_same_v<A, variable_arguments> ? 1u : 0u) + ... + 0u);
    static_assert(variadic_count == 0 || (variadic_count == 1 && alloc.slots[sizeof...(A) - 1].kind == slot_variadic),
                  "gc_abi: variable_arguments is the last parameter, once");
    static_assert(!alloc.stack_words || (!hidden_result && !variadic_count),
                  "gc_abi: stack arguments with a hidden result or variable arguments (no function of the game shows "
                  "it)");

#if defined(GC_DECOMP_ORACLE)
    // Argument and result registers, for the oracle's fingerprint of a starting state (gc_oracle.cpp).
    static constexpr u32 argument_gpr_mask() {
        u32 mask = hidden_result ? (1u << 3) : 0u;
        for (std::size_t i = 0; i < sizeof...(A); i++) {
            if (alloc.slots[i].kind == slot_word)
                mask |= 1u << alloc.slots[i].reg;
            else if (alloc.slots[i].kind == slot_pair)
                mask |= 3u << alloc.slots[i].reg;
            else if (alloc.slots[i].kind == slot_variadic)
                for (unsigned reg = alloc.slots[i].reg; reg <= 10u; reg++)
                    mask |= 1u << reg; // the variable arguments may be in any of the registers left
        }
        return mask;
    }
    static constexpr u32 argument_fpr_mask() {
        u32 mask = 0;
        for (std::size_t i = 0; i < sizeof...(A); i++) {
            if (alloc.slots[i].kind == slot_fpr)
                mask |= 1u << alloc.slots[i].reg;
            else if (alloc.slots[i].kind == slot_variadic)
                for (unsigned reg = alloc.slots[i].fpr; reg <= 8u; reg++)
                    mask |= 1u << reg;
        }
        return mask;
    }
#endif

    template <std::size_t... I> static R call(const registers& r, std::index_sequence<I...>) {
        if constexpr (alloc.stack_words == 0u)
            return Fn(read_value<A>(r, alloc.slots[I])...);
        else
            return Fn(read_argument<A, alloc.slots[I].kind, alloc.slots[I].reg>(r)...);
    }
    template <class T, u8 Kind, u8 Reg> static T read_argument(const registers& r) {
        if constexpr (Kind == slot_stack)
            return read_stack<T>(stack_argument_address(r.gpr[1], Reg));
        else
            return read_value<T>(r, slot{Kind, Reg});
    }
    static void invoke(const registers& r) {
        (check_argument<A>(), ...);
        check_stack_arguments<hidden_result ? 4u : 3u, A...>();
        check_result<R>();
        // A variadic original starts with the EABI test of CR bit 6 (bc 4,6 over its stfd f1..f8, taken when the bit is
        // clear): its outcome, for the walk of the original's path (gc_path.h) [verified on the game's variadic
        // function in both versions; an original without it would show as a path error in the oracle].
        if constexpr (variadic_count != 0)
            ::gc::path::taken((*r.cr & cr_bit6) == 0);
        if constexpr (alloc.next_fpr > 1u)
            claim_fpu_if_off(); // reached with MSR[FP] = 0 only when the original has no floating-point instruction
        if constexpr (std::is_void_v<R>) {
            call(r, std::index_sequence_for<A...>{});
        } else if constexpr (hidden_result) {
            const u32 destination = r.gpr[3];
            const R value = call(r, std::index_sequence_for<A...>{});
            *ptr_from_guest_address<R>(destination) = value; // field by field (gc_mem.h); r3 keeps the pointer
        } else {
            const R value = call(r, std::index_sequence_for<A...>{});
            if constexpr (is_fpr_v<R>)
                claim_fpu_if_off(); // a guest call inside Fn may have left MSR[FP] = 0
            write_value<R>(r, slot{is_pair_v<R> ? slot_pair : (is_fpr_v<R> ? slot_fpr : slot_word),
                                   static_cast<u8>(is_fpr_v<R> ? 1 : 3)},
                           value);
        }
    }
};

template <class F> struct signature_tag {
    static constexpr char id = 0;
};

template <auto Fn> inline u64 call_count = 0;

// Set while the cross-check runs the recompiled original of `address`: the entry declines (lets the original run).
extern u32 bypass_address;
// MSR of the CPU the gateway is installed on (gc_abi.cpp install), read at every entry; MSR[FP] is bit 0x2000 (PPC bit
// 18, as DolRecomp's ppc_fp_available_inline tests it).
extern const u32* guest_msr;
inline constexpr u32 msr_fp = 0x00002000u;
// MSR[FP] = 0 at the entry of `address`: true if its registration has registration_uses_fpu (the entry then declines,
// counted as fpu_declined in the report and, in an oracle build, apart from the compared calls), false otherwise.
bool decline_without_fpu(u32 address) noexcept;
// Guest cost of the decompiled function Fn (one per C++ function, pointed to by its export record).
template <auto Fn> inline guest_cost_state guest_cost{};
// Name of the decompiled function Fn (GC_DECOMP_EXPORT, set by make_export at static initialization).
template <auto Fn> inline const char* export_name = nullptr;
// call<Fn> to a function not registered in this build: one warning per function (see guest_cost_state).
inline void note_unregistered_call(guest_cost_state& cost, const char* name) noexcept {
    if (cost.unregistered_warned)
        return;
    cost.unregistered_warned = true;
    std::fprintf(stderr, "gc_abi: WARNING: gc::abi::call to %s, which is not registered in this build (row not enabled "
                         "in the functions table): no guest cost charged for it\n",
                 name ? name : "a decompiled function");
}
// Some registration has a guest cost and GCRT_DECOMP_GUEST_COST is not 0 (gc_abi.cpp install). charge_guest_cost adds
// one call of `cost` to the cycle counter (gcrt_cpu_add_cycles) only while the CPU runs on the cycle clock
// (GCRT_CLOCK_CYCLES: the default pacing of normal play and the bench, see "Guest time"); with the real-time clock
// (GCRT_PACING=host) it does nothing.
extern bool guest_cost_enabled;
// GCRT_DECOMP_TEST_LATE_CHARGE=1 (test only, read by install): nothing charged before guest calls (issue #68), as before
// the fix; the oracle's call hooks keep the pending cycles of the original's block too.
extern bool test_late_charge;
void charge_guest_cost(GcrtCpu* g, guest_cost_state& cost) noexcept;
// Call site of `outer`'s original that a call to the guest address `target` is (gc_path.h): the one on the walk's
// current edge (`next` = the walk's node) with the largest `after` below the last one matched on that edge, target
// equal or indirect. Sets outer.call_site / call_after; false if none (gc_abi.cpp).
bool match_call_site(path_walk& outer, u32 target) noexcept;
// Walk of the graph of one call (gc_path.h), around the C++ function: starts the walk of `cost.path` (a walk without
// graph if the function has none: the markers of the code it runs are then not recorded) and restores the caller's
// walk. `from_decompiled`: a plain C++ call from the decompiled function whose walk is current (call<Fn>,
// call_address): the walk is chained to it, and its call site to this function is matched (calls before the end);
// otherwise (entry from guest code, the oracle's run) the walk starts a new chain.
struct path_scope {
    path_walk walk;
    path_walk* const saved;
    path_scope(const guest_cost_state& cost, bool from_decompiled) noexcept : saved(current_path) {
        walk.address = cost.address;
        if (from_decompiled && saved) {
            walk.outer = saved;
            if (saved->graph)
                match_call_site(*saved, cost.address);
        }
        if (cost.path) {
            walk.graph = cost.path;
            walk.node = cost.path->entry.next;
            walk.cycles = cost.path->entry.cycles;
        }
        current_path = &walk;
    }
    ~path_scope() { current_path = saved; }
    path_scope(const path_scope&) = delete;
    path_scope& operator=(const path_scope&) = delete;
};
// True if the walk ended exactly on a return of the original (no outcome missing, none in excess).
inline bool path_complete(const path_walk& w) noexcept {
    return w.graph && !w.error && w.node == path_return;
}
// charge_guest_cost for a call whose path was walked (`scope`): the cycles of the walk when the function has a graph
// and the walk is complete; otherwise as charge_guest_cost, and a path error is counted when there was a graph. The
// cycles already charged before guest calls (walk.charged) are taken out.
void charge_guest_cost(GcrtCpu* g, guest_cost_state& cost, const path_scope& scope) noexcept;
// Entry of a decompiled function that runs: when it was reached by a hook in generated code
// (gcrt_hle_dispatch_from_hook), the cycles still pending in that block (-downcount) are charged now (same total,
// charged before the function instead of when the block returns); downcount is cleared in every case (reached from
// the chassis it only held the previous block's value, already charged, and the chassis does not read it again).
// No effect under GCRT_DECOMP_TEST_LATE_CHARGE=1 (test only, gc_abi.cpp).
void charge_pending_at_entry(GcrtCpu* g) noexcept;
// Same before a nested guest run from decompiled code: downcount holds only cycles not charged yet there (cleared at
// the entry, or set by a block hook of the oracle's run of an original).
void charge_pending_cycles(GcrtCpu* g) noexcept;
// Prefix of a guest call from the decompiled function whose walk is `w` to `target` (gc_path.h): matches its call
// site, then the walk's cycles minus the site's `after`. False if the walk has no graph or no site matches.
bool call_prefix(path_walk& w, u32 target, u64& prefix) noexcept;
// True if the function registered at `address` has registration_uses_fpu (not counted).
bool registered_uses_fpu(u32 address) noexcept;
// True if the gateway is installed and MSR[FP] = 0.
inline bool fpu_off() noexcept {
    return guest_msr && !(*guest_msr & msr_fp);
}
// Called by entry after the decompiled function when GCRT_DECOMP_CROSSCHECK is on (gc_abi.cpp).
extern bool crosscheck_enabled;
void crosscheck(GcrtCpu* g, u32 address, const u32* saved_gpr, const f64* saved_fpr, const f64* saved_ps1);
void first_call(u32 address);
// Nested run of guest code with the registers already set; events are delivered during the callee as during any
// guest code (runtime/core/hle: gcrt_guest_call_interruptible).
bool run_guest(GcrtCpu* g, u32 address) noexcept;
// run_guest for a call of decompiled code into guest code (call_guest): first charges, on the cycle clock, the
// pending cycles and the prefix of every decompiled function on the C++ stack (see "Calls into guest code").
bool run_guest_call(GcrtCpu* g, u32 address) noexcept;
// Same with MSR[EE] = 0 during the call (gcrt_guest_call_prepared): the oracle's run of an original under comparison
// and the cross-check's second run of an original, whose stores must be F's alone. parkable (the oracle's run, whose
// callees run interruptible): the thread may be parked on its guest fiber when a switch falls due in such a callee
// (gcrt_guest_call_masked_parkable); never in the original's own code.
bool run_guest_masked(GcrtCpu* g, u32 address, bool parkable = false) noexcept;
#if defined(GC_DECOMP_ORACLE)
// Oracle builds: a call of decompiled code to the function at `address` (call_guest, call_address, call): run_guest,
// except while the caller is being compared, where the oracle compares it with the original's call and replays it
// (`argument_gprs`, `argument_fprs`: bit n = rn / fn holds an argument of the call's C++ type; bits 11 and up of
// `argument_gprs`: the words of the stack arguments, bit 11 the one at 8(r1), gc_oracle_stack.h).
bool call_function(GcrtCpu* g, u32 address, u32 argument_gprs, u32 argument_fprs) noexcept;
// True while the oracle compares a decompiled function (its calls must go through call_function).
bool oracle_replaying() noexcept;
#else
// Other builds: no oracle, the calls are plain (the tests below fold away at compile time; nothing of the oracle is
// left in a production executable).
constexpr bool oracle_replaying() noexcept {
    return false;
}
#endif
// Guest address, in this build, of the registered decompiled function whose C++ function is `direct`, 0 if none.
u32 address_of_function(void (*direct)()) noexcept;
GcrtCpu* current_cpu() noexcept;
// The second half (ps1) of the registers the original saves as pairs (registration::paired_fprs), around the C++
// function. The EABI preserves f14..f31 as doubles only: a callee that uses fN in single precision and gives it back
// with lfd leaves its own value in ps1. An original with psq_st/psq_l hides that from its caller, and the C++ function,
// which never touches these registers, must do the same. ps1 goes through the single-precision word psq_st writes (GQR0
// = 0, floats; a denormal is stored as 0). Like the original's own psq_st and psq_l, both ends claim an FPU this thread
// does not hold. Nothing to give back when an exception unwinds the call (call_no_return).
struct paired_scope {
    explicit paired_scope(u32 fprs) noexcept : fprs_(fprs) {
        if (!fprs_)
            return;
        claim_fpu_if_off();
        exceptions_ = std::uncaught_exceptions();
        const registers r = registers_of(current_cpu());
        for (unsigned n = 14; n <= 31; n++)
            if ((fprs_ >> n) & 1u) {
                const f32 single = static_cast<f32>(r.ps1[n]);
                saved_[n - 14] = std::fpclassify(single) == FP_SUBNORMAL ? 0.0f : single;
            }
    }
    ~paired_scope() {
        if (!fprs_ || std::uncaught_exceptions() != exceptions_)
            return;
        claim_fpu_if_off();
        const registers r = registers_of(current_cpu());
        for (unsigned n = 14; n <= 31; n++)
            if ((fprs_ >> n) & 1u)
                r.ps1[n] = static_cast<f64>(saved_[n - 14]);
    }
    paired_scope(const paired_scope&) = delete;
    paired_scope& operator=(const paired_scope&) = delete;

private:
    u32 fprs_;
    int exceptions_ = 0;
    std::array<f32, 18> saved_{};
};

#if defined(GC_DECOMP_ORACLE)
// Oracle executable only (build option GCRT_DECOMP_ORACLE, tools/build.py --oracle; gc_oracle.cpp): what the oracle
// needs to know of a decompiled function's C++ signature.
struct oracle_signature {
    u32 argument_gprs; // bit n: rn holds an argument (or the hidden result pointer)
    u32 argument_fprs; // bit n: fn holds an argument
    u8 result_kind;    // result_kind
};
// Runs the recompiled original, then the decompiled version (`invoke`) from the same state, compares them and leaves
// the original's results (registers and memory). False: not handled (nested call during another comparison), the
// caller runs the decompiled version as usual.
bool oracle_entry(GcrtCpu* g, u32 address, void (*invoke)(const registers&), const oracle_signature& signature);
// Nested guest runs started through run_guest (gc_abi.cpp), counted so that the oracle sees a decompiled version that
// calls guest code (not comparable as a leaf).
extern u64 guest_calls;
// Oracle: compares a call of the decompiled version being compared with the original's and replays it; false when
// no comparison runs (gc_oracle.cpp).
bool oracle_replay_call(GcrtCpu* g, u32 address, u32 argument_gprs, u32 argument_fprs) noexcept;
bool oracle_is_replaying() noexcept;
// The entry of `address` declined because MSR[FP] = 0 (decline_without_fpu): counted apart by the oracle ("declined,
// FPU off"), neither compared nor "not compared"; during another comparison it also makes that function not a leaf.
void oracle_declined_fpu(u32 address) noexcept;
// The entry of the registered function declined because its original runs (bypass_address): `lr` is the return
// address that original was entered with (the nested run's), which a non-leaf original saves in its caller's frame.
void oracle_bypassed_entry(u32 lr) noexcept;
#endif

} // namespace detail

// Thrown by call_no_return (below) once its call is made: unwinds the decompiled code to the gateway, the HLE entry
// of the decompiled function the game called (entry) or the oracle's comparison (gc_oracle.cpp compare_call), which
// catch it; it never crosses generated C code. Not an error of the decompiled code: its original never comes back from
// that call either.
struct no_return_reached {
    u32 address; // the guest function that does not return
};

// HLE entry of the decompiled function Fn (recompiled -> decompiled).
template <auto Fn> bool entry(GcrtCpu* g, u32 address) {
    if (address == detail::bypass_address) {
#if defined(GC_DECOMP_ORACLE)
        detail::oracle_bypassed_entry(*registers_of(g).lr); // the LR the original runs with (gc_oracle.cpp)
#endif
        return false; // cross-check or oracle in progress: the recompiled original runs
    }
    if (detail::fpu_off() && detail::decline_without_fpu(address))
        return false; // FPU not given to this thread yet: the original runs and raises "FPU unavailable" itself
    const registers r = registers_of(g);
    const u32 return_address = *r.lr;
    if (detail::call_count<Fn>++ == 0)
        detail::first_call(address);
    // The cycles still pending in the block that reached this entry (a hook in generated code) are charged now, before
    // any guest code the function may call (issue #68).
    detail::charge_pending_at_entry(g);
    try {
#if defined(GC_DECOMP_ORACLE)
    {
        using traits = detail::function_traits<Fn>;
        static constexpr detail::oracle_signature signature{traits::argument_gpr_mask(), traits::argument_fpr_mask(),
                                                            detail::result_kind_of<typename traits::result>()};
        if (detail::oracle_entry(g, address, &traits::invoke, signature)) {
            *r.pc = return_address; // the registers and memory are the original's
            return true;
        }
    }
#endif
    {
        const detail::path_scope path(detail::guest_cost<Fn>, false); // the walk of the original's path (gc_path.h)
        const detail::paired_scope pairs(detail::guest_cost<Fn>.paired_fprs);
        if (detail::crosscheck_enabled) {
            u32 gpr[11];
            f64 fpr[9], ps1[9];
            for (unsigned i = 3; i <= 10; i++)
                gpr[i] = r.gpr[i];
            for (unsigned i = 1; i <= 8; i++) {
                fpr[i] = r.fpr[i];
                ps1[i] = r.ps1[i];
            }
            detail::function_traits<Fn>::invoke(r);
            detail::crosscheck(g, address, gpr, fpr, ps1);
        } else {
            detail::function_traits<Fn>::invoke(r);
        }
        if (detail::guest_cost_enabled)
            detail::charge_guest_cost(g, detail::guest_cost<Fn>, path);
    }
    } catch (const no_return_reached&) {
        // Fn called a guest function that does not return (call_no_return): the game is stopped (stop reason of that
        // function's nested run, e.g. OSPanic, or set by stop_after_no_return). Back to the chassis, which stops; no
        // guest cost is charged (the original would not have finished either). The unwinding has already closed the
        // walk of Fn's path (path_scope restores the caller's walk), and those of the decompiled calls in between.
        *r.pc = return_address;
        return true;
    }
    *r.pc = return_address;
    return true;
}

template <auto Fn> export_record make_export(const char* name, u32 flags) {
    using traits = detail::function_traits<Fn>;
    detail::export_name<Fn> = name;
    return export_record{name,
                         &entry<Fn>,
                         reinterpret_cast<void (*)()>(Fn),
                         &detail::signature_tag<typename traits::pointer>::id,
                         flags | ((traits::variadic_count ? stack_words_unknown : traits::alloc.stack_words)
                                  << flag_stack_words_shift),
                         &detail::call_count<Fn>,
                         detail::result_kind_of<typename traits::result>(),
                         &detail::guest_cost<Fn>};
}

// Guest frame of one guest call (decompiled -> recompiled). The original passes an aggregate argument by value as the
// address of a copy in its own stack frame (EABI: r4 = r1 + 8 or so, the copy made just before the call), and a local
// whose address it gives to a callee lives in that frame too. Decompiled code keeps its locals on the host stack and
// never moves the guest stack pointer, so such an argument gets a slot in a temporary frame opened under the guest r1
// for the call: place() copies the host object into a slot (the same host object twice: the same slot), enter() sets
// r1 to the frame's base and stores the back chain there as stwu would (4(r1) is left to the callee's LR save, the
// slots start at 8(r1)), and the destructor puts r1 back, then copies each slot of a non-const object back to the
// host (the callee's results), unless an exception unwinds the call (call_no_return). The frame lies in the dead
// stack under the entry r1, where the original's own frame would be; no slot, no frame (r1 untouched). Slots: at most
// max_slots of at most max_slot_size bytes, sizes a multiple of 4. The oracle compares such an argument by the bytes
// it points to, not by its address (gc_oracle.cpp "Arguments in a guest frame").
class guest_frame {
public:
    static constexpr u32 max_slots = 8;
    static constexpr u32 max_slot_size = 0x40;
    guest_frame() noexcept;
    ~guest_frame();
    guest_frame(const guest_frame&) = delete;
    guest_frame& operator=(const guest_frame&) = delete;
    // Guest address of the slot holding `size` bytes of `host`; `out`: copied back to there after the call (nullptr:
    // an input only).
    u32 place(const void* host, u32 size, void* out);
    // Guest address of a slot of `size` bytes left as the stack holds it (a local of the decompiled code that lives in
    // guest memory for as long as the frame is open: gcsrc.h GC_GUEST_LOCAL, GC_VA_LIST); never copied either way.
    u32 reserve(u32 size);
    // The same, `below_entry` bytes under the current r1 (its first byte). That is the r1 the function was entered with
    // as long as no other guest frame is open: the place is then where the original's own frame keeps the local, and what
    // the stack held there before the call is the original's too. First slot of its frame only.
    u32 reserve_at(u32 size, u32 below_entry);
    // Opens the frame (nothing without a slot).
    void enter() noexcept;
    // Size of the slot that starts at `address` in an open frame of this thread (the innermost first), 0 if none
    // (oracle).
    static u32 slot_size(u32 address) noexcept;
    // The slot of an open frame of this thread that holds `address` (its start and size, and the number of its frame,
    // which no other frame has), false if none (oracle).
    static bool slot_containing(u32 address, u32& start, u32& size, u64& frame) noexcept;
    // True while a frame of this thread is open (oracle).
    static bool open() noexcept;

private:
    struct slot {
        const void* host;
        void* out;
        u32 address;
        u32 size;
    };
    std::array<slot, max_slots> slots_{};
    u32 count_ = 0;
    u32 entry_r1_ = 0;
    u32 low_ = 0; // lowest slot address so far
    bool entered_ = false;
    u64 number_ = 0; // set by enter()
    int exceptions_ = 0; // std::uncaught_exceptions() at construction
    guest_frame* outer_ = nullptr;
};

namespace detail {
// An aggregate passed by value: a guest class (gc_mem.h rules) that is neither ptr nor be.
template <class T> inline constexpr bool is_aggregate_argument_v = is_hidden_struct_v<T>;

struct no_frame {}; // call_guest without stack arguments
} // namespace detail

// One argument of a guest call as its register holds it: a pointer to an object of guest memory, its guest address;
// a pointer to a host object (a local), the address of its slot in `frame` (copied back after the call unless const);
// an aggregate by value (given by reference: a C++ copy of it would lose the source), the address of a copy in `frame`;
// any other value, itself.
template <class T> ptr<T> frame_argument(guest_frame& frame, T* object) {
    static_assert(!std::is_function_v<T>, "gc_abi: a host function is not a guest argument");
    if (object == nullptr)
        return nullptr;
    u32 address = 0;
    if (::gc::detail::guest_of(object, ::gc::detail::object_size<T>(), &address))
        return ptr_from_guest_address<T>(address);
    // A host object goes into a slot, copied by words: at most 0x40 bytes, a multiple of 4 (any other type passed by
    // a host pointer must designate guest memory, as before the frame: a fault otherwise).
    if constexpr (sizeof(T) % 4 == 0 && sizeof(T) <= guest_frame::max_slot_size) {
        void* out = nullptr;
        if constexpr (!std::is_const_v<T>)
            out = object;
        return ptr_from_guest_address<T>(frame.place(object, sizeof(T), out));
    } else {
        return address_of(*object);
    }
}
template <class T>
    requires detail::is_aggregate_argument_v<T>
ptr<const T> frame_argument(guest_frame& frame, const T& value) {
    static_assert(sizeof(T) % 4 == 0 && sizeof(T) <= guest_frame::max_slot_size,
                  "gc_abi: an aggregate passed by value is copied by words into a slot of at most 0x40 bytes");
    // A slot of its own (never shared with the object itself or another copy of it), filled by whole words as the
    // original does: padding included, which a C++ copy of T may lose (gc_mem.h, "Structure assignment").
    const u32 copy = frame.reserve(sizeof(T));
    const auto store_word = [copy](u32 offset, u32 word) {
        store(*ptr_from_guest_address<gc::be<u32>>(copy + offset), word);
    };
    u32 source = 0;
    if (::gc::detail::guest_of(&value, sizeof(T), &source)) {
        for (u32 i = 0; i < sizeof(T); i += 4)
            store_word(i, load(*ptr_from_guest_address<gc::be<u32>>(source + i))); // the observer sees these reads
    } else {
        // A host object: its padding is whatever the host stack held, 0 in the copy (the assignment goes field by
        // field, be<T>'s is never trivial).
        alignas(T) unsigned char bytes[sizeof(T)] = {};
        reinterpret_cast<T&>(bytes) = value;
        for (u32 i = 0; i < sizeof(T); i += 4)
            store_word(i, static_cast<u32>(::gc::detail::big_endian_bytes(bytes + i, 4)));
    }
    return ptr_from_guest_address<const T>(copy);
}
template <class T>
    requires(!detail::is_aggregate_argument_v<T> && !std::is_pointer_v<T>)
T frame_argument(guest_frame&, T value) {
    return value;
}

// Calls the guest function at `address` (decompiled -> recompiled). R: void or a value type (no hidden structure).
template <class R, class... A> R call_guest(u32 address, A... args) {
    (detail::check_argument<A>(), ...);
    static_assert((!std::is_same_v<A, variable_arguments> && ...),
                  "gc_abi: variable arguments are passed one by one, as values (the callee's va_arg reads them)");
    detail::check_result<R>();
    static_assert(!detail::is_hidden_struct_v<R>, "gc_abi: call_guest does not return structures yet");
    // static: read by the lambdas below (oracle builds).
    static constexpr auto alloc = detail::allocation<A...>::compute(3u);
    detail::check_stack_arguments<3u, A...>();
    GcrtCpu* g = detail::current_cpu();
    const registers r = registers_of(g);
    if constexpr (alloc.next_fpr > 1u)
        detail::claim_fpu_if_off(); // before writing them: the callee's own exception would reload the registers
    unsigned i = 0;
    // The stack arguments: words from 8(r1) of a guest frame of their own, under those already open (the slots of the
    // call's other arguments), until the end of this function, which puts r1 back.
    [[maybe_unused]] std::conditional_t<alloc.stack_words != 0u, guest_frame, detail::no_frame> frame;
    if constexpr (alloc.stack_words == 0u) {
        ((detail::write_value<A>(r, alloc.slots[i++], args)), ...);
    } else {
        frame.reserve(4u * alloc.stack_words);
        frame.enter();
        const auto write = [&](const auto& v, detail::slot s) {
            using T = std::remove_cvref_t<decltype(v)>;
            if (s.kind == detail::slot_stack)
                detail::write_stack<T>(detail::stack_argument_address(r.gpr[1], s.reg), v);
            else
                detail::write_value<T>(r, s, v);
        };
        (write(args, alloc.slots[i++]), ...);
    }
    (void)i;
    // CR bit 6: a floating-point argument in f1..f8 or not (see the EABI notes at the top).
    *r.cr = alloc.next_fpr > 1u ? (*r.cr | cr_bit6) : (*r.cr & ~cr_bit6);
#if defined(GC_DECOMP_ORACLE)
    // Argument registers of the call's C++ type, for the oracle's comparison of the call (computed at compile time).
    constexpr u32 gprs = [] {
        u32 m = 0;
        for (std::size_t k = 0; k < sizeof...(A); k++)
            if (alloc.slots[k].kind != detail::slot_fpr && alloc.slots[k].kind != detail::slot_stack)
                m |= (alloc.slots[k].kind == detail::slot_pair ? 3u : 1u) << alloc.slots[k].reg;
        return m | (((1u << alloc.stack_words) - 1u) << 11);
    }();
    constexpr u32 fprs = [] {
        u32 m = 0;
        for (std::size_t k = 0; k < sizeof...(A); k++)
            if (alloc.slots[k].kind == detail::slot_fpr)
                m |= 1u << alloc.slots[k].reg;
        return m;
    }();
    detail::call_function(g, address, gprs, fprs);
#else
    detail::run_guest_call(g, address);
#endif
    if constexpr (!std::is_void_v<R>) {
        constexpr detail::slot result{detail::is_pair_v<R> ? detail::slot_pair
                                                           : (detail::is_fpr_v<R> ? detail::slot_fpr : detail::slot_word),
                                      static_cast<u8>(detail::is_fpr_v<R> ? 1 : 3)};
        if constexpr (detail::is_fpr_v<R>)
            detail::claim_fpu_if_off(); // an interrupt after the callee's last floating-point instruction
        return detail::read_value<R>(r, result);
    }
}

namespace detail {
// Outside an oracle comparison: the guest function `address`, declared without return, came back to decompiled code
// (its nested run returned): stops the game as a halt does (GCRT_STOP_GUEST_HALT), unless a stop reason is set
// already (gc_abi.cpp).
void stop_after_no_return(u32 address) noexcept;
} // namespace detail

// Calls the guest function at `address` that never returns (a failed assertion, a panic: [decomp] no_return of the
// game's game.toml), arguments as for call_guest, and does not return either: the game stops in that function, and
// the decompiled code that called it is unwound to the gateway (no_return_reached). The C++ after such a call is never
// run, so the faithful code of a block that only leads to the call (an assertion block) ends at the call, where the
// original went on (its compiler did not know): no read through the null pointer an assertion has just reported. In an
// oracle comparison the call is compared and replayed like any other, then the comparison ends there on both sides
// (gc_oracle.cpp, "Calls that do not return").
template <class... A> [[noreturn]] void call_no_return(u32 address, A... args) {
    call_guest<void, A...>(address, args...);
    if (!detail::oracle_replaying())
        detail::stop_after_no_return(address);
    throw no_return_reached{address};
}

// Calls the function at a run-time `address` (pointer read from guest memory): the decompiled C++ function if one is
// registered there with exactly this C++ type, otherwise the guest code. A decompiled function whose original uses the
// FPU is reached through the guest code while MSR[FP] = 0 (its entry declines there, registration_uses_fpu).
// Limit: a plain C++ call between decompiled functions does not go through the gateway; see notes/decomp.md.
template <class R, class... A> R call_address(u32 address, A... args) {
    // While the oracle compares the caller (oracle builds only), the call goes through call_guest, so that the oracle
    // records it.
    if (const export_record* e = find(address);
        e && !detail::oracle_replaying() && !(detail::fpu_off() && detail::registered_uses_fpu(address))) {
        using pointer = R (*)(A...);
        if (e->signature == &detail::signature_tag<pointer>::id) {
            // A plain C++ call: the callee's guest cost is charged here, its entry is not reached.
            static const guest_cost_state no_cost{};
            const detail::path_scope path(e->cost ? *e->cost : no_cost, true); // the callee's own walk (gc_path.h)
            const detail::paired_scope pairs(e->cost ? e->cost->paired_fprs : 0u);
            if constexpr (std::is_void_v<R>) {
                reinterpret_cast<pointer>(e->direct)(args...);
                if (detail::guest_cost_enabled && e->cost)
                    detail::charge_guest_cost(detail::current_cpu(), *e->cost, path);
                return;
            } else {
                const R value = reinterpret_cast<pointer>(e->direct)(args...);
                if (detail::guest_cost_enabled && e->cost)
                    detail::charge_guest_cost(detail::current_cpu(), *e->cost, path);
                return value;
            }
        }
        std::fprintf(stderr, "gc_abi: %s (%08X) called with another C++ type: guest code used\n", e->name,
                     static_cast<unsigned>(address));
    }
    return call_guest<R, A...>(address, args...);
}

// Calls the decompiled function Fn (decompiled -> decompiled): a plain C++ call, except while the oracle compares the
// caller (oracle builds), where it goes through the oracle as a call to Fn's guest address (recorded calls replayed).
// The export record of Fn must be registered in this build for that (a disabled row is not: the comparison then shows
// a call to address 0).
namespace detail {
// call_guest with the callee's own parameter types (their registers), the arguments converted to them.
template <class R, class... P, class... A> R call_through_oracle(R (*)(P...), u32 address, A... args) {
    return call_guest<R, P...>(address, static_cast<P>(args)...);
}
} // namespace detail

template <auto Fn, class... A> auto call(A... args) {
#if defined(GC_DECOMP_ORACLE)
    if (detail::oracle_replaying()) {
        static const u32 address = detail::address_of_function(reinterpret_cast<void (*)()>(Fn));
        return detail::call_through_oracle(Fn, address, args...);
    }
#endif
    // A plain C++ call: Fn's entry is not reached, so its guest cost is charged here (as the original caller ran the
    // original callee). Fn must be registered in the build for that (its cost is set by install): warned otherwise.
    if (!detail::guest_cost<Fn>.registered)
        detail::note_unregistered_call(detail::guest_cost<Fn>, detail::export_name<Fn>);
    const detail::path_scope path(detail::guest_cost<Fn>, true); // Fn's own walk (gc_path.h)
    const detail::paired_scope pairs(detail::guest_cost<Fn>.paired_fprs);
    if constexpr (std::is_void_v<decltype(Fn(args...))>) {
        Fn(args...);
        if (detail::guest_cost_enabled)
            detail::charge_guest_cost(detail::current_cpu(), detail::guest_cost<Fn>, path);
    } else {
        auto value = Fn(args...);
        if (detail::guest_cost_enabled)
            detail::charge_guest_cost(detail::current_cpu(), detail::guest_cost<Fn>, path);
        return value;
    }
}

#if defined(GC_DECOMP_ORACLE_NEGATIVE)
// Negative test of the oracle only (tools/build.py --oracle-negative, never in another build): deliberately wrong
// variants of decompiled functions use these to stand for a gateway that would not preserve a register.
namespace testing {
void clobber_gpr(unsigned reg, u32 value) noexcept;
void clobber_cr(u32 value) noexcept;
// A store of `value` at (entry r1 + `offset`), through gc_mem.h: a variant that writes into its caller's frame.
void store_word_at_entry_sp(u32 offset, u32 value) noexcept;
} // namespace testing
#endif

} // namespace gc::abi

// Defines the export record of a decompiled function (in its source file). `name` is the identifier listed in the
// game's functions.tsv; the build generates the table that gives it its address in each version.
#define GC_DECOMP_EXPORT(name, function, flags)                                                                        \
    extern const ::gc::abi::export_record gc_decomp_export_##name;                                                    \
    const ::gc::abi::export_record gc_decomp_export_##name = ::gc::abi::make_export<&function>(#name, flags)

#endif // GC_ABI_H
