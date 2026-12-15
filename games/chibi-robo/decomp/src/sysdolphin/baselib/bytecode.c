/* HSD byte code (sysdolphin/baselib/bytecode.c): the interpreter of the small stack programs some animated values are
 * computed with (its only caller is robj.c, the constraint objects).
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * bytecode_exports.cpp, which binds the texts and the calls below to guest memory and guest code.
 *
 * Unit bounds and names: games/chibi-robo/matching.toml. HSD_ByteCodeEval and the names of its parameters and of the
 * variables stack and operand are doldecomp/melee's (names only, project rules) [hypothesis]; the command names are
 * this project's, from what each command does. The code was written from the disassembly of both versions
 * (identical in US and PAL, the addresses aside). Assertion lines are the original's, read in its code. The function
 * is never run by the reference scenarios.
 *
 * A program is a byte string of commands. A command is one byte; five of them are followed by an operand of 1, 2 or
 * 4 bytes, most significant first, and act once it is read. Values live on a stack of HSD list cells (HSD_SList)
 * whose data word holds the value itself: a float or an integer, as the command says. A program ends with BC_END,
 * which returns the float on top of the stack. Angles are in degrees. */

#ifdef __MWERKS__
/* Kept in every HSD source of the zone (decisions.md 2026-12-15). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"

/* Double-precision product (fmul frA, frC) and conversion of a float to a word toward zero (fctiwz): the gcsrc.h of the
 * texp.c branch (lot 6) defines both; until it is merged here, the same definitions. */
#ifndef GC_FMUL
#if GC_ORIGINAL_COMPILER
#define GC_FMUL(a, c) ((f64)(a) * (f64)(c))
#define GC_FCTIWZ(x) ((s32)(x))
#else
#define GC_FMUL(a, c) ::gc::fp::fmul(GC_FP_MODE, (a), (c))
#define GC_FCTIWZ(x) ::gc::fp::fctiwz(x)
#endif
#endif

/* Single-precision quotient (fdivs frA, frB), double-precision b - a * c (fnmsub frA, frC, frB: the original compiler
 * fuses the product and the subtraction) and the estimate of 1 / sqrt(x) of the console's CPU (frsqrte). Signed word
 * division and remainder (divw): the PC traps on a zero divisor, the console gives a value (bytecode_exports.cpp).
 * BC_WORD_OF: the word of a float local (the original stores it and loads it back as a word). */
#if GC_ORIGINAL_COMPILER
#define BC_FDIVS(a, b) ((a) / (b))
#define BC_FNMSUB(a, c, b) ((b) - (a) * (c))
#define BC_FRSQRTE(x) __frsqrte(x)
#define BC_DIVW(a, b) ((a) / (b))
#define BC_REMW(a, b) ((a) % (b))
#define BC_WORD_OF(f) (*(u32*)&(f))
#else
#define BC_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define BC_FNMSUB(a, c, b) ::gc::fp::fnmsub((a), (c), (b))
#define BC_FRSQRTE(x) ::gc::fp::frsqrte(x)
#define BC_DIVW(a, b) bytecode_divw((a), (b))
#define BC_REMW(a, b) bytecode_remw((a), (b))
#define BC_WORD_OF(f) ::std::bit_cast<u32>(static_cast<f32>(f))
#endif

/* A value of the stack: the cell's data word, read as a float or as an integer. */
typedef union BCValue {
    BE(f32) f;
    BE(s32) i;
    BE(u32) word; /* integer arithmetic that wraps around (add, subtract, multiply, negate) */
} BCValue;

/* A cell of the stack (an HSD_SList whose data is the value), top first. */
typedef struct BCStack {
    PTR(struct BCStack) next;
    BCValue value;
} BCStack;

/* The commands. BC_JUMP and BC_JUMP_IF_TRUE skip `operand` bytes forward (from the byte after the operand). */
enum {
    BC_NOP = 0x00,
    BC_END = 0x01,           /* returns the float on top; the stack is emptied */
    BC_PUSH_ARG = 0x02,      /* 2-byte operand: pushes args[operand] */
    BC_JUMP_IF_TRUE = 0x03,  /* 2-byte operand: pops an integer, jumps if it is not zero */
    BC_JUMP = 0x04,          /* 2-byte operand */
    BC_POP = 0x05,           /* 1-byte operand: pops `operand` values */
    BC_PUSH_CONST = 0x06,    /* 4-byte operand: pushes the operand's word */
    BC_FLOAT_TO_INT = 0x07,  /* toward zero */
    BC_INT_TO_FLOAT = 0x08,
    BC_NEG_FLOAT = 0x09,
    BC_NEG_INT = 0x0A,
    BC_RANDOM_BIT = 0x0B,    /* replaces the top with 0 or 1 at random */
    BC_RANDOM_FLOAT = 0x0C,  /* replaces the top with HSD_Randf's float */
    BC_SIN = 0x0D,
    BC_COS = 0x0E,
    BC_TAN = 0x0F,
    BC_ASIN = 0x10,
    BC_ACOS = 0x11,
    BC_ATAN = 0x12,
    BC_LOG = 0x13,
    BC_EXP = 0x14,
    BC_ABS_FLOAT = 0x15,
    BC_SQRT = 0x16,
    /* Two operands: the one below the top (left) and the top (right) are replaced by the result. */
    BC_ADD_FLOAT = 0x17,
    BC_SUB_FLOAT = 0x18,
    BC_MUL_FLOAT = 0x19,
    BC_DIV_FLOAT = 0x1A,
    BC_FMOD = 0x1B,
    BC_ADD_INT = 0x1C,
    BC_SUB_INT = 0x1D,
    BC_MUL_INT = 0x1E,
    BC_DIV_INT = 0x1F,
    BC_REM_INT = 0x20,
    BC_POW = 0x21,
    BC_MIN_FLOAT = 0x22,
    BC_MAX_FLOAT = 0x23,
    BC_MIN_INT = 0x24,
    BC_MAX_INT = 0x25,
    BC_ATAN2 = 0x26,         /* atan2(left, right) */
    BC_RANDOM_INT = 0x27,    /* an integer from left to right, both included */
    BC_ABS_INT = 0x28,       /* one operand */
    BC_LESS_INT = 0x29,      /* comparisons and logic give 1 or 0 */
    BC_GREATER_INT = 0x2A,
    BC_LESS_EQUAL_INT = 0x2B,
    BC_GREATER_EQUAL_INT = 0x2C,
    BC_EQUAL_INT = 0x2D,
    BC_NOT_EQUAL_INT = 0x2E,
    BC_AND = 0x2F,
    BC_OR = 0x30,
    BC_NOT = 0x31,           /* one operand */
    BC_XOR = 0x32,
    BC_LESS_FLOAT = 0x33,
    BC_GREATER_FLOAT = 0x34,
    BC_LESS_EQUAL_FLOAT = 0x35,
    BC_GREATER_EQUAL_FLOAT = 0x36,
    BC_EQUAL_FLOAT = 0x37,
    BC_NOT_EQUAL_FLOAT = 0x38,
    BC_BIT_AND = 0x39,
    BC_BIT_OR = 0x3A,
    BC_BIT_XOR = 0x3B,
    BC_PICK = 0x3C,          /* 1-byte operand: pushes a copy of the value `operand` cells below the top */
    BC_UNIMPLEMENTED = 0xFF  /* 1-byte operand; stops the game */
};

/* Degrees to radians and back (double constants, pi / 180 and 180 / pi), and pi / 2 as a float. */
#define BC_DEG_TO_RAD 0.017453292519943295
#define BC_RAD_TO_DEG 57.29577951308232
#define BC_HALF_PI 1.5707964f

#if GC_ORIGINAL_COMPILER
/* Functions of other units and libraries this unit calls: the HSD lists (with this unit's view of a cell), the
 * random numbers of HSD, the C library's double-precision functions [hypothesis on their names, reverse L6-R1]. */
BCStack* HSD_SListAllocAndPrepend(BCStack* list, s32 data);
BCStack* HSD_SListRemove(BCStack* list);
f32 HSD_Randf(void);
s32 HSD_Randi(s32 count);
f64 sin(f64 x);
f64 cos(f64 x);
f64 tan(f64 x);
f64 asin(f64 x);
f64 acos(f64 x);
f64 atan(f64 x);
f64 atan2(f64 y, f64 x);
f64 log(f64 x);
f64 exp(f64 x);
f64 fmod(f64 x, f64 y);
f64 pow(f64 x, f64 y);
void OSReport(const char* format, ...);
void HSD_Panic(const char* file, s32 line, const char* message);
void __assert(const char* file, s32 line, const char* expression);
#endif

#define BC_FILE GC_TEXT(bytecode_file, "bytecode.c")
/* The assertions of a command at `line` (the original's line): a value on the stack, and one below it. */
#define BC_ASSERT_STACK(line)                                                                                          \
    if (stack == NULL)                                                                                                 \
    __assert(BC_FILE, line, GC_TEXT(bytecode_assert_stack, "stack"))
#define BC_ASSERT_TWO_VALUES(line)                                                                                     \
    BC_ASSERT_STACK(line);                                                                                             \
    if (stack->next == NULL)                                                                                           \
    __assert(BC_FILE, line, GC_TEXT(bytecode_assert_next, "stack->next"))

/* sqrt of a float, computed in line as the C library's header does: three Newton steps from the CPU's estimate of
 * 1 / sqrt(x), in double precision, then x times the result rounded to single precision (through memory). x itself
 * when it is not above zero. */
static inline f32 SquareRoot(f32 x)
{
    volatile f32 root;
    f64 estimate;

    if (x > 0.0f) {
        estimate = BC_FRSQRTE(x);
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), BC_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), BC_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), BC_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        root = GC_FRSP(GC_FMUL(x, estimate));
        return root;
    }
    return x;
}

/* Runs the program `pc` with the float arguments `args` (nb_args of them) and returns its result (0 without a
 * program). A float is written into its cell as a whole word: the original reads it back from the local's memory.
 * NonMatching (CodeWarrior, three tries, 85.8 % in US and PAL): same instructions, but pc, operand and command sit in
 * r29, r30 and r28 where the original has r28, r29 and r30 (the order of the declarations does not change it); in
 * BC_ATAN2 the original loads `popped` before the constant 0; the original copies command into r4 for OSReport
 * before the command switch, ours in its default case.
 * Branch markers (gc_path.h) are not written: the function stays disabled (never run by the reference scenarios). */
f32 HSD_ByteCodeEval(PTR(BE(u8)) pc, PTR(BCValue) args, u32 nb_args)
{
    PTR(BCStack) stack = NULL;
    PTR(BCStack) cell;
    s32 operand_count = 0; /* bytes of the operand still to read */
    u32 operand;
    s32 command;           /* the last command read */
    u32 i;
    f32 popped;            /* the right operand of a float command, or the program's result */
    f32 result;            /* a float result, written into its cell as a word (BC_WORD_OF) */
    f32 left_float;        /* the left operand of BC_ATAN2 */
    f32 angle;
    s32 right;             /* the right operand of an integer command */
    s32 left;

    if (pc == NULL) {
        return 0.0f;
    }
    for (;;) {
        if (operand_count > 0) {
            operand = (operand << 8) | *pc++;
            if (--operand_count != 0) {
                continue;
            }
            switch (command) {
            case BC_PUSH_ARG:
                if (!(operand < nb_args)) {
                    __assert(BC_FILE, 281, GC_TEXT(bytecode_assert_operand, "operand < nb_args"));
                }
                stack = HSD_SListAllocAndPrepend(stack, args[operand].i);
                break;
            case BC_POP:
                for (i = 0; i < operand; i++) {
                    stack = HSD_SListRemove(stack);
                }
                break;
            case BC_PICK:
                for (cell = stack, i = 0; cell != NULL && i < operand; cell = cell->next, i++) {
                }
                if (cell == NULL) {
                    OSReport(GC_TEXT(bytecode_no_stack, "specified stack doesn't exist (%d).\n"), operand);
                    HSD_Panic(BC_FILE, 299, GC_TEXT(bytecode_empty_message, ""));
                } else {
                    stack = HSD_SListAllocAndPrepend(stack, cell->value.i);
                }
                break;
            case BC_JUMP_IF_TRUE:
                BC_ASSERT_STACK(307);
                if (stack->value.i != 0) {
                    pc += operand;
                }
                stack = HSD_SListRemove(stack);
                break;
            case BC_JUMP:
                pc += operand;
                break;
            case BC_PUSH_CONST:
                stack = HSD_SListAllocAndPrepend(stack, operand);
                break;
            case BC_UNIMPLEMENTED:
                HSD_Panic(BC_FILE, 323, GC_TEXT(bytecode_not_implemented, "not yet implemented.\n"));
                /* no break: the original goes on to the next panic */
            default:
                HSD_Panic(BC_FILE, 326, GC_TEXT(bytecode_unexpected_code, "unexpected byte code.\n"));
                break;
            }
            continue;
        }

        command = *pc++;
        switch (command) {
        case BC_NOP:
            break;
        case BC_END:
            BC_ASSERT_STACK(339);
            popped = stack->value.f;
            while (stack != NULL) {
                stack = HSD_SListRemove(stack);
            }
            return popped;
        case BC_POP:
        case BC_PICK:
        case BC_UNIMPLEMENTED:
            operand_count = 1;
            operand = 0;
            break;
        case BC_PUSH_ARG:
        case BC_JUMP_IF_TRUE:
        case BC_JUMP:
            operand_count = 2;
            operand = 0;
            break;
        case BC_PUSH_CONST:
            operand_count = 4;
            operand = 0;
            break;

        case BC_FLOAT_TO_INT:
            BC_ASSERT_STACK(376);
            stack->value.i = GC_FCTIWZ(stack->value.f);
            break;
        case BC_INT_TO_FLOAT:
            BC_ASSERT_STACK(381);
            result = (f32)stack->value.i;
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_NEG_FLOAT:
            BC_ASSERT_STACK(387);
            result = -stack->value.f;
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_NEG_INT:
            BC_ASSERT_STACK(393);
            stack->value.word = -stack->value.word;
            break;
        case BC_RANDOM_BIT:
            BC_ASSERT_STACK(399);
            stack->value.i = HSD_Randi(2);
            break;
        case BC_RANDOM_FLOAT:
            BC_ASSERT_STACK(405);
            result = HSD_Randf();
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_SIN:
            BC_ASSERT_STACK(411);
            result = GC_FRSP(sin(GC_FRSP(GC_FMUL(BC_DEG_TO_RAD, stack->value.f))));
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_COS:
            BC_ASSERT_STACK(417);
            result = GC_FRSP(cos(GC_FRSP(GC_FMUL(BC_DEG_TO_RAD, stack->value.f))));
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_TAN:
            BC_ASSERT_STACK(423);
            result = GC_FRSP(tan(GC_FRSP(GC_FMUL(BC_DEG_TO_RAD, stack->value.f))));
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_ASIN:
            BC_ASSERT_STACK(429);
            result = GC_FRSP(GC_FMUL(BC_RAD_TO_DEG, GC_FRSP(asin(stack->value.f))));
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_ACOS:
            BC_ASSERT_STACK(435);
            result = GC_FRSP(GC_FMUL(BC_RAD_TO_DEG, GC_FRSP(acos(stack->value.f))));
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_ATAN:
            BC_ASSERT_STACK(441);
            result = GC_FRSP(GC_FMUL(BC_RAD_TO_DEG, GC_FRSP(atan(stack->value.f))));
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_LOG:
            BC_ASSERT_STACK(447);
            result = GC_FRSP(log(stack->value.f));
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_EXP:
            BC_ASSERT_STACK(453);
            result = GC_FRSP(exp(stack->value.f));
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_ABS_FLOAT:
            BC_ASSERT_STACK(459);
            if (stack->value.f < 0.0f) {
                result = -stack->value.f;
                stack->value.word = BC_WORD_OF(result);
            }
            break;
        case BC_ABS_INT:
            BC_ASSERT_STACK(467);
            if (stack->value.i < 0) {
                stack->value.word = -stack->value.word;
            }
            break;
        case BC_SQRT:
            BC_ASSERT_STACK(474);
            result = SquareRoot(stack->value.f);
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_NOT:
            BC_ASSERT_STACK(480);
            stack->value.i = stack->value.i == 0;
            break;

        case BC_ADD_FLOAT:
            BC_ASSERT_TWO_VALUES(501);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            result = GC_FADDS(stack->value.f, popped);
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_SUB_FLOAT:
            BC_ASSERT_TWO_VALUES(507);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            result = GC_FSUBS(stack->value.f, popped);
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_MUL_FLOAT:
            BC_ASSERT_TWO_VALUES(513);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            result = GC_FMULS(stack->value.f, popped);
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_DIV_FLOAT:
            BC_ASSERT_TWO_VALUES(519);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            result = BC_FDIVS(stack->value.f, popped);
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_FMOD:
            BC_ASSERT_TWO_VALUES(525);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            result = GC_FRSP(fmod(stack->value.f, popped));
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_ADD_INT:
            BC_ASSERT_TWO_VALUES(531);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.word = stack->value.word + (u32)right;
            break;
        case BC_SUB_INT:
            BC_ASSERT_TWO_VALUES(536);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.word = stack->value.word - (u32)right;
            break;
        case BC_MUL_INT:
            BC_ASSERT_TWO_VALUES(541);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.word = stack->value.word * (u32)right;
            break;
        case BC_DIV_INT:
            BC_ASSERT_TWO_VALUES(546);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = BC_DIVW(stack->value.i, right);
            break;
        case BC_REM_INT:
            BC_ASSERT_TWO_VALUES(551);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = BC_REMW(stack->value.i, right);
            break;
        case BC_POW:
            BC_ASSERT_TWO_VALUES(556);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            result = GC_FRSP(pow(stack->value.f, popped));
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_MIN_FLOAT:
            BC_ASSERT_TWO_VALUES(562);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            if (stack->value.f > popped) {
                stack->value.word = BC_WORD_OF(popped);
            }
            break;
        case BC_MAX_FLOAT:
            BC_ASSERT_TWO_VALUES(569);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            if (stack->value.f < popped) {
                stack->value.word = BC_WORD_OF(popped);
            }
            break;
        case BC_MIN_INT:
            BC_ASSERT_TWO_VALUES(576);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            if (stack->value.i > right) {
                stack->value.i = right;
            }
            break;
        case BC_MAX_INT:
            BC_ASSERT_TWO_VALUES(583);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            if (stack->value.i < right) {
                stack->value.i = right;
            }
            break;
        case BC_ATAN2:
            BC_ASSERT_TWO_VALUES(590);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            /* Straight up or down when the right operand is zero (atan2 is not called). */
            left_float = stack->value.f;
            if (0.0f == popped) {
                angle = left_float >= 0.0f ? BC_HALF_PI : -BC_HALF_PI;
            } else {
                angle = GC_FRSP(atan2(left_float, popped));
            }
            result = GC_FRSP(GC_FMUL(BC_RAD_TO_DEG, angle));
            stack->value.word = BC_WORD_OF(result);
            break;
        case BC_LESS_FLOAT:
            BC_ASSERT_TWO_VALUES(596);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.f < popped;
            break;
        case BC_GREATER_FLOAT:
            BC_ASSERT_TWO_VALUES(601);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.f > popped;
            break;
        case BC_LESS_EQUAL_FLOAT:
            BC_ASSERT_TWO_VALUES(606);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.f <= popped;
            break;
        case BC_GREATER_EQUAL_FLOAT:
            BC_ASSERT_TWO_VALUES(611);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.f >= popped;
            break;
        case BC_EQUAL_FLOAT:
            BC_ASSERT_TWO_VALUES(616);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.f == popped;
            break;
        case BC_NOT_EQUAL_FLOAT:
            BC_ASSERT_TWO_VALUES(621);
            popped = stack->value.f;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.f != popped;
            break;
        case BC_LESS_INT:
            BC_ASSERT_TWO_VALUES(626);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.i < right;
            break;
        case BC_GREATER_INT:
            BC_ASSERT_TWO_VALUES(631);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.i > right;
            break;
        case BC_LESS_EQUAL_INT:
            BC_ASSERT_TWO_VALUES(636);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.i <= right;
            break;
        case BC_GREATER_EQUAL_INT:
            BC_ASSERT_TWO_VALUES(641);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.i >= right;
            break;
        case BC_EQUAL_INT:
            BC_ASSERT_TWO_VALUES(646);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.i == right;
            break;
        case BC_NOT_EQUAL_INT:
            BC_ASSERT_TWO_VALUES(651);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.i != right;
            break;
        case BC_AND:
            BC_ASSERT_TWO_VALUES(656);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.i != 0 && right != 0;
            break;
        case BC_OR:
            BC_ASSERT_TWO_VALUES(661);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.i != 0 || right != 0;
            break;
        case BC_XOR:
            BC_ASSERT_TWO_VALUES(666);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            left = stack->value.i;
            stack->value.i = (left == 0 && right != 0) || (left != 0 && right == 0);
            break;
        case BC_BIT_AND:
            BC_ASSERT_TWO_VALUES(671);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.i & right;
            break;
        case BC_BIT_OR:
            BC_ASSERT_TWO_VALUES(676);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.i | right;
            break;
        case BC_BIT_XOR:
            BC_ASSERT_TWO_VALUES(681);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            stack->value.i = stack->value.i ^ right;
            break;
        case BC_RANDOM_INT:
            BC_ASSERT_TWO_VALUES(687);
            right = stack->value.i;
            stack = HSD_SListRemove(stack);
            left = stack->value.i;
            stack->value.i = left + HSD_Randi(right - left + 1);
            break;
        default:
            OSReport(GC_TEXT(bytecode_unexpected_opcode, "unexpected opcode 0x%x.\n"), command);
            HSD_Panic(BC_FILE, 693, GC_TEXT(bytecode_empty_message, ""));
            break;
        }
    }
}
