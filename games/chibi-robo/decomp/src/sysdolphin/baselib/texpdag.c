/* HSD TEV expression graph (sysdolphin/baselib/texpdag.c): the simplification of the TEV stage nodes a material
 * builds (texp.c), then the dependency graph of the stages, the order in which they run and the colour registers
 * that carry their results from one stage to the next.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * texpdag_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's data (its
 * lookup tables, its texts, its empty input) are never defined here: declared extern, they are the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. No source of this unit exists in
 * cbr_decomp: written from the disassembly of both versions (identical in US and PAL, the addresses aside). Function
 * names from doldecomp/melee's sysdolphin (names only, project rules); TExpSimplifyExtra has no Melee counterpart
 * (descriptive name). SimplifyByMerge (0x17C8 bytes) is not written yet: it stays the original's code (declared
 * below, called as a guest function). */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw: the
 * console compiler is told so here rather than in the zone's option set (decisions.md 2026-12-15). clang never sees
 * it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "texp.h"

/* Most stages an expression compiles to (the size of the arrays HSD_TExpCompile gives this unit). */
#define HSD_TEXP_MAX_NUM 32

#if GC_ORIGINAL_COMPILER
/* The unit's data (the game's, in its memory): the GX colour argument that reads the colour, then the alpha, of each
 * output register of a stage (registers 0-2, then the previous-stage register), the GX alpha argument that reads its
 * alpha, and the empty input (no node, the constant 0) that replaces an input the simplification removes. */
extern u32 stage_colour_arg[4];
extern u32 stage_colour_alpha_arg[4];
extern u32 stage_alpha_arg[4];
extern HSD_TEArg zero_input;

/* Functions of other units and libraries this unit calls. */
void* memset(void* destination, s32 value, u32 size);
void __assert(const char* file, s32 line, const char* expression);
#endif

/* Not written yet (see the head of the file): the original's code. */
s32 SimplifyByMerge(PTR(HSD_TExp) texp);
s32 HSD_TExpSimplify(PTR(HSD_TExp) texp);
/* Defined after HSD_TExpSimplify, which the original compiler does not inline it into. */
static void TExpSimplifyExtra(PTR(HSD_TExp) texp);

/* A failed assertion of this unit at `line` (the original's line): `text` names the text of its condition. The
 * original branches over the call when the condition holds (GC_TAKEN). */
#define DAG_ASSERT(line, text, literal, condition)                                                                    \
    (GC_TAKEN(condition) ? (void)0 : __assert(GC_TEXT(texpdag_file, "texpdag.c"), line, GC_TEXT(text, literal)))

/* Colour registers of one schedule (`order`, the stages from last to first): each stage's results go to the
 * highest-numbered register free at that point (a register is free again once every stage that reads it has run).
 * Returns how many colour and alpha registers the schedule needs. `dep` is not read. */
static s32 assign_reg(s32 num, PTR(BE(u32)) dep, PTR(HSD_TExpDag) list, PTR(BE(s32)) order)
{
    u8 colour_readers[4] = {0, 0, 0, 0};
    u8 alpha_readers[4] = {0, 0, 0, 0};
    s32 lowest_colour = 4;
    s32 lowest_alpha = 4;
    s32 i;
    s32 j;
    PTR(HSD_TETev) tev;

    for (i = num - 1; i >= 0; i--) {
        tev = list[order[i]].tev;
        /* This stage reads the registers of the stages it depends on: one reader less for each. */
        for (j = 0; j < 4; j++) {
            if (HSD_TExpGetType(tev->c_in[j].exp) == HSD_TE_TEV) {
                if (tev->c_in[j].sel == HSD_TE_RGB)
                    colour_readers[tev->c_in[j].exp->tev.c_dst]--;
                else
                    alpha_readers[tev->c_in[j].exp->tev.a_dst]--;
            }
            if (HSD_TExpGetType(tev->a_in[j].exp) == HSD_TE_TEV)
                alpha_readers[tev->a_in[j].exp->tev.a_dst]--;
        }
        tev = list[order[i]].tev;
        if (tev->c_ref > 0) {
            for (j = 3; j >= 0; j--) {
                if (colour_readers[j] == 0) {
                    colour_readers[j] = tev->c_ref;
                    tev->c_dst = j;
                    if (lowest_colour > j)
                        lowest_colour = j;
                    break;
                }
            }
        }
        if (tev->a_ref > 0) {
            for (j = 3; j >= 0; j--) {
                if (alpha_readers[j] == 0) {
                    alpha_readers[j] = tev->a_ref;
                    tev->a_dst = j;
                    if (lowest_alpha > j)
                        lowest_alpha = j;
                    break;
                }
            }
        }
    }
    return (4 - lowest_colour) + (4 - lowest_alpha);
}

/* Search of the schedule that needs the fewest registers: puts stage `idx` at position `depth` of `order`, then tries
 * every stage whose dependencies are all placed (`done` the stages placed, `ready` the candidates). A complete
 * schedule that beats `*best_count` is copied into `best`. `dep` gives each stage's direct dependencies as bits,
 * `full_dep` all of them. */
static void order_dag(s32 num, PTR(BE(u32)) dep, PTR(BE(u32)) full_dep, PTR(HSD_TExpDag) list, s32 depth, u8 idx,
                      u32 done, u32 ready, PTR(BE(s32)) order, PTR(BE(s32)) best_count, PTR(BE(s32)) best)
{
    u32 bit = 1 << idx;
    u32 blocked;
    s32 count;
    s32 i;

    order[depth] = idx;
    done = done | bit;
    ready = ready & ~bit;
    if (depth + 1 == num) {
        count = assign_reg(num, dep, list, order);
        if (count < *best_count) {
            *best_count = count;
            for (i = 0; i < num; i++)
                best[i] = order[i];
        }
    } else {
        /* The new candidates are this stage's dependencies, less those another candidate still depends on. */
        ready = ready | dep[idx];
        blocked = 0;
        for (i = 0; i < num; i++) {
            if (ready & (1 << i))
                blocked |= full_dep[i];
        }
        ready = ready & ~blocked;
        if (list[idx].nb_dep == 1 && (ready & dep[idx])) {
            /* A single dependency, now ready: it comes next, no other order is tried. */
            order_dag(num, dep, full_dep, list, depth + 1, list[idx].depend[0]->idx, done, ready, order, best_count,
                      best);
        } else {
            for (i = 0; i < num; i++) {
                if (ready & (1 << i))
                    order_dag(num, dep, full_dep, list, depth + 1, i, done, ready, order, best_count, best);
            }
        }
    }
}

/* Distance of each stage from the root (`dist`, by the stage's index in `tevs`): the longest chain of inputs that
 * leads to it. The original compiler inlines two levels of the recursion. */
static void CalcDistance(PTR(PTR(HSD_TExp)) tevs, PTR(BE(s32)) dist, PTR(HSD_TExp) tev, s32 num, s32 d)
{
    s32 i;
    s32 j;

    for (i = 0; i < num; i++) {
        if (tevs[i] == tev) {
            if (dist[i] < d) {
                dist[i] = d;
                for (j = 0; j < 4; j++) {
                    if (tev->tev.c_in[j].type == HSD_TE_TEV)
                        CalcDistance(tevs, dist, tev->tev.c_in[j].exp, num, d + 1);
                    if (tev->tev.a_in[j].type == HSD_TE_TEV)
                        CalcDistance(tevs, dist, tev->tev.a_in[j].exp, num, d + 1);
                }
            }
            break;
        }
    }
}

/* Dependency graph of the stages of an expression: collects the stages under `root`, sorts them by distance from
 * it, and fills `list` (one node per stage, with the nodes it reads). Returns the number of stages. */
s32 HSD_TExpMakeDag(PTR(HSD_TExp) root, PTR(HSD_TExpDag) list)
{
    PTR(HSD_TExp) tevs[HSD_TEXP_MAX_NUM];
    BE(s32) dist[HSD_TEXP_MAX_NUM];
    s32 num;
    s32 i;
    s32 j;
    s32 k;
    s32 l;
    s32 swap;
    PTR(HSD_TExp) tev;
    PTR(HSD_TExpDag) node;
    PTR(HSD_TExpDag) input;

    DAG_ASSERT(238, texpdag_assert_root, "HSD_TExpGetType(root) == HSD_TE_TEV", HSD_TExpGetType(root) == HSD_TE_TEV);
    num = 0;
    tevs[num++] = root;
    for (j = 0; j < num; j++) {
        DAG_ASSERT(246, texpdag_assert_max, "j<HSD_TEXP_MAX_NUM", j < HSD_TEXP_MAX_NUM);
        tev = tevs[j];
        for (i = 0; i < 4; i++) {
            if (tev->tev.c_in[i].type == HSD_TE_TEV) {
                for (k = 0; k < num; k++) {
                    if (tevs[k] == tev->tev.c_in[i].exp)
                        break;
                }
                if (k >= num)
                    tevs[num++] = tev->tev.c_in[i].exp;
            }
        }
        for (i = 0; i < 4; i++) {
            if (tev->tev.a_in[i].type == HSD_TE_TEV) {
                for (k = 0; k < num; k++) {
                    if (tevs[k] == tev->tev.a_in[i].exp)
                        break;
                }
                if (k >= num)
                    tevs[num++] = tev->tev.a_in[i].exp;
            }
        }
    }

    for (i = 0; i < num; i++)
        dist[i] = -1;
    CalcDistance(GC_ADDRESS_OF(tevs[0]), GC_ADDRESS_OF(dist[0]), tevs[0], num, 0);
    for (i = 0; i < num; i++) {
        for (j = i + 1; j < num; j++) {
            if (dist[j - 1] > dist[j]) {
                swap = dist[j - 1];
                dist[j - 1] = dist[j];
                dist[j] = swap;
                tev = tevs[j - 1];
                tevs[j - 1] = tevs[j];
                tevs[j] = tev;
            }
        }
    }

    for (i = num - 1; i >= 0; i--) {
        node = GC_ADDRESS_OF(list[i]);
        node->idx = i;
        node->nb_ref = 0;
        node->nb_dep = 0;
        node->tev = GC_ADDRESS_OF(tevs[i]->tev);
        tev = tevs[i];
        for (j = 0; j < 4; j++) {
            if (tev->tev.c_in[j].type == HSD_TE_TEV) {
                for (l = i; l < num; l++) {
                    if (tev->tev.c_in[j].exp == tevs[l]) {
                        input = GC_ADDRESS_OF(list[l]);
                        for (k = 0; k < node->nb_dep; k++) {
                            if (node->depend[k] == input)
                                break;
                        }
                        if (k >= node->nb_dep) {
                            node->depend[node->nb_dep++] = input;
                            input->nb_ref++;
                        }
                        break;
                    }
                }
                DAG_ASSERT(325, texpdag_assert_input, "l < num", l < num);
            }
        }
        for (j = 0; j < 4; j++) {
            if (tev->tev.a_in[j].type == HSD_TE_TEV) {
                for (l = i; l < num; l++) {
                    if (tev->tev.a_in[j].exp == tevs[l]) {
                        input = GC_ADDRESS_OF(list[l]);
                        for (k = 0; k < node->nb_dep; k++) {
                            if (node->depend[k] == input)
                                break;
                        }
                        if (k >= node->nb_dep) {
                            node->depend[node->nb_dep++] = input;
                            input->nb_ref++;
                        }
                        break;
                    }
                }
                DAG_ASSERT(347, texpdag_assert_input, "l < num", l < num);
            }
        }
    }
    return num;
}

/* All the dependencies of each stage, direct or not (`full_dep`), from the direct ones (`dep`). Inlined by the
 * original compiler. */
static inline void make_full_dependancy_mtx(s32 num, PTR(BE(u32)) dep, PTR(BE(u32)) full_dep)
{
    s32 i;
    s32 j;
    s32 changed;
    u32 bit;
    u32 deps;
    u32 old;

    for (i = 0; i < num; i++)
        full_dep[i] = dep[i];
    do {
        changed = 0;
        for (i = 0; i < num; i++) {
            bit = 1 << i;
            deps = full_dep[i];
            for (j = 0; j < num; j++) {
                if (full_dep[j] & bit) {
                    old = full_dep[j];
                    full_dep[j] |= deps;
                    if (old != full_dep[j])
                        changed = 1;
                }
            }
        }
    } while (changed);
}

/* Order of the stages of a graph (`result`, last stage first) and the colour registers they write: the order that
 * needs the fewest registers. Marks the registers used in `resource` and gives each input read from another stage
 * the GX argument of that stage's register. */
void HSD_TExpSchedule(s32 num, PTR(HSD_TExpDag) list, PTR(PTR(HSD_TExp)) result, PTR(HSD_TExpRes) resource)
{
    BE(u32) dep[HSD_TEXP_MAX_NUM];
    BE(u32) full_dep[HSD_TEXP_MAX_NUM];
    BE(s32) order[HSD_TEXP_MAX_NUM];
    BE(s32) best[HSD_TEXP_MAX_NUM];
    BE(s32) best_count;
    s32 i;
    s32 j;

    best_count = 5;
    memset(GC_ADDRESS_OF(best[0]), 0, sizeof(best));
    for (i = 0; i < num; i++) {
        dep[i] = 0;
        for (j = 0; j < list[i].nb_dep; j++)
            dep[i] |= 1 << list[i].depend[j]->idx;
    }
    make_full_dependancy_mtx(num, GC_ADDRESS_OF(dep[0]), GC_ADDRESS_OF(full_dep[0]));
    order_dag(num, GC_ADDRESS_OF(dep[0]), GC_ADDRESS_OF(full_dep[0]), list, 0, 0, 0, 0, GC_ADDRESS_OF(order[0]),
              GC_ADDRESS_OF(best_count), GC_ADDRESS_OF(best[0]));

    for (i = 0; i < num; i++) {
        result[i] = GC_PTR_CAST(HSD_TExp, list[best[i]].tev);
        if (result[i]->tev.c_dst != HSD_TE_UNDEF) {
            resource->reg[result[i]->tev.c_dst + 4].color = 3;
            for (j = 0; j < 4; j++) {
                if (HSD_TExpGetType(result[i]->tev.c_in[j].exp) == HSD_TE_TEV) {
                    if (result[i]->tev.c_in[j].sel == HSD_TE_RGB)
                        result[i]->tev.c_in[j].arg = stage_colour_arg[result[i]->tev.c_in[j].exp->tev.c_dst];
                    else
                        result[i]->tev.c_in[j].arg = stage_colour_alpha_arg[result[i]->tev.c_in[j].exp->tev.a_dst];
                }
            }
        }
        if (result[i]->tev.a_dst != HSD_TE_UNDEF) {
            resource->reg[result[i]->tev.a_dst + 4].alpha = 1;
            for (j = 0; j < 4; j++) {
                if (HSD_TExpGetType(result[i]->tev.a_in[j].exp) == HSD_TE_TEV)
                    result[i]->tev.a_in[j].arg = stage_alpha_arg[result[i]->tev.a_in[j].exp->tev.a_dst];
            }
        }
    }
}

/* Simplifies the stages that feed this one, then replaces an input that only passes on a value (a stage that adds
 * nothing to its fourth input, or that computes nothing) by that value. Returns 1 if anything changed. */
static s32 SimplifySrc(PTR(HSD_TExp) texp)
{
    u8 sel;
    PTR(HSD_TExp) input;
    s32 changed = 0;
    s32 i;

    for (i = 0; i < 4; i++) {
        if (texp->tev.c_in[i].type == HSD_TE_TEV) {
            input = texp->tev.c_in[i].exp;
            sel = texp->tev.c_in[i].sel;
            if (HSD_TExpSimplify(input))
                changed = 1;
            if (sel == HSD_TE_RGB) {
                switch (input->tev.c_op) {
                case HSD_TE_UNDEF:
                    /* The stage computes no colour: the input reads nothing. */
                    HSD_TExpUnref(input, sel);
                    texp->tev.c_in[i] = zero_input;
                    changed = 1;
                    break;
                case GX_TEV_ADD:
                    /* 0 + 0 + d, no bias, no scale: the input is the stage's fourth input. */
                    if (input->tev.c_in[0].sel == HSD_TE_0 && input->tev.c_in[1].sel == HSD_TE_0 &&
                        input->tev.c_bias == 0 && input->tev.c_scale == 0) {
                        switch (input->tev.c_in[3].type) {
                        case HSD_TE_IMM:
                            texp->tev.c_in[i] = input->tev.c_in[3];
                            HSD_TExpRef(texp->tev.c_in[i].exp, texp->tev.c_in[i].sel);
                            HSD_TExpUnref(input, sel);
                            changed = 1;
                            break;
                        case HSD_TE_TEV:
                            /* Kept when it clamps the last input of a stage whose range needs it. */
                            if (i == 3 && input->tev.c_clamp != 0 && input->tev.c_range == 1)
                                break;
                            texp->tev.c_in[i] = input->tev.c_in[3];
                            HSD_TExpRef(texp->tev.c_in[i].exp, texp->tev.c_in[i].sel);
                            HSD_TExpUnref(input, sel);
                            changed = 1;
                            break;
                        case HSD_TE_TEX:
                            /* One texture and one swap per stage. */
                            if (texp->tev.tex != NULL && texp->tev.tex != input->tev.tex)
                                break;
                            if (texp->tev.tex_swap != HSD_TE_UNDEF && input->tev.tex_swap != HSD_TE_UNDEF &&
                                texp->tev.tex_swap != input->tev.tex_swap)
                                break;
                            texp->tev.c_in[i] = input->tev.c_in[3];
                            texp->tev.tex = input->tev.tex;
                            if (texp->tev.tex_swap == HSD_TE_UNDEF)
                                texp->tev.tex_swap = input->tev.tex_swap;
                            HSD_TExpUnref(input, sel);
                            changed = 1;
                            break;
                        case HSD_TE_RAS:
                            /* One colour channel and one swap per stage. */
                            if (texp->tev.chan != HSD_TE_UNDEF && texp->tev.chan != input->tev.chan)
                                break;
                            if (texp->tev.ras_swap != HSD_TE_UNDEF && input->tev.ras_swap != HSD_TE_UNDEF &&
                                texp->tev.ras_swap != input->tev.ras_swap)
                                break;
                            texp->tev.c_in[i] = input->tev.c_in[3];
                            texp->tev.chan = input->tev.chan;
                            if (texp->tev.ras_swap == HSD_TE_UNDEF)
                                texp->tev.ras_swap = input->tev.ras_swap;
                            HSD_TExpUnref(input, sel);
                            changed = 1;
                            break;
                        }
                    }
                    break;
                }
            } else {
                switch (input->tev.a_op) {
                case HSD_TE_UNDEF:
                    /* The stage computes no alpha: the input reads nothing. */
                    HSD_TExpUnref(input, sel);
                    texp->tev.c_in[i] = zero_input;
                    changed = 1;
                    break;
                case GX_TEV_ADD:
                    /* Nothing is done for an alpha read as a colour input. */
                    break;
                }
            }
        }
    }

    for (i = 0; i < 4; i++) {
        if (texp->tev.a_in[i].type == HSD_TE_TEV) {
            input = texp->tev.a_in[i].exp;
            sel = texp->tev.a_in[i].sel;
            /* Here the original ignores whether the input changed. */
            HSD_TExpSimplify(input);
            switch (input->tev.a_op) {
            case HSD_TE_UNDEF:
                HSD_TExpUnref(input, sel);
                texp->tev.a_in[i] = zero_input;
                changed = 1;
                break;
            case GX_TEV_ADD:
                if (input->tev.a_in[0].sel == HSD_TE_0 && input->tev.a_in[1].sel == HSD_TE_0 &&
                    input->tev.a_bias == 0 && input->tev.a_scale == 0) {
                    switch (input->tev.a_in[3].type) {
                    case HSD_TE_IMM:
                        texp->tev.a_in[i] = input->tev.a_in[3];
                        HSD_TExpRef(texp->tev.a_in[i].exp, texp->tev.a_in[i].sel);
                        HSD_TExpUnref(input, sel);
                        changed = 1;
                        /* The original has no break here: it goes on with the stage case (input reference
                         * taken and released a second time). */
                    case HSD_TE_TEV:
                        if (i == 3 && input->tev.a_clamp != 0 && input->tev.a_range == 1)
                            break;
                        texp->tev.a_in[i] = input->tev.a_in[3];
                        HSD_TExpRef(texp->tev.a_in[i].exp, texp->tev.a_in[i].sel);
                        HSD_TExpUnref(input, sel);
                        changed = 1;
                        break;
                    case HSD_TE_TEX:
                        if (texp->tev.tex != NULL && texp->tev.tex != input->tev.tex)
                            break;
                        texp->tev.a_in[i] = input->tev.a_in[3];
                        texp->tev.tex = input->tev.tex;
                        HSD_TExpUnref(input, sel);
                        changed = 1;
                        break;
                    case HSD_TE_RAS:
                        if (texp->tev.chan != HSD_TE_UNDEF && texp->tev.chan != input->tev.chan)
                            break;
                        texp->tev.a_in[i] = input->tev.a_in[3];
                        texp->tev.chan = input->tev.chan;
                        HSD_TExpUnref(input, sel);
                        changed = 1;
                        break;
                    }
                }
                break;
            }
        }
    }
    return changed;
}

/* Simplifies one stage by itself, until nothing changes: forgets the texture and the colour channel no input reads,
 * drops a colour or alpha result nobody references, and removes the inputs an operation ignores (a times 0, the
 * comparisons with nothing to compare). Returns 1 if anything changed. */
static s32 SimplifyThis(PTR(HSD_TExp) texp)
{
    s32 result = 0;
    s32 changed;
    s32 i;
    s32 colour_tex;
    s32 alpha_tex;
    s32 colour_ras;
    s32 alpha_ras;

    do {
        colour_tex = -1;
        alpha_tex = -1;
        colour_ras = -1;
        alpha_ras = -1;
        for (i = 0; i < 4; i++) {
            switch (texp->tev.c_in[i].type) {
            case HSD_TE_TEX:
                colour_tex = i;
                break;
            case HSD_TE_RAS:
                colour_ras = i;
                break;
            }
            switch (texp->tev.a_in[i].type) {
            case HSD_TE_TEX:
                alpha_tex = i;
                break;
            case HSD_TE_RAS:
                alpha_ras = i;
                break;
            }
        }
        if (colour_tex == -1 && alpha_tex == -1) {
            texp->tev.tex = NULL;
            texp->tev.tex_swap = HSD_TE_UNDEF;
        }
        if (colour_ras == -1 && alpha_ras == -1) {
            texp->tev.chan = HSD_TE_UNDEF;
            texp->tev.ras_swap = HSD_TE_UNDEF;
        }

        changed = 0;
        /* The colour part, unless the alpha operation is a comparison of colour components (8-13). */
        if (texp->tev.a_op == HSD_TE_UNDEF || texp->tev.a_op == GX_TEV_COMP_A8_GT ||
            texp->tev.a_op == GX_TEV_COMP_A8_EQ || texp->tev.a_op == GX_TEV_ADD || texp->tev.a_op == GX_TEV_SUB) {
            if (texp->tev.c_op != HSD_TE_UNDEF && texp->tev.c_ref == 0) {
                texp->tev.c_op = HSD_TE_UNDEF;
                for (i = 0; i < 4; i++) {
                    HSD_TExpUnref(texp->tev.c_in[i].exp, texp->tev.c_in[i].sel);
                    texp->tev.c_in[i] = zero_input;
                }
                changed = 1;
            }
            switch (texp->tev.c_op) {
            case GX_TEV_ADD:
            case GX_TEV_SUB:
                /* (1 - c) * a + c * b + d: with c = 0, b is not read; with c = 1, a is not read. */
                if (texp->tev.c_in[2].sel == HSD_TE_0) {
                    if (texp->tev.c_in[1].sel != HSD_TE_0) {
                        HSD_TExpUnref(texp->tev.c_in[1].exp, texp->tev.c_in[1].sel);
                        texp->tev.c_in[1] = zero_input;
                        changed = 1;
                    }
                    if (texp->tev.c_op == GX_TEV_ADD && texp->tev.c_in[3].sel == HSD_TE_0) {
                        /* a + 0: a becomes the added input. */
                        texp->tev.c_in[3] = texp->tev.c_in[0];
                        texp->tev.c_in[0] = zero_input;
                        texp->tev.c_clamp = 1;
                        changed = 1;
                    }
                }
                if (texp->tev.c_in[2].sel == HSD_TE_1) {
                    if (texp->tev.c_in[0].sel != HSD_TE_0) {
                        HSD_TExpUnref(texp->tev.c_in[0].exp, texp->tev.c_in[0].sel);
                        texp->tev.c_in[0] = zero_input;
                        changed = 1;
                    }
                    if (texp->tev.c_op == GX_TEV_ADD && texp->tev.c_in[3].sel == HSD_TE_0) {
                        texp->tev.c_in[3] = texp->tev.c_in[1];
                        texp->tev.c_in[1] = zero_input;
                        texp->tev.c_in[2] = zero_input;
                        changed = 1;
                    }
                }
                if (texp->tev.c_in[0].sel == HSD_TE_0 && texp->tev.c_in[1].sel == HSD_TE_1) {
                    /* 0 * (1 - c) + 1 * c: the factor itself. */
                    texp->tev.c_in[0] = texp->tev.c_in[2];
                    texp->tev.c_in[1] = zero_input;
                    texp->tev.c_in[2] = zero_input;
                    changed = 1;
                }
                if (texp->tev.c_in[0].sel == HSD_TE_0 && texp->tev.c_in[1].sel == HSD_TE_0 &&
                    texp->tev.c_in[3].sel == HSD_TE_0 && texp->tev.c_bias == 0) {
                    /* Nothing left to compute. */
                    texp->tev.c_op = HSD_TE_UNDEF;
                    HSD_TExpUnref(texp->tev.c_in[2].exp, texp->tev.c_in[2].sel);
                    texp->tev.c_in[2] = zero_input;
                    changed = 1;
                }
                break;
            case GX_TEV_COMP_R8_GT:
            case GX_TEV_COMP_GR16_GT:
            case GX_TEV_COMP_BGR24_GT:
            case GX_TEV_COMP_RGB8_GT:
                /* a > b with b = 0 or a = 0: no comparison left (d alone, or d plus c). */
                if (texp->tev.c_in[2].sel == HSD_TE_0) {
                    texp->tev.c_op = GX_TEV_ADD;
                    HSD_TExpUnref(texp->tev.c_in[0].exp, texp->tev.c_in[0].sel);
                    texp->tev.c_in[0] = zero_input;
                    HSD_TExpUnref(texp->tev.c_in[1].exp, texp->tev.c_in[1].sel);
                    texp->tev.c_in[1] = zero_input;
                    changed = 1;
                } else if (texp->tev.c_in[0].sel == HSD_TE_0) {
                    texp->tev.c_op = GX_TEV_ADD;
                    HSD_TExpUnref(texp->tev.c_in[1].exp, texp->tev.c_in[1].sel);
                    texp->tev.c_in[1] = zero_input;
                    HSD_TExpUnref(texp->tev.c_in[2].exp, texp->tev.c_in[2].sel);
                    texp->tev.c_in[2] = zero_input;
                    changed = 1;
                }
                break;
            case GX_TEV_COMP_R8_EQ:
            case GX_TEV_COMP_GR16_EQ:
            case GX_TEV_COMP_BGR24_EQ:
            case GX_TEV_COMP_RGB8_EQ:
                /* a == b with c = 0, or with a = b = 0 (always equal: d plus c). */
                if (texp->tev.c_in[2].sel == HSD_TE_0) {
                    texp->tev.c_op = GX_TEV_ADD;
                    HSD_TExpUnref(texp->tev.c_in[0].exp, texp->tev.c_in[0].sel);
                    texp->tev.c_in[0] = zero_input;
                    HSD_TExpUnref(texp->tev.c_in[1].exp, texp->tev.c_in[1].sel);
                    texp->tev.c_in[1] = zero_input;
                    changed = 1;
                } else if (texp->tev.c_in[0].sel == HSD_TE_0 && texp->tev.c_in[1].sel == HSD_TE_0) {
                    texp->tev.c_op = GX_TEV_ADD;
                    texp->tev.c_in[0] = texp->tev.c_in[2];
                    texp->tev.c_in[2] = zero_input;
                    changed = 1;
                }
                break;
            }
        }

        /* The alpha part, the same way. */
        if (texp->tev.a_op != HSD_TE_UNDEF && texp->tev.a_ref == 0) {
            texp->tev.a_op = HSD_TE_UNDEF;
            for (i = 0; i < 4; i++) {
                HSD_TExpUnref(texp->tev.a_in[i].exp, texp->tev.a_in[i].sel);
                texp->tev.a_in[i] = zero_input;
            }
            changed = 1;
        }
        switch (texp->tev.a_op) {
        case GX_TEV_ADD:
        case GX_TEV_SUB:
            if (texp->tev.a_in[2].sel == HSD_TE_0) {
                if (texp->tev.a_in[1].sel != HSD_TE_0) {
                    HSD_TExpUnref(texp->tev.a_in[1].exp, texp->tev.a_in[1].sel);
                    texp->tev.a_in[1] = zero_input;
                    changed = 1;
                }
                if (texp->tev.a_op == GX_TEV_ADD && texp->tev.a_in[3].sel == HSD_TE_0) {
                    texp->tev.a_in[3] = texp->tev.a_in[0];
                    texp->tev.a_in[0] = zero_input;
                    changed = 1;
                }
            }
            if (texp->tev.a_in[2].sel == HSD_TE_1) {
                if (texp->tev.a_in[0].sel != HSD_TE_0) {
                    HSD_TExpUnref(texp->tev.a_in[0].exp, texp->tev.a_in[0].sel);
                    texp->tev.a_in[0] = zero_input;
                    changed = 1;
                }
                if (texp->tev.a_op == GX_TEV_ADD && texp->tev.a_in[3].sel == HSD_TE_0) {
                    texp->tev.a_in[3] = texp->tev.a_in[1];
                    texp->tev.a_in[1] = zero_input;
                    texp->tev.a_in[2] = zero_input;
                    changed = 1;
                }
            }
            if (texp->tev.a_in[0].sel == HSD_TE_0 && texp->tev.a_in[1].sel == HSD_TE_0 &&
                texp->tev.a_in[3].sel == HSD_TE_0) {
                texp->tev.a_op = HSD_TE_UNDEF;
                changed = 1;
            }
            break;
        case GX_TEV_COMP_R8_GT:
        case GX_TEV_COMP_R8_EQ:
        case GX_TEV_COMP_GR16_GT:
        case GX_TEV_COMP_GR16_EQ:
        case GX_TEV_COMP_BGR24_GT:
        case GX_TEV_COMP_BGR24_EQ:
            if (texp->tev.a_in[2].sel == HSD_TE_0) {
                texp->tev.a_op = GX_TEV_ADD;
                HSD_TExpUnref(texp->tev.a_in[0].exp, texp->tev.a_in[0].sel);
                texp->tev.a_in[0] = zero_input;
                HSD_TExpUnref(texp->tev.a_in[1].exp, texp->tev.a_in[1].sel);
                texp->tev.a_in[1] = zero_input;
                changed = 1;
            }
            break;
        case GX_TEV_COMP_A8_GT:
            if (texp->tev.a_in[2].sel == HSD_TE_0) {
                texp->tev.a_op = GX_TEV_ADD;
                HSD_TExpUnref(texp->tev.a_in[0].exp, texp->tev.a_in[0].sel);
                texp->tev.a_in[0] = zero_input;
                HSD_TExpUnref(texp->tev.a_in[1].exp, texp->tev.a_in[1].sel);
                texp->tev.a_in[1] = zero_input;
                changed = 1;
            } else if (texp->tev.a_in[0].sel == HSD_TE_0) {
                texp->tev.a_op = GX_TEV_ADD;
                HSD_TExpUnref(texp->tev.a_in[1].exp, texp->tev.a_in[1].sel);
                texp->tev.a_in[1] = zero_input;
                HSD_TExpUnref(texp->tev.a_in[2].exp, texp->tev.a_in[2].sel);
                texp->tev.a_in[2] = zero_input;
                changed = 1;
            }
            break;
        case GX_TEV_COMP_A8_EQ:
            if (texp->tev.a_in[2].sel == HSD_TE_0) {
                texp->tev.a_op = GX_TEV_ADD;
                HSD_TExpUnref(texp->tev.a_in[0].exp, texp->tev.a_in[0].sel);
                texp->tev.a_in[0] = zero_input;
                HSD_TExpUnref(texp->tev.a_in[1].exp, texp->tev.a_in[1].sel);
                texp->tev.a_in[1] = zero_input;
                changed = 1;
            } else if (texp->tev.a_in[0].sel == HSD_TE_0 && texp->tev.a_in[1].sel == HSD_TE_0) {
                texp->tev.a_op = GX_TEV_ADD;
                texp->tev.a_in[0] = texp->tev.a_in[2];
                texp->tev.a_in[2] = zero_input;
                changed = 1;
            }
            break;
        }
        if (changed)
            result = 1;
    } while (changed);
    return result;
}

/* Simplifies a stage and the stages that feed it. Returns 1 if anything changed. */
s32 HSD_TExpSimplify(PTR(HSD_TExp) texp)
{
    s32 changed;

    changed = 0;
    if (GC_FALLS_THROUGH(HSD_TExpGetType(texp) != HSD_TE_TEV))
        return 0;
    if (GC_FALLS_THROUGH(GC_CALL(SimplifySrc)(texp)))
        changed = 1;
    if (GC_FALLS_THROUGH(GC_CALL(SimplifyThis)(texp)))
        changed = 1;
    if (GC_FALLS_THROUGH(SimplifyByMerge(texp)))
        changed = 1;
    GC_CALL(TExpSimplifyExtra)(texp);
    return changed;
}

/* Range of a stage's colour result (c_range): 1 when it may leave [0, 1], from the range of its added input, of its
 * other inputs, its operation, bias and scale (in 1/256 steps; 0x100 = 1). Inlined by the original compiler. */
static inline void SetColourRange(PTR(HSD_TExp) texp)
{
    s32 range = 0;
    s32 i;

    if (GC_FALLS_THROUGH(texp->tev.c_in[3].sel != HSD_TE_0)) {
        switch (GC_PATH_SWITCH(HSD_TExpGetType(texp->tev.c_in[3].exp), stage_kind_path)) {
        case HSD_TE_TEV:
            if (GC_FALLS_THROUGH(texp->tev.c_in[3].sel == HSD_TE_RGB)) {
                if (GC_FALLS_THROUGH(texp->tev.c_in[3].exp->tev.c_clamp != 1) &&
                    GC_FALLS_THROUGH(texp->tev.c_in[3].exp->tev.c_range == 1)) {
                    texp->tev.c_range = 1;
                    return;
                }
                range = 0x100;
            } else {
                if (GC_FALLS_THROUGH(texp->tev.c_in[3].exp->tev.a_clamp != 1) &&
                    GC_FALLS_THROUGH(texp->tev.c_in[3].exp->tev.a_range == 1)) {
                    texp->tev.c_range = 1;
                    return;
                }
                range = 0x100;
            }
            break;
        default:
            range = 0x100;
            break;
        }
    }
    for (i = 0; i < 3; i++) {
        if (GC_FALLS_THROUGH(texp->tev.c_in[i].sel != HSD_TE_0)) {
            if (GC_FALLS_THROUGH(texp->tev.c_op == GX_TEV_SUB)) {
                texp->tev.c_range = 1;
                return;
            }
            range += 0x100;
            break;
        }
        GC_TAKEN(i < 2); /* the original counts the loop down in CTR (bdnz) */
    }
    switch (GC_PATH_SWITCH(texp->tev.c_bias, bias_path)) {
    case GX_TB_ADDHALF:
        range += 0x80;
        break;
    case GX_TB_SUBHALF:
        texp->tev.c_range = 1;
        return;
    }
    switch (GC_PATH_SWITCH(texp->tev.c_scale, scale_path)) {
    case GX_CS_SCALE_2:
        range *= 2;
        break;
    case GX_CS_SCALE_4:
        range *= 4;
        break;
    case GX_CS_DIVIDE_2:
        range /= 2;
        break;
    }
    texp->tev.c_range = range > 0x100;
}

/* Range of a stage's alpha result (a_range), the same way. Inlined by the original compiler. */
static inline void SetAlphaRange(PTR(HSD_TExp) texp)
{
    s32 range = 0;
    s32 i;

    if (GC_FALLS_THROUGH(texp->tev.a_in[3].sel != HSD_TE_0)) {
        switch (GC_PATH_SWITCH(HSD_TExpGetType(texp->tev.a_in[3].exp), stage_kind_path)) {
        case HSD_TE_TEV:
            if (GC_FALLS_THROUGH(texp->tev.a_in[3].exp->tev.a_clamp != 1) &&
                GC_FALLS_THROUGH(texp->tev.a_in[3].exp->tev.a_range == 1)) {
                texp->tev.a_range = 1;
                return;
            }
            range = 0x100;
            break;
        default:
            range = 0x100;
            break;
        }
    }
    for (i = 0; i < 3; i++) {
        if (GC_FALLS_THROUGH(texp->tev.a_in[i].sel != HSD_TE_0)) {
            if (GC_FALLS_THROUGH(texp->tev.a_op == GX_TEV_SUB)) {
                texp->tev.a_range = 1;
                return;
            }
            range += 0x100;
            break;
        }
        GC_TAKEN(i < 2); /* the original counts the loop down in CTR (bdnz) */
    }
    switch (GC_PATH_SWITCH(texp->tev.a_bias, bias_path)) {
    case GX_TB_ADDHALF:
        range += 0x80;
        break;
    case GX_TB_SUBHALF:
        texp->tev.a_range = 1;
        return;
    }
    switch (GC_PATH_SWITCH(texp->tev.a_scale, scale_path)) {
    case GX_CS_SCALE_2:
        range *= 2;
        break;
    case GX_CS_SCALE_4:
        range *= 4;
        break;
    case GX_CS_DIVIDE_2:
        range /= 2;
        break;
    }
    texp->tev.a_range = range > 0x100;
}

/* The ranges of a stage's colour and alpha results. */
static void TExpSimplifyExtra(PTR(HSD_TExp) texp)
{
    SetColourRange(texp);
    SetAlphaRange(texp);
}

/* A stage that only passes on its fourth input: 0 + 0 + d, no bias, no scale. Inlined by the original compiler. */
static inline s32 IsColourPassThrough(PTR(HSD_TExp) texp)
{
    return GC_FALLS_THROUGH(texp->tev.c_op == GX_TEV_ADD) && GC_FALLS_THROUGH(texp->tev.c_in[0].sel == HSD_TE_0) &&
           GC_FALLS_THROUGH(texp->tev.c_in[1].sel == HSD_TE_0) && GC_FALLS_THROUGH(texp->tev.c_bias == 0) &&
           GC_FALLS_THROUGH(texp->tev.c_scale == 0);
}

static inline s32 IsAlphaPassThrough(PTR(HSD_TExp) texp)
{
    return GC_FALLS_THROUGH(texp->tev.a_op == GX_TEV_ADD) && GC_FALLS_THROUGH(texp->tev.a_in[0].sel == HSD_TE_0) &&
           GC_FALLS_THROUGH(texp->tev.a_in[1].sel == HSD_TE_0) && GC_FALLS_THROUGH(texp->tev.a_bias == 0) &&
           GC_FALLS_THROUGH(texp->tev.a_scale == 0);
}

/* Second simplification, after the registers are assigned: an input that passes on an immediate or a constant colour
 * (the stage's one constant selection) is read directly. Returns 0. */
s32 HSD_TExpSimplify2(PTR(HSD_TExp) texp)
{
    s32 i;

    for (i = 0; i < 4; i++) {
        PTR(HSD_TExp) input = texp->tev.c_in[i].exp;
        u8 sel = texp->tev.c_in[i].sel;

        if (GC_FALLS_THROUGH(texp->tev.c_in[i].type == HSD_TE_TEV) && GC_FALLS_THROUGH(sel == HSD_TE_RGB) &&
            GC_FALLS_THROUGH(IsColourPassThrough(input))) {
            switch (GC_PATH_SWITCH(input->tev.c_in[3].type, pass_through_kind_path)) {
            case HSD_TE_KONST:
                if (GC_FALLS_THROUGH(texp->tev.kcsel == HSD_TE_UNDEF))
                    texp->tev.kcsel = input->tev.kcsel;
                else if (GC_TAKEN(texp->tev.kcsel != input->tev.kcsel))
                    break;
                /* fall through: the constant is now the stage's */
            case HSD_TE_IMM:
                texp->tev.c_in[i] = input->tev.c_in[3];
                HSD_TExpRef(texp->tev.c_in[i].exp, texp->tev.c_in[i].sel);
                HSD_TExpUnref(input, sel);
                break;
            }
        }
        GC_TAKEN(i < 3); /* the original tests the end of the loop at its bottom only */
    }
    for (i = 0; i < 4; i++) {
        u8 sel = texp->tev.a_in[i].sel;
        PTR(HSD_TExp) input = texp->tev.a_in[i].exp;

        if (GC_FALLS_THROUGH(texp->tev.a_in[i].type == HSD_TE_TEV) && GC_FALLS_THROUGH(IsAlphaPassThrough(input))) {
            switch (GC_PATH_SWITCH(input->tev.a_in[3].type, pass_through_kind_path)) {
            case HSD_TE_KONST:
                if (GC_FALLS_THROUGH(texp->tev.kasel == HSD_TE_UNDEF))
                    texp->tev.kasel = input->tev.kasel;
                else if (GC_TAKEN(texp->tev.kasel != input->tev.kasel))
                    break;
                /* fall through */
            case HSD_TE_IMM:
                texp->tev.a_in[i] = input->tev.a_in[3];
                HSD_TExpRef(texp->tev.a_in[i].exp, texp->tev.a_in[i].sel);
                HSD_TExpUnref(input, sel);
                break;
            }
        }
        GC_TAKEN(i < 3); /* the original tests the end of the loop at its bottom only */
    }
    return 0;
}
