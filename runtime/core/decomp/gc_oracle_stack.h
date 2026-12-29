// The stack arguments of a recorded call, for the decompilation oracle (gc_oracle.cpp "Calls").
//
// Arguments that find no register left are words from 8(r1) at the call (gc_abi.h, notes at the top). They lie in the
// dead stack of the compared function, which the comparison of memory leaves out: a wrong one would go unseen. So the
// words at each call of the original are kept and compared with those of the decompiled version's call, as the argument
// registers are: by value, or by content when a word points into the original's own frame (gc_oracle_compare.h
// "Arguments in a guest frame").
//
// Bit 11 + i of `argument_gprs` (call_function) tells that the C++ type of the decompiled version's call has a word i.
// The original's side has no such type: what the callee reads is taken from its code (stack_reads). It tells
//   * a call made with fewer words than the callee reads: a difference (missing_word);
//   * the words that may be pointers into the frame. A word the callee does not read is compared by value only: the
//     address of a local there is reported though right.
// Not known for a variadic callee: the words given are compared by value, and a word left out is NOT seen. Such calls are
// counted in the summary of the compared function (stack_words_unchecked), for the report to tell.
//
// No dependency on the game; tested out of the game with the oracle.
#ifndef GC_ORACLE_STACK_H
#define GC_ORACLE_STACK_H

#include "decomp/gc_oracle_compare.h"

#include <array>

namespace gc::oracle {

inline constexpr u32 max_stack_words = 8;       // gc::abi::max_stack_words
inline constexpr u8 first_stack_register = 11;  // frame_pointee::reg and argument_gprs bit of the word at 8(r1)

// Address of word `index` of the arguments of a call made with the stack pointer `r1`.
inline u32 stack_word_address(u32 r1, u32 index) noexcept {
    return canonical_address(r1) + 8u + 4u * index;
}

// What a function reads of its own stack arguments, from its code (tools/decomp_functions.py stack_words_read, given by
// the build for every function it knows: gcrt_decomp_oracle_stack_reads).
struct stack_reads {
    u32 words = 0;      // up to the last word read
    bool known = false; // false: a variadic function (it takes the address of that area), or one the build does not know
};

// The stack arguments of one recorded call of the original.
struct stack_arguments {
    std::array<u32, max_stack_words> words{}; // at the call, whether they are arguments or not
    stack_reads callee;                       // what the callee reads of them
    // Words the call must give, compared by content if they point into the frame.
    u32 followed() const noexcept { return callee.known ? callee.words : 0u; }
};

// Keeps the words at a call made with `r1` to `callee`, and adds to `pointees` those that point into the original's
// frame [r1, entry r1). Only a cached-memory address counts (as frame_pairs::translate: a float may look like one).
template <class ReadWord>
stack_arguments record_stack_arguments(u32 r1, u32 entry_r1, stack_reads callee, ReadWord read_word,
                                       std::vector<frame_pointee>& pointees) {
    stack_arguments out;
    out.callee = callee;
    for (u32 i = 0; i < max_stack_words; i++)
        out.words[i] = read_word(stack_word_address(r1, i));
    for (u32 i = 0; i < out.followed(); i++) {
        const u32 w = out.words[i];
        if ((w & 0xC0000000u) == 0x80000000u && w >= canonical_address(r1) && w < canonical_address(entry_r1))
            pointees.push_back(frame_pointee{static_cast<u8>(first_stack_register + i), w});
    }
    return out;
}

// The first word the callee reads that the decompiled version's call (`argument_gprs`) does not give, or
// max_stack_words if it gives them all.
inline u32 missing_word(const stack_arguments& original, u32 argument_gprs) noexcept {
    for (u32 i = 0; i < original.followed(); i++)
        if (!((argument_gprs >> (first_stack_register + i)) & 1u))
            return i;
    return max_stack_words;
}

// Name of an argument in a difference: r3..r10, or s<offset from r1 at the call> for a stack word.
struct argument_name {
    char kind;
    unsigned number;
};
constexpr argument_name name_of_argument(unsigned reg) noexcept {
    return reg < first_stack_register ? argument_name{'r', reg}
                                      : argument_name{'s', 8u + 4u * (reg - first_stack_register)};
}

} // namespace gc::oracle

#endif // GC_ORACLE_STACK_H
