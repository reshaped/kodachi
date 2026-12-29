// The three choosers. Each scans its bank twice. Pass 0 takes the registers a
// call preserves or passes arguments in, from 4 up. Pass 1 takes the first
// four, and runs unless pass 0 finds a preferred register. The lowest rank
// that either pass finds wins.
#include "shcgen_cache.h"
#include "shcgen_reg_choice.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// VC4.1 updates the word in memory, as the originals do, when the mask is
// addressed as a single element. A plain scalar gives a load, OR and store.
#define USED_FPR_MASK (&g_used_fpr_mask)[0]

// The stamp in FPR cache slot r - bias. VC6 folds bias into the load's
// displacement, as the originals do, only where r joins g_fpr_contents before
// bias comes off. That pointer lies outside the array, so the native build
// subtracts first.
#if defined(_MSC_VER)
#define FPR_STAMP(r, bias) ((g_fpr_contents + (r) - (bias))->stamp)
#else
#define FPR_STAMP(r, bias) (g_fpr_contents[(r) - (bias)].stamp)
#endif

// Whether a register of this rank caches a value. Of those with one such rank,
// the choosers keep the register with the oldest stamp, across both passes. At
// any other rank above 0 they keep the first register they scan. Rank 0 ends
// the search.
#define CACHED_RANK(rank)                                                      \
    ((rank) == SHCGEN_RANK_PREFERRED_CACHED || (rank) == SHCGEN_RANK_CACHED || \
     (rank) == SHCGEN_RANK_CACHED + 1)

// Keep the first register scanned at any other rank. The assignment to slot is
// unconditional. VC6 builds the originals of R04 and later only so. With an if
// guarding it, 229 of choose_general_register's 524 bytes differ.
#define KEEP_FIRST(slot, reg) ((slot) = (slot) == -1 ? (reg) : (slot))

// Add to excluded the registers from 4 up that held, a mask of the bank's
// variables, names, and the bits of more. VC6 builds R04 and later only with
// the signed store, and VC4.1 the earlier releases only with the plain one.
#if SHC_VC6
#define EXCLUDE_VARIABLES(excluded, held, more)                                \
    SHCGEN_SIGNED_REG_MASK(excluded) =                                         \
        (short)((short)(excluded) | ((short)(held) & ~SHCGEN_REMAP_REG_MASK) | \
                (more))
#else
#define EXCLUDE_VARIABLES(excluded, held, more)                                \
    excluded = (unsigned short)((excluded) |                                   \
                                ((held) & ~SHCGEN_REMAP_REG_MASK) | (more))
#endif

// Pass 0 scans R4 to R14 upward. Pass 1 scans R0 to R3 upward when ascending is
// 1 and g_r0_candidate is clear, and downward otherwise.
short SHC_CDECL choose_general_register(unsigned short excluded,
                                        short preferred, signed char ascending)
{
    short pass;
    short best;
    short by_rank[SHCGEN_RANK_FALLBACK];
    short reg;
    short scan_first;
    short scan_last;
    short scan_step;
    short rank;
    short holder;
    unsigned short chosen_bit;

    best = -1;
#if SHC_VC4 && SHC_RELEASE == 5103
    // In R03, VC4.1 loads the byte into AX and masks g_var_gpr_mask in CX only
    // through holder. The scan below uses holder again.
    holder = *(volatile signed char *)&g_chooser_extra_excluded;
    holder |= g_var_gpr_mask & ~SHCGEN_REMAP_REG_MASK;
    excluded |= holder;
#else
    EXCLUDE_VARIABLES(excluded, g_var_gpr_mask,
                      (short)g_chooser_extra_excluded);
#endif
    for (reg = 0; reg < SHCGEN_RANK_FALLBACK; reg++) {
        by_rank[reg] = -1;
    }
    // While g_r0_candidate is set, R0 ranks one worse than it otherwise would.
    // R0 counts as the register chosen last and as the one register avoided,
    // which rank_register_choice charges once. Pass 1 also drops R0 from
    // preferred and scans down to it.
#if defined(SHC_SATURN) || defined(SHC_SF3)
    if (SHCGEN_R0VAR_AVOIDS(g_r0_candidate)) {
#else
    if (g_r0_candidate != 0) {
#endif
        g_last_chosen_reg = SHC_REG_R0;
        g_avoid_reg_mask = SHCGEN_R0_MASK;
    }
    for (pass = 0; pass <= 1 && best == -1; pass++) {
        if (pass == 1) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
            if (SHCGEN_R0VAR_HELD(g_r0_candidate)) {
#else
            if (g_r0_candidate != 0) {
#endif
                scan_first = SHC_REG_R4 - 1;
                scan_last = SHC_REG_R0;
                scan_step = -1;
                if ((preferred & SHCGEN_R0_MASK) != 0
#if defined(SHC_SATURN) || defined(SHC_SF3)
                    && SHCGEN_R0VAR_AVOIDS(g_r0_candidate)
#endif
                ) {
                    preferred &= ~SHCGEN_R0_MASK;
                }
            } else {
                if (ascending == 1) {
                    scan_first = SHC_REG_R0;
                    scan_last = SHC_REG_R4 - 1;
                    scan_step = 1;
                } else {
                    scan_first = SHC_REG_R4 - 1;
                    scan_last = SHC_REG_R0;
                    scan_step = -1;
                }
            }
        } else {
            scan_first = SHC_REG_R4;
            scan_last = SHC_REG_SP - 1;
            scan_step = 1;
        }
        reg = scan_first;
        while (reg != scan_last + scan_step && best == -1) {
            if (((short)excluded & (1 << reg)) == 0) {
                rank = rank_register_choice((int)reg, (int)(short)preferred,
                                            g_gpr_contents);
                if (rank == SHCGEN_RANK_PREFERRED) {
                    best = reg;
                } else if (CACHED_RANK(rank)) {
                    holder = by_rank[rank - 1];
                    if (holder == -1 || g_gpr_contents[holder].stamp >
                                            g_gpr_contents[reg].stamp) {
                        by_rank[rank - 1] = reg;
                    }
                } else {
                    KEEP_FIRST(by_rank[rank - 1], reg);
                }
            }
            reg = (short)(reg + scan_step);
        }
    }
    if (best == -1) {
        for (reg = 0; reg < SHCGEN_RANK_FALLBACK; reg++) {
            if (by_rank[reg] != -1) {
                best = by_rank[reg];
                break;
            }
        }
    }
    if (best != -1) {
        chosen_bit = (unsigned short)(1 << best);
        invalidate_register_contents(SHCGEN_GPRS_IN_BOTH(chosen_bit));
        g_used_gpr_mask |= chosen_bit;
        g_last_chosen_reg = (signed char)best;
    }
    if (best == SHC_REG_R0) {
        g_r0_used = 1;
    }
    return best;
}

// Pass 0 scans FR4 to FR15 upward, and pass 1 FR3 to FR0 downward.
short SHC_CDECL choose_float_register(unsigned short excluded, short preferred)
{
    short scan_first;
    short scan_last;
    short scan_step;
    short pass;
    short by_rank[SHCGEN_RANK_FALLBACK];
    short reg;
    short rank;
    short best;
    short holder;

    best = -1;
    EXCLUDE_VARIABLES(excluded, g_var_fpr_mask, 0);
    for (reg = 0; reg < SHCGEN_RANK_FALLBACK; reg++) {
        by_rank[reg] = -1;
    }
    for (pass = 0; pass <= 1 && best == -1; pass++) {
        if (pass == 1) {
            scan_first = SHC_REG_FR3;
            scan_last = SHC_REG_FR0;
            scan_step = -1;
        } else {
            scan_first = SHC_REG_FR4;
            scan_last = SHC_REG_FR15;
            scan_step = 1;
        }
        reg = scan_first;
        while (reg != scan_last + scan_step && best == -1) {
            if (((short)excluded & (1 << (reg - SHC_REG_FR0))) == 0) {
                rank = rank_register_choice((int)reg - SHC_REG_FR0,
                                            (int)preferred, g_fpr_contents);
                if (rank == SHCGEN_RANK_PREFERRED) {
                    best = reg;
                } else if (CACHED_RANK(rank)) {
                    holder = by_rank[rank - 1];
                    if (holder == -1 || FPR_STAMP(holder, SHC_REG_FR0) >
                                            FPR_STAMP(reg, SHC_REG_FR0)) {
                        by_rank[rank - 1] = reg;
                    }
                } else {
                    KEEP_FIRST(by_rank[rank - 1], reg);
                }
            }
            reg = (short)(reg + scan_step);
        }
    }
    if (best == -1) {
        for (reg = 0; reg < SHCGEN_RANK_FALLBACK; reg++) {
            if (by_rank[reg] != -1) {
                best = by_rank[reg];
                break;
            }
        }
    }
    if (best != -1) {
        invalidate_register_contents(1U << best);
        g_last_chosen_reg = (signed char)best;
        USED_FPR_MASK |= (unsigned short)(1 << (best - SHC_REG_FR0));
    }
    return best;
}

// A DR number less SHC_REG_DR0 is the bank index of its first FR. Less
// DR_SECOND_BIAS, it is the index of the second: DR2 gives FR2 and FR3.
#define DR_SECOND_BIAS (SHC_REG_DR0 - 1)

// Pass 0 scans DR4 to DR14 upward, and pass 1 DR2 and DR0. A pair displaces
// the one held at a cached rank only if both its FRs' stamps are older.
short SHC_CDECL choose_float_register_pair(unsigned short excluded,
                                           short preferred)
{
    short pass;
    short best;
    short by_rank[SHCGEN_RANK_FALLBACK];
    short reg;
    short scan_first;
    short scan_last;
    short scan_step;
    short rank;
    short holder;

    best = -1;
    EXCLUDE_VARIABLES(excluded, g_var_fpr_mask, 0);
    for (reg = 0; reg < SHCGEN_RANK_FALLBACK; reg++) {
        by_rank[reg] = -1;
    }
    for (pass = 0; pass <= 1 && best == -1; pass++) {
        if (pass == 1) {
            scan_first = SHC_REG_DR2;
            scan_last = SHC_REG_DR0;
            scan_step = -2;
        } else {
            scan_first = SHC_REG_DR4;
            scan_last = SHC_REG_DR14;
            scan_step = 2;
        }
        reg = scan_first;
        while (reg != scan_last + scan_step && best == -1) {
            if (((short)excluded & ((1 << (reg - DR_SECOND_BIAS)) |
                                    (1 << (reg - SHC_REG_DR0)))) == 0) {
                rank = rank_register_pair_choice(
                    (int)reg - SHC_REG_DR0, (int)preferred, g_fpr_contents);
                if (rank == SHCGEN_RANK_PREFERRED) {
                    best = reg;
                } else if (CACHED_RANK(rank)) {
                    holder = by_rank[rank - 1];
                    if (holder == -1 || (FPR_STAMP(holder, SHC_REG_DR0) >
                                             FPR_STAMP(reg, SHC_REG_DR0) &&
                                         FPR_STAMP(holder, DR_SECOND_BIAS) >
                                             FPR_STAMP(reg, DR_SECOND_BIAS))) {
                        by_rank[rank - 1] = reg;
                    }
                } else {
                    KEEP_FIRST(by_rank[rank - 1], reg);
                }
            }
            reg = (short)(reg + scan_step);
        }
    }
    if (best == -1) {
        for (reg = 0; reg < SHCGEN_RANK_FALLBACK; reg++) {
            if (by_rank[reg] != -1) {
                best = by_rank[reg];
                break;
            }
        }
    }
    if (best != -1) {
        // DR14's FR15 lands on bit 31 of the combined mask, hence the unsigned
        // shifts.
        invalidate_register_contents(
            ((1U << (best - SHC_REG_DR0)) | (1U << (best - DR_SECOND_BIAS)))
            << 16);
        g_last_chosen_reg = (signed char)best;
        USED_FPR_MASK |= (unsigned short)((1U << (best - DR_SECOND_BIAS)) |
                                          (1U << (best - SHC_REG_DR0)));
    }
    return best;
}

// R10's unit, r10/register_choice.c, goes on to other sources.
#undef DR_SECOND_BIAS
#undef EXCLUDE_VARIABLES
#undef KEEP_FIRST
#undef CACHED_RANK
#undef FPR_STAMP
#undef USED_FPR_MASK
