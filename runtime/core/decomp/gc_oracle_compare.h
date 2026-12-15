// gc_oracle_compare.h: what the decompilation oracle compares between a recompiled original and its decompiled
// version, shared by the in-game oracle (gc_oracle.cpp) and the offline replay of captured cases
// (oracle_replay.cpp). Generic: no game here, no CPU dependency (plain values only).
//
// Rules (stage document, notes/decomp.md D1.3):
//   * result registers, by result kind: r3 (word, and hidden structure pointer), r3:r4 (64-bit), f1 as bits
//     (ps0 and ps1 for f32, ps0 for f64);
//   * registers the PowerPC EABI preserves: r1, r2, r13, r14..r31, f14..f31 (ps0 and ps1 bits), cr2..cr4;
//   * bytes written to guest memory, address and final value, except the dead stack under the entry r1
//     ([r1 - dead stack, r1), default_dead_stack bytes unless the caller gives another size): a byte written by only
//     one side is a difference even if its value did not change. The LR save word [r1 + 4, r1 + 8) is compared too,
//     with one exception (lr_save_rule below): for a function that has call sites, the original's store there of the
//     LR it was entered with, which the decompiled C++ does not make;
//   * FPSCR is not compared. This is only sound for a game whose own code never reads FPSCR (no mffs, mtfsf, mtfsb,
//     mcrfs): a sticky exception bit or a rounding mode left by one side would then never change a result. Each game
//     states why that holds for it next to its functions table (games/<game>/decomp/); a game that reads FPSCR needs
//     it compared first.
#ifndef GC_ORACLE_COMPARE_H
#define GC_ORACLE_COMPARE_H

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace gc::oracle {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

// Guest registers the oracle keeps (floating-point registers as raw IEEE-754 bits).
struct reg_state {
    u32 gpr[32];
    u64 fpr[32];
    u64 ps1[32];
    u32 cr, xer, lr, ctr, fpscr;
};

// One byte of guest memory written during a run: its canonical address (0x80000000 | offset in RAM), the value it
// had before the run and the value it has after.
struct byte_write {
    u32 address;
    u8 before;
    u8 after;
};

// Same values as gc::abi::detail::result_kind (gc_abi.h).
enum result_kind : u8 { result_none, result_word, result_pair, result_f32, result_f64, result_memory };

// cr2, cr3, cr4: CR field n occupies bits 31-4n..28-4n counted from the least significant bit (cr0 is the top
// nibble).
inline constexpr u32 preserved_cr_mask = 0x00FFF000u;
// Default size of the dead stack under the entry r1 that is not compared (stack frame of the function itself, dead
// after its return): 64 KiB. The in-game oracle takes another size from GCRT_DECOMP_ORACLE_DEAD_STACK; each case
// records the size it was compared with.
inline constexpr u32 default_dead_stack = 0x10000u;

inline u32 canonical_address(u32 address) noexcept {
    return 0x80000000u | (address & 0x3FFFFFFFu);
}

// One difference between the original and the decompiled version.
struct difference {
    char what[16];  // "r3", "f1.ps1", "cr", "mem"...
    u32 address;    // "mem": guest address of the byte
    u64 original;   // value seen after the original (mem: byte, or 0x100 if the original did not write it)
    u64 decompiled; // value seen after the decompiled version (mem: byte, or 0x100 if it did not write it)
};
inline constexpr u64 not_written = 0x100u;

// Bytes written by one run, each address once, sorted by address: `before` is the first old value seen, `after`
// the value in memory after the run.
class write_set {
public:
    // Records a write of `size` bytes (big-endian `old_value`) at `address`; `after` is read later by finish().
    void add(u32 address, u32 size, u64 old_value) {
        for (u32 i = 0; i < size; i++) {
            const u8 old_byte = static_cast<u8>(old_value >> (8u * (size - 1u - i)));
            bytes_.push_back(byte_write{canonical_address(address + i), old_byte, 0});
        }
    }
    // Keeps the first old value of each byte and reads the final values with `read_byte(address)`.
    template <class ReadByte> void finish(ReadByte read_byte) {
        std::stable_sort(bytes_.begin(), bytes_.end(),
                         [](const byte_write& a, const byte_write& b) { return a.address < b.address; });
        bytes_.erase(std::unique(bytes_.begin(), bytes_.end(),
                                 [](const byte_write& a, const byte_write& b) { return a.address == b.address; }),
                     bytes_.end());
        for (byte_write& b : bytes_)
            b.after = read_byte(b.address);
    }
    const std::vector<byte_write>& bytes() const noexcept { return bytes_; }
    void clear() noexcept { bytes_.clear(); }

private:
    std::vector<byte_write> bytes_;
};

namespace detail {
inline void push(std::vector<difference>& out, const char* what, u32 address, u64 original, u64 decompiled) {
    difference d{};
    std::snprintf(d.what, sizeof(d.what), "%s", what);
    d.address = address;
    d.original = original;
    d.decompiled = decompiled;
    out.push_back(d);
}
// Not compared: the dead stack under the entry r1.
inline bool in_dead_stack(u32 address, u32 entry_r1, u32 dead_stack) noexcept {
    const u32 r1 = canonical_address(entry_r1);
    return address < r1 && r1 - address <= dead_stack;
}
// The LR save word of the caller's frame, [r1 + 4, r1 + 8) at entry.
inline bool in_lr_word(u32 address, u32 entry_r1) noexcept {
    return address - (canonical_address(entry_r1) + 4u) < 4u;
}
} // namespace detail

// Arguments in a guest frame (gc_abi.h guest_frame). The original passes an aggregate by value, or a local whose
// address a callee gets, as a pointer into its own frame; the decompiled version as a pointer to a slot of the
// temporary frame it opens for the call. The two addresses differ by construction, so such an argument is compared by
// the bytes it points to. At each call of the original, every argument register that points into its own frame
// ([r1 at the call, entry r1)) gets a snapshot of up to frame_pointee_bytes bytes there, with the bytes the original
// (or a callee before) wrote during this run marked `defined`: only those are compared (a local the callee only
// writes holds stack garbage on both sides). While the decompiled version replays the callee, the callee's stores
// into such a pointee are moved to the slot, and its other stores into the dead stack (its own frame, dead after the
// return) are dropped: they would land on the decompiled version's frame.
inline constexpr u32 frame_pointee_bytes = 0x40;
struct frame_pointee {
    u8 reg = 0;      // argument register (3..10)
    u32 address = 0; // canonical address in the original's frame
    u32 length = 0;  // bytes snapshotted (up to the entry r1)
    u8 bytes[frame_pointee_bytes]{};
    u64 defined = 0; // bit i: byte i written during the run before the call
};
// Offset of the first defined byte of `p` that differs from the decompiled slot's `slot` bytes (`size` of them), or -1.
inline int pointee_difference(const frame_pointee& p, const u8* slot, u32 size) noexcept {
    for (u32 i = 0; i < size && i < p.length; i++)
        if ((p.defined >> i & 1u) && p.bytes[i] != slot[i])
            return static_cast<int>(i);
    return -1;
}
// One argument whose two sides are compared by content: the original's pointee and the decompiled slot.
struct pointee_pair {
    u32 original = 0, decompiled = 0, size = 0;
};
// Pointers between frame objects (a va_list record holds the address of its register save area, gcsrc.h GC_VA_LIST).
// In a pointee compared by content, a word that points into the original's frame on one side and into a slot of an
// open guest frame on the other differs by construction, like the pointee's own address: such a word is not compared
// by value; it pairs the object it points to instead (the original's address minus the offset of the decompiled
// pointer in its slot, against that slot), so that the callee's stores there are moved to the slot and a result
// register that points there is moved too (translate_frame_address). A word is paired only if all four of its bytes
// were written by the original (`defined`), both words are cached-memory addresses (0x8xxxxxxx: a stack pointer; a
// float such as 3.6f = 0x4066F889 would otherwise canonicalize into the frame, as seen on a real case) and the original
// value lies in [call r1, entry r1). `slot_of(address,
// start, size)` gives the slot of an open guest frame that holds a decompiled address (guest_frame::slot_containing).
// Returns the `defined` bits of `p` left to compare (the paired words' cleared); appends the pairs to `pairs` (up to
// `capacity` in all).
template <class SlotOf>
inline u64 pair_frame_pointers(const frame_pointee& p, const u8* slot, u32 size, u32 call_r1, u32 entry_r1,
                               SlotOf slot_of, pointee_pair* pairs, std::size_t& count, std::size_t capacity) noexcept {
    u64 defined = p.defined;
    const u32 low = canonical_address(call_r1), high = canonical_address(entry_r1);
    for (u32 w = 0; w + 4 <= size && w + 4 <= p.length; w += 4) {
        if (((p.defined >> w) & 0xFu) != 0xFu)
            continue;
        const u32 original = (u32{p.bytes[w]} << 24) | (u32{p.bytes[w + 1]} << 16) | (u32{p.bytes[w + 2]} << 8) |
                             p.bytes[w + 3];
        const u32 decompiled = (u32{slot[w]} << 24) | (u32{slot[w + 1]} << 16) | (u32{slot[w + 2]} << 8) | slot[w + 3];
        u32 start = 0, length = 0;
        if ((original & 0xC0000000u) != 0x80000000u || (decompiled & 0xC0000000u) != 0x80000000u || original < low ||
            original >= high || !slot_of(decompiled, start, length) || count == capacity)
            continue;
        const u32 offset = canonical_address(decompiled) - canonical_address(start);
        pairs[count++] = pointee_pair{original - offset, canonical_address(start), length};
        defined &= ~(u64{0xFu} << w);
    }
    return defined;
}
// A register a replayed callee left pointing into a paired object of the original's frame: the same place in the
// decompiled version's slot (high address bits kept). False if it points into no pair.
inline bool translate_frame_address(u32 value, const pointee_pair* pairs, std::size_t count, u32* to) noexcept {
    if ((value & 0xC0000000u) != 0x80000000u)
        return false; // not a cached-memory address (see pair_frame_pointers)
    const u32 a = value;
    for (std::size_t i = 0; i < count; i++)
        if (a - pairs[i].original < pairs[i].size) {
            *to = (value & ~0x3FFFFFFFu) | ((pairs[i].decompiled + (a - pairs[i].original)) & 0x3FFFFFFFu);
            return true;
        }
    return false;
}
// Where the replay of a callee's store of the byte at `address` goes: `*to` (moved into a slot, or as is) and true,
// or false (dropped: the original's dead stack while the decompiled version has a frame open).
inline bool replay_target(u32 address, const pointee_pair* pairs, std::size_t count, bool frame_open, u32 entry_r1,
                          u32 dead_stack, u32* to) noexcept {
    for (std::size_t i = 0; i < count; i++)
        if (address - pairs[i].original < pairs[i].size) {
            *to = pairs[i].decompiled + (address - pairs[i].original);
            return true;
        }
    if (frame_open && detail::in_dead_stack(address, entry_r1, dead_stack))
        return false;
    *to = address;
    return true;
}

// The one store into the caller's frame that the comparison leaves out. The PowerPC EABI has a function that calls
// others save its return address in the caller's frame, at 4(r1) on entry (Metrowerks prologues of this kind of game:
// mflr r0 then stw r0,4(r1) before the stwu, or stw r0,<frame + 4>(r1) after it); the decompiled C++ keeps its return
// address on the host instead, and the word is dead once the function returned. So the original's bytes there are
// left out only if all three hold:
//   * `has_call_sites`: the function's code has call instructions (a leaf has no reason to save LR: any store of a
//     leaf there stays a difference);
//   * the original wrote all four bytes of the word, and its final value there is exactly `entry_lr`, the LR that
//     original was entered with (in the in-game oracle, the return address of the nested run that ran it, not the
//     game caller's: gc_oracle.cpp oracle_bypassed_entry); any other value, or a partial store, stays a difference;
//   * only bytes the decompiled version did not write are left out: a byte it wrote there is compared as usual (the
//     decompiled C++ has no reason to store into its caller's frame).
struct lr_save_rule {
    bool has_call_sites = false;
    u32 entry_lr = 0;
};

// True if `writes` (sorted, final values) hold the four bytes of the LR save word of `entry_r1` with exactly
// `entry_lr` (big-endian).
inline bool holds_entry_lr(const std::vector<byte_write>& writes, u32 entry_r1, u32 entry_lr) noexcept {
    const u32 word = canonical_address(entry_r1) + 4u;
    auto it = std::lower_bound(writes.begin(), writes.end(), word,
                               [](const byte_write& b, u32 address) { return b.address < address; });
    for (u32 i = 0; i < 4; i++, ++it) {
        if (it == writes.end() || it->address != word + i ||
            it->after != static_cast<u8>(entry_lr >> (8u * (3u - i))))
            return false;
    }
    return true;
}

// True if the bytes of the LR save word that only the original wrote are left out (rule above).
inline bool lr_word_masked(const lr_save_rule& rule, const std::vector<byte_write>& original_writes, u32 entry_r1) {
    return rule.has_call_sites && holds_entry_lr(original_writes, entry_r1, rule.entry_lr);
}

// Differences between the original's outputs (registers `original`, writes `original_writes`) and the decompiled
// version's, for a function whose result is of kind `kind`, entered with r1 = `entry_r1`, `dead_stack` bytes under
// it not compared, `lr` its LR save word rule (default: a leaf, the word is compared). Appends to `out`.
inline void compare(const reg_state& original, const reg_state& decompiled, u8 kind, u32 entry_r1,
                    const std::vector<byte_write>& original_writes, const std::vector<byte_write>& decompiled_writes,
                    std::vector<difference>& out, u32 dead_stack = default_dead_stack, lr_save_rule lr = {}) {
    const bool mask_lr = lr_word_masked(lr, original_writes, entry_r1);
    char name[16];
    auto gpr = [&](unsigned i) {
        if (original.gpr[i] != decompiled.gpr[i]) {
            std::snprintf(name, sizeof(name), "r%u", i);
            detail::push(out, name, 0, original.gpr[i], decompiled.gpr[i]);
        }
    };
    auto fpr = [&](unsigned i, bool with_ps1) {
        if (original.fpr[i] != decompiled.fpr[i]) {
            std::snprintf(name, sizeof(name), "f%u", i);
            detail::push(out, name, 0, original.fpr[i], decompiled.fpr[i]);
        }
        if (with_ps1 && original.ps1[i] != decompiled.ps1[i]) {
            std::snprintf(name, sizeof(name), "f%u.ps1", i);
            detail::push(out, name, 0, original.ps1[i], decompiled.ps1[i]);
        }
    };
    switch (kind) {
    case result_word:
    case result_memory:
        gpr(3);
        break;
    case result_pair:
        gpr(3);
        gpr(4);
        break;
    case result_f32:
        fpr(1, true);
        break;
    case result_f64:
        fpr(1, false);
        break;
    default:
        break;
    }
    gpr(1);
    gpr(2);
    for (unsigned i = 13; i < 32; i++)
        gpr(i);
    for (unsigned i = 14; i < 32; i++)
        fpr(i, true);
    if ((original.cr & preserved_cr_mask) != (decompiled.cr & preserved_cr_mask))
        detail::push(out, "cr2-cr4", 0, original.cr & preserved_cr_mask, decompiled.cr & preserved_cr_mask);
    // Memory: merge of the two sorted write sets.
    std::size_t i = 0, j = 0;
    const auto& a = original_writes;
    const auto& b = decompiled_writes;
    while (i < a.size() || j < b.size()) {
        if (j == b.size() || (i < a.size() && a[i].address < b[j].address)) {
            if (!detail::in_dead_stack(a[i].address, entry_r1, dead_stack) &&
                !(mask_lr && detail::in_lr_word(a[i].address, entry_r1)))
                detail::push(out, "mem", a[i].address, a[i].after, not_written);
            i++;
        } else if (i == a.size() || b[j].address < a[i].address) {
            if (!detail::in_dead_stack(b[j].address, entry_r1, dead_stack))
                detail::push(out, "mem", b[j].address, not_written, b[j].after);
            j++;
        } else {
            if (a[i].after != b[j].after && !detail::in_dead_stack(a[i].address, entry_r1, dead_stack))
                detail::push(out, "mem", a[i].address, a[i].after, b[j].after);
            i++;
            j++;
        }
    }
}

// Readable form of one difference ("r3: original 00000001, decompiled 00000000").
inline void describe(const difference& d, char* text, std::size_t size) {
    // Calls of a non-leaf function (gc_oracle.cpp replay_call): "callN" (target), "callN.rM" / "callN.fM"
    // (argument), "callN+" (a call the original did not make), "callmemN" (a byte written before call N),
    // "calls-missing" (calls the decompiled version did not make: original = count, decompiled = calls made).
    if (d.what[0] == 'c' && d.what[1] == 'a') {
        if (d.what[4] == 'm') {
            char o[8], c[8];
            std::snprintf(o, sizeof(o), d.original == not_written ? "--" : "%02X", static_cast<unsigned>(d.original));
            std::snprintf(c, sizeof(c), d.decompiled == not_written ? "--" : "%02X",
                          static_cast<unsigned>(d.decompiled));
            std::snprintf(text, size, "%s: byte %08X before the call: original %s, decompiled %s (-- = not written)",
                          d.what, static_cast<unsigned>(d.address), o, c);
        } else if (d.what[4] == 's') {
            std::snprintf(text, size, "calls: the original made %llu, the decompiled version %llu (next target %08X)",
                          static_cast<unsigned long long>(d.original), static_cast<unsigned long long>(d.decompiled),
                          static_cast<unsigned>(d.address));
        } else if (std::strchr(d.what, '+')) {
            std::snprintf(text, size, "%s: call to %08X the original did not make", d.what,
                          static_cast<unsigned>(d.address));
        } else if (std::strchr(d.what, '.')) {
            std::snprintf(text, size, "%s (call to %08X) argument: original %08llX, decompiled %08llX", d.what,
                          static_cast<unsigned>(d.address), static_cast<unsigned long long>(d.original),
                          static_cast<unsigned long long>(d.decompiled));
        } else {
            std::snprintf(text, size, "%s target: original %08llX, decompiled %08llX", d.what,
                          static_cast<unsigned long long>(d.original), static_cast<unsigned long long>(d.decompiled));
        }
        return;
    }
    if (d.what[0] == 'm') {
        char o[8], c[8];
        std::snprintf(o, sizeof(o), d.original == not_written ? "--" : "%02X", static_cast<unsigned>(d.original));
        std::snprintf(c, sizeof(c), d.decompiled == not_written ? "--" : "%02X", static_cast<unsigned>(d.decompiled));
        std::snprintf(text, size, "byte %08X: original %s, decompiled %s (-- = not written)",
                      static_cast<unsigned>(d.address), o, c);
    } else if (d.what[0] == 'u') {
        std::snprintf(text, size, "byte %08X: stored by the decompiled version without the write journal",
                      static_cast<unsigned>(d.address));
    } else if (d.what[0] == 'f') {
        std::snprintf(text, size, "%s bits: original %016llX, decompiled %016llX", d.what,
                      static_cast<unsigned long long>(d.original), static_cast<unsigned long long>(d.decompiled));
    } else {
        std::snprintf(text, size, "%s: original %08llX, decompiled %08llX", d.what,
                      static_cast<unsigned long long>(d.original), static_cast<unsigned long long>(d.decompiled));
    }
}

// FNV-1a 64 of a byte range (fingerprint of a starting state).
inline u64 fnv1a(u64 hash, const void* data, std::size_t size) noexcept {
    const auto* p = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < size; i++) {
        hash ^= p[i];
        hash *= 0x100000001B3ull;
    }
    return hash;
}
inline constexpr u64 fnv_offset = 0xCBF29CE484222325ull;

} // namespace gc::oracle

#endif // GC_ORACLE_COMPARE_H
