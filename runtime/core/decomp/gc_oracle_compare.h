// gc_oracle_compare.h: what the decompilation oracle compares between a recompiled original and its decompiled
// version, shared by the in-game oracle (gc_oracle.cpp) and the offline replay of captured cases
// (oracle_replay.cpp). Generic: no game here, no CPU dependency (plain values only).
//
// Rules (stage document, notes/decomp.md D1.3):
//   * result registers, by result kind: r3 (word), r3:r4 (64-bit), f1 as bits (ps0 and ps1 for f32, ps0 for f64). A
//     structure is returned in memory, compared with the other bytes; r3, which held its hidden pointer at the entry,
//     is then an ordinary volatile register: compilers reuse it before the return (CodeWarrior copies the last words
//     through it), so it is not compared. This is only sound if no caller reads r3 after such a call: a game checks
//     it in its own code;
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
#include <cstddef>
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

// What a callee left in the second half (ps1) of f14..f31. The EABI preserves these registers as doubles: a library
// function written in assembly may use them as pairs and give them back with lfd, which restores ps0 alone (the SDK's
// PSMTXConcat does it to f14, f15 and f31). The original then goes on with the callee's ps1, and so does the decompiled
// version in production, which makes the same call: the replay of the callee gives it too. A register whose ps0 changed
// as well was not preserved at all: left as it is, and the final comparison shows it.
inline void replay_preserved_ps1(const reg_state& before, const reg_state& after, u64 (&ps1)[32]) noexcept {
    for (unsigned r = 14; r <= 31; r++)
        if (after.fpr[r] == before.fpr[r] && after.ps1[r] != before.ps1[r])
            ps1[r] = after.ps1[r];
}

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

    // One of the stores was to this byte.
    bool holds(u32 address) const noexcept {
        return std::any_of(bytes_.begin(), bytes_.end(), [&](const byte_write& b) { return b.address == address; });
    }

private:
    std::vector<byte_write> bytes_;
};

// The bytes a run wrote so far, each once, sorted, with their current values: what finish() gives on a copy of the
// whole journal, without sorting it again at every call of the compared function (a function that makes 10,000 calls
// spent a minute there). Only the stores journaled since the last update are sorted in. Every byte already known is
// still read again: it may have changed without the journal (a native replacement that stores through the host).
// shortcut: one read per known byte and per call; many calls AND megabytes written would need more.
class live_writes {
public:
    // Takes in what `journal` (write_set::bytes() before its finish(), only added to between two updates) gained, but
    // the addresses `skip` tells. Returns the bytes that are new or whose value changed, sorted.
    template <class Skip, class ReadByte>
    std::vector<byte_write> update(const std::vector<byte_write>& journal, Skip skip, ReadByte read_byte) {
        write_set added;
        for (; journaled_ < journal.size(); journaled_++)
            if (const byte_write& b = journal[journaled_]; !skip(b.address) && !find(b.address))
                added.add(b.address, 1, b.before);
        std::vector<byte_write> changed;
        for (byte_write& b : bytes_)
            if (const u8 now = read_byte(b.address); now != b.after) {
                b.after = now;
                changed.push_back(b);
            }
        added.finish(read_byte);
        insert(bytes_, added.bytes());
        insert(changed, added.bytes());
        return changed;
    }
    // Follows another object: `changed` is what its update() returned.
    void apply(const std::vector<byte_write>& changed) {
        std::vector<byte_write> added;
        for (const byte_write& b : changed)
            if (byte_write* known = find(b.address))
                known->after = b.after;
            else
                added.push_back(b);
        insert(bytes_, added);
    }
    const std::vector<byte_write>& bytes() const noexcept { return bytes_; }
    void clear() noexcept {
        bytes_.clear();
        journaled_ = 0;
    }

private:
    static bool before(const byte_write& a, const byte_write& b) noexcept { return a.address < b.address; }
    byte_write* find(u32 address) noexcept {
        const auto it = std::lower_bound(bytes_.begin(), bytes_.end(), byte_write{address, 0, 0}, before);
        return it != bytes_.end() && it->address == address ? &*it : nullptr;
    }
    static void insert(std::vector<byte_write>& into, const std::vector<byte_write>& sorted) {
        if (sorted.empty())
            return;
        const auto old_size = static_cast<std::ptrdiff_t>(into.size());
        into.insert(into.end(), sorted.begin(), sorted.end());
        std::inplace_merge(into.begin(), into.begin() + old_size, into.end(), before);
    }
    std::vector<byte_write> bytes_;
    std::size_t journaled_ = 0; // entries of the journal taken in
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

// A call the original makes while the running thread does not have the FPU (MSR[FP] = 0): it has run no floating-point
// instruction since it lost it, so the values its callee will find in f1..f8 are not in the registers but in the
// thread's context, where the callee's first floating-point instruction takes them (hle/native_os.c fpu_unavailable:
// OSSwitchFPUContext, __OSSaveFPUContext, __OSLoadFPUContext). The gateway of the decompiled version has made that
// switch already, for a floating-point argument (gc_abi.h claim_fpu_if_off): its stores are ahead of the original's.
struct fpu_switch {
    static constexpr u32 current_context = 0x800000D4u, fpu_owner = 0x800000D8u; // low memory of the OS
    u32 context = 0; // the context that will be loaded; 0: none, the registers in place are the ones the callee finds
    u32 owner = 0;   // the context the registers in place belong to, saved first; 0: none
    static constexpr u32 fpr(u32 context, unsigned r) noexcept { return context + 0x90u + 8u * r; }
    // The byte is one the switch stores: the owner word, the registers the exception saves in the context, and what
    // __OSSaveFPUContext writes into the owner's (FPRs and FPSCR, state, paired singles).
    bool stores(u32 address) const noexcept {
        const auto in = [&](u32 from, u32 size) { return address - from < size; };
        return in(fpu_owner, 4) || in(context + 0x0Cu, 12) || in(context + 0x80u, 16) || in(context + 0x198u, 8) ||
               (owner && (in(owner + 0x90u, 0x108) || in(owner + 0x1A2u, 2) || in(owner + 0x1C8u, 0x100)));
    }
};
// The switch still to come at a call made with `fpu_on` = MSR[FP]. None if the thread is still the owner, or if its
// context holds no floating-point registers (state bit 0): __OSLoadFPUContext then loads nothing.
template <class ReadWord> inline fpu_switch pending_fpu_switch(bool fpu_on, ReadWord read_word) {
    if (fpu_on)
        return {};
    const u32 context = read_word(fpu_switch::current_context), owner = read_word(fpu_switch::fpu_owner);
    if (!context || context == owner || !(read_word(context + 0x1A0u) & 1u))
        return {};
    return {canonical_address(context), owner ? canonical_address(owner) : 0u};
}

// Arguments in a guest frame (gc_abi.h guest_frame). The original passes an aggregate by value, or a local whose
// address a callee gets, as a pointer into its own frame; the decompiled version as a pointer to a slot of a guest
// frame. The two addresses differ by construction, so such an argument is compared by the bytes it points to, over the
// whole slot. A pointer past the first byte of a slot (an element of an array, a field) counts as one to that object
// only if an argument gave its first byte before (the slot being still open), or gives it at this call (frame_pairs::given_inside). At each call of the original with such an argument ([r1 at the call, entry r1)), the original's frame is
// kept, with the bytes the original (or a callee before) wrote during this run marked `defined`: only those are
// compared (a local the callee only writes holds stack garbage on both sides), and of those not the ones the callee
// wrote before it read them (`first`): what they held says nothing to it, and both sides hold its value afterwards.
struct frame_pointee {
    u8 reg = 0;      // argument register (3..10), or a word on the stack (gc_oracle_stack.h)
    u32 address = 0; // canonical address in the original's frame
};
// What the callee of the original did first with a byte of the frame (gc_oracle.cpp "First access").
enum first_access : u8 {
    access_none,             // neither read nor written
    access_read,             // read
    access_written,          // written, and every load before that was seen
    access_written_unseen,   // written, after something that may have read it unseen
};
struct frame_snapshot {
    u32 start = 0; // canonical address of the first byte
    std::vector<u8> bytes;
    std::vector<u8> defined; // 1: written during the run before the call
    std::vector<u32> since;  // 1 + the calls completed before the last of these writes (empty: not known)
    std::vector<u8> first;   // first_access of the callee (empty: not known)
    bool written(u32 address, u32 size) const noexcept {
        for (u32 i = address - start; i < address - start + size; i++)
            if (!defined[i])
                return false;
        return true;
    }
    u8 byte(u32 address) const noexcept { return bytes[address - start]; }
    first_access access(u32 address) const noexcept {
        const u32 i = address - start;
        return i < first.size() ? static_cast<first_access>(first[i]) : access_none;
    }
    bool overwritten(u32 address, u32 size) const noexcept {
        for (u32 a = address; a < address + size; a++)
            if (access(a) != access_written)
                return false;
        return true;
    }
    bool read(u32 address, u32 size) const noexcept { // at least one byte, before any store of the callee to it
        for (u32 a = address; a < address + size; a++)
            if (access(a) == access_read)
                return true;
        return false;
    }
    // Nothing the object holds comes from the time of call `call` or before: each byte is undefined, written after
    // that call, or written first by this callee.
    bool renewed_since(u32 address, u32 size, u32 call) const noexcept {
        for (u32 a = address; a < address + size; a++)
            if (const u32 i = a - start;
                i >= since.size() || (defined[i] && since[i] < call + 2u && access(a) != access_written))
                return false;
        return true;
    }
};
// An object of the original's frame and the slot of the decompiled version that stands for it (canonical addresses);
// `frame` tells one open guest frame from another at the same address (gc_abi.h guest_frame::slot_containing).
struct pointee_pair {
    u32 original = 0, decompiled = 0, size = 0;
    u64 frame = 0;
    bool argument = false; // given to a callee in an argument register: compared by content over the whole slot
    mutable u32 used = 0;  // last call that looked something up in the object (frame_pairs::containing)
    u32 reached = 0;       // 1 + the last call whose callee is given the object, or a way to it (frame_pairs::reach)
};
// The objects paired so far in the compared call. A pair holds as long as its slot is open: a local in guest memory
// (gcsrc.h GC_GUEST_LOCAL, GC_VA_LIST) until the end of its scope, a slot opened for one call during that call.
class frame_pairs {
public:
    // What the comparison of the call accepts with less than a comparison by value (information for the report):
    u64 pointer_words = 0; // words of an argument's object compared as pointers (compare_pointee)
    u64 by_pointer = 0;    // objects paired by a pointer to them and never an argument while paired: neither their
                           // contents nor the offset of that first pointer are checked
    u64 inside = 0;        // arguments that point inside an object, past its first byte (given_inside)
    u32 call = 0;          // the call being compared (its number), for pointee_pair::used
    void clear() noexcept { *this = {}; }
    // Keeps the pairs for which `open(pair)` is true.
    template <class Open> void keep(Open open) {
        std::erase_if(pairs_, [&](const pointee_pair& p) { return !open(p); });
    }
    // False if `p` contradicts any of the pairs already known: one side the same object, the other not (nothing changes
    // then). One exception, with the frame `s` at the call: the original's compiler gives one place of its frame to two
    // locals that are never alive together, where the decompiled version has two slots open. The old pair ends and `p`
    // takes its place if only the original's side is shared and nothing the object holds dates from the last call that
    // used the old pair or before (frame_snapshot::renewed_since). The contents are compared as for any other object. A
    // pair the callee of this call has a way to is never replaced: it uses both objects at once.
    bool add(const pointee_pair& p, const frame_snapshot* s = nullptr) {
        auto original = [&](const pointee_pair& k) {
            return p.original < k.original + k.size && k.original < p.original + p.size;
        };
        auto decompiled = [&](const pointee_pair& k) {
            return p.decompiled < k.decompiled + k.size && k.decompiled < p.decompiled + p.size;
        };
        auto contradicts = [&](const pointee_pair& k) {
            return (original(k) || decompiled(k)) && p.decompiled - p.original != k.decompiled - k.original;
        };
        for (const pointee_pair& k : pairs_)
            if (contradicts(k) && (decompiled(k) || !s || k.reached == call + 1u ||
                                   !s->renewed_since(p.original, p.size, k.used)))
                return false;
        std::erase_if(pairs_, contradicts);
        for (pointee_pair& k : pairs_) {
            if (!original(k) && !decompiled(k))
                continue;
            k.used = call;
            if (p.argument) {
                by_pointer -= !k.argument;
                k.argument = true;
                k.reached = call + 1u;
            }
            return true;
        }
        by_pointer += !p.argument;
        pairs_.push_back(p);
        pairs_.back().used = call;
        pairs_.back().reached = p.argument ? call + 1u : 0u;
        return true;
    }
    // The object of an argument that points inside it, past its first byte (canonical addresses on each side), or nullptr:
    // the pair already known, by an argument that gave the object's first byte, if the two pointers are at the same place
    // of it. The offset is never taken at its word: with no such pair, or another offset, the two addresses are the
    // difference. An integer of the original equal to such an address is taken for a pointer, as in compare_pointee: a
    // decompiled version that passes exactly its translation is accepted. A pair holds as long as its slot is open, even
    // if the original has given the place to another local since: the contents, compared as for any argument, tell then.
    // `low`: the lowest address of the frame at this call (frame_snapshot::start), under which nothing is kept. Counts
    // the argument (`inside`), and marks the object as given to the callee of this call.
    const pointee_pair* given_inside(u32 original, u32 decompiled, u32 low) {
        for (pointee_pair& k : pairs_)
            if (k.argument && k.original >= low && holds(k, original) &&
                original - k.original == decompiled - k.decompiled) {
                inside++;
                k.used = call;
                k.reached = call + 1u;
                return &k;
            }
        return nullptr;
    }
    // Pairs the target of a pointer found in a paired object (`original`, `decompiled`: the word on each side) with the
    // slot the decompiled word points into, if both point into a frame. `*known`: false if they do not. Returns false
    // if that contradicts a known pair.
    template <class SlotOf>
    bool add_target(u32 original, u32 decompiled, u32 low, u32 high, SlotOf slot_of, bool* known,
                    const frame_snapshot* s = nullptr) {
        pointee_pair slot;
        *known = original >= low && original < high && (decompiled & 0xC0000000u) == 0x80000000u &&
                 slot_of(decompiled, slot);
        if (!*known)
            return true;
        const u32 offset = decompiled - slot.decompiled;
        slot.original = original - offset;
        return original - low >= offset && high - slot.original >= slot.size && add(slot, s);
    }
    // The pair whose original object holds the `size` bytes at `address` (used by the call being compared, then), or
    // nullptr.
    const pointee_pair* containing(u32 address, u32 size) const noexcept {
        for (const pointee_pair& p : pairs_)
            if (address - p.original < p.size && p.size - (address - p.original) >= size) {
                p.used = call;
                return &p;
            }
        return nullptr;
    }
    // Marks as reached every object the callee of the call being compared has a way to: the arguments, then what the
    // pointers held in a reached object lead to, if the callee was seen to read them (`s`: the frame at the call). The
    // decompiled version's word has to point to the same place of the object's slot; if not, the target is paired anew.
    // A pointer the callee did not read proves nothing: it may be left from an object that is gone.
    template <class SlotOf, class ReadByte>
    void reach(const frame_snapshot& s, u32 call_r1, u32 entry_r1, SlotOf slot_of, ReadByte read_byte) {
        const u32 low = canonical_address(call_r1), high = canonical_address(entry_r1);
        for (bool more = true; more;) {
            more = false;
            for (std::size_t i = 0; i < pairs_.size(); i++) {
                const pointee_pair from = pairs_[i]; // a copy: a target may be added
                if (from.reached != call + 1u || from.original < s.start)
                    continue;
                for (u32 a = (from.original + 3u) & ~3u; a + 4u <= from.original + from.size; a += 4) {
                    if (!s.written(a, 4) || !s.read(a, 4))
                        continue;
                    u32 original = 0, decompiled = 0;
                    for (u32 k = 0; k < 4; k++) {
                        original = (original << 8) | s.byte(a + k);
                        decompiled = (decompiled << 8) | read_byte(from.decompiled + (a - from.original) + k);
                    }
                    bool known = false;
                    auto agrees = [&](const pointee_pair& p) {
                        return holds(p, original) && p.decompiled + (original - p.original) == decompiled;
                    };
                    if (std::none_of(pairs_.begin(), pairs_.end(), agrees))
                        add_target(original, decompiled, low, high, slot_of, &known, &s);
                    for (pointee_pair& to : pairs_)
                        if (to.reached != call + 1u && agrees(to)) {
                            to.reached = call + 1u;
                            more = true;
                        }
                }
            }
        }
    }
    // The byte is in an object the callee of the call being compared has a way to. An older pair says nothing: the
    // original may have had that object in the same place as the end of the array it passes now.
    bool reached(u32 address) const noexcept {
        return std::any_of(pairs_.begin(), pairs_.end(),
                           [&](const pointee_pair& p) { return p.reached == call + 1u && holds(p, address); });
    }
    // A pointer into a paired object of the original's frame: the same place in the decompiled version's slot. False
    // if `value` points into none, or is not a cached-memory address (0x8xxxxxxx, as a stack pointer; a float such as
    // 3.6f = 0x4066F889 would otherwise canonicalize into the frame, as seen on a real case).
    bool translate(u32 value, u32* to) const noexcept {
        const pointee_pair* p = (value & 0xC0000000u) == 0x80000000u ? containing(value, 1) : nullptr;
        if (p)
            *to = p->decompiled + (value - p->original);
        return p != nullptr;
    }

private:
    static bool holds(const pointee_pair& p, u32 address) noexcept { return address - p.original < p.size; }
    std::vector<pointee_pair> pairs_;
};
// The first difference between an object of the original's frame and its slot: a byte, or a whole word that points
// into the original's frame.
struct pointee_difference {
    u32 address = 0; // in the original's frame; 0: no difference
    u32 original = 0, decompiled = 0;
};
// Compares by content the object `p` (its original side in `s`) with its slot, read by `read_byte`. Pointers between
// frame objects differ by construction, like the object's own address: a word the original wrote whole and that points
// into its frame ([call r1, entry r1)) is compared so:
//   * into a paired object: the decompiled word must be exactly its translation;
//   * into an object not seen yet, while the decompiled word points into a slot (`slot_of(address, slot)` gives the
//     slot of an open guest frame that holds it): the two are paired (a va_list record holds the address of its
//     register save area, gcsrc.h GC_VA_LIST), a difference if that contradicts a known pair;
//   * otherwise by value, as any other word.
// Nothing tells a pointer from an integer (or a float) of the same value: a word equal to an address of a paired object
// is taken for a pointer. That reports a difference that is not one when the decompiled version rightly holds the same
// integer. It also MISSES a difference in these cases:
//   * the original holds an integer X equal to an address of a paired object, and the decompiled version wrongly holds
//     exactly the translation of X instead of X;
//   * the first pointer to an object not seen yet is taken at its word: a wrong offset into the right slot, a pointer to
//     the wrong slot, or an integer that happens to point into a slot is accepted as long as no other pair contradicts
//     it;
//   * the contents of an object only pointed to are not compared at this call (never, if it is never an argument).
// `pairs` counts the words and the objects concerned (frame_pairs), for the report.
template <class SlotOf, class ReadByte>
inline pointee_difference compare_pointee(const frame_snapshot& s, const pointee_pair& p, u32 call_r1, u32 entry_r1,
                                          SlotOf slot_of, ReadByte read_byte, frame_pairs& pairs) {
    const u32 low = canonical_address(call_r1), high = canonical_address(entry_r1);
    pointee_difference first;
    auto differs = [&](u32 address, u32 original, u32 decompiled) {
        if (!first.address)
            first = pointee_difference{address, original, decompiled};
    };
    for (u32 i = 0; i < p.size;) {
        const u32 a = p.original + i;
        if (s.overwritten(a, 1) && (a % 4u != 0 || i + 4u > p.size || s.overwritten(a, 4))) {
            i++; // the callee wrote it before reading it
            continue;
        }
        if (a % 4u == 0 && i + 4u <= p.size && s.written(a, 4)) {
            u32 original = 0, decompiled = 0, expected = 0;
            for (u32 k = 0; k < 4; k++) {
                original = (original << 8) | s.byte(a + k);
                decompiled = (decompiled << 8) | read_byte(p.decompiled + i + k);
            }
            if (pairs.translate(original, &expected)) {
                pairs.pointer_words++;
                if (decompiled != expected)
                    differs(a, original, decompiled);
                i += 4;
                continue;
            }
            bool known = false;
            const bool agrees = pairs.add_target(original, decompiled, low, high, slot_of, &known);
            if (known) {
                pairs.pointer_words++;
                if (!agrees)
                    differs(a, original, decompiled);
                i += 4;
                continue;
            }
        }
        if (s.written(a, 1) && s.byte(a) != read_byte(p.decompiled + i) && !s.overwritten(a, 1))
            differs(a, s.byte(a), read_byte(p.decompiled + i));
        i++;
    }
    return first;
}
// The first byte of the original's frame that its callee used outside every object the decompiled version gives it at
// this call (frame_pairs::reached): a local smaller than the original's, or none at all. `address` 0: none. Used:
// written (the store would be dropped by the replay and the decompiled version would never miss it), or read before it
// was written while it held something the original had put there. Left out: the two words at the call's r1 (back chain,
// and the word where the callee saves its return address), and any byte the callee left alone (a local too small then
// changes nothing in this run). The words the callee reads as its stack arguments are left out too, by the `call_r1`
// given (compared by gc_oracle_stack.h). Not seen: an array the decompiled version splits into locals that are all
// given to the callee, or takes for two locals in one place (two pointers the callee reads); what a native replacement
// reads, or writes without the journal; what a callee reads through an address the original itself stored outside its
// frame, when no call was given one before. Reported though right: a local the callee reaches by a pointer kept
// outside the frame, or copied by a native replacement.
struct frame_overrun {
    u32 address = 0;
    u8 value = 0; // what the callee wrote or read there
};
inline frame_overrun find_overrun(const frame_snapshot& s, const std::vector<byte_write>& callee_writes, u32 call_r1,
                                  u32 entry_r1, const frame_pairs& pairs) {
    const u32 low = canonical_address(call_r1) + 8u, high = canonical_address(entry_r1);
    frame_overrun out;
    for (const byte_write& b : callee_writes)
        if (b.address >= low && b.address < high && !pairs.reached(b.address)) {
            out = frame_overrun{b.address, b.after};
            break;
        }
    for (u32 a = low; a < high && (!out.address || a < out.address); a++)
        if (s.access(a) == access_read && s.written(a, 1) && !pairs.reached(a))
            return frame_overrun{a, s.byte(a)};
    return out;
}
// Where the replay of a callee's store of the byte at `address` goes: `*to` (moved into a slot, or as is) and true,
// or false (dropped: the original's dead stack while the decompiled version has a frame open, where it would land on
// the decompiled version's frame).
inline bool replay_target(u32 address, const frame_pairs& pairs, bool frame_open, u32 entry_r1, u32 dead_stack,
                          u32* to) noexcept {
    if (const pointee_pair* p = pairs.containing(address, 1)) {
        *to = p->decompiled + (address - p->original);
        return true;
    }
    if (frame_open && detail::in_dead_stack(address, entry_r1, dead_stack))
        return false;
    *to = address;
    return true;
}
// Replays a callee's stores (sorted, final values) for the decompiled version, byte by byte through `store(address,
// value)`: each where replay_target says, and a whole word stored into a paired object translated if it points into
// one. A word stored anywhere else keeps its value: the final comparison of memory is by value.
template <class Store>
inline void replay_stores(const std::vector<byte_write>& writes, const frame_pairs& pairs, bool frame_open,
                          u32 entry_r1, u32 dead_stack, Store store) {
    for (std::size_t i = 0; i < writes.size(); i++) {
        const u32 a = writes[i].address;
        u32 to = 0, moved = 0;
        if (!replay_target(a, pairs, frame_open, entry_r1, dead_stack, &to))
            continue;
        if (a % 4u == 0 && i + 3 < writes.size() && writes[i + 3].address == a + 3u && pairs.containing(a, 4) &&
            pairs.translate((u32{writes[i].after} << 24) | (u32{writes[i + 1].after} << 16) |
                                (u32{writes[i + 2].after} << 8) | writes[i + 3].after,
                            &moved)) {
            for (u32 k = 0; k < 4; k++)
                store(to + k, static_cast<u8>(moved >> (8u * (3u - k))));
            i += 3;
            continue;
        }
        store(to, writes[i].after);
    }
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
    default: // result_none; result_memory (the structure is among the bytes, r3 is not a result: rules above)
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
    // "callN.sM" for the argument at M(r1), "callN.sM-" if the call does not give it (gc_oracle_stack.h),
    // "callN.rM>" (find_overrun: past the object that argument rM points to; "callN>": below all of them),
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
        } else if (std::strchr(d.what, '>')) {
            std::snprintf(text, size, "%s: byte %08X, which the callee used (%02X), is in no object of the decompiled "
                                      "version: a local smaller than the original's", d.what,
                          static_cast<unsigned>(d.address), static_cast<unsigned>(d.original));
        } else if (std::strchr(d.what, '-')) {
            std::snprintf(text, size, "%s (call to %08X): the callee reads this word on the stack (%08llX), the "
                                      "decompiled version's call does not give it", d.what,
                          static_cast<unsigned>(d.address), static_cast<unsigned long long>(d.original));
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
