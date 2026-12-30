// gc_oracle_branch.h: how the decompilation oracle reads a call instruction of a function being compared (gc_oracle.cpp
// call_hook) and recognizes the register save/restore helpers of the ABI. Plain values only (no CPU, no game), so
// that it can be tested on hand-written instruction words (tests/decomp/test_call_sites.py).
//
// PowerPC branches read here (PowerPC User Instruction Set Architecture, Book I, "Branch Processor"; cross-checked on
// the game's code, notes/decomp.md D1.1): b/bl (opcode 18, LI, AA, LK), bc/bcl (opcode 16, BO, BI, BD, AA, LK),
// bclr/bclrl and bcctr/bcctrl (opcode 19, extended opcodes 16 and 528, BO, BI, LK). BO bit 0x04 clear: CTR is
// decremented and tested (BO bit 0x02: branch if CTR = 0); bcctr never decrements CTR (that form is invalid). BO bit
// 0x10 set: the condition is not tested; otherwise CR bit BI must equal BO bit 0x08.
#ifndef GC_ORACLE_BRANCH_H
#define GC_ORACLE_BRANCH_H

#include <cstdint>

namespace gc::oracle {

using branch_u32 = std::uint32_t;

enum class branch_kind : std::uint8_t {
    none,      // not a branch the oracle handles (or a return, bclr without link)
    not_taken, // a conditional branch whose condition fails: the instruction falls through by itself
    internal,  // a branch without link to an address inside the function (bctr: a case of a jump table)
    call,      // a branch with link (bl, bcl, bclrl, bcctrl): the function goes on after it
    tail,      // a branch without link out of the function (b, bc, bcctr): it leaves for another one
};

struct branch_decision {
    branch_kind kind = branch_kind::none;
    branch_u32 target = 0;    // branch target (immediate, LR or CTR, low two bits cleared)
    branch_u32 ctr_after = 0; // CTR once the instruction ran (decremented by a bc/bclr whose BO says so)
};

// Reads the instruction `word` at `address` of the function [start, start + size), with the registers CR, CTR and LR
// it would see.
inline branch_decision decode_branch(branch_u32 word, branch_u32 address, branch_u32 start, branch_u32 size,
                                     branch_u32 cr, branch_u32 ctr, branch_u32 lr) noexcept {
    branch_decision d;
    d.ctr_after = ctr;
    const branch_u32 op = word >> 26, xo = (word >> 1) & 0x3FFu, lk = word & 1u;
    const bool to_lr = op == 19 && xo == 16, to_ctr = op == 19 && xo == 528;
    if (op != 18 && op != 16 && !to_lr && !to_ctr)
        return d;
    if (to_lr && !lk)
        return d; // a return (blr, bclr): not a call
    if (op != 18) {
        const branch_u32 bo = (word >> 21) & 31u, bi = (word >> 16) & 31u;
        const bool decrement = !(bo & 4u) && !to_ctr;
        if (decrement)
            d.ctr_after = ctr - 1u;
        const bool ctr_ok = !decrement || ((d.ctr_after != 0) != ((bo & 2u) != 0));
        const bool cond_ok = (bo & 16u) || (((cr >> (31u - bi)) & 1u) == ((bo >> 3) & 1u));
        if (!(ctr_ok && cond_ok)) {
            d.kind = branch_kind::not_taken;
            return d;
        }
    }
    if (op == 18 || op == 16) {
        std::int32_t off = op == 18 ? static_cast<std::int32_t>(word & 0x03FFFFFCu)
                                    : static_cast<std::int32_t>(word & 0xFFFCu);
        if (op == 18 && (off & 0x02000000))
            off -= 0x04000000;
        if (op == 16 && (off & 0x8000))
            off -= 0x10000;
        d.target = (word & 2u) ? static_cast<branch_u32>(off) : address + static_cast<branch_u32>(off);
        if (!lk && d.target - start < size) {
            d.kind = branch_kind::internal;
            return d;
        }
    } else {
        d.target = (to_lr ? lr : ctr) & ~3u;
        // bctr to a case of the function: a jump table (tools/decomp_functions.py jump_analysis proves the table, this
        // reads the value CTR really has). Its own entry stays a tail call: that is a recursive call, and no proven
        // table holds it.
        if (to_ctr && !lk && d.target != start && d.target - start < size) {
            d.kind = branch_kind::internal;
            return d;
        }
    }
    d.kind = lk ? branch_kind::call : branch_kind::tail;
    return d;
}

// True if the oracle records the branch `d` as a call of the function being compared (gc_oracle.cpp call_hook): a taken
// call or tail branch whose target is not a register save/restore helper (`helper_end`: register_helper_end of the
// target; such a branch runs inline, with link or not).
inline bool is_recorded_call(const branch_decision& d, branch_u32 helper_end) noexcept {
    return (d.kind == branch_kind::call || d.kind == branch_kind::tail) && helper_end == 0;
}

// End (address after its blr) of the register save/restore helper of the ABI at `target` (_savegpr_N, _restgpr_N,
// _savefpr_N, _restfpr_N, and the forms that also return from their caller), 0 if `target` is not one; `read_word`
// gives the instruction word at an address. Recognized from its code: up to 18 stores or loads of r14..r31 / f14..f31
// relative to r11 (stw, lwz, stfd, lfd), then, for a restore that also returns from its caller, lwz r0,4(r11) /
// mtlr r0 / mr r1,r11, and a blr. Such a branch, with or without link, is part of the caller's prologue or epilogue:
// the oracle runs it inline (the decompiled C++ has no such call).
template <class ReadWord> branch_u32 register_helper_end(branch_u32 target, ReadWord read_word) {
    branch_u32 a = target;
    unsigned ladder = 0;
    for (unsigned i = 0; i < 24; i++, a += 4) {
        const branch_u32 w = read_word(a);
        const branch_u32 op = w >> 26, rt = (w >> 21) & 31u, ra = (w >> 16) & 31u;
        if ((op == 36 || op == 32 || op == 54 || op == 50) && ra == 11 && rt >= 14) {
            ladder++;
            continue;
        }
        if (ladder && (w == 0x800B0004u || w == 0x7C0803A6u || w == 0x7D615B78u)) // lwz r0,4(r11); mtlr r0; mr r1,r11
            continue;
        if (ladder && w == 0x4E800020u) // blr
            return a + 4;
        break;
    }
    return 0;
}

// Cost groups of the recompiled original (DolRecomp: src/backend/c_cfg.c c_function_cfg_build, instruction_ends_block,
// instruction_uses_fallback, instruction_cycles; src/backend/emitter.c emit_function, emit_group_charge). The code it
// generates charges the guest cycles of a group (`ctx->downcount -= N`) at the group's head, AFTER the HLE hook compiled
// at that address (--hle-hooks): a hook that handles the instruction returns before the charge. A head is the
// function's entry, the instruction after one that ends a group, the target of a b or bc inside the function, and the
// first instruction of each file DolRecomp writes (a function cut between two output files goes on in the next file
// with a new group there): the instructions do not show that one, so the caller passes it (`starts_file`).
// True if `word` ends a group: b, bc, bclr, bcctr, sc, rfi, or an instruction DolRecomp runs through its fallback
// (dcbst, dcbf, dcbi, icbi, mfspr/mtspr of an SPR it does not compile, a word it does not decode).
// shortcut: of the words DolRecomp does not decode, only the invalid forms of opcodes 17, 19 and 31 read here are
// recognized, and its embedded data words are not; tests/decomp/check_group_heads.py compares this rule with the
// generated code of every enabled function.
inline bool ends_cost_group(branch_u32 word) noexcept {
    const branch_u32 op = word >> 26, xo = (word >> 1) & 0x3FFu, rc = word & 1u;
    if (op == 16 || op == 17 || op == 18) // bc, sc (any other opcode-17 word: not decoded), b
        return true;
    if (op == 19)
        return xo == 16 || xo == 528 || xo == 50; // bclr, bcctr, rfi (an invalid rfi: not decoded either)
    if (op != 31)
        return false;
    if (xo == 54 || xo == 86 || xo == 470 || xo == 982) // dcbst, dcbf, dcbi, icbi
        return true;
    if (xo == 339 || xo == 467) { // mfspr, mtspr
        if (rc)
            return true; // not decoded
        const branch_u32 spr = ((word >> 16) & 31u) | ((word >> 6) & 0x3E0u);
        switch (spr) {
        case 1: case 8: case 9: case 26: case 27: case 282:                     // XER, LR, CTR, SRR0, SRR1, DAR
        case 912: case 913: case 914: case 915: case 916: case 917: case 918: case 919: case 920: // GQR0-7, HID2
            return false;
        case 268: case 269: // TBL, TBU: compiled for mfspr only
            return xo == 467;
        default:
            return true;
        }
    }
    return false;
}

// Cycles DolRecomp charges at `address` of the function [start, start + size) when the instruction there is a branch
// heading its own group (a branch ends its group, so the group is the branch alone: instruction_cycles, one cycle), 0
// when the branch sits inside a group already charged. The oracle's call hook, which replaces a call instruction and
// returns before the group's charge, charges this itself (gc_oracle.cpp call_hook): without it, a call that follows a
// conditional branch, or that a branch targets, was measured one cycle short of the original. `read_word` gives the
// instruction word at an address. `starts_file`: `address` is the first instruction of an output file of the recompiler
// (tools/build.py gives the oracle these addresses inside the enabled functions).
template <class ReadWord>
branch_u32 call_site_group_charge(branch_u32 address, branch_u32 start, branch_u32 size, ReadWord read_word,
                                  bool starts_file) {
    bool head = starts_file || address == start || ends_cost_group(read_word(address - 4u));
    for (branch_u32 a = start; !head && a - start < size; a += 4) {
        const branch_u32 w = read_word(a), op = w >> 26;
        if (op != 16 && op != 18)
            continue;
        std::int32_t off = op == 18 ? static_cast<std::int32_t>(w & 0x03FFFFFCu) : static_cast<std::int32_t>(w & 0xFFFCu);
        if (op == 18 && (off & 0x02000000))
            off -= 0x04000000;
        if (op == 16 && (off & 0x8000))
            off -= 0x10000;
        head = ((w & 2u) ? static_cast<branch_u32>(off) : a + static_cast<branch_u32>(off)) == address;
    }
    return head ? 1u : 0u;
}

// The same for an address that starts no output file of the recompiler.
template <class ReadWord>
branch_u32 call_site_group_charge(branch_u32 address, branch_u32 start, branch_u32 size, ReadWord read_word) {
    return call_site_group_charge(address, start, size, read_word, false);
}

// Cost of a compared call. The guest cycles between its entry and its end are the original's own, those of its calls,
// and at most one thing of the decompiled version, which runs no guest code: the OS's FPU switch, when the gateway
// claims the FPU (gc_abi.h claim_fpu_if_off: for a floating-point argument, or for the register pairs of paired_scope).
// `claimed`, the cycles of these claims, are taken out only if the original's run paid for the same switch: entered
// with MSR[FP] = 0, it ended with the FPU on (a callee's floating-point instruction took it). Otherwise the claim is a
// cost the original does not have; it is left in, like any other cycle charged while the decompiled version ran, so
// that the call shows as a difference of cost.
inline unsigned long long claim_cycles(bool fpu_was_off, bool original_took_fpu, unsigned long long claimed) {
    return fpu_was_off && original_took_fpu ? claimed : 0;
}
// The original's own cycles, to compare with the cost of the path its decompiled version walked.
inline unsigned long long exclusive_cycles(unsigned long long total, unsigned long long callees,
                                           unsigned long long claim) {
    return callees + claim < total ? total - callees - claim : 0;
}

} // namespace gc::oracle

#endif // GC_ORACLE_BRANCH_H
