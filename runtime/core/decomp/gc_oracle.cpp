// Decompilation oracle (stage 2, D1.3): in-game differential comparison of each decompiled function with its
// recompiled original, on the real calls of a run and on hand-written synthetic cases. Built only into the oracle
// executable (CMake option GCRT_DECOMP_ORACLE, tools/build.py --oracle): this file and every call to it are absent
// otherwise. Generic: no game here (names, addresses, sizes and basic blocks come from the registration table that
// tools/build.py generates).
//
// One call of a decompiled function F (gc_abi.h entry<F>, recompiled -> decompiled):
//   1. R0 = guest registers at entry;
//   2. the recompiled original runs in a nested run of the chassis (gcrt_guest_call_prepared, the entry declines
//      its own address meanwhile), with DolRecomp's write journal attached (called before every RAM store of the
//      generated code, cpu.c mem_write*): W1 = bytes written, R1 = registers after it. Any block run outside
//      [F, F + size) during that run, or a nested call of another decompiled function, marks F "not a leaf". The
//      oracle build compiles a hook at the start of every basic block of F (tools/build.py): each one that runs is
//      recorded (block coverage of the original). A store outside RAM (hardware registers, write-gather pipe, locked
//      cache: everything cpu.c sends to external_write) makes F not comparable: it cannot be undone;
//   3. W1 is undone, R0 restored, the decompiled version runs with the gc_mem.h observer installed (W2 = bytes
//      written, L2 = bytes read), R2 = registers after it. If it calls guest code (run_guest), F is not comparable
//      as a leaf; the RAM writes of that guest code are journaled into W2 so that they are undone too;
//   4. comparison (gc_oracle_compare.h): result registers, registers the EABI preserves, bytes written (not the dead
//      stack under r1, GCRT_DECOMP_ORACLE_DEAD_STACK bytes, default 64 KiB; nor, for a function with call sites, the
//      original's store of its entry LR into the LR save word 4(r1), lr_save_rule); FPSCR is not compared (see
//      gc_oracle_compare.h). Then the side effects of the stores on the CPU layer: the lwarx reservation after each
//      version, and every byte the decompiled code stored must have been told to the write journal (the store hook
//      of gc_mem.h, installed by gc_abi.cpp), as every store of the original is;
//   5. W2 is undone, W1 and R1 put back: the game goes on with the ORIGINAL's results, the oracle changes nothing
//      in the game's behavior (it only runs both versions);
//   6. the starting state (argument registers and the bytes the decompiled version read) is fingerprinted; distinct
//      ones are counted and the first ones stored as replayable cases (oracle_replay.cpp, tools/decomp_oracle.py);
//      the distinct results of the original (r3, r3:r4 or the bits of f1) and the distinct sets of blocks run are
//      counted too. This is basic-block coverage (not edge or path coverage): which blocks ran, not which edges
//      between them nor which sequences of blocks.
// Functions that call others are compared with their calls recorded during the original and replayed to the
// decompiled version ("Calls" below: target, arguments and memory at each call compared). Not compared (they run as
// their original): a transfer out of the function the build did not hook, a store the journal does not see (dcbz,
// dcbz_l), a thread switch refused during the nested run of the original.
//
// Guest fibers (hle/gcrt_guest_fibers.h; mission F-D1, notes/decomp.md "Oracle et fibres"). The original's own blocks
// run masked (MSR[EE] = 0: a switch due there stays refused), its callees interruptible (see "Calls"): a thread switch
// due in a callee PARKS the thread with the comparison in progress on its host stack (run_guest_masked parkable), and
// other threads run before the callee returns. Their stores land in the same write journal as the callee's (one
// journal, no thread attribution) and at points the decompiled version cannot reproduce: "same effects" is then not
// defined. Such a real call ("parked_in_original") is counted apart, as fpu_reclaimed_in_original: the game goes on with
// the original's results (nothing undone), the decompiled version does not run, no case, block or cost is recorded
// from it (cost_unmeasured), and it counts in not_compared too (tools/decomp_oracle.py takes it out: neither a
// difference nor a compared call nor a missing one). While a comparison is parked, the other threads run in the state
// of a recorded callee (s_call_active): every decompiled function they enter runs as its original, nothing else is
// compared; the switches they refuse are not the compared function's (call_hook).
//
// Write journal: another part of the runtime may have attached its own journal (hle/native_os.c, idle detection of a
// looping OSYieldThread). The oracle's journal goes on calling it, so that it sees the original's stores as in a
// normal build; when that journal detaches or replaces itself during a run (the idle detection does so on its first
// store outside the thread's stack), the oracle stays attached and only remembers the change, applied when the run
// ends: W1 is always complete. GCRT_DECOMP_ORACLE_TEST_DETACHING_JOURNAL=1 (test only, refused by the promotion)
// attaches, when no other journal is there, a journal that detaches itself on its first store as the idle detection
// does, to exercise that case on every call; =2 also turns the oracle's re-attachment off, to show what it prevents.
// GCRT_DECOMP_ORACLE_TEST_NO_STORE_HOOK=1 (test only, refused by the promotion) removes the store hook of gc_mem.h
// (gc_abi.cpp): every function whose decompiled version stores must then show an "unjournaled" difference, and a
// "reservation" one when a synthetic case holds a reservation in the stored block.
//
// Synthetic cases (GCRT_DECOMP_ORACLE_SYNTHETIC=<folder of .txt files>, format below): starting states written by
// hand to reach branches the scenarios do not reach. At the first comparable call of F, each case of F is injected
// into a scratch area of the dead stack (under the caller's r1; [hypothesis] no live data there and nothing another
// thread reads during the call, notes/decomp.md D1.3), both versions run from it as above, and everything is put
// back afterwards (registers, scratch area, W1, W2): the game does not see them. For a synthetic case the dead stack
// that is not compared is only the saved part of the scratch area under the case's r1 (synthetic_dead_stack bytes,
// not the 64 KiB of a real call): a store anywhere else, even through a pointer argument that points a few KiB
// under S, is compared. They count apart from the real calls (synthetic_* in the summary) and are written as
// replayable cases with their label. A case of a function this executable does not register (a disabled row, not
// built) is checked for syntax and skipped: counted in the header (synthetic_skipped, synthetic_skipped_functions),
// and tools/decomp_oracle.py decides whether that name may be missing.
//
// FPU off: for a function whose original holds a floating-point instruction, the gateway declines its entry while
// MSR[FP] = 0 (gc_abi.h registration_uses_fpu) before reaching the oracle: the original runs as in the game, "FPU
// unavailable" exception included, and the call is counted as fpu_declined, neither compared nor not compared.
//   case <function> <label>     starts a case (one function, any label without spaces)
//   area <bytes>                size of the scratch area (default 0x100, at most 0x400), zero-filled first
//   rN = <value>                gpr N; fN = <hex bits> (fpr N), pN = <hex bits> (ps1 of fpr N)
//   mem <address> <1|2|4> <value>   big-endian store into the area before the run
//   reserve <value>             a lwarx reservation is valid at that address when both versions start
//   end
// <value> and <address>: hexadecimal, or S, S+<hex>, S-<hex> with S the start of the scratch area. r1 is set by the
// oracle (0x100 bytes under the area, so the area is above the stack pointer and compared). '#' starts a comment.
//
// Limits (notes/decomp.md D1.3): writes outside RAM are detected and refused, not compared; the observer of gc_mem.h
// does not see plain u8 struct fields (gc_mem.h refuses the byte pointers, not the fields): a decompiled write to
// such a field is neither compared nor undone.
//
// Environment: GCRT_DECOMP_ORACLE_OUT=<folder>: report file oracle-<version>-<pid>-<time>.jsonl there (header,
// cases, differences, one summary per function, end); without it, only the summary lines on stdout at exit
// ("ORACLE ..."). Every case and difference line is flushed when written, so that a run cut short keeps them (its
// missing summaries and end line tell tools/decomp_oracle.py it did not finish). GCRT_DECOMP_ORACLE_CASES=<n>: cases
// stored per function (default 64). GCRT_DECOMP_ORACLE_CHECK_WRITES=1: check of the oracle itself (s_check_writes).
// Every setting that changes what is compared or stored (dead stack, stored cases, cross-check, test mode of the
// journal, content of the synthetic cases) is written in the header, with a run identifier; tools/decomp_oracle.py
// refuses to promote results whose settings are not the defaults, and counts one run only once.
#include "decomp/gc_abi.h"
#include "decomp/gc_float.h"
#include "decomp/gc_oracle_branch.h"
#include "decomp/gc_oracle_compare.h"
#include "decomp/gc_oracle_stack.h"

// C headers without their own extern "C" (DolRecomp's cpu.h): the write journal is a C symbol.
extern "C" {
#include "cpu/gcrt_cpu.h"
#include "hle/gcrt_hle.h"
}
#define GC_ORACLE_LOADS_DECLARATIONS
#include "decomp/gc_oracle_loads.h"
#include "hle/gcrt_guest_fibers.h"
#include "hle/gcrt_native.h"
#include "hle/gcrt_native_modules.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <chrono>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <process.h>
#define GC_ORACLE_GETPID _getpid
#else
#include <unistd.h>
#define GC_ORACLE_GETPID getpid
#endif

namespace gc::abi::detail {

namespace {

using oracle::byte_write;
using oracle::difference;
using oracle::reg_state;

// leaf_yes: no call; leaf_calls: calls other functions, compared with its calls recorded and replayed (see "Calls"
// at the top); leaf_no: not comparable (a transfer out of the function the oracle did not record); leaf_unsupported:
// not comparable (a store the journal does not see, a store outside RAM, a refused thread switch).
enum leaf_state : u8 { leaf_unknown, leaf_yes, leaf_calls, leaf_no, leaf_unsupported };
bool comparable(leaf_state s) {
    return s == leaf_yes || s == leaf_calls;
}

struct synthetic_case {
    std::string label;
    u32 area = 0x100;
    struct reg_set {
        char kind; // 'r', 'f', 'p'
        unsigned index;
        bool relative;
        s64 value; // relative: offset from S
    };
    std::vector<reg_set> regs;
    struct mem_set {
        u32 offset; // from S
        u32 size;
        bool relative;
        s64 value;
    };
    std::vector<mem_set> mem;
    // `reserve <value>`: a lwarx reservation valid at that address when both versions start (default: none, as the
    // scenarios almost always call a function).
    bool reserve = false;
    bool reserve_relative = false;
    s64 reserve_value = 0;
    // `call [rN = <value>] [fN = <hex bits>] [pN = <hex bits>] ...`: the results of the next call the original makes
    // (the callee is never run in a synthetic case: the oracle simulates it); registers not listed keep the values
    // they had at the call. One line per call, in order.
    std::vector<std::vector<reg_set>> calls;
};

// One call the original of the function being compared made (see "Calls" at the top).
struct call_record {
    u32 site = 0, target = 0;
    bool tail = false;
    oracle::reg_state before{}, after{}; // registers at the call and after the callee
    bool reserve_valid_after = false;
    u32 reserve_addr_after = 0;
    // Bytes the function wrote before the call (current values), not the dead stack: those that are new or changed
    // since the call before (oracle::live_writes). all_written: all of them, GCRT_DECOMP_ORACLE_CHECK_WRITES only.
    std::vector<byte_write> written, all_written;
    std::vector<byte_write> callee_writes;  // bytes the callee wrote (value before, value after)
    // Argument registers that point into the original's own frame, and the bytes from the lowest one up to the entry
    // r1 ("Arguments in a guest frame", gc_oracle_compare.h).
    std::vector<oracle::frame_pointee> pointees;
    oracle::frame_snapshot frame;
    oracle::stack_arguments stack; // the words at 8(r1): arguments the callee gets on the stack (gc_oracle_stack.h)
    // Exclusive cycles of the original from its entry up to this call instruction included (issue #68): the cycles of
    // the run so far, less those of the calls before, plus those still pending in its block. Checked against the
    // prefix the gateway charges before the decompiled version's call (oracle_replay_call).
    u64 prefix = 0;
    // MSR[FP] changed during the callee: the OS's lazy FPU switch ran there and loaded (0 -> 1) or lent (1 -> 0) all
    // 32 floating-point registers, f14..f31 included (see the end of oracle_replay_call). msr_fp_after: MSR[FP] after.
    bool fpu_changed_hands = false;
    u32 msr_fp_after = 0;
    // Call made with the FPU off: `before` has f1..f8 from the thread's context (gc_oracle_compare.h fpu_switch).
    oracle::fpu_switch fpu;
};

struct function_state {
    u32 address = 0;
    u32 size = 0;
    const char* name = "?";
    leaf_state leaf = leaf_unknown;
    char leaf_reason[112] = "";
    u64 calls = 0;
    u64 compared = 0;
    u64 mismatches = 0;    // compared calls with at least one difference
    u64 not_compared = 0;  // calls run as the original only (not a leaf, unsupported, original did not return)
    // Entries the gateway declined because MSR[FP] = 0 (gc_abi.h registration_uses_fpu): the original ran in the game
    // as in a build without this function, "FPU unavailable" exception included. Neither compared nor "not compared":
    // nothing was asked of the decompiled version.
    u64 fpu_declined = 0;
    // Compared calls (real and synthetic) during which the decompiled version ran an fmadds under NI = 1 whose result
    // Dolphin's interpreter would flush to zero and DolRecomp's ppc_fma does not (gc_float.h): information only, the
    // reference of the comparison is the recompiled original.
    u64 fmadds_dolphin_divergent = 0;
    // Compared calls (real and synthetic): what was accepted in the original's frame with less than a comparison by value
    // (gc_oracle_compare.h frame_pairs): words compared as pointers, objects known only by a pointer to them,
    // arguments that point inside an object. Information only.
    u64 frame_pointer_words = 0, frame_objects_by_pointer = 0, frame_arguments_inside = 0;
    // Calls made to a callee whose stack arguments are not known: a word left out is not seen (gc_oracle_stack.h).
    u64 stack_words_unchecked = 0;
    u64 stored = 0;        // cases written
    u64 printed = 0;       // differences printed on stderr
    std::unordered_set<u64> fingerprints;     // distinct starting states
    std::unordered_set<u64> bad_fingerprints; // distinct starting states with a difference
    // Basic blocks (tools/build.py): starts of the reachable ones (blocks[0] = entry), and of the unreachable ones.
    std::vector<u32> blocks, dead_blocks;
    std::vector<u8> assert_block; // blocks[i] only leads to a function that never returns (tools/build.py)
    std::vector<u64> block_hits, dead_block_hits; // compared calls (real and synthetic) that ran each block
    std::vector<u64> synthetic_block_hits;        // synthetic cases that ran each block (assertion blocks: listed)
    std::vector<u32> call_sites;                  // instructions that call or leave the function (sorted)
    u64 recorded_calls = 0, max_calls = 0;        // calls recorded during compared runs of the original
    u64 refused_switches = 0;                     // thread switches refused during a nested run of the original
    // Real calls not compared because the original took "FPU unavailable" in its own code (anomaly A24): a callee
    // left MSR[FP] = 0 (an interrupt whose handler used the FPU, delivered during the callee); the original's next
    // floating-point instruction ran the OS's FPU switch, where the decompiled version claims the FPU at a guest
    // argument or result instead (gc_abi.h claim_fpu_if_off): the scratch words of the context differ by design. Only
    // that call is left out (counted in not_compared too); the function stays comparable.
    u64 fpu_reclaimed_in_original = 0;
    // Real calls not compared because the thread was parked during a callee of the original (guest fibers, see the
    // top): other threads ran and stored before the original returned. Counted in not_compared too.
    u64 parked_in_original = 0;
    std::vector<u8> call_blocks, call_dead;       // blocks run by the current call of the original
    std::unordered_set<u64> paths;                 // distinct sets of blocks run (not edges, not paths)
    std::set<std::pair<u64, u64>> results;         // distinct results of the original
    // Synthetic cases.
    std::vector<synthetic_case> synthetic;
    bool synthetic_done = false;
    u64 synthetic_compared = 0, synthetic_mismatches = 0, synthetic_not_compared = 0;
    // Compared synthetic cases that both versions ended at a call that does not return (see "Calls that do not
    // return"): counted in synthetic_compared too, reported apart (their registers are not compared).
    u64 synthetic_no_return = 0;
    // Runs of the original during which another journal detached or replaced itself (the oracle stayed attached),
    // and self-checks of the undo and redo of W1 that failed (must stay 0).
    u64 journal_reattached = 0, restore_errors = 0;
    // EXCLUSIVE guest cycles of the original in the game calls of this function (its runs by the oracle, synthetic
    // cases excluded): the cycles of the whole run minus those of its recorded calls (call_hook), which production
    // charges where they run (the chassis for a recompiled callee, the callee's own guest cost for a decompiled one).
    // Total, calls measured, least and most of one call. The guest cost of the decompiled version
    // (registration::guest_cost_256ths, decomp/guest_cost.tsv of the game) is their mean (tools/decomp_oracle.py
    // cost). cost_callee_cycles: the recorded calls' cycles taken out (inclusive = cost_cycles + cost_callee_cycles).
    // cost_unmeasured: game calls whose exclusive cost could not be measured (run as the original alone, not compared,
    // by a function with call sites: its calls were not recorded, so their cycles cannot be taken out).
    // cost_nested_*: runs of this function's original inside a recorded callee of another comparison (a real game
    // call too, kept apart: tools/decomp_oracle.py cost uses them only for a function without calls of its own);
    // measured only for a function without call sites (its run there is exclusive).
    u64 cost_cycles = 0, cost_calls = 0, cost_min = UINT64_MAX, cost_max = 0;
    u64 cost_callee_cycles = 0, cost_unmeasured = 0, cost_nested_calls = 0, cost_nested_cycles = 0;
    // Cost by path (gc_path.h): measured calls whose decompiled version walked its original's graph, and those whose
    // walk did not end on a return or whose cycles differ from the original's exclusive cycles (0 expected).
    u64 path_checked = 0, path_mismatches = 0;
    // The same check on the synthetic cases (run_synthetic): they force the paths the game's calls do not take.
    u64 synthetic_path_checked = 0, synthetic_path_mismatches = 0;
    // Calls before the end (issue #68, gc_path.h): calls of the decompiled version whose prefix the gateway knows
    // (its walk has a graph), and those whose prefix differs from the original's (call_record::prefix, 0 expected) or
    // that match no call site of the original's graph (prefix unknown, counted as a mismatch).
    u64 prefix_checked = 0, prefix_mismatches = 0;
};

const char* s_version = "?";
const char* s_sources_hash = "";
#if defined(GC_DECOMP_ORACLE_NEGATIVE)
constexpr bool negative_build = true; // wrong variants registered (tools/build.py --oracle-negative)
#else
constexpr bool negative_build = false;
#endif
std::vector<function_state> s_functions;
std::unordered_map<u32, std::pair<u32, u32>> s_probes; // block start -> (function index, block index | 0x80000000 dead)
std::FILE* s_out = nullptr;
std::string s_out_path;
std::string s_synthetic_dir;
unsigned s_synthetic_loaded = 0;
// FNV-1a 64 of the synthetic files loaded, in load order: name, 0, content with CRLF read as LF, 0 (the same as
// synthetic_content_hash of tools/decomp_oracle.py over the current files).
u64 s_synthetic_content = oracle::fnv_offset;
std::vector<std::string> s_synthetic_errors;
// Cases of a function this executable does not register (a disabled row of the game's table, not built): skipped and
// counted apart, by function. tools/decomp_oracle.py checks that every such name is a disabled row of the table (any
// other name, an enabled row that was not built or a misspelled one, refuses the promotion).
std::vector<std::pair<std::string, unsigned>> s_synthetic_skipped;
unsigned s_synthetic_skipped_count = 0;
u64 s_case_limit = 64;
u32 s_dead_stack = oracle::default_dead_stack;
// Synthetic cases: the case's r1 is 0x100 under S and the saved scratch area starts 0x400 under S, so the frame of
// the function may use 0x300 bytes under its r1; below that, every store is compared.
constexpr u32 synthetic_dead_stack = 0x300u;
unsigned s_test_detaching_journal = 0; // GCRT_DECOMP_ORACLE_TEST_DETACHING_JOURNAL (test only)
unsigned s_test_no_store_hook = 0;     // GCRT_DECOMP_ORACLE_TEST_NO_STORE_HOOK (test only)
// GCRT_DECOMP_ORACLE_TEST_FREE_ORIGINAL (test only): the guest clock (cycles, ticks, time base) is put back after
// everything the oracle runs for a game call, so the original's results are kept but its cycles are not charged, as in
// a production executable where the decompiled function replaces it at no guest cost.
unsigned s_test_free_original = 0;
// Walk of the original's path by the decompiled version of the last comparison (gc_path.h; compare_call), checked
// against the original's exclusive cycles by oracle_entry.
struct path_result {
    bool walked = false;
    bool complete = false;
    u64 cycles = 0;
    u32 steps = 0;
};
path_result s_path_last;
// GCRT_DECOMP_ORACLE_TEST_PATH_SKEW=<n> (test only): n cycles added to the cost of every walk before it is checked,
// so that every checked call and synthetic case must be reported as a mismatch of exactly n (counter-test of the
// path check).
u64 s_test_path_skew = 0;
const gc::abi::guest_cost_state s_no_cost{};
unsigned s_depth = 0;               // > 0 while a comparison runs
function_state* s_running = nullptr; // function being compared
bool s_in_original = false;          // the original of s_running is running (block hooks record)
bool s_initialized = false;

// Calls (see "Calls" at the top). Call instructions of the registered functions -> function index.
std::unordered_map<u32, u32> s_call_probes;
std::vector<call_record> s_calls;    // calls of the current run of the original
bool s_call_active = false;          // a recorded callee is running (nested run): hooks ignore what it does
// MSR[EE] the game has in the compared original (issue #65, option B). The original's own blocks run with MSR[EE] = 0
// (no interrupt handler may store into W1: the decompiled version would not do it and the comparison would fail),
// but its callees run as production runs those of the decompiled version (run_guest, gcrt_guest_call_interruptible):
// with this EE, the events due during them delivered at their block boundaries, and the EE they leave kept. Their
// stores, those of the handlers included, are the callee's (callee_writes), replayed to the decompiled version: both
// versions see the same memory after each call. Put into the original's results (R1) when it returns.
bool s_original_ee = false;
bool s_fpu_switch_in_original = false; // check_history saw the OS's FPU switch code among F's own blocks (A24)
constexpr u32 k_msr_ee = 0x00008000u;
constexpr u32 k_msr_fp = 0x00002000u;
u64 s_callee_cycles = 0;             // guest cycles of the recorded calls of the current game call (exclusive cost)
u64 s_claim_cycles = 0;              // FPU switch run by the decompiled version (gc_oracle_branch.h claim_cycles)
u64 s_cost_start = 0;                // g->cycles when the exclusive cost of the current call starts (call prefixes)
bool s_replaying = false;            // the decompiled version runs: its calls are compared and replayed
std::size_t s_replay_index = 0;      // next recorded call to replay
oracle::frame_pairs s_frame_pairs;   // frame objects of the original paired with slots so far (oracle_replay_call)
const synthetic_case* s_synthetic_case = nullptr; // synthetic case being run (its calls are simulated)
bool s_synthetic_call_missing = false;            // the original made more calls than the case has `call` lines
// Calls that do not return. Anomaly A4: a synthetic case entering an assertion block reaches a call to a function
// of [decomp] no_return (tools/build.py: gcrt_decomp_oracle_no_return), which the oracle simulates like any call; but
// that call never returns in the game, and the original goes on after it only because its compiler did not know
// (typically reading through the null pointer just asserted), where the faithful decompiled code
// (gc::abi::call_no_return) stops. So the case ENDS at that call on both sides: the original's nested run is ended
// there (call_hook), the decompiled version is unwound by no_return_reached (compare_call). Memory and the calls
// (that one included: target, arguments, memory at the call) are compared; registers are not (neither side has
// left the function). One side only ending there is a difference ("no-return").
std::unordered_set<u32> s_no_return;               // guest addresses of the functions that do not return
bool s_original_no_return = false;                 // the original of the current synthetic case reached one
// First instructions of the recompiler's output files inside the enabled functions (tools/build.py:
// gcrt_decomp_oracle_file_starts): each heads a cost group of the recompiled code (call_site_group_charge).
std::unordered_set<u32> s_file_starts;
oracle::write_set* s_callee_writes = nullptr;     // journal segment of the running callee
std::vector<std::size_t> s_call_ends;             // writes of the original journaled when each recorded call ended
bool s_frame_given = false;                       // a recorded call was given an address in the original's frame
oracle::live_writes s_original_live;              // bytes the original wrote before its last recorded call
// The same for each version while the calls are replayed (oracle_replay_call).
oracle::live_writes s_theirs_live, s_mine_live;
// GCRT_DECOMP_ORACLE_CHECK_WRITES=1 (check of the oracle itself, slow): at every call the bytes written so far are also
// taken from the whole journal, as before oracle::live_writes, and the run stops if the two differ.
bool s_check_writes = false;
// Stores of the original into its own frame [low, high) so far (record_pointees): 1 + the calls completed before the
// last store to each byte, 0 if never written; `journaled`: entries of the journal taken in.
struct frame_stores {
    u32 low = 0, high = 0;
    std::size_t journaled = 0;
    u32 calls = 0;
    std::vector<u32> since;
};
frame_stores s_frame_stores;
std::vector<difference> s_call_diffs;             // differences found at the calls of the decompiled version
u32 s_entry_r1 = 0, s_compare_dead_stack = 0;     // r1 at the entry of the compared run and its dead stack
// LR the original of the compared run was entered with (the nested run's return address, oracle_bypassed_entry; 0
// until its entry hook declined): the value its prologue saves in the LR save word (gc_oracle_compare.h).
u32 s_entry_lr = 0;
bool s_entry_lr_wanted = false; // the next bypassed entry is the compared original's
std::unordered_map<u32, u32> s_frame_helpers;     // call target -> end of a register save/restore helper (0: not one)

// --- registers -----------------------------------------------------------------------------------------------------

struct cpu_snapshot {
    reg_state regs;
    u32 pc, msr, reserve_addr;
    bool reserve_valid;
};

cpu_snapshot take(const CPUState* c) {
    cpu_snapshot s{};
    std::memcpy(s.regs.gpr, c->gpr, sizeof(s.regs.gpr));
    std::memcpy(s.regs.fpr, c->fpr, sizeof(s.regs.fpr));
    std::memcpy(s.regs.ps1, c->ps1, sizeof(s.regs.ps1));
    s.regs.cr = c->cr;
    s.regs.xer = c->xer;
    s.regs.lr = c->lr;
    s.regs.ctr = c->ctr;
    s.regs.fpscr = c->fpscr;
    s.pc = c->pc;
    s.msr = c->msr;
    s.reserve_addr = c->reserve_addr;
    s.reserve_valid = c->reserve_valid;
    return s;
}

void put(CPUState* c, const cpu_snapshot& s) {
    std::memcpy(c->gpr, s.regs.gpr, sizeof(s.regs.gpr));
    std::memcpy(c->fpr, s.regs.fpr, sizeof(s.regs.fpr));
    std::memcpy(c->ps1, s.regs.ps1, sizeof(s.regs.ps1));
    c->cr = s.regs.cr;
    c->xer = s.regs.xer;
    c->lr = s.regs.lr;
    c->ctr = s.regs.ctr;
    c->fpscr = s.regs.fpscr;
    c->pc = s.pc;
    c->msr = s.msr;
    c->reserve_addr = s.reserve_addr;
    c->reserve_valid = s.reserve_valid;
}

// --- memory --------------------------------------------------------------------------------------------------------

CPUState* s_state = nullptr;

u8* ram_byte(u32 address) {
    const u32 offset = address & 0x3FFFFFFFu;
    return offset < s_state->ram_size ? s_state->ram + offset : nullptr;
}
u8 read_byte(u32 address) {
    const u8* p = ram_byte(address);
    return p ? *p : 0;
}
void write_byte(u32 address, u8 value) {
    if (u8* p = ram_byte(address))
        *p = value;
}

// DolRecomp's write journal (cpu.c: called with the RAM offset and size before the store), into *s_journal_target.
// The journal another part of the runtime may have attached (hle/native_os.c, idle detection) keeps being called; if
// it detaches or replaces itself meanwhile (ppc_set_mem_write_journal from inside it), the oracle's journal is put
// back at once and the change is kept for detach_journal (see "Write journal" at the top).
oracle::write_set s_original_writes;
oracle::write_set* s_journal_target = &s_original_writes;
// While the decompiled version runs: every store the write journal is told of (gc_mem.h store hook, gc_abi.cpp), so
// that a store of decompiled code the journal never saw (the idle detection would miss it) is a difference.
oracle::write_set* s_journal_seen = nullptr;
PPCMemWriteJournal s_previous_journal = nullptr;
void* s_previous_user = nullptr;
u64 s_reattached = 0; // re-attachments during the current run

// Test journal (GCRT_DECOMP_ORACLE_TEST_DETACHING_JOURNAL): detaches itself on its first store, as the idle detection
// of hle/native_os.c (spin_journal) does on its first store outside the thread's stack.
void test_detaching_journal(u32 /*offset*/, u32 /*size*/, void* /*user*/) {
    ppc_set_mem_write_journal(nullptr, nullptr);
}

// First access. For each byte of the frame of the original F, what a recorded callee did first with it
// (gc_oracle_compare.h first_access), while that callee runs. Its stores come from the write journal; its loads from
// the header the recompiled code of an oracle executable is compiled with (gc_oracle_loads.h), which tells every load
// that touches the watched bytes. Loads that no one tells: those of a native replacement (watched_host_call) and of a
// delegated instruction other than a move of a special register. After one of them, a store is not known to come
// first: such a byte is compared as before. A native replacement that stores without the journal leaves the byte
// "neither read nor written", compared too. [hypothesis] Code the runtime runs on its own while the callee runs (a
// native timer, the sound) reads no stack frame of the game.
std::vector<u8>* s_first_access = nullptr; // the watched frame's bytes; null: no callee is watched
u32 s_first_access_start = 0;              // RAM offset of the first one
u64 s_unseen_loads = 0;                    // native replacements and delegated instructions run by the callee

void note_access(u32 offset, u32 size, oracle::first_access kind) {
    for (u32 i = 0; i < size; i++)
        if (const u32 at = offset + i - s_first_access_start;
            at < s_first_access->size() && (*s_first_access)[at] == oracle::access_none)
            (*s_first_access)[at] = kind;
}

void journal(u32 offset, u32 size, void* /*user*/) {
    if (s_previous_journal) {
        s_previous_journal(offset, size, s_previous_user);
        if (g_mem_write_journal != &journal && s_test_detaching_journal != 2) {
            s_previous_journal = g_mem_write_journal;
            s_previous_user = g_mem_write_journal_user;
            ppc_set_mem_write_journal(&journal, nullptr);
            s_reattached++;
        }
    }
    u64 old_value = 0;
    for (u32 i = 0; i < size && i < 8; i++)
        old_value = (old_value << 8) | (offset + i < s_state->ram_size ? s_state->ram[offset + i] : 0u);
    s_journal_target->add(0x80000000u + offset, size < 8 ? size : 8, old_value);
    if (s_callee_writes)
        s_callee_writes->add(0x80000000u + offset, size < 8 ? size : 8, old_value);
    if (s_first_access)
        note_access(offset, size, s_unseen_loads ? oracle::access_written_unseen : oracle::access_written);
    if (s_journal_seen)
        s_journal_seen->add(0x80000000u + offset, size < 8 ? size : 8, old_value);
}

// `test_previous`: the original's run, where the test journal (if asked for) stands in for an absent one.
void attach_journal(oracle::write_set* target, bool test_previous = false) {
    s_journal_target = target;
    s_previous_journal = g_mem_write_journal;
    s_previous_user = g_mem_write_journal_user;
    if (test_previous && s_test_detaching_journal && !s_previous_journal)
        s_previous_journal = &test_detaching_journal;
    s_reattached = 0;
    ppc_set_mem_write_journal(&journal, nullptr);
}
void detach_journal() {
    // The test journal stands in only during the original's run: never left attached to the game.
    if (s_previous_journal == &test_detaching_journal)
        s_previous_journal = nullptr;
    ppc_set_mem_write_journal(s_previous_journal, s_previous_user);
}

// Stores outside RAM during the original (everything cpu.c does not resolve to RAM goes to external_write, or to
// external_write32 for ecowx): counted, then passed on unchanged.
u64 s_external_writes = 0;
u32 s_first_external = 0;
PPCExternalWrite s_external_write = nullptr;
PPCExternalWrite32 s_external_write32 = nullptr;
void external_write(CPUState* cpu, u32 ea, u64 value, u8 size) {
    if (!s_external_writes++)
        s_first_external = ea;
    if (s_external_write)
        s_external_write(cpu, ea, value, size);
}
void external_write32(CPUState* cpu, u32 ea, u32 value, u8 rid) {
    if (!s_external_writes++)
        s_first_external = ea;
    if (s_external_write32)
        s_external_write32(cpu, ea, value, rid);
}

// Observer of the decompiled version (gc_mem.h, GC_MEM_OBSERVER).
struct read_record {
    u32 address;
    u32 size;
    u64 value;
};
struct decompiled_observer final : gc::memory_observer {
    oracle::write_set writes;   // everything to undo: the observed stores and the journal's (guest code it calls)
    oracle::write_set observed; // the stores of the decompiled code itself
    std::vector<read_record> reads;
    void on_read(std::uint32_t address, std::uint32_t size, std::uint64_t value) override {
        reads.push_back(read_record{oracle::canonical_address(address), size, value});
    }
    void on_write(std::uint32_t address, std::uint32_t size, std::uint64_t old_value, std::uint64_t) override {
        writes.add(address, size, old_value);
        observed.add(address, size, old_value);
    }
};

decompiled_observer* s_observer = nullptr; // observer of the decompiled run being compared (replay_call)

// --- leaf check ----------------------------------------------------------------------------------------------------

// Reads the function's code once: calls (bl, bcl, bclrl, bcctrl), tail branches out of the function (b, bcctr) and
// stores the write journal does not see (dcbz, dcbz_l) make it not comparable here.
void check_code(function_state& f) {
    for (u32 a = f.address; a < f.address + f.size; a += 4) {
        const u32 w = (u32{read_byte(a)} << 24) | (u32{read_byte(a + 1)} << 16) | (u32{read_byte(a + 2)} << 8) |
                      read_byte(a + 3);
        const u32 op = w >> 26, xo = (w >> 1) & 0x3FFu, lk = w & 1u;
        const char* reason = nullptr;
        if ((op == 18 || op == 16) && lk)
            reason = "call (bl/bcl)";
        else if (op == 19 && (xo == 16 || xo == 528) && lk)
            reason = "call (bclrl/bcctrl)";
        else if (op == 19 && xo == 528)
            reason = "indirect tail branch (bcctr)";
        else if (op == 18) {
            s32 offset = static_cast<s32>(w & 0x03FFFFFCu);
            if (offset & 0x02000000)
                offset -= 0x04000000;
            const u32 target = (w & 2u) ? static_cast<u32>(offset) : a + static_cast<u32>(offset);
            if (target < f.address || target >= f.address + f.size)
                reason = "tail branch out of the function (b)";
        } else if ((op == 31 || op == 4) && xo == 1014) {
            f.leaf = leaf_unsupported;
            std::snprintf(f.leaf_reason, sizeof(f.leaf_reason), "dcbz at %08X: store not seen by the write journal",
                          static_cast<unsigned>(a));
            return;
        }
        if (reason) {
            // Every such instruction is a call site of the build (tools/decomp_functions.py call_sites), hooked: the
            // calls are recorded and replayed. One the build did not list cannot be followed.
            if (!std::binary_search(f.call_sites.begin(), f.call_sites.end(), a)) {
                f.leaf = leaf_no;
                std::snprintf(f.leaf_reason, sizeof(f.leaf_reason), "%s at %08X: not a hooked call site", reason,
                              static_cast<unsigned>(a));
                return;
            }
            f.leaf = leaf_calls;
        }
    }
    if (f.leaf != leaf_calls)
        f.leaf = leaf_yes;
}

u32 read_word(u32 a) {
    return (u32{read_byte(a)} << 24) | (u32{read_byte(a + 1)} << 16) | (u32{read_byte(a + 2)} << 8) | read_byte(a + 3);
}

// End (address after its blr) of the register save/restore helper of the ABI at `target`, 0 if `target` is not one
// (gc_oracle_branch.h register_helper_end), cached: check_history also accepts the blocks of the helpers seen.
u32 frame_helper_end(u32 target) {
    if (const auto it = s_frame_helpers.find(target); it != s_frame_helpers.end())
        return it->second;
    const u32 end = oracle::register_helper_end(target, &read_word);
    s_frame_helpers[target] = end;
    return end;
}

// What each function the build knows reads of its stack arguments (gcrt_decomp_oracle_stack_reads, gc_oracle_stack.h).
std::unordered_map<u32, oracle::stack_reads> s_stack_reads;
oracle::stack_reads stack_reads_of(u32 target) {
    const auto it = s_stack_reads.find(target);
    return it == s_stack_reads.end() ? oracle::stack_reads{} : it->second;
}

// Not followed: the dead stack of the compared run (the LR save word is: replay_call applies its rule).
bool skipped_write(u32 address) {
    return oracle::detail::in_dead_stack(address, s_entry_r1, s_compare_dead_stack);
}
// Brings `live` up to date with `writes` (bytes sorted, current values read now). Returns what is new or changed.
std::vector<byte_write> update_live(oracle::live_writes& live, const oracle::write_set& writes) {
    return live.update(writes.bytes(), &skipped_write, &read_byte);
}

// The same bytes from the whole journal (s_check_writes), and the stop if `live` holds anything else.
std::vector<byte_write> all_live_writes(oracle::write_set writes) {
    writes.finish(&read_byte);
    std::vector<byte_write> out;
    for (const byte_write& b : writes.bytes())
        if (!skipped_write(b.address))
            out.push_back(b);
    return out;
}
void check_live(const std::vector<byte_write>& live, const std::vector<byte_write>& all, const char* side) {
    const auto same = [](const byte_write& a, const byte_write& b) {
        return a.address == b.address && a.before == b.before && a.after == b.after;
    };
    if (std::equal(live.begin(), live.end(), all.begin(), all.end(), same))
        return;
    std::size_t i = 0;
    while (i < live.size() && i < all.size() && same(live[i], all[i]))
        i++;
    std::fprintf(stderr, "gc_oracle: CHECK_WRITES FAILED %s, %s, call %zu: %zu bytes followed, %zu in the whole "
                         "journal, first difference at %08X\n", s_running ? s_running->name : "?", side,
                 s_replaying ? s_replay_index - 1 : s_calls.size(), live.size(), all.size(),
                 static_cast<unsigned>(i < all.size() ? all[i].address : live[i].address));
    std::fflush(nullptr);
    std::_Exit(3);
}

// --- calls of the original -----------------------------------------------------------------------------------------
//
// Calls. The oracle build compiles a hook at every instruction of a decompiled function F that calls another function
// or leaves for one (tools/decomp_functions.py call_sites). While the original of F runs under comparison, the hook
// at such an instruction (if the branch is taken, BO/BI/CTR evaluated as the instruction would) records the call: its
// target (immediate, ctr or lr), the registers, and the bytes F wrote so far (outside the dead stack); then the callee
// runs ONCE, for real, in a nested run of the chassis with a journal segment of its own (its stores), and the hook
// resumes F after the instruction (or, for a tail branch, at F's return address). Branches to the register
// save/restore helpers of the ABI (frame_helper_end), with link or not, run inline, unrecorded. How the instruction is
// read: gc_oracle_branch.h (tested on hand-written words, tests/decomp/test_call_sites.py). In a synthetic case the
// callee never runs: its results are the case's `call` lines. While the decompiled version runs, each of its calls
// (run_guest: call_guest, call_address, gc::abi::call) is not executed: replay_call compares it with the next
// recorded call (target, the argument registers of its C++ type, the bytes written so far) and replays the callee
// (its stores, then the volatile registers it left). An argument that points into the original's own frame is compared
// by content, but for the bytes the callee wrote before reading them ("First access"), and what the callee used of that
// frame outside every object the decompiled version stands for is a difference (gc_oracle_compare.h find_overrun: a
// local array shorter than the original's). [hypothesis, code read] The callee sees lr = the nested run's
// return address (saved in its own frame, dead stack); a native replacement that stores through the host directly,
// not through cpu.c, is not replayed; thread switches are refused during a nested run (counted: the function becomes
// not comparable).
// Known defect, oracle executable only [verified on a game function]: a callee, or the original of F itself (also
// run nested), that waits for another thread or an interrupt never returns from its nested run (block budget of the
// chassis), and the game stops there instead of F becoming not comparable; a refused switch is only seen once the
// nested run returned, after a run made in altered conditions. Production builds have no nested run of this kind.

void set_regs(CPUState* c, const std::vector<synthetic_case::reg_set>& regs, u32 base) {
    for (const auto& r : regs) {
        const u64 v = static_cast<u64>(r.relative ? static_cast<s64>(base) + r.value : r.value);
        if (r.kind == 'r')
            c->gpr[r.index] = static_cast<u32>(v);
        else if (r.kind == 'f')
            std::memcpy(&c->fpr[r.index], &v, sizeof(v));
        else
            std::memcpy(&c->ps1[r.index], &v, sizeof(v));
    }
}
u32 s_synthetic_base = 0; // S of the running synthetic case
u32 s_ring_checked = 0;    // chassis history checked up to there (blocks of recorded callees are not F's)

void mark_not_comparable(function_state& f, leaf_state state, const char* reason);

// Blocks the chassis ran in [from, to) of its history, outside recorded calls: each must be in F or in a register
// save/restore helper; anything else is a transfer out of F that the oracle did not record (F not comparable). Checked
// before each recorded call and at the end, so a long callee does not overflow the history.
void check_history(GcrtCpu* g, function_state& f, u32 from, u32 to) {
    if (!comparable(f.leaf))
        return;
    if (to - from > g->ring_mask + 1u) {
        char reason[112];
        std::snprintf(reason, sizeof(reason), "more blocks than the history holds (%u)", static_cast<unsigned>(to - from));
        mark_not_comparable(f, leaf_no, reason);
        return;
    }
    for (u32 i = from; i != to; i++) {
        const u32 pc = g->ring[i & g->ring_mask];
        if (pc >= f.address && pc < f.address + f.size)
            continue;
        bool helper = false;
        for (const auto& [start, end] : s_frame_helpers)
            helper |= end && pc >= start && pc < end;
        if (!helper && gcrt_native_os_fpu_switch_code(pc)) {
            s_fpu_switch_in_original = true; // "FPU unavailable" in F's own code: this call only (compare_call)
            continue;
        }
        if (!helper) {
            char reason[112];
            std::snprintf(reason, sizeof(reason), "ran the block %08X", static_cast<unsigned>(pc));
            mark_not_comparable(f, leaf_no, reason);
            return;
        }
    }
}

cpu_snapshot take(const CPUState* c);

// Arguments in a guest frame (gc_oracle_compare.h): each argument of the call (register or stack word) that points into
// the original's own frame [r1, entry r1), and that frame. The later calls of the run keep the frame too, with or
// without such an argument: a callee may have kept the address it was given.
void record_pointees(call_record& rec, u32 r1) {
    const u32 low = oracle::canonical_address(r1), high = oracle::canonical_address(s_entry_r1);
    for (unsigned r = 3; r <= 10; r++) {
        const u32 a = oracle::canonical_address(rec.before.gpr[r]);
        if (a >= low && a < high)
            rec.pointees.push_back(oracle::frame_pointee{static_cast<u8>(r), a});
    }
    rec.stack = oracle::record_stack_arguments(r1, s_entry_r1, stack_reads_of(rec.target), &read_word, rec.pointees);
    s_frame_given |= !rec.pointees.empty();
    if (!s_frame_given)
        return;
    oracle::frame_snapshot& s = rec.frame;
    s.start = low;
    for (u32 a = low; a < high; a++)
        s.bytes.push_back(read_byte(a));
    s.first.resize(high - low);
    const std::vector<byte_write>& writes = s_original_writes.bytes(); // unsorted here: every store of the run so far
    frame_stores& known = s_frame_stores;
    if (known.low != low || known.high != high) { // the first time, or r1 moved
        known = frame_stores{low, high, 0, 0, {}};
        known.since.resize(high - low);
    }
    for (; known.journaled < writes.size(); known.journaled++) {
        while (known.calls < s_call_ends.size() && s_call_ends[known.calls] <= known.journaled)
            known.calls++;
        if (const u32 at = writes[known.journaled].address - low; at < high - low)
            known.since[at] = known.calls + 1u;
    }
    s.since = known.since;
    for (const u32 since : s.since)
        s.defined.push_back(since != 0);
}

// The dispatcher of the native replacements while a callee is watched ("First access"): the hooks of the oracle and
// of the decompiled functions, which run recompiled code only, and the return addresses of the runtime are passed on;
// any other replacement that ran (one that declines leaves the recompiled code to run) may have read the frame unseen.
std::unordered_set<u32> s_own_hooks;
GcrtHostCall s_chassis_host_call = nullptr, s_compiled_host_call = nullptr;
bool watched_host_call(CPUState* c, u32 address, GcrtHostCall dispatch) {
    if (s_own_hooks.count(address) || gcrt_hle_is_return_address(address))
        return dispatch(c, address);
    s_unseen_loads++; // before it runs: its own stores may follow its loads
    const bool ran = dispatch(c, address);
    s_unseen_loads -= !ran;
    return ran;
}

void watch_callee(GcrtCpu* g, oracle::frame_snapshot& s) {
    s_first_access = &s.first;
    s_first_access_start = s.start & 0x3FFFFFFFu;
    s_unseen_loads = 0;
    gc_oracle_load_watch = {s_first_access_start - 8u, static_cast<u32>(s.first.size()) + 8u};
    s_chassis_host_call = g->host_call;
    s_compiled_host_call = g->state.host_call;
    if (g->host_call)
        g->host_call = [](CPUState* c, u32 address) { return watched_host_call(c, address, s_chassis_host_call); };
    if (g->state.host_call)
        g->state.host_call = [](CPUState* c, u32 address) {
            return watched_host_call(c, address, s_compiled_host_call);
        };
}
void unwatch_callee(GcrtCpu* g) {
    gc_oracle_load_watch = {0, 0};
    s_first_access = nullptr;
    g->host_call = s_chassis_host_call;
    g->state.host_call = s_compiled_host_call;
}

bool call_hook(GcrtCpu* g, u32 address, function_state& f) {
    if (s_running != &f || !s_in_original || s_call_active)
        return false;
    CPUState* c = &g->state;
    const oracle::branch_decision d =
        oracle::decode_branch(read_word(address), address, f.address, f.size, c->cr, c->ctr, c->lr);
    // Not taken (the instruction falls through, CTR decremented by itself), a branch inside the function, a return,
    // or a register save/restore helper reached by bl or by a tail b (part of the prologue or epilogue): the
    // instruction runs as compiled.
    const bool taken = d.kind == oracle::branch_kind::call || d.kind == oracle::branch_kind::tail;
    if (!taken || !oracle::is_recorded_call(d, frame_helper_end(d.target)))
        return false;
    const u32 target = d.target;
    const bool lk = d.kind == oracle::branch_kind::call;
    const u32 ctr_after = d.ctr_after;
    // The instruction is replaced by the hook: its own side effects first (cycles, CTR, LR). Cycles: when the
    // instruction heads its cost group, the recompiled code charges the group after this hook, so never once the hook
    // has handled it (gc_oracle_branch.h call_site_group_charge). Reached from the chassis (the call is the first
    // instruction of a generated file, or the block before it ended there), downcount still holds the previous block's
    // value, already charged: dropped, as at the gateway's entry (gc_abi.cpp charge_pending_at_entry), and the group is
    // charged here, since the chassis charges nothing after a hook.
    const u32 group = oracle::call_site_group_charge(
        address, f.address, f.size, &read_word, s_file_starts.count(oracle::canonical_address(address)) != 0);
    if (gcrt_hle_dispatch_from_hook()) {
        c->downcount -= static_cast<s64>(group);
    } else {
        c->downcount = 0;
        if (group)
            gcrt_cpu_add_cycles(g, group);
    }
    c->ctr = ctr_after;
    call_record rec;
    rec.site = address;
    rec.target = oracle::canonical_address(target);
    rec.tail = !lk;
    const u32 return_to = lk ? address + 4u : c->lr;
    if (lk)
        c->lr = address + 4u;
    rec.written = update_live(s_original_live, s_original_writes);
    if (s_check_writes) {
        rec.all_written = all_live_writes(s_original_writes);
        check_live(s_original_live.bytes(), rec.all_written, "original");
    }
    rec.before = take(c).regs;
    if (gcrt_native_os_active())
        rec.fpu = oracle::pending_fpu_switch((c->msr & k_msr_fp) != 0, &read_word);
    for (unsigned r = 1; r <= 8 && rec.fpu.context; r++) {
        const u32 a = oracle::fpu_switch::fpr(rec.fpu.context, r);
        rec.before.fpr[r] = (u64{read_word(a)} << 32) | read_word(a + 4u);
    }
    record_pointees(rec, c->gpr[1]);
    {
        const u64 pending = c->downcount < 0 ? static_cast<u64>(-c->downcount) : 0u;
        const u64 run = g->cycles + pending - s_cost_start;
        rec.prefix = run - std::min(run, s_callee_cycles);
    }
    if (s_synthetic_case) {
        // Simulated: the callee never runs (a panic, an allocation... could not be undone).
        if (s_no_return.count(rec.target))
            s_original_no_return = true; // no results: the case ends at this call (below)
        else if (s_calls.size() < s_synthetic_case->calls.size())
            set_regs(c, s_synthetic_case->calls[s_calls.size()], s_synthetic_base);
        else
            s_synthetic_call_missing = true;
    } else {
        oracle::write_set segment;
        s_callee_writes = &segment;
        s_call_active = true;
        const u64 external = s_external_writes;
        check_history(g, f, s_ring_checked, g->ring_pos);
        const u64 refused = gcrt_native_os_refused_nested();
        const u64 parks = gcrt_guest_fibers_parks();
        // Cycles of the callee (taken out of F's cost: production charges them where the callee runs). The block of
        // F that holds the call keeps its own downcount (see run_guest, gc_abi.cpp): without that, its cycles before
        // the call would be lost and the callee's last block charged twice, once by the nested run and once when F's
        // block returns to the chassis.
        s64 outer_downcount = c->downcount;
        // Issue #68: the cycles pending in F's block (its code up to the call included) are charged before the callee,
        // as the recompiled game charges them at the callee's first block boundary, instead of when F's block returns
        // (same total, same block boundaries: the block ends at this hook). GCRT_DECOMP_TEST_LATE_CHARGE=1 (test only)
        // keeps them pending, as before the fix.
        GCRT_TIMELINE("nested pending call %08X %lld", static_cast<unsigned>(target),
                      static_cast<long long>(-outer_downcount));
        if (!test_late_charge && outer_downcount < 0) {
            gcrt_cpu_add_cycles(g, static_cast<u64>(-outer_downcount));
            outer_downcount = 0;
        }
        const u64 cycles_before = g->cycles;
        const u32 msr_fp_before = c->msr & k_msr_fp;
        // Restores pc and lr (= return_to for a call); the callee runs with the game's EE, which it may change.
        c->msr = (c->msr & ~k_msr_ee) | (s_original_ee ? k_msr_ee : 0u);
        const bool watched = !rec.frame.bytes.empty();
        if (watched)
            watch_callee(g, rec.frame);
        gcrt_guest_call_interruptible(g, target);
        if (watched)
            unwatch_callee(g);
        s_original_ee = (c->msr & k_msr_ee) != 0;
        c->msr &= ~k_msr_ee; // F's own blocks go on with MSR[EE] = 0
        s_callee_cycles += g->cycles - cycles_before;
        c->downcount = outer_downcount;
        // Refusals while the thread was parked are the other threads' (their own nested calls), not this run's; the
        // parked call is not compared anyway (compare_call).
        if (gcrt_guest_fibers_parks() == parks)
            f.refused_switches += gcrt_native_os_refused_nested() - refused;
        s_ring_checked = g->ring_pos;
        s_external_writes = external; // the callee's stores outside RAM are not F's: they stay done
        s_call_active = false;
        s_callee_writes = nullptr;
        segment.finish(&read_byte);
        rec.callee_writes = segment.bytes();
        rec.msr_fp_after = c->msr & k_msr_fp;
        rec.fpu_changed_hands = rec.msr_fp_after != msr_fp_before;
    }
    rec.after = take(c).regs;
    rec.reserve_valid_after = c->reserve_valid;
    rec.reserve_addr_after = c->reserve_addr;
    s_calls.push_back(std::move(rec));
    s_call_ends.push_back(s_original_writes.bytes().size());
    if (s_original_no_return) {
        if (s_entry_lr) {
            // End of the original's nested run: its return address (the nested run's own, oracle_bypassed_entry), as
            // if F returned now. The frame F set up is left as it is: compare_call compares no register here, and
            // the state is put back after the case.
            c->pc = s_entry_lr;
            return true;
        }
        mark_not_comparable(f, leaf_unsupported, "a call that does not return before the entry LR was seen");
    }
    c->pc = return_to;
    return true;
}

function_state* find_function(u32 address) {
    for (function_state& f : s_functions)
        if (f.address == address)
            return &f;
    return nullptr;
}
function_state* find_function(const std::string& name) {
    for (function_state& f : s_functions)
        if (name == f.name)
            return &f;
    return nullptr;
}

// Hook compiled at the start of a basic block of a decompiled function (tools/build.py, oracle builds): records that
// the block ran during the comparison of its function, then declines (the original goes on).
// Also the hook of every call instruction (call_hook), which may start a block too: the block is recorded first.
bool block_hook(GcrtCpu* g, u32 address) {
    if (!s_running || !s_in_original || s_call_active)
        return false;
    const auto it = s_probes.find(address);
    if (it != s_probes.end() && &s_functions[it->second.first] == s_running) {
        const u32 index = it->second.second;
        if (index & 0x80000000u)
            s_running->call_dead[index & 0x7FFFFFFFu] = 1;
        else
            s_running->call_blocks[index] = 1;
    }
    const auto call = s_call_probes.find(address);
    if (call != s_call_probes.end() && &s_functions[call->second] == s_running)
        return call_hook(g, address, *s_running);
    return false;
}

// --- report --------------------------------------------------------------------------------------------------------

void print_regs(std::FILE* out, const char* key, const reg_state& r) {
    std::fprintf(out, "\"%s\":{\"gpr\":[", key);
    for (unsigned i = 0; i < 32; i++)
        std::fprintf(out, "%s\"%08X\"", i ? "," : "", static_cast<unsigned>(r.gpr[i]));
    std::fprintf(out, "],\"fpr\":[");
    for (unsigned i = 0; i < 32; i++)
        std::fprintf(out, "%s\"%016llX\"", i ? "," : "", static_cast<unsigned long long>(r.fpr[i]));
    std::fprintf(out, "],\"ps1\":[");
    for (unsigned i = 0; i < 32; i++)
        std::fprintf(out, "%s\"%016llX\"", i ? "," : "", static_cast<unsigned long long>(r.ps1[i]));
    std::fprintf(out, "],\"cr\":\"%08X\",\"xer\":\"%08X\",\"lr\":\"%08X\",\"ctr\":\"%08X\",\"fpscr\":\"%08X\"}",
                 static_cast<unsigned>(r.cr), static_cast<unsigned>(r.xer), static_cast<unsigned>(r.lr),
                 static_cast<unsigned>(r.ctr), static_cast<unsigned>(r.fpscr));
}

// Byte runs [address, "before hex", "after hex"] of a write set.
void print_writes(std::FILE* out, const char* key, const std::vector<byte_write>& bytes) {
    std::fprintf(out, "\"%s\":[", key);
    for (std::size_t i = 0; i < bytes.size();) {
        std::size_t j = i + 1;
        while (j < bytes.size() && bytes[j].address == bytes[j - 1].address + 1)
            j++;
        std::fprintf(out, "%s[\"%08X\",\"", i ? "," : "", static_cast<unsigned>(bytes[i].address));
        for (std::size_t k = i; k < j; k++)
            std::fprintf(out, "%02X", bytes[k].before);
        std::fprintf(out, "\",\"");
        for (std::size_t k = i; k < j; k++)
            std::fprintf(out, "%02X", bytes[k].after);
        std::fprintf(out, "\"]");
        i = j;
    }
    std::fputc(']', out);
}

void print_reads(std::FILE* out, const std::vector<read_record>& reads) {
    std::fprintf(out, "\"reads\":[");
    for (std::size_t i = 0; i < reads.size(); i++)
        std::fprintf(out, "%s[\"%08X\",%u,\"%0*llX\"]", i ? "," : "", static_cast<unsigned>(reads[i].address),
                     static_cast<unsigned>(reads[i].size), static_cast<int>(2 * reads[i].size),
                     static_cast<unsigned long long>(reads[i].value));
    std::fputc(']', out);
}

void print_block_list(std::FILE* out, const char* key, const std::vector<u32>& blocks, const std::vector<u8>* only) {
    std::fprintf(out, "\"%s\":[", key);
    bool first = true;
    for (std::size_t i = 0; i < blocks.size(); i++)
        if (!only || (*only)[i]) {
            std::fprintf(out, "%s\"%08X\"", first ? "" : ",", static_cast<unsigned>(blocks[i]));
            first = false;
        }
    std::fputc(']', out);
}

void print_case(const char* kind, const function_state& f, u64 fingerprint, u8 result_kind, const reg_state& r0,
                const std::vector<read_record>& reads, const reg_state& r1, const std::vector<byte_write>& w1,
                const reg_state* r2, const std::vector<byte_write>* w2, const std::vector<difference>* diffs,
                const char* synthetic, u32 dead_stack) {
    if (!s_out)
        return;
    std::fprintf(s_out, "{\"kind\":\"%s\",\"function\":\"%s\",\"version\":\"%s\",\"address\":\"%08X\",\"size\":%u,"
                        "\"result_kind\":%u,\"fingerprint\":\"%016llX\",\"dead_stack\":\"%08X\",\"call_sites\":%zu,"
                        "\"original_entry_lr\":\"%08X\",",
                 kind, f.name, s_version, static_cast<unsigned>(f.address), static_cast<unsigned>(f.size),
                 static_cast<unsigned>(result_kind), static_cast<unsigned long long>(fingerprint),
                 static_cast<unsigned>(dead_stack), f.call_sites.size(), static_cast<unsigned>(s_entry_lr));
    if (synthetic)
        std::fprintf(s_out, "\"synthetic\":\"%s\",", synthetic);
    print_block_list(s_out, "blocks", f.blocks, &f.call_blocks);
    // Calls of the original: [site, target, r3 after, r4 after, f1 bits after, bytes the callee wrote].
    std::fprintf(s_out, ",\"calls\":[");
    for (std::size_t i = 0; i < s_calls.size(); i++)
        std::fprintf(s_out, "%s[\"%08X\",\"%08X\",\"%08X\",\"%08X\",\"%016llX\",%zu]", i ? "," : "",
                     static_cast<unsigned>(s_calls[i].site), static_cast<unsigned>(s_calls[i].target),
                     static_cast<unsigned>(s_calls[i].after.gpr[3]), static_cast<unsigned>(s_calls[i].after.gpr[4]),
                     static_cast<unsigned long long>(s_calls[i].after.fpr[1]), s_calls[i].callee_writes.size());
    std::fputc(']', s_out);
    std::fputc(',', s_out);
    print_regs(s_out, "entry", r0);
    std::fputc(',', s_out);
    print_reads(s_out, reads);
    std::fputc(',', s_out);
    print_regs(s_out, "original", r1);
    std::fputc(',', s_out);
    print_writes(s_out, "original_writes", w1);
    if (r2 && w2) {
        std::fputc(',', s_out);
        print_regs(s_out, "decompiled", *r2);
        std::fputc(',', s_out);
        print_writes(s_out, "decompiled_writes", *w2);
    }
    if (diffs) {
        std::fprintf(s_out, ",\"differences\":[");
        for (std::size_t i = 0; i < diffs->size(); i++) {
            char text[160];
            oracle::describe((*diffs)[i], text, sizeof(text));
            std::fprintf(s_out, "%s\"%s\"", i ? "," : "", text);
        }
        std::fputc(']', s_out);
    }
    std::fprintf(s_out, "}\n");
    std::fflush(s_out); // a run cut short keeps its cases and differences
}

void print_u64_list(std::FILE* out, const char* key, const std::vector<u64>& values) {
    std::fprintf(out, ",\"%s\":[", key);
    for (std::size_t i = 0; i < values.size(); i++)
        std::fprintf(out, "%s%llu", i ? "," : "", static_cast<unsigned long long>(values[i]));
    std::fputc(']', out);
}

void report_at_exit() {
    for (const function_state& f : s_functions) {
        const char* leaf = f.leaf == leaf_yes            ? "yes"
                           : f.leaf == leaf_calls       ? "calls"
                           : f.leaf == leaf_no          ? "no"
                           : f.leaf == leaf_unsupported ? "unsupported"
                                                        : "unknown";
        u64 covered = 0;
        for (u64 n : f.block_hits)
            covered += n != 0;
        std::fprintf(stdout,
                     "ORACLE %-32s %s %08X calls=%llu compared=%llu mismatches=%llu cases=%zu bad_cases=%zu "
                     "stored=%llu not_compared=%llu leaf=%s blocks=%llu/%zu results=%zu synthetic=%llu/%zu "
                     "synthetic_mismatches=%llu synthetic_no_return=%llu journal_reattached=%llu restore_errors=%llu "
                     "fpu_declined=%llu fpu_reclaimed_in_original=%llu parked_in_original=%llu "
                     "fmadds_dolphin_divergent=%llu%s%s\n",
                     f.name, s_version, static_cast<unsigned>(f.address), static_cast<unsigned long long>(f.calls),
                     static_cast<unsigned long long>(f.compared), static_cast<unsigned long long>(f.mismatches),
                     f.fingerprints.size(), f.bad_fingerprints.size(), static_cast<unsigned long long>(f.stored),
                     static_cast<unsigned long long>(f.not_compared), leaf, static_cast<unsigned long long>(covered),
                     f.blocks.size(), f.results.size(), static_cast<unsigned long long>(f.synthetic_compared),
                     f.synthetic.size(), static_cast<unsigned long long>(f.synthetic_mismatches),
                     static_cast<unsigned long long>(f.synthetic_no_return),
                     static_cast<unsigned long long>(f.journal_reattached),
                     static_cast<unsigned long long>(f.restore_errors),
                     static_cast<unsigned long long>(f.fpu_declined),
                     static_cast<unsigned long long>(f.fpu_reclaimed_in_original),
                     static_cast<unsigned long long>(f.parked_in_original),
                     static_cast<unsigned long long>(f.fmadds_dolphin_divergent), f.leaf_reason[0] ? " reason=" : "",
                     f.leaf_reason);
        if (f.cost_calls || f.cost_unmeasured || f.cost_nested_calls)
            std::fprintf(stdout,
                         "ORACLE-COST %-32s %s %08X calls=%llu cycles=%llu min=%llu max=%llu callees=%llu "
                         "unmeasured=%llu nested=%llu/%llu%s\n",
                         f.name, s_version, static_cast<unsigned>(f.address),
                         static_cast<unsigned long long>(f.cost_calls), static_cast<unsigned long long>(f.cost_cycles),
                         static_cast<unsigned long long>(f.cost_calls ? f.cost_min : 0),
                         static_cast<unsigned long long>(f.cost_max),
                         static_cast<unsigned long long>(f.cost_callee_cycles),
                         static_cast<unsigned long long>(f.cost_unmeasured),
                         static_cast<unsigned long long>(f.cost_nested_calls),
                         static_cast<unsigned long long>(f.cost_nested_cycles),
                         s_test_free_original ? " (not charged: test)" : "");
        if (f.path_checked || f.path_mismatches || f.synthetic_path_checked)
            std::fprintf(stdout,
                         "ORACLE-PATH %-32s %s %08X checked=%llu mismatches=%llu synthetic_checked=%llu "
                         "synthetic_mismatches=%llu\n",
                         f.name, s_version, static_cast<unsigned>(f.address),
                         static_cast<unsigned long long>(f.path_checked),
                         static_cast<unsigned long long>(f.path_mismatches),
                         static_cast<unsigned long long>(f.synthetic_path_checked),
                         static_cast<unsigned long long>(f.synthetic_path_mismatches));
        if (f.prefix_checked || f.prefix_mismatches)
            std::fprintf(stdout, "ORACLE-PREFIX %-32s %s %08X checked=%llu mismatches=%llu\n", f.name, s_version,
                         static_cast<unsigned>(f.address), static_cast<unsigned long long>(f.prefix_checked),
                         static_cast<unsigned long long>(f.prefix_mismatches));
        if (!s_out)
            continue;
        std::fprintf(s_out,
                     "{\"kind\":\"summary\",\"function\":\"%s\",\"version\":\"%s\",\"address\":\"%08X\","
                     "\"size\":%u,\"calls\":%llu,\"compared\":%llu,\"mismatches\":%llu,\"cases\":%zu,"
                     "\"bad_cases\":%zu,\"stored\":%llu,\"not_compared\":%llu,\"leaf\":\"%s\",\"reason\":\"%s\","
                     "\"synthetic_cases\":%zu,\"synthetic_compared\":%llu,\"synthetic_mismatches\":%llu,"
                     "\"synthetic_not_compared\":%llu,\"synthetic_no_return\":%llu,\"journal_reattached\":%llu,"
                     "\"restore_errors\":%llu,"
                     "\"fpu_declined\":%llu,\"fmadds_dolphin_divergent\":%llu,\"paths\":%zu,"
                     "\"recorded_calls\":%llu,\"max_calls\":%llu,\"refused_switches\":%llu,\"fpu_reclaimed_in_original\":%llu,"
                     "\"parked_in_original\":%llu,\"cost_calls\":%llu,\"cost_cycles\":%llu,\"cost_min\":%llu,\"cost_max\":%llu,"
                     "\"cost_exclusive\":true,\"cost_callee_cycles\":%llu,\"cost_unmeasured\":%llu,"
                     "\"cost_nested_calls\":%llu,\"cost_nested_cycles\":%llu,\"path_checked\":%llu,"
                     "\"path_mismatches\":%llu,\"synthetic_path_checked\":%llu,\"synthetic_path_mismatches\":%llu,"
                     "\"prefix_checked\":%llu,\"prefix_mismatches\":%llu,"
                     "\"frame_pointer_words\":%llu,\"frame_objects_by_pointer\":%llu,"
                     "\"frame_arguments_inside\":%llu,"
                     "\"stack_words_unchecked\":%llu,",
                     f.name, s_version, static_cast<unsigned>(f.address), static_cast<unsigned>(f.size),
                     static_cast<unsigned long long>(f.calls), static_cast<unsigned long long>(f.compared),
                     static_cast<unsigned long long>(f.mismatches), f.fingerprints.size(), f.bad_fingerprints.size(),
                     static_cast<unsigned long long>(f.stored), static_cast<unsigned long long>(f.not_compared), leaf,
                     f.leaf_reason, f.synthetic.size(), static_cast<unsigned long long>(f.synthetic_compared),
                     static_cast<unsigned long long>(f.synthetic_mismatches),
                     static_cast<unsigned long long>(f.synthetic_not_compared),
                     static_cast<unsigned long long>(f.synthetic_no_return),
                     static_cast<unsigned long long>(f.journal_reattached),
                     static_cast<unsigned long long>(f.restore_errors),
                     static_cast<unsigned long long>(f.fpu_declined),
                     static_cast<unsigned long long>(f.fmadds_dolphin_divergent), f.paths.size(),
                     static_cast<unsigned long long>(f.recorded_calls), static_cast<unsigned long long>(f.max_calls),
                     static_cast<unsigned long long>(f.refused_switches),
                     static_cast<unsigned long long>(f.fpu_reclaimed_in_original),
                     static_cast<unsigned long long>(f.parked_in_original),
                     static_cast<unsigned long long>(f.cost_calls), static_cast<unsigned long long>(f.cost_cycles),
                     static_cast<unsigned long long>(f.cost_calls ? f.cost_min : 0),
                     static_cast<unsigned long long>(f.cost_max),
                     static_cast<unsigned long long>(f.cost_callee_cycles),
                     static_cast<unsigned long long>(f.cost_unmeasured),
                     static_cast<unsigned long long>(f.cost_nested_calls),
                     static_cast<unsigned long long>(f.cost_nested_cycles),
                     static_cast<unsigned long long>(f.path_checked),
                     static_cast<unsigned long long>(f.path_mismatches),
                     static_cast<unsigned long long>(f.synthetic_path_checked),
                     static_cast<unsigned long long>(f.synthetic_path_mismatches),
                     static_cast<unsigned long long>(f.prefix_checked),
                     static_cast<unsigned long long>(f.prefix_mismatches),
                     static_cast<unsigned long long>(f.frame_pointer_words),
                     static_cast<unsigned long long>(f.frame_objects_by_pointer),
                     static_cast<unsigned long long>(f.frame_arguments_inside),
                     static_cast<unsigned long long>(f.stack_words_unchecked));
        print_block_list(s_out, "blocks", f.blocks, nullptr);
        print_u64_list(s_out, "block_hits", f.block_hits);
        print_u64_list(s_out, "synthetic_block_hits", f.synthetic_block_hits);
        std::fputc(',', s_out);
        print_block_list(s_out, "assert_blocks", f.blocks, &f.assert_block);
        std::fputc(',', s_out);
        print_block_list(s_out, "dead_blocks", f.dead_blocks, nullptr);
        print_u64_list(s_out, "dead_block_hits", f.dead_block_hits);
        // Distinct results of the original (hex of the result registers), at most 64 listed.
        std::fprintf(s_out, ",\"results_count\":%zu,\"results\":[", f.results.size());
        std::size_t n = 0;
        for (const auto& [a, b] : f.results) {
            if (n == 64)
                break;
            std::fprintf(s_out, "%s\"%llX:%llX\"", n++ ? "," : "", static_cast<unsigned long long>(a),
                         static_cast<unsigned long long>(b));
        }
        // Distinct starting states of this run (tools/decomp_oracle.py adds the runs up), at most 65536.
        n = 0;
        std::fprintf(s_out, "],\"fingerprints\":[");
        for (u64 h : f.fingerprints) {
            if (n == 65536)
                break;
            std::fprintf(s_out, "%s\"%016llX\"", n++ ? "," : "", static_cast<unsigned long long>(h));
        }
        std::fprintf(s_out, "],\"fingerprints_truncated\":%s}\n", n < f.fingerprints.size() ? "true" : "false");
    }
    if (!s_out_path.empty())
        std::fprintf(stdout, "ORACLE file %s\n", s_out_path.c_str());
    std::fflush(stdout);
    if (s_out) {
        // Last line: the run reached its normal exit (tools/decomp_oracle.py refuses a file without it).
        std::fprintf(s_out, "{\"kind\":\"end\",\"functions\":%zu}\n", s_functions.size());
        std::fclose(s_out);
        s_out = nullptr;
    }
}

// --- synthetic cases -----------------------------------------------------------------------------------------------

// "S", "S+hex", "S-hex" or "hex".
bool parse_value(const std::string& text, bool& relative, s64& value) {
    if (text.empty())
        return false;
    char* end = nullptr;
    if (text[0] == 'S') {
        relative = true;
        if (text.size() == 1) {
            value = 0;
            return true;
        }
        if (text[1] != '+' && text[1] != '-')
            return false;
        const s64 v = static_cast<s64>(std::strtoull(text.c_str() + 2, &end, 16));
        value = text[1] == '-' ? -v : v;
        return end && *end == '\0';
    }
    relative = false;
    value = static_cast<s64>(std::strtoull(text.c_str(), &end, 16));
    return end && *end == '\0';
}

void load_synthetic_file(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        s_synthetic_errors.push_back(path + ": cannot read");
        return;
    }
    std::string line;
    unsigned number = 0;
    function_state* f = nullptr;
    synthetic_case c;
    std::string skipped; // function of the current case when it is not registered in this build
    auto error = [&](const char* what) {
        s_synthetic_errors.push_back(path + ":" + std::to_string(number) + ": " + what);
    };
    while (std::getline(in, line)) {
        number++;
        if (const auto hash = line.find('#'); hash != std::string::npos)
            line.resize(hash);
        std::istringstream ls(line);
        std::string tag;
        if (!(ls >> tag))
            continue;
        if (tag == "case") {
            std::string name;
            c = synthetic_case{};
            ls >> name >> c.label;
            f = find_function(name);
            // Not registered: skipped (its lines are still checked), counted apart; the report tool decides whether
            // the name may be absent (a disabled row) or not.
            skipped = f ? std::string() : name;
            if (name.empty())
                error("case without a function");
            if (c.label.empty())
                error("case without a label");
        } else if (tag == "area") {
            std::string v;
            ls >> v;
            c.area = static_cast<u32>(std::strtoul(v.c_str(), nullptr, 16));
            if (c.area == 0 || c.area > 0x400 || (c.area & 3))
                error("area: 4 to 0x400 bytes, multiple of 4");
        } else if (tag == "mem") {
            std::string a, size, v;
            ls >> a >> size >> v;
            synthetic_case::mem_set m{};
            bool rel = false;
            s64 addr = 0;
            m.size = static_cast<u32>(std::strtoul(size.c_str(), nullptr, 0));
            if (!parse_value(a, rel, addr) || !rel || addr < 0 || (m.size != 1 && m.size != 2 && m.size != 4) ||
                !parse_value(v, m.relative, m.value)) {
                error("mem <S+offset> <1|2|4> <value>");
                continue;
            }
            m.offset = static_cast<u32>(addr);
            c.mem.push_back(m);
        } else if (tag == "reserve") {
            std::string v;
            ls >> v;
            if (!parse_value(v, c.reserve_relative, c.reserve_value)) {
                error("reserve <value>");
                continue;
            }
            c.reserve = true;
        } else if (tag == "call") {
            // call [rN = v] [fN = bits] [pN = bits] ...: results of the next call (simulated)
            std::vector<synthetic_case::reg_set> regs;
            std::string reg, eq, v;
            bool ok = true;
            while (ls >> reg) {
                synthetic_case::reg_set r{};
                if (!(ls >> eq >> v) || eq != "=" || reg.size() < 2 ||
                    (reg[0] != 'r' && reg[0] != 'f' && reg[0] != 'p')) {
                    ok = false;
                    break;
                }
                r.kind = reg[0];
                r.index = static_cast<unsigned>(std::strtoul(reg.c_str() + 1, nullptr, 10));
                if (r.index >= 32 || (r.kind == 'r' && r.index == 1) || !parse_value(v, r.relative, r.value) ||
                    (r.relative && r.kind != 'r')) {
                    ok = false;
                    break;
                }
                regs.push_back(r);
            }
            if (!ok)
                error("call [rN = <value>] [fN = <hex bits>] [pN = <hex bits>] ...");
            else
                c.calls.push_back(std::move(regs));
        } else if (tag == "end") {
            if (f) {
                bool ok = true;
                for (const auto& m : c.mem)
                    ok &= m.offset + m.size <= c.area;
                if (!ok)
                    error("mem outside the area");
                else {
                    f->synthetic.push_back(c);
                    s_synthetic_loaded++;
                }
            } else if (!skipped.empty()) {
                auto it = std::find_if(s_synthetic_skipped.begin(), s_synthetic_skipped.end(),
                                       [&](const auto& s) { return s.first == skipped; });
                if (it == s_synthetic_skipped.end())
                    s_synthetic_skipped.emplace_back(skipped, 1u);
                else
                    it->second++;
                s_synthetic_skipped_count++;
            }
            f = nullptr;
            skipped.clear();
        } else if (tag.size() >= 2 && (tag[0] == 'r' || tag[0] == 'f' || tag[0] == 'p')) {
            std::string eq, v;
            ls >> eq >> v;
            synthetic_case::reg_set r{};
            r.kind = tag[0];
            r.index = static_cast<unsigned>(std::strtoul(tag.c_str() + 1, nullptr, 10));
            if (eq != "=" || r.index >= 32 || (r.kind == 'r' && r.index == 1) || !parse_value(v, r.relative, r.value) ||
                (r.relative && r.kind != 'r')) {
                error("register: rN = <value> (not r1), fN = <hex bits>, pN = <hex bits>");
                continue;
            }
            c.regs.push_back(r);
        } else {
            error("unknown line");
        }
    }
}

// Every *.txt file of the folder, in name order.
void load_synthetic(const char* dir) {
    s_synthetic_dir = dir;
    std::vector<std::filesystem::path> files;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(s_synthetic_dir, error))
        if (entry.is_regular_file() && entry.path().extension() == ".txt")
            files.push_back(entry.path());
    if (error) {
        s_synthetic_errors.push_back(s_synthetic_dir + ": cannot list the folder");
        return;
    }
    std::sort(files.begin(), files.end());
    for (const auto& file : files) {
        std::ifstream raw(file, std::ios::binary);
        std::string content((std::istreambuf_iterator<char>(raw)), std::istreambuf_iterator<char>());
        std::string normalized;
        normalized.reserve(content.size());
        for (std::size_t i = 0; i < content.size(); i++)
            if (!(content[i] == '\r' && i + 1 < content.size() && content[i + 1] == '\n'))
                normalized.push_back(content[i]);
        const std::string name = file.filename().string();
        const char zero = 0;
        s_synthetic_content = oracle::fnv1a(s_synthetic_content, name.data(), name.size());
        s_synthetic_content = oracle::fnv1a(s_synthetic_content, &zero, 1);
        s_synthetic_content = oracle::fnv1a(s_synthetic_content, normalized.data(), normalized.size());
        s_synthetic_content = oracle::fnv1a(s_synthetic_content, &zero, 1);
        load_synthetic_file(file.string());
    }
}

// --- one comparison ------------------------------------------------------------------------------------------------

u64 result_key_hash(const std::vector<u8>& blocks) {
    return oracle::fnv1a(oracle::fnv_offset, blocks.data(), blocks.size());
}

std::pair<u64, u64> result_of(const reg_state& r, u8 kind) {
    switch (kind) {
    case oracle::result_word:
    case oracle::result_memory:
        return {r.gpr[3], 0};
    case oracle::result_pair:
        return {r.gpr[3], r.gpr[4]};
    case oracle::result_f32:
        return {r.fpr[1], r.ps1[1]};
    case oracle::result_f64:
        return {r.fpr[1], 0};
    default:
        return {0, 0};
    }
}

void mark_not_comparable(function_state& f, leaf_state state, const char* reason) {
    f.leaf = state;
    std::snprintf(f.leaf_reason, sizeof(f.leaf_reason), "%s", reason);
}

// Runs the original then the decompiled version from the current CPU state and compares them. `synthetic`: label of a
// synthetic case (everything is undone afterwards; the caller restores R0) or nullptr for a real call (the game keeps
// the original's results). True if compared.
bool compare_call(GcrtCpu* g, function_state& f, void (*invoke)(const registers&), const oracle_signature& signature,
                  const char* synthetic, u32 dead_stack) {
    CPUState* c = &g->state;
    auto not_compared = [&]() {
        if (synthetic)
            f.synthetic_not_compared++;
        else
            f.not_compared++;
        return false;
    };

    // 1-2. Original, with the write journal, the block hooks and the stores outside RAM watched.
    const cpu_snapshot r0 = take(c);
    s_original_writes.clear();
    s_calls.clear();
    s_call_ends.clear();
    s_original_live.clear();
    s_frame_stores = frame_stores{};
    s_frame_given = false;
    s_synthetic_call_missing = false;
    s_original_no_return = false;
    s_fpu_switch_in_original = false;
    s_entry_r1 = r0.regs.gpr[1];
    s_entry_lr = 0;
    s_entry_lr_wanted = true;
    s_compare_dead_stack = dead_stack;
    const u64 refused_before = f.refused_switches;
    std::fill(f.call_blocks.begin(), f.call_blocks.end(), u8{0});
    std::fill(f.call_dead.begin(), f.call_dead.end(), u8{0});
    attach_journal(&s_original_writes, true);
    s_external_writes = 0;
    s_external_write = c->external_write;
    s_external_write32 = c->external_write32;
    c->external_write = &external_write;
    c->external_write32 = &external_write32;
    s_ring_checked = g->ring_pos;
    s_depth++;
    s_running = &f;
    s_in_original = true;
    bypass_address = f.address;
    s_original_ee = (r0.msr & k_msr_ee) != 0;
    const u64 parks_before = gcrt_guest_fibers_parks();
    const bool returned = run_guest_masked(g, f.address, true);
    const bool parked = gcrt_guest_fibers_parks() != parks_before;
    if (returned)
        c->msr = (c->msr & ~k_msr_ee) | (s_original_ee ? k_msr_ee : 0u); // the EE F's callees left (R1)
    bypass_address = 0;
    s_entry_lr_wanted = false;
    s_in_original = false;
    s_running = nullptr;
    s_depth--;
    c->external_write = s_external_write;
    c->external_write32 = s_external_write32;
    if (s_reattached)
        f.journal_reattached++;
    detach_journal();
    s_original_writes.finish(&read_byte);
    const std::vector<byte_write> w1 = s_original_writes.bytes();
    auto undo_original = [&]() {
        for (const byte_write& b : w1)
            write_byte(b.address, b.before);
    };
    if (!returned) {
        // Issue #52: the original (or one of its callees) waited for an interrupt or another thread inside the
        // nested run, where neither can come; the held-interrupt limit set in gcrt_decomp_oracle_configure stopped it
        // instead of the 200 M-block budget. The run then stops (the original cannot be resumed half-way).
        if (g->stop == GCRT_STOP_HELD_INTERRUPT)
            mark_not_comparable(f, leaf_unsupported,
                                "the original's nested run held an interrupt for more than 1 guest second");
        if (synthetic)
            undo_original();
        return not_compared();
    }
    if (parked) {
        // Other threads ran during a callee (see "Guest fibers" at the top): counted apart. A synthetic case simulates
        // its callees and cannot be parked; if it were, everything is undone as for any case not compared.
        if (synthetic)
            undo_original();
        else
            f.parked_in_original++;
        return not_compared(); // real call: registers and memory are the original's (and the other threads')
    }
    if (s_external_writes) {
        // A store to a hardware register cannot be undone, and the decompiled version cannot be compared on it.
        char reason[112];
        std::snprintf(reason, sizeof(reason), "the original wrote outside RAM at %08X (%llu stores): not comparable",
                      static_cast<unsigned>(s_first_external), static_cast<unsigned long long>(s_external_writes));
        mark_not_comparable(f, leaf_unsupported, reason);
        if (synthetic)
            undo_original();
        return not_compared();
    }
    if (f.refused_switches != refused_before) {
        // A thread switch the game would have made was refused in the nested run: the original did not behave as in
        // the game; nothing of this run is evidence.
        mark_not_comparable(f, leaf_unsupported, "a thread switch was refused during the original's nested run");
        if (synthetic)
            undo_original();
        return not_compared();
    }
    if (s_synthetic_call_missing) {
        if (synthetic)
            undo_original();
        std::fprintf(stderr, "gc_oracle: %s synthetic %s: the original made more calls than the case's `call` lines\n",
                     f.name, synthetic ? synthetic : "?");
        return not_compared();
    }
    check_history(g, f, s_ring_checked, g->ring_pos);
    if (!comparable(f.leaf)) {
        if (synthetic)
            undo_original();
        return not_compared(); // real call: registers and memory are the original's
    }
    if (s_fpu_switch_in_original) {
        if (synthetic)
            undo_original();
        else
            f.fpu_reclaimed_in_original++;
        return not_compared(); // real call: registers and memory are the original's
    }
    if (!f.call_blocks.empty())
        f.call_blocks[0] = 1; // the entry block ran (the original returned); it has no block hook of its own
    const cpu_snapshot r1 = take(c);

    // 3. Back to the starting state, then the decompiled version under the observer (and the journal, for guest code
    // it would call).
    undo_original();
    put(c, r0);
    decompiled_observer observer;
    oracle::write_set journaled;
    gc::memory_observer* previous = gc::set_memory_observer(&observer);
    attach_journal(&observer.writes);
    s_journal_seen = &journaled;
    const u64 guest_calls_before = guest_calls;
    const u64 divergences_before = gc::fp::detail::fmadds_dolphin_divergences;
    s_call_diffs.clear();
    s_replay_index = 0;
    s_frame_pairs.clear();
    s_theirs_live.clear();
    s_mine_live.clear();
    s_observer = &observer;
    s_depth++;
    s_running = &f;
    s_replaying = true;
    bool decompiled_no_return = false;
    u32 no_return_target = 0;
    const u64 claims_before = gc::abi::detail::fpu_claim_cycles();
    try {
        // The walk of the original's path (gc_path.h), as the gateway does it in production.
        const export_record* record = gc::abi::find(f.address);
        const gc::abi::detail::path_scope path(record && record->cost ? *record->cost : s_no_cost, false);
        const gc::abi::detail::paired_scope pairs(record && record->cost ? record->cost->paired_fprs : 0u);
        invoke(registers_of(g));
        if (path.walk.graph)
            s_path_last = path_result{true, gc::abi::detail::path_complete(path.walk),
                                      path.walk.cycles + s_test_path_skew,
                                      path.walk.steps};
    } catch (const no_return_reached& e) {
        // The decompiled version called a function that does not return (gc::abi::call_no_return), after its call
        // was compared and replayed: it stops there (see "Calls that do not return"). The unwinding closed the walk
        // of its path unfinished; no cost by path is checked for this call, as the gateway charges none for it
        // (gc_abi.h entry).
        decompiled_no_return = true;
        no_return_target = e.address;
        s_path_last = path_result{};
    }
    s_claim_cycles = oracle::claim_cycles((r0.msr & k_msr_fp) == 0, (r1.msr & k_msr_fp) != 0,
                                          gc::abi::detail::fpu_claim_cycles() - claims_before);
    s_replaying = false;
    s_running = nullptr;
    s_depth--;
    s_observer = nullptr;
    if (s_replay_index < s_calls.size())
        s_call_diffs.push_back(difference{"calls-missing", s_calls[s_replay_index].target,
                                          static_cast<u64>(s_calls.size()), static_cast<u64>(s_replay_index)});
    const bool fmadds_divergent = gc::fp::detail::fmadds_dolphin_divergences != divergences_before;
    s_journal_seen = nullptr;
    detach_journal();
    gc::set_memory_observer(previous);
    const cpu_snapshot r2 = take(c);
    observer.writes.finish(&read_byte);
    observer.observed.finish(&read_byte);
    journaled.finish(&read_byte);
    const std::vector<byte_write>& w2 = observer.writes.bytes();
    // Self-check of the undo: a byte both versions wrote had, before the decompiled version, the value it had before
    // the original (both sorted by address).
    for (std::size_t i = 0, j = 0; i < w1.size() && j < w2.size();) {
        if (w1[i].address < w2[j].address)
            i++;
        else if (w2[j].address < w1[i].address)
            j++;
        else {
            if (w1[i].before != w2[j].before) {
                f.restore_errors++;
                break;
            }
            i++, j++;
        }
    }
    auto finish = [&]() {
        // 5. Undo the decompiled version; a real call goes on with the original's results.
        for (const byte_write& b : w2)
            write_byte(b.address, b.before);
        if (synthetic) {
            put(c, r0);
            return;
        }
        for (const byte_write& b : w1)
            write_byte(b.address, b.after);
        put(c, r1);
        // Self-check of the redo: the game goes on with exactly the bytes the original wrote.
        for (const byte_write& b : w1)
            if (read_byte(b.address) != b.after) {
                f.restore_errors++;
                break;
            }
    };
    if (guest_calls != guest_calls_before || !comparable(f.leaf)) {
        if (comparable(f.leaf))
            mark_not_comparable(f, leaf_no, "the decompiled version ran guest code outside the replay of its calls");
        finish();
        return not_compared();
    }

    // 4. Comparison.
    std::vector<difference> diffs;
    // Calls that do not return: both sides ended at one, registers not compared (the original's own registers stand
    // for both); one side only, a difference.
    const bool original_no_return = s_original_no_return;
    const bool both_no_return = original_no_return && decompiled_no_return;
    if (original_no_return != decompiled_no_return)
        diffs.push_back(difference{"no-return", 0, original_no_return ? 1u : 0u, decompiled_no_return ? 1u : 0u});
    // The LR save word: the original's store of the LR it was entered with is left out for a function with call sites
    // only (gc_oracle_compare.h lr_save_rule; s_entry_lr = 0 if its entry was not seen: never left out then).
    oracle::compare(r1.regs, both_no_return ? r1.regs : r2.regs, signature.result_kind, r0.regs.gpr[1], w1, w2, diffs,
                    dead_stack,
                    oracle::lr_save_rule{!f.call_sites.empty() && s_entry_lr != 0, s_entry_lr});
    // The calls: target, arguments and memory at each call, extra or missing calls (replay_call).
    diffs.insert(diffs.end(), s_call_diffs.begin(), s_call_diffs.end());
    // Side effects of the stores on the CPU layer, which the comparison of the bytes does not see: the lwarx
    // reservation (cleared by a store to the reserved block), and the write journal, which must be told of every store
    // of the decompiled code as it is of every store of the original (both sorted by address).
    if (r1.reserve_valid != r2.reserve_valid)
        diffs.push_back(difference{"reservation", r0.reserve_addr, r1.reserve_valid ? 1u : 0u,
                                   r2.reserve_valid ? 1u : 0u});
    {
        const std::vector<byte_write>& seen = journaled.bytes();
        std::size_t j = 0;
        for (const byte_write& b : observer.observed.bytes()) {
            while (j < seen.size() && seen[j].address < b.address)
                j++;
            if (j == seen.size() || seen[j].address != b.address) {
                diffs.push_back(difference{"unjournaled", b.address, 0, 0});
                break; // one is enough: the store hook is missing or bypassed
            }
        }
    }

    // Coverage and results (compared calls only).
    f.fmadds_dolphin_divergent += fmadds_divergent;
    f.frame_pointer_words += s_frame_pairs.pointer_words;
    f.frame_objects_by_pointer += s_frame_pairs.by_pointer;
    f.frame_arguments_inside += s_frame_pairs.inside;
    for (std::size_t i = 0; i < f.call_blocks.size(); i++) {
        f.block_hits[i] += f.call_blocks[i];
        if (synthetic)
            f.synthetic_block_hits[i] += f.call_blocks[i];
    }
    f.recorded_calls += s_calls.size();
    f.max_calls = std::max<u64>(f.max_calls, s_calls.size());
    for (std::size_t i = 0; i < f.call_dead.size(); i++)
        f.dead_block_hits[i] += f.call_dead[i];
    if (f.paths.size() < (1u << 16))
        f.paths.insert(result_key_hash(f.call_blocks));
    if (f.results.size() < 4096 && !both_no_return) // a case ended at a no-return call has no result
        f.results.insert(result_of(r1.regs, signature.result_kind));

    // 6. Fingerprint of the starting state: argument registers and the bytes the decompiled version read.
    u64 h = oracle::fnv_offset;
    for (unsigned i = 0; i < 32; i++)
        if (signature.argument_gprs & (1u << i))
            h = oracle::fnv1a(h, &r0.regs.gpr[i], 4);
    for (unsigned i = 0; i < 32; i++)
        if (signature.argument_fprs & (1u << i))
            h = oracle::fnv1a(h, &r0.regs.fpr[i], 8);
    for (const call_record& k : s_calls) {
        // What each callee returned is an input of the rest of the function.
        h = oracle::fnv1a(h, &k.target, 4);
        h = oracle::fnv1a(h, &k.after.gpr[3], 8);
        h = oracle::fnv1a(h, &k.after.fpr[1], 8);
    }
    for (const read_record& r : observer.reads) {
        h = oracle::fnv1a(h, &r.address, 4);
        h = oracle::fnv1a(h, &r.size, 4);
        h = oracle::fnv1a(h, &r.value, 8);
    }
    bool is_new = false;
    if (synthetic) {
        f.synthetic_compared++;
        if (both_no_return) {
            f.synthetic_no_return++;
            std::fprintf(stderr,
                         "gc_oracle: %s (%s %08X) synthetic %s: both versions ended at the call to %08X, which does not "
                         "return ([decomp] no_return): memory and calls compared, registers not; %zu differences\n",
                         f.name, s_version, static_cast<unsigned>(f.address), synthetic,
                         static_cast<unsigned>(no_return_target), diffs.size());
        }
    } else {
        f.compared++;
        is_new = f.fingerprints.size() < (1u << 20) && f.fingerprints.insert(h).second;
    }
    if (!diffs.empty()) {
        bool new_bad = true;
        if (synthetic)
            f.synthetic_mismatches++;
        else {
            f.mismatches++;
            new_bad = f.bad_fingerprints.insert(h).second;
        }
        if (f.printed < 4 || synthetic) {
            f.printed++;
            std::fprintf(stderr, "gc_oracle: MISMATCH %s (%s %08X)%s%s, entry r3=%08X r4=%08X r5=%08X f1=%016llX:",
                         f.name, s_version, static_cast<unsigned>(f.address), synthetic ? " synthetic " : "",
                         synthetic ? synthetic : "", static_cast<unsigned>(r0.regs.gpr[3]),
                         static_cast<unsigned>(r0.regs.gpr[4]), static_cast<unsigned>(r0.regs.gpr[5]),
                         static_cast<unsigned long long>(r0.regs.fpr[1]));
            for (std::size_t i = 0; i < diffs.size() && i < 6; i++) {
                char text[160];
                oracle::describe(diffs[i], text, sizeof(text));
                std::fprintf(stderr, "%s %s", i ? ";" : "", text);
            }
            std::fprintf(stderr, "%s\n", diffs.size() > 6 ? "; ..." : "");
        }
        if (new_bad && (synthetic || f.bad_fingerprints.size() <= 16))
            print_case("mismatch", f, h, signature.result_kind, r0.regs, observer.reads, r1.regs, w1, &r2.regs, &w2,
                       &diffs, synthetic, dead_stack);
    } else if (synthetic || (is_new && f.stored < s_case_limit)) {
        if (!synthetic)
            f.stored++;
        print_case("case", f, h, signature.result_kind, r0.regs, observer.reads, r1.regs, w1, nullptr, nullptr,
                   nullptr, synthetic, dead_stack);
    }
    finish();
    return true;
}

// Synthetic cases of `f`, from the current state (a real call of f, before it is handled): each one in a scratch area
// of the dead stack, everything put back afterwards.
void run_synthetic(GcrtCpu* g, function_state& f, void (*invoke)(const registers&),
                   const oracle_signature& signature) {
    f.synthetic_done = true;
    if (f.synthetic.empty())
        return;
    CPUState* c = &g->state;
    const cpu_snapshot saved = take(c);
    // Scratch area: 0x800 bytes under the caller's r1 (dead stack), the case's r1 0x100 bytes under it.
    const u32 base = (oracle::canonical_address(saved.regs.gpr[1]) - 0x800u) & ~0xFFu;
    const u32 save_from = base - 0x400u, save_size = 0x800u;
    std::vector<u8> saved_bytes(save_size);
    for (u32 i = 0; i < save_size; i++)
        saved_bytes[i] = read_byte(save_from + i);
    for (const synthetic_case& sc : f.synthetic) {
        for (u32 i = 0; i < sc.area; i++)
            write_byte(base + i, 0);
        for (const auto& m : sc.mem) {
            const u64 v = static_cast<u64>(m.relative ? static_cast<s64>(base) + m.value : m.value);
            for (u32 i = 0; i < m.size; i++)
                write_byte(base + m.offset + i, static_cast<u8>(v >> (8u * (m.size - 1u - i))));
        }
        put(c, saved);
        c->gpr[1] = base - 0x100u;
        for (const auto& r : sc.regs) {
            const u64 v = static_cast<u64>(r.relative ? static_cast<s64>(base) + r.value : r.value);
            if (r.kind == 'r')
                c->gpr[r.index] = static_cast<u32>(v);
            else if (r.kind == 'f')
                std::memcpy(&c->fpr[r.index], &v, sizeof(v));
            else
                std::memcpy(&c->ps1[r.index], &v, sizeof(v));
        }
        if (sc.reserve) {
            c->reserve_addr = static_cast<u32>(sc.reserve_relative ? static_cast<s64>(base) + sc.reserve_value
                                                                   : sc.reserve_value);
            c->reserve_valid = true;
        }
        s_synthetic_case = &sc;
        s_synthetic_base = base;
        // Cost by path on the case (gc_path.h): the exclusive cycles of the original's run (its calls are simulated
        // in a synthetic case, they run no guest code) against the cost of the decompiled version's walk, as for the
        // game's calls (oracle_entry). One line per case, for the coverage of the original's paths.
        const u64 cycles_before = g->cycles;
        s_callee_cycles = s_claim_cycles = 0;
        s_cost_start = cycles_before;
        s_path_last = path_result{};
        const bool compared = compare_call(g, f, invoke, signature, sc.label.c_str(), synthetic_dead_stack);
        if (compared && s_path_last.walked) {
            const u64 spent = oracle::exclusive_cycles(g->cycles - cycles_before, s_callee_cycles, s_claim_cycles);
            const bool same = s_path_last.complete && s_path_last.cycles == spent;
            f.synthetic_path_checked++;
            if (!same)
                f.synthetic_path_mismatches++;
            std::fprintf(stdout, "ORACLE-PATH-CASE %s %s %s original=%llu path=%llu steps=%u walk=%s%s\n", f.name,
                         s_version, sc.label.c_str(), static_cast<unsigned long long>(spent),
                         static_cast<unsigned long long>(s_path_last.cycles), s_path_last.steps,
                         s_path_last.complete ? "complete" : "incomplete", same ? "" : " MISMATCH");
        }
        s_path_last = path_result{};
        s_synthetic_case = nullptr;
        for (u32 i = 0; i < save_size; i++)
            write_byte(save_from + i, saved_bytes[i]);
        put(c, saved);
        if (!comparable(f.leaf))
            break;
    }
}

void initialize() {
    s_initialized = true;
    if (const char* n = std::getenv("GCRT_DECOMP_ORACLE_CASES"); n && n[0])
        s_case_limit = std::strtoull(n, nullptr, 0);
    if (const char* n = std::getenv("GCRT_DECOMP_ORACLE_DEAD_STACK"); n && n[0])
        s_dead_stack = static_cast<u32>(std::strtoul(n, nullptr, 0));
    if (const char* n = std::getenv("GCRT_DECOMP_ORACLE_TEST_DETACHING_JOURNAL"); n && n[0])
        s_test_detaching_journal = static_cast<unsigned>(std::strtoul(n, nullptr, 0));
    if (const char* n = std::getenv("GCRT_DECOMP_ORACLE_TEST_NO_STORE_HOOK"); n && n[0])
        s_test_no_store_hook = static_cast<unsigned>(std::strtoul(n, nullptr, 0));
    if (s_test_no_store_hook)
        gc::set_guest_store_hook(nullptr); // the stores of decompiled code bypass the CPU layer, as before mission 8
    if (const char* n = std::getenv("GCRT_DECOMP_ORACLE_TEST_FREE_ORIGINAL"); n && n[0])
        s_test_free_original = static_cast<unsigned>(std::strtoul(n, nullptr, 0));
    if (s_test_free_original)
        std::fprintf(stderr, "gc_oracle: TEST: the cycles of the oracle's runs of the originals are not charged\n");
    if (const char* n = std::getenv("GCRT_DECOMP_ORACLE_CHECK_WRITES"); n && n[0])
        s_check_writes = std::strtoul(n, nullptr, 0) != 0;
    if (const char* n = std::getenv("GCRT_DECOMP_ORACLE_TEST_PATH_SKEW"); n && n[0])
        s_test_path_skew = std::strtoull(n, nullptr, 0);
    if (s_test_path_skew)
        std::fprintf(stderr, "gc_oracle: TEST: %llu cycles added to every cost by path before its check\n",
                     static_cast<unsigned long long>(s_test_path_skew));
    if (const char* dir = std::getenv("GCRT_DECOMP_ORACLE_SYNTHETIC"); dir && dir[0])
        load_synthetic(dir);
    for (const std::string& e : s_synthetic_errors)
        std::fprintf(stderr, "gc_oracle: synthetic cases: %s\n", e.c_str());
    if (const char* dir = std::getenv("GCRT_DECOMP_ORACLE_OUT"); dir && dir[0]) {
        char name[96];
        const int pid = static_cast<int>(GC_ORACLE_GETPID());
        const long long started = static_cast<long long>(std::time(nullptr));
        std::snprintf(name, sizeof(name), "/oracle-%s-%d-%lld.jsonl", s_version, pid, started);
        // Run identifier: process, start time and a high-resolution clock reading (two runs never share one, a copy
        // of a result file keeps it).
        char run[80];
        std::snprintf(run, sizeof(run), "%d-%lld-%016llX", pid, started,
                      static_cast<unsigned long long>(
                          std::chrono::high_resolution_clock::now().time_since_epoch().count()));
        s_out_path = std::string(dir) + name;
        s_out = std::fopen(s_out_path.c_str(), "w");
        if (!s_out)
            std::fprintf(stderr, "gc_oracle: cannot write %s: no report file\n", s_out_path.c_str());
        else {
            std::fprintf(s_out,
                         "{\"kind\":\"header\",\"version\":\"%s\",\"run\":\"%s\",\"functions\":%zu,\"negative\":%s,"
                         "\"sources\":\"%s\",\"dead_stack\":\"%08X\",\"synthetic_dead_stack\":\"%08X\","
                         "\"case_limit\":%llu,\"crosscheck\":%s,\"synthetic_cases\":%u,\"synthetic_content\":\"%016llX\","
                         "\"synthetic_errors\":%zu,\"test_detaching_journal\":%u,\"test_no_store_hook\":%u,"
                         "\"synthetic_skipped\":%u,\"synthetic_skipped_functions\":{",
                         s_version, run, s_functions.size(), negative_build ? "true" : "false", s_sources_hash,
                         static_cast<unsigned>(s_dead_stack), static_cast<unsigned>(synthetic_dead_stack),
                         static_cast<unsigned long long>(s_case_limit), crosscheck_enabled ? "true" : "false",
                         s_synthetic_loaded, static_cast<unsigned long long>(s_synthetic_content),
                         s_synthetic_errors.size(), s_test_detaching_journal, s_test_no_store_hook,
                         s_synthetic_skipped_count);
            for (std::size_t i = 0; i < s_synthetic_skipped.size(); i++) {
                // Identifier characters only (the name comes from a case file): anything else is written as '?'.
                std::string name = s_synthetic_skipped[i].first;
                for (char& ch : name)
                    if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_'))
                        ch = '?';
                std::fprintf(s_out, "%s\"%s\":%u", i ? "," : "", name.c_str(), s_synthetic_skipped[i].second);
            }
            std::fprintf(s_out, "}}\n");
            std::fflush(s_out);
        }
    }
    std::fprintf(stderr, "gc_oracle: %zu decompiled functions compared with their recompiled originals (%s), %u "
                         "synthetic cases (%u skipped: function not built)%s%s\n",
                 s_functions.size(), s_version, s_synthetic_loaded, s_synthetic_skipped_count,
                 s_out ? ", report " : "", s_out ? s_out_path.c_str() : "");
    std::atexit(&report_at_exit);
}

} // namespace

bool oracle_entry(GcrtCpu* g, u32 address, void (*invoke)(const registers&), const oracle_signature& signature) {
    // GCRT_DECOMP_ORACLE_TEST_PRODUCTION=1 (test only): nothing is compared, every decompiled function runs as in a
    // production executable (its guest calls through run_guest_call, its cost charged by the gateway), in an oracle
    // executable whose other hooks are those of the comparison: measures the production path of a test function
    // (oracle_tests), which production builds never compile (issue #68).
    static const bool test_production = [] {
        const char* v = std::getenv("GCRT_DECOMP_ORACLE_TEST_PRODUCTION");
        if (v && v[0] == '1') {
            std::fprintf(stderr, "gc_oracle: GCRT_DECOMP_ORACLE_TEST_PRODUCTION=1 (test only): no comparison, the "
                                 "decompiled functions run as in production\n");
            return true;
        }
        return false;
    }();
    if (test_production)
        return false;
    if (s_depth) {
        // Inside a recorded callee (its nested run): it runs as its ORIGINAL, as everything the oracle runs for the
        // game (returning false here would run the decompiled version for real: its errors would reach the game and
        // the record of the caller's original, e.g. a wrong variant of the negative test).
        if (s_call_active) {
            const u32 outer_bypass = bypass_address;
            bypass_address = address;
            const u64 cycles_before = g->cycles;
            const u64 parks_before = gcrt_guest_fibers_parks();
            run_guest(g, address);
            bypass_address = outer_bypass;
            // A real game call of this function too (its caller is compared): its cost, kept apart, is exclusive
            // only for a function without call sites (its own calls are not recorded here), and only if no thread was
            // parked meanwhile (the cycles would include other threads').
            if (function_state* nested = find_function(address);
                nested && nested->call_sites.empty() && gcrt_guest_fibers_parks() == parks_before) {
                nested->cost_nested_calls++;
                nested->cost_nested_cycles += g->cycles - cycles_before;
            }
            return true;
        }
        // Another decompiled function reached during a comparison otherwise (no recorded call): the function being
        // compared cannot be compared.
        if (s_running && comparable(s_running->leaf)) {
            s_running->leaf = leaf_no;
            std::snprintf(s_running->leaf_reason, sizeof(s_running->leaf_reason),
                          "called the decompiled function at %08X", static_cast<unsigned>(address));
        }
        return false;
    }
    if (!s_initialized)
        initialize();
    function_state* f = find_function(address);
    if (!f)
        return false;
    CPUState* c = &g->state;
    if (s_test_free_original) {
        const u64 cycles = g->cycles, ticks = g->ticks, tb_synced = g->tb_synced;
        const auto timebase = c->timebase;
        s_test_free_original = 0; // the nested call below takes the normal path
        const bool handled = oracle_entry(g, address, invoke, signature);
        s_test_free_original = 1;
        g->cycles = cycles;
        g->ticks = ticks;
        g->tb_synced = tb_synced;
        c->timebase = timebase;
        return handled;
    }
    s_state = c;
    f->calls++;
    if (f->leaf == leaf_unknown)
        check_code(*f);
    if (comparable(f->leaf) && !f->synthetic_done)
        run_synthetic(g, *f, invoke, signature);
    // Exclusive guest cycles of this game call of the original: the cycles of the call (the decompiled version runs
    // natively and the calls it makes are replayed, not run: the difference is the original's, once an FPU switch of
    // the decompiled version is out, s_claim_cycles) minus those of the original's recorded calls (call_hook,
    // s_callee_cycles). A run that recorded nothing (not compared) is exclusive only for a function without call
    // sites; otherwise it is counted as unmeasured.
    const u64 cycles_before = g->cycles;
    const u64 parks_before = gcrt_guest_fibers_parks();
    s_callee_cycles = s_claim_cycles = 0;
    s_cost_start = cycles_before;
    auto note_cost = [&](bool calls_recorded) {
        // A thread parked during the call (guest fibers): its cycles include other threads'.
        if ((!calls_recorded && !f->call_sites.empty()) || gcrt_guest_fibers_parks() != parks_before) {
            f->cost_unmeasured++;
            return;
        }
        const u64 spent = oracle::exclusive_cycles(g->cycles - cycles_before, s_callee_cycles, s_claim_cycles);
        f->cost_callee_cycles += s_callee_cycles;
        f->cost_cycles += spent;
        f->cost_calls++;
        f->cost_min = std::min(f->cost_min, spent);
        f->cost_max = std::max(f->cost_max, spent);
        // Cost by path: the cycles the gateway would charge for this call against the original's.
        if (s_path_last.walked) {
            f->path_checked++;
            if (!s_path_last.complete || s_path_last.cycles != spent) {
                if (f->path_mismatches++ < 5)
                    std::fprintf(stderr, "gc_oracle: PATH COST MISMATCH %s: original %llu exclusive cycles, path "
                                         "%llu (%u outcomes marked, walk %s)\n", f->name,
                                 static_cast<unsigned long long>(spent),
                                 static_cast<unsigned long long>(s_path_last.cycles), s_path_last.steps,
                                 s_path_last.complete ? "complete" : "incomplete");
            }
        }
    };
    s_path_last = path_result{};
    if (!comparable(f->leaf)) {
        // Not comparable: the original runs alone (the game keeps its results).
        f->not_compared++;
        bypass_address = address;
        run_guest(g, address);
        bypass_address = 0;
        note_cost(false);
        return true;
    }
    // A compared call had all its calls recorded (a transfer the build did not hook, seen by check_history, makes the
    // call not compared: its cycles were not taken out).
    const bool compared = compare_call(g, *f, invoke, signature, nullptr, s_dead_stack);
    note_cost(compared);
    return true; // registers and memory are the original's
}

bool oracle_is_replaying() noexcept {
    return s_replaying;
}


void oracle_bypassed_entry(u32 lr) noexcept {
    // The first declined entry after compare_call armed it is the compared original's own (its nested run starts at
    // its address); later ones are functions reached inside recorded callees.
    if (s_entry_lr_wanted) {
        s_entry_lr = lr;
        s_entry_lr_wanted = false;
    }
}

// A call of the decompiled version being compared (run_guest): compared with the next call the original made, then
// replayed instead of run (see "Calls" at the top). False when no comparison runs: the call is made as usual.
bool oracle_replay_call(GcrtCpu* g, u32 address, u32 argument_gprs, u32 argument_fprs) noexcept {
    if (!s_replaying || !s_running)
        return false;
    CPUState* c = &g->state;
    const std::size_t index = s_replay_index++;
    const u32 target = oracle::canonical_address(address);
    char what[16];
    if (index >= s_calls.size()) {
        std::snprintf(what, sizeof(what), "call%zu+", index);
        s_call_diffs.push_back(difference{"", target, 0, target});
        std::snprintf(s_call_diffs.back().what, sizeof(what), "%s", what);
        return true; // an extra call: not run (its result registers keep their values)
    }
    const call_record& k = s_calls[index];
    if (k.target != target) {
        std::snprintf(what, sizeof(what), "call%zu", index);
        s_call_diffs.push_back(difference{"", target, k.target, target});
        std::snprintf(s_call_diffs.back().what, sizeof(what), "%s", what);
    }
    // Calls before the end (issue #68): the prefix the gateway charges before this call in production (the walk of the
    // decompiled version, compare_call) against the original's cycles up to its call instruction. Checked when the
    // walk has a graph; reported as a summary line, not as a difference of the call (the results are not concerned).
    if (gc::abi::detail::current_path && gc::abi::detail::current_path->graph) {
        u64 prefix = 0;
        const bool known = gc::abi::detail::call_prefix(*gc::abi::detail::current_path, address, prefix);
        s_running->prefix_checked++;
        if (!known || prefix != k.prefix) {
            if (s_running->prefix_mismatches++ < 5)
                std::fprintf(stderr, "gc_oracle: PREFIX MISMATCH %s call %zu to %08X (site %08X): original %llu cycles "
                                     "before the call, gateway %s%llu\n", s_running->name, index,
                             static_cast<unsigned>(target), static_cast<unsigned>(k.site),
                             static_cast<unsigned long long>(k.prefix), known ? "" : "unknown (no call site matched) ",
                             static_cast<unsigned long long>(prefix));
        }
    }
    // Arguments in a guest frame (gc_oracle_compare.h): a slot of the decompiled version's frame against a pointer
    // into the original's frame, compared by content; any other register by value. All these arguments are paired
    // first: the pointers inside one of them may point into another.
    auto slot_of = [](u32 a, oracle::pointee_pair& slot) {
        if (!guest_frame::slot_containing(a, slot.decompiled, slot.size, slot.frame))
            return false;
        slot.decompiled = oracle::canonical_address(slot.decompiled);
        return true;
    };
    s_frame_pairs.keep([&](const oracle::pointee_pair& p) {
        oracle::pointee_pair slot;
        return slot_of(p.decompiled, slot) && slot.frame == p.frame;
    });
    s_frame_pairs.call = static_cast<u32>(index);
    constexpr unsigned argument_count = oracle::first_stack_register + oracle::max_stack_words;
    u32 values[argument_count] = {}; // r3..r10, then the words on the stack
    u32 original_values[argument_count] = {};
    for (unsigned r = 3; r < argument_count; r++) {
        const unsigned word = r - oracle::first_stack_register;
        const bool on_stack = r >= oracle::first_stack_register;
        values[r] = !on_stack ? c->gpr[r] : read_word(oracle::stack_word_address(c->gpr[1], word));
        original_values[r] = !on_stack ? k.before.gpr[r] : k.stack.words[word];
    }
    oracle::pointee_pair arguments[argument_count]; // by register; size 0: compared by value
    for (const oracle::frame_pointee& p : k.pointees) {
        oracle::pointee_pair& a = arguments[p.reg];
        if (!((argument_gprs >> p.reg) & 1u) || !guest_frame::slot_size(values[p.reg]))
            continue;
        slot_of(values[p.reg], a);
        a.original = p.address;
        a.argument = true;
        a.size = std::min(a.size, oracle::canonical_address(s_entry_r1) - p.address);
        if (!s_frame_pairs.add(a, &k.frame))
            a.size = 0; // not the object the same pointer stood for before: the two addresses are the difference
    }
    // Then the pointers inside a slot, once the objects given by their first byte are paired.
    for (const oracle::frame_pointee& p : k.pointees) {
        const u32 value = values[p.reg];
        if (!((argument_gprs >> p.reg) & 1u) || guest_frame::slot_size(value))
            continue;
        if (value != oracle::canonical_address(value) || original_values[p.reg] != p.address)
            continue; // not two cached-memory addresses (as frame_pairs::translate)
        if (const oracle::pointee_pair* object = s_frame_pairs.given_inside(p.address, value, k.frame.start))
            arguments[p.reg] = *object;
    }
    for (unsigned r = 3; r < argument_count; r++) {
        if (!((argument_gprs >> r) & 1u))
            continue;
        const auto [letter, number] = oracle::name_of_argument(r);
        if (arguments[r].size) {
            if (const oracle::pointee_difference d =
                    oracle::compare_pointee(k.frame, arguments[r], k.before.gpr[1], s_entry_r1, slot_of, &read_byte,
                                            s_frame_pairs);
                d.address) {
                std::snprintf(what, sizeof(what), "call%zu.%c%u*", index, letter, number);
                s_call_diffs.push_back(difference{"", d.address, d.original, d.decompiled});
                std::snprintf(s_call_diffs.back().what, sizeof(what), "%s", what);
            }
            continue;
        }
        if (arguments[r].original || values[r] != original_values[r]) {
            std::snprintf(what, sizeof(what), "call%zu.%c%u", index, letter, number);
            s_call_diffs.push_back(difference{"", target, original_values[r], values[r]});
            std::snprintf(s_call_diffs.back().what, sizeof(what), "%s", what);
        }
    }
    s_running->stack_words_unchecked += !k.stack.callee.known;
    if (const u32 word = oracle::missing_word(k.stack, argument_gprs); word < oracle::max_stack_words) {
        std::snprintf(what, sizeof(what), "call%zu.s%u-", index, 8u + 4u * word);
        s_call_diffs.push_back(difference{"", target, k.stack.words[word], oracle::not_written});
        std::snprintf(s_call_diffs.back().what, sizeof(what), "%s", what);
    }
    // What the callee used of the original's frame outside every object it has a way to (one difference per call).
    if (!k.frame.bytes.empty())
        s_frame_pairs.reach(k.frame, k.before.gpr[1], s_entry_r1, slot_of, &read_byte);
    if (const oracle::frame_overrun o =
            oracle::find_overrun(k.frame, k.callee_writes, k.before.gpr[1] + 4u * k.stack.followed(), s_entry_r1,
                                 s_frame_pairs);
        o.address) {
        const oracle::frame_pointee* below = nullptr; // the argument that points nearest under it
        for (const oracle::frame_pointee& p : k.pointees)
            if (((argument_gprs >> p.reg) & 1u) && p.address <= o.address && (!below || p.address > below->address))
                below = &p;
        if (below)
            std::snprintf(what, sizeof(what), "call%zu.%c%u>", index, oracle::name_of_argument(below->reg).kind,
                          oracle::name_of_argument(below->reg).number);
        else
            std::snprintf(what, sizeof(what), "call%zu>", index);
        s_call_diffs.push_back(difference{"", o.address, o.value, oracle::not_written});
        std::snprintf(s_call_diffs.back().what, sizeof(what), "%s", what);
    }
    for (unsigned r = 1; r <= 8; r++) {
        u64 bits;
        std::memcpy(&bits, &c->fpr[r], sizeof(bits));
        if ((argument_fprs >> r) & 1u && bits != k.before.fpr[r]) {
            std::snprintf(what, sizeof(what), "call%zu.f%u", index, r);
            s_call_diffs.push_back(difference{"", target, k.before.fpr[r], bits});
            std::snprintf(s_call_diffs.back().what, sizeof(what), "%s", what);
        }
    }
    // Memory at the call: the bytes each side wrote so far (outside the dead stack), same rules as the final
    // comparison (written by one side only = a difference; the LR save word rule, gc_oracle_compare.h: a function
    // with a call site). The callee may read any of them.
    if (s_observer) {
        s_theirs_live.apply(k.written);
        update_live(s_mine_live, s_observer->writes);
        const std::vector<byte_write>& mine = s_mine_live.bytes();
        const std::vector<byte_write>& theirs = s_theirs_live.bytes();
        if (s_check_writes) {
            check_live(theirs, k.all_written, "original, replayed");
            check_live(mine, all_live_writes(s_observer->writes), "decompiled");
        }
        const bool mask_lr =
            oracle::lr_word_masked(oracle::lr_save_rule{s_entry_lr != 0, s_entry_lr}, theirs, s_entry_r1);
        // The FPU switch the gateway made and the original's callee has yet to make: left out here, where one side is
        // ahead of the other; the final comparison has these bytes, whether or not the callee makes the switch. Not a
        // byte the decompiled code itself stored (`observed`: the switch is not made through gc_mem.h): the callee's
        // switch would hide it from the final comparison.
        const bool switched = k.fpu.context && (c->msr & k_msr_fp) &&
                              oracle::canonical_address(read_word(oracle::fpu_switch::fpu_owner)) == k.fpu.context;
        std::size_t i = 0, j = 0;
        while (i < theirs.size() || j < mine.size()) {
            difference d{};
            if (j == mine.size() || (i < theirs.size() && theirs[i].address < mine[j].address)) {
                d.address = theirs[i].address, d.original = theirs[i].after, d.decompiled = oracle::not_written;
                i++;
                if (mask_lr && oracle::detail::in_lr_word(d.address, s_entry_r1))
                    continue;
            } else if (i == theirs.size() || mine[j].address < theirs[i].address) {
                d.address = mine[j].address, d.original = oracle::not_written, d.decompiled = mine[j].after;
                j++;
            } else {
                d.address = theirs[i].address, d.original = theirs[i].after, d.decompiled = mine[j].after;
                const bool same = theirs[i].after == mine[j].after;
                i++, j++;
                if (same)
                    continue;
            }
            if (switched && d.decompiled != oracle::not_written && k.fpu.stores(d.address) &&
                !s_observer->observed.holds(d.address))
                continue;
            std::snprintf(d.what, sizeof(d.what), "callmem%zu", index);
            s_call_diffs.push_back(d);
            break; // the first one tells
        }
        // Replay of the callee: its stores (added to the decompiled side's writes, so they are compared and undone).
        // With a guest frame open, its stores into the original's frame go to the slots or are dropped, and the
        // pointers it stores into a slot are translated (gc_oracle_compare.h replay_stores).
        oracle::replay_stores(k.callee_writes, s_frame_pairs, guest_frame::open(), s_entry_r1, s_compare_dead_stack,
                              [](u32 to, u8 value) {
                                  s_observer->writes.add(to, 1, read_byte(to));
                                  write_byte(to, value);
                              });
    }
    // Then the registers the callee may change (EABI volatile): r0, r3..r12, f0..f13, CR0, CR1, CR5..CR7, CTR, XER,
    // and the reservation; the preserved ones are left as they are (a callee that changed them shows in the final
    // comparison, since the original's final registers come after it), except the second half of f14..f31, which the
    // ABI does not cover (replay_preserved_ps1).
    c->gpr[0] = k.after.gpr[0];
    for (unsigned r = 3; r <= 12; r++) {
        c->gpr[r] = k.after.gpr[r];
        // A result that points into a paired object of the original's frame: the decompiled version's own copy of it.
        if (u32 to = 0; s_frame_pairs.translate(c->gpr[r], &to))
            c->gpr[r] = to;
    }
    for (unsigned r = 0; r <= 13; r++) {
        std::memcpy(&c->fpr[r], &k.after.fpr[r], sizeof(u64));
        std::memcpy(&c->ps1[r], &k.after.ps1[r], sizeof(u64));
    }
    u64 ps1[32];
    static_assert(sizeof(ps1) == sizeof(c->ps1));
    std::memcpy(ps1, c->ps1, sizeof(ps1));
    oracle::replay_preserved_ps1(k.before, k.after, ps1);
    std::memcpy(c->ps1, ps1, sizeof(ps1));
    if (k.fpu_changed_hands) {
        // The FPU changed hands inside the callee (e.g. it was the thread's first floating-point instruction since
        // another thread used the FPU): the OS's switch replaced f14..f31 and the FPSCR too, as it does in production
        // when the decompiled version makes the same call. Not the callee's own code: replayed, not compared.
        // shortcut: MSR[FP] alone, a callee that hands the FPU over and back (0 -> 1 -> 0) is missed; upgrade to the
        // FPU owner word if such a difference shows.
        for (unsigned r = 14; r <= 31; r++) {
            std::memcpy(&c->fpr[r], &k.after.fpr[r], sizeof(u64));
            std::memcpy(&c->ps1[r], &k.after.ps1[r], sizeof(u64));
        }
        c->fpscr = k.after.fpscr;
        c->msr = (c->msr & ~k_msr_fp) | k.msr_fp_after;
    }
    c->cr = (c->cr & oracle::preserved_cr_mask) | (k.after.cr & ~oracle::preserved_cr_mask);
    c->ctr = k.after.ctr;
    c->xer = k.after.xer;
    c->reserve_valid = k.reserve_valid_after;
    c->reserve_addr = k.reserve_addr_after;
    return true;
}

void oracle_declined_fpu(u32 address) noexcept {
    if (s_call_active)
        return; // inside a recorded callee: not the compared function's business
    if (s_depth) {
        // Reached during a comparison (in the original's nested run, or by guest code the decompiled version called):
        // the function being compared is not a leaf, as when oracle_entry is reached (the gateway declined first).
        if (s_running && comparable(s_running->leaf)) {
            s_running->leaf = leaf_no;
            std::snprintf(s_running->leaf_reason, sizeof(s_running->leaf_reason),
                          "called the decompiled function at %08X", static_cast<unsigned>(address));
        }
        return;
    }
    if (function_state* f = find_function(address))
        f->fpu_declined++;
}

} // namespace gc::abi::detail

#if defined(GC_DECOMP_ORACLE_NEGATIVE)
namespace gc::abi::testing {
void clobber_gpr(unsigned reg, u32 value) noexcept {
    if (GcrtCpu* g = detail::current_cpu(); g && reg < 32)
        g->state.gpr[reg] = value;
}
void clobber_cr(u32 value) noexcept {
    if (GcrtCpu* g = detail::current_cpu())
        g->state.cr = value;
}
void store_word_at_entry_sp(u32 offset, u32 value) noexcept {
    // r1 is the entry r1 while a decompiled function runs (the C++ never moves the guest stack pointer). Through
    // gc_mem.h, so that the oracle's observer sees the store as one of the decompiled version's.
    if (GcrtCpu* g = detail::current_cpu())
        gc::store(*gc::ptr_from_guest_address<gc::be<u32>>(g->state.gpr[1] + offset), value);
}
} // namespace gc::abi::testing
#endif

// Called by the registration table of an oracle build after gcrt_decomp_oracle_configure: the guest addresses of the
// functions that do not return ([decomp] no_return of the game, tools/build.py), see "Calls that do not return".
// Told by the recompiled code (gc_oracle_loads.h, "First access").
extern "C" {
GcOracleLoadWatch gc_oracle_load_watch = {0, 0};
void gc_oracle_load_seen(u32 address, u32 size) {
    using namespace gc::abi::detail;
    if (s_first_access)
        note_access(address & 0x3FFFFFFFu, size, gc::oracle::access_read);
}
void gc_oracle_load_unseen(void) {
    gc::abi::detail::s_unseen_loads++;
}
}

extern "C" void gcrt_decomp_oracle_no_return(const unsigned* addresses, unsigned count) {
    using namespace gc::abi::detail;
    s_no_return.clear();
    for (unsigned i = 0; i < count; i++)
        s_no_return.insert(gc::oracle::canonical_address(addresses[i]));
}

// Called by the registration table of an oracle build after gcrt_decomp_oracle_configure: `count` pairs, the guest address
// of a function and the words it reads of its stack arguments (tools/build.py; gc::abi::stack_words_unknown: not known).
extern "C" void gcrt_decomp_oracle_stack_reads(const unsigned* pairs, unsigned count) {
    using namespace gc::abi::detail;
    s_stack_reads.clear();
    for (unsigned i = 0; i < count; i++)
        s_stack_reads[gc::oracle::canonical_address(pairs[2 * i])] =
            pairs[2 * i + 1] <= gc::oracle::max_stack_words ? gc::oracle::stack_reads{pairs[2 * i + 1], true}
                                                            : gc::oracle::stack_reads{};
}

// Called by the registration table of an oracle build after gcrt_decomp_oracle_configure: the guest addresses where
// an output file of the recompiler starts inside an enabled function (tools/build.py), see call_hook.
extern "C" void gcrt_decomp_oracle_file_starts(const unsigned* addresses, unsigned count) {
    using namespace gc::abi::detail;
    s_file_starts.clear();
    for (unsigned i = 0; i < count; i++)
        s_file_starts.insert(gc::oracle::canonical_address(addresses[i]));
}

// Called by the registration table that tools/build.py generates for an oracle build, before
// gcrt_decomp_install_table: the version, the size and the basic blocks of each function (leaf check, block
// coverage), and the hash of the sources the executable was built from (header of the report file). A hook declining
// at once is registered at the start of every block but the entry (compiled by DolRecomp, tools/build.py).
extern "C" void gcrt_decomp_oracle_configure(GcrtCpu* g, const char* version, const unsigned* addresses,
                                             const unsigned* sizes, const char* const* names, unsigned count,
                                             const unsigned* block_first, const unsigned* blocks,
                                             const unsigned* call_first, const unsigned* calls,
                                             const char* sources_hash) {
    using namespace gc::abi::detail;
    s_version = version;
    s_sources_hash = sources_hash ? sources_hash : "";
    // Issue #52: a nested run (original of F, or a callee) that holds a due interrupt for more than 1 guest second
    // stops with GCRT_STOP_HELD_INTERRUPT (runtime/core/hle/native_irq.c) instead of exhausting its block budget;
    // compare_call marks F not comparable. The production gateway sets the same limit (gc_abi.cpp, install).
    gcrt_guest_call_set_held_irq_limit(GCRT_TB_HZ);
    s_functions.clear();
    s_functions.resize(count);
    s_probes.clear();
    s_call_probes.clear();
    for (unsigned i = 0; i < count; i++) {
        function_state& f = s_functions[i];
        f.address = addresses[i];
        f.size = sizes[i];
        f.name = names[i];
        for (unsigned k = block_first[i]; k < block_first[i + 1]; k++) {
            const u32 b = blocks[k];
            const bool dead = b & 1u;
            const bool assertion = b & 2u; // only leads to a function that never returns (tools/build.py)
            const u32 start = b & ~3u;
            if (dead) {
                s_probes[start] = {i, 0x80000000u | static_cast<u32>(f.dead_blocks.size())};
                f.dead_blocks.push_back(start);
            } else {
                if (start != f.address)
                    s_probes[start] = {i, static_cast<u32>(f.blocks.size())};
                f.blocks.push_back(start);
                f.assert_block.push_back(assertion ? 1 : 0);
            }
        }
        if (f.blocks.empty() || f.blocks[0] != f.address) {
            f.blocks.insert(f.blocks.begin(), f.address);
            f.assert_block.insert(f.assert_block.begin(), u8{0});
        }
        for (unsigned k = call_first[i]; k < call_first[i + 1]; k++) {
            f.call_sites.push_back(calls[k]);
            s_call_probes[calls[k]] = i;
        }
        std::sort(f.call_sites.begin(), f.call_sites.end());
        f.synthetic_block_hits.assign(f.blocks.size(), 0);
        f.block_hits.assign(f.blocks.size(), 0);
        f.dead_block_hits.assign(f.dead_blocks.size(), 0);
        f.call_blocks.assign(f.blocks.size(), 0);
        f.call_dead.assign(f.dead_blocks.size(), 0);
    }
    s_own_hooks.clear();
    s_own_hooks.insert(addresses, addresses + count);
    for (const auto& [start, where] : s_probes)
        s_own_hooks.insert(start);
    for (const auto& [site, where] : s_call_probes)
        s_own_hooks.insert(site);
    gc_oracle_loads_compiled_in = 1; // the reference the link needs (gc_oracle_loads.h)
    for (const auto& [start, where] : s_probes)
        gcrt_hle_register(g, start, "oracle-block", &block_hook);
    for (const auto& [site, where] : s_call_probes)
        if (!s_probes.count(site))
            gcrt_hle_register(g, site, "oracle-call", &block_hook); // the same hook: block, then call
}
