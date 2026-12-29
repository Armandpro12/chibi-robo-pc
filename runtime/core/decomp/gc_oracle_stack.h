// The stack arguments of a recorded call, for the decompilation oracle (gc_oracle.cpp "Calls").
//
// Arguments that find no register left are words from 8(r1) at the call (gc_abi.h, notes at the top). They lie in the
// dead stack of the compared function, which the comparison of memory leaves out: a wrong one would go unseen. So the
// words at each call of the original are kept and compared with those of the decompiled version's call, as the argument
// registers are: by value, or by content when a word points into the original's own frame (gc_oracle_compare.h
// "Arguments in a guest frame").
//
// Bit 11 + i of `argument_gprs` (call_function) tells that the C++ type of the decompiled version's call has a word i.
// The original's side has no such type: what the callee reads is taken from its code (stack_words_read). It tells
//   * a call made with fewer words than the callee reads: a difference (missing_word);
//   * the words that may be pointers into the frame. A word the callee does not read, or one given to a variadic
//     callee, is compared by value only: the address of a local there is reported though right.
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

// What a function reads of its own stack arguments.
struct stack_reads {
    u32 words = 0;         // up to the last word read
    bool variadic = false; // it takes the address of that area (va_start): the number of words is not in its code
};
// From the function's code at `target`, up to its first blr. The arguments are read there relative to r1, moved once
// by the prologue (stwu r1,-N(r1)): lwz, lbz, lhz, lha, lfs, lfd at N + 8 or above; an addi of such an address is a
// va_start. The scan needs no size: a second stwu of r1 is the next function's prologue. A frame allocated by stwux
// (too large for stwu) is not followed: no words.
template <class ReadWord> stack_reads stack_words_read(u32 target, ReadWord read_word) {
    stack_reads out;
    int frame = 0;
    for (u32 i = 0; i < 0x4000u; i++) {
        const u32 w = read_word(target + 4u * i);
        if (w == 0x4E800020u) // blr
            break;
        const u32 op = w >> 26, rt = (w >> 21) & 31u, ra = (w >> 16) & 31u;
        if (ra != 1)
            continue;
        const int offset = static_cast<std::int16_t>(w & 0xFFFFu);
        if (op == 37 && rt == 1) { // stwu r1,offset(r1)
            if (frame)
                break;
            frame = -offset;
            continue;
        }
        if (op == 31 && ((w >> 1) & 0x3FFu) == 183 && rt == 1) // stwux r1,r1,rB
            break;
        const int from = offset - frame - 8;
        if (from < 0)
            continue;
        if (op == 14 && rt != 1) // addi
            return stack_reads{0, true};
        const bool wide = op == 50; // lfd
        if (op == 32 || op == 34 || op == 40 || op == 42 || op == 48 || wide)
            out.words = std::max(out.words, static_cast<u32>(from) / 4u + (wide ? 2u : 1u));
    }
    return out;
}

// The stack arguments of one recorded call of the original.
struct stack_arguments {
    std::array<u32, max_stack_words> words{}; // at the call, whether they are arguments or not
    stack_reads callee;                       // what the callee reads of them
    // Words compared by content if they point into the frame.
    u32 followed() const noexcept { return callee.variadic ? 0u : std::min(callee.words, max_stack_words); }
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
