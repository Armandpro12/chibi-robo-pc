// Offline replay of the oracle's cases (runtime/core/decomp/oracle_replay.cpp; tools/decomp_oracle.py replay and
// mutate link this file next to it): the gateway pieces of gc_abi.cpp that decompiled code references and
// oracle_replay.cpp does not define, the guest frame of a guest call (gc_abi.h guest_frame) and claim_fpu_if_off.
// gc_abi.cpp itself cannot be linked into the replay: it needs the live runtime (DolRecomp's CPU state, the HLE
// table, the native OS) and defines its own versions of what oracle_replay.cpp replaces.
// shortcut: kept outside runtime/core/decomp, whose every file is an input of the oracle's proofs (a change there makes
// them all stale); move it into oracle_replay.cpp with the next change of that folder.
//
// Generic: no game here. Built with the replay's flags (GC_MEM_OBSERVER, without GC_DECOMP_ORACLE).
#include "decomp/gc_abi.h"

#include <cstring>
#include <exception>

namespace gc::abi {

namespace detail {

// A case records no MSR and the replay has none (oracle_replay.cpp: guest_msr = nullptr, so fpu_off() is false and no
// entry declines): every replayed call runs as with MSR[FP] = 1, where gc_abi.cpp's claim_fpu_if_off returns at its
// first test. Nothing to do, as there.
void claim_fpu_if_off() noexcept {}

namespace {
thread_local guest_frame* s_open_frame = nullptr;

// The replay's CPU state holds only the registers: the stack pointer through registers_of (oracle_replay.cpp).
u32& guest_r1() {
    return registers_of(current_cpu()).gpr[1];
}

void store_guest_word(u32 address, u32 value) {
    gc::store(*ptr_from_guest_address<gc::be<u32>>(address), value); // seen by the replay's observer
}
} // namespace

} // namespace detail

// The same frame as gc_abi.cpp (keep both in step): slots in the dead stack under the entry r1, which the comparison
// leaves out; r1 moved for the call and put back after it; non-const slots copied back to the host. The replay reaches
// a frame only on a path that calls guest code: a case with calls is skipped, and a call reached anyway (a mutant)
// is reported by run_guest and not run, so the frame's effects are those of the game around a callee that does
// nothing.
guest_frame::guest_frame() noexcept : exceptions_(std::uncaught_exceptions()) {}

u32 guest_frame::place(const void* host, u32 size, void* out) {
    for (u32 i = 0; i < count_; i++) {
        const slot& s = slots_[i];
        if (!s.host)
            continue; // a reserved slot (reserve) holds no host object
        const auto* a = static_cast<const unsigned char*>(host);
        const auto* b = static_cast<const unsigned char*>(s.host);
        if (a == b && size == s.size) {
            if (out)
                slots_[i].out = out;
            return s.address;
        }
        if (a < b + s.size && b < a + size)
            gc::detail::fault("gc_abi: two overlapping host objects given to one guest call", 0u, size);
    }
    if (count_ == max_slots || entered_)
        gc::detail::fault("gc_abi: guest frame full, or a slot placed after the frame was opened", 0u, size);
    if (count_ == 0) {
        entry_r1_ = detail::guest_r1();
        low_ = entry_r1_ & ~7u;
    }
    low_ = (low_ - size) & ~7u;
    slots_[count_++] = slot{host, out, low_, size};
    for (u32 i = 0; i < size; i += 4) {
        unsigned char b[4];
        std::memcpy(b, static_cast<const unsigned char*>(host) + i, 4);
        detail::store_guest_word(low_ + i, (u32{b[0]} << 24) | (u32{b[1]} << 16) | (u32{b[2]} << 8) | b[3]);
    }
    return low_;
}

u32 guest_frame::reserve(u32 size) {
    if (count_ == max_slots || entered_)
        gc::detail::fault("gc_abi: guest frame full, or a slot reserved after the frame was opened", 0u, size);
    if (count_ == 0) {
        entry_r1_ = detail::guest_r1();
        low_ = entry_r1_ & ~7u;
    }
    low_ = (low_ - size) & ~7u;
    slots_[count_++] = slot{nullptr, nullptr, low_, size};
    return low_;
}

u32 guest_frame::reserve_at(u32 size, u32 below_entry) {
    if (count_ != 0 || entered_ || below_entry < size || below_entry % 4 != 0)
        gc::detail::fault("gc_abi: a local placed as in the original's frame must be the frame's only slot, whole under "
                          "the entry r1",
                          below_entry, size);
    entry_r1_ = detail::guest_r1();
    low_ = entry_r1_ - below_entry;
    slots_[count_++] = slot{nullptr, nullptr, low_, size};
    return low_;
}

void guest_frame::enter() noexcept {
    if (count_ == 0)
        return;
    const u32 base = (low_ - 8u) & ~15u;
    detail::store_guest_word(base, entry_r1_);
    detail::guest_r1() = base;
    entered_ = true;
    outer_ = detail::s_open_frame;
    detail::s_open_frame = this;
}

guest_frame::~guest_frame() {
    if (!entered_)
        return;
    detail::guest_r1() = entry_r1_;
    detail::s_open_frame = outer_;
    if (std::uncaught_exceptions() != exceptions_)
        return;
    for (u32 i = 0; i < count_; i++) {
        const slot& s = slots_[i];
        if (!s.out)
            continue;
        for (u32 k = 0; k < s.size; k += 4) {
            u32 v;
            {
#if defined(GC_MEM_OBSERVER)
                const gc::detail::observer_call quiet;
#endif
                v = gc::load(*ptr_from_guest_address<gc::be<u32>>(s.address + k));
            }
            const unsigned char b[4] = {static_cast<unsigned char>(v >> 24), static_cast<unsigned char>(v >> 16),
                                        static_cast<unsigned char>(v >> 8), static_cast<unsigned char>(v)};
            std::memcpy(static_cast<unsigned char*>(s.out) + k, b, 4);
        }
    }
}

} // namespace gc::abi
