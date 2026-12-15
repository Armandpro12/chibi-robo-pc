// Clang companion of bytecode.c (HSD byte code interpreter): binds the unit's texts and the functions it calls to
// guest memory and guest code, compiles bytecode.c inside a namespace, then exports its function to the gateway
// (option A, decisions.md 2026-12-13; same pattern as aobj_exports.cpp). Never compiled by the original compiler.
//
// shortcut: hsd_byte_code_eval stays disabled (functions.tsv): no reference scenario runs it, and its source has no
// branch markers (gc_path.h), so a production build would refuse it; write them and a synthetic case set before
// enabling it (an oracle build with --decomp-enable compiles and exports it with a mean cost).
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <bit>
#include <cstddef>
#include <cstdint>

namespace hsd_bytecode {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the source's single-precision operations and its
// double products and roundings are computed as the console does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

// divw as the console's code gives it through DolRecomp (emitter.c, PPC_OP_DIVW): a zero divisor, or the smallest word
// divided by -1, gives -1 for a negative dividend and 0 otherwise; the PC would trap. The remainder is the dividend
// minus quotient times divisor, wrapping (divw, mullw, subf in the original).
static s32 bytecode_divw(s32 dividend, s32 divisor)
{
    if (divisor == 0 || (dividend == INT32_MIN && divisor == -1))
        return dividend < 0 ? -1 : 0;
    return dividend / divisor;
}
static s32 bytecode_remw(s32 dividend, s32 divisor)
{
    const u32 product = static_cast<u32>(bytecode_divw(dividend, divisor)) * static_cast<u32>(divisor);
    return static_cast<s32>(static_cast<u32>(dividend) - product);
}

// Texts the unit passes to the assertion, report and panic functions (GC_TEXT names of bytecode.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0xB, global_id::hsd_bytecode_file> bytecode_file{};
constexpr text<0x12, global_id::hsd_bytecode_assert_operand> bytecode_assert_operand{};
constexpr text<0x25, global_id::hsd_bytecode_no_stack> bytecode_no_stack{};
constexpr text<0x16, global_id::hsd_bytecode_not_implemented> bytecode_not_implemented{};
constexpr text<0x17, global_id::hsd_bytecode_unexpected_code> bytecode_unexpected_code{};
constexpr text<0xC, global_id::hsd_bytecode_assert_next> bytecode_assert_next{};
constexpr text<0x19, global_id::hsd_bytecode_unexpected_opcode> bytecode_unexpected_opcode{};
constexpr text<1, global_id::hsd_bytecode_empty_message> bytecode_empty_message{};
constexpr text<6, global_id::hsd_bytecode_assert_stack> bytecode_assert_stack{};

struct BCStack;

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define BYTECODE_GUEST(result, name, id)                                                                              \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
BYTECODE_GUEST(PTR(BCStack), HSD_SListAllocAndPrepend, global_id::hsd_slist_alloc_and_prepend)
BYTECODE_GUEST(PTR(BCStack), HSD_SListRemove, global_id::hsd_slist_remove)
BYTECODE_GUEST(f32, HSD_Randf, global_id::hsd_randf)
BYTECODE_GUEST(s32, HSD_Randi, global_id::hsd_randi)
BYTECODE_GUEST(f64, sin, global_id::msl_sin)
BYTECODE_GUEST(f64, cos, global_id::msl_cos)
BYTECODE_GUEST(f64, tan, global_id::msl_tan)
BYTECODE_GUEST(f64, asin, global_id::msl_asin)
BYTECODE_GUEST(f64, acos, global_id::msl_acos)
BYTECODE_GUEST(f64, atan, global_id::msl_atan)
BYTECODE_GUEST(f64, atan2, global_id::msl_atan2)
BYTECODE_GUEST(f64, log, global_id::msl_log)
BYTECODE_GUEST(f64, exp, global_id::msl_exp)
BYTECODE_GUEST(f64, fmod, global_id::msl_fmod)
BYTECODE_GUEST(f64, pow, global_id::msl_pow)
BYTECODE_GUEST(void, OSReport, global_id::os_report)
#undef BYTECODE_GUEST

// Assertions and panics stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
constexpr gc::guest_function<global_id::hsd_panic> hsd_panic{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}
template <class F, class M> [[noreturn]] static void HSD_Panic(const F& file, s32 line, const M& message) {
    gcsrc::call_guest_no_return(hsd_panic.address(), file, line, message);
}

#include "bytecode.c"

static_assert(sizeof(BCValue) == 4 && sizeof(BCStack) == 8 && offsetof(BCStack, value) == 4,
              "guest layout of a stack cell (an HSD_SList: next, then the data word)");

} // namespace hsd_bytecode

GC_DECOMP_EXPORT(hsd_byte_code_eval, hsd_bytecode::HSD_ByteCodeEval, gc::abi::flag_none);
