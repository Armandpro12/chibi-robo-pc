/* Two-mode prelude of a decompiled unit written once for two compilers (matching pilot, option A).
 *
 * The same source file is compiled:
 *   - by the console's original compiler (__MWERKS__ defined), to check that it gives the original machine code
 *     (tools/mwcc_match.py, local only): plain C types, plain pointers, direct calls;
 *   - by clang, inside a companion file of the game (C++ only), into the mixed executable: the same names then stand
 *     for the guest memory layer (gc::be, gc::ptr, gc::global, decomp/gc_mem.h) and the guest calls
 *     (decomp/gc_abi.h), and the branch markers feed the oracle's path walk (decomp/gc_path.h).
 *
 * Generic: no game name, address or structure. Only what the original compiler accepts may appear outside the
 * clang branch: C89-style C (no C++11, no <cstdint>, no // comments needed). */
#ifndef GCSRC_H
#define GCSRC_H

#if defined(__MWERKS__)

#define GC_ORIGINAL_COMPILER 1

typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef float f32;
typedef double f64;

/* Guest layout of a field or global: the plain type on the console. */
#define BE(type) type
/* Pointer stored in guest memory (a field or a parameter that designates guest data). */
#define PTR(type) type*

/* Branch markers: the condition itself; the original compiler produces the branches. */
#define GC_TAKEN(condition) (condition)
#define GC_FALLS_THROUGH(condition) (condition)
/* switch lowered by the original compiler: `replay` is used only by clang (it records the original's branches). */
#define GC_PATH_SWITCH(value, replay) (value)
/* switch lowered to a bound check and a jump table of `count` entries. */
#define GC_PATH_JUMP_TABLE(value, count) (value)
/* Call of another decompiled function where the original makes a call (not where it inlines the callee). */
#define GC_CALL(function) function

#ifndef NULL
#define NULL 0
#endif

#else /* clang: the mixed executable */

#include "decomp/gc_abi.h"
#include "decomp/gc_mem.h"
#include "decomp/gc_path.h"

#define GC_ORIGINAL_COMPILER 0

using s8 = gc::s8;
using u8 = gc::u8;
using s16 = gc::s16;
using u16 = gc::u16;
using s32 = gc::s32;
using u32 = gc::u32;
using f32 = float;
using f64 = double;

#define BE(type) gc::be<type>
#define PTR(type) gc::ptr<type>

#define GC_TAKEN(condition) ::gc::path::taken(condition)
#define GC_FALLS_THROUGH(condition) ::gc::path::falls_through(condition)
/* `replay(value)` marks every branch the original takes to reach the case of `value`, and returns `value`. */
#define GC_PATH_SWITCH(value, replay) replay(value)
#define GC_PATH_JUMP_TABLE(value, count) ::gcsrc::bounded_jump_table((value), (count))
/* Through the ABI gateway (gc::abi::call), as the oracle expects a call the original makes: counted, with its cost. */
#define GC_CALL(function) ::gcsrc::decompiled_call<&function>{}

namespace gcsrc {
/* The original's unsigned bound check (taken when `value` is past the last entry), then its jump table. */
inline u32 bounded_jump_table(u32 value, u32 count) noexcept {
    if (::gc::path::taken(value > count - 1))
        return value;
    return ::gc::path::jump_table(value, count);
}

template <auto Function> struct decompiled_call {
    template <class... A> auto operator()(A... args) const { return ::gc::abi::call<Function>(args...); }
};
} // namespace gcsrc

#endif

#endif /* GCSRC_H */
