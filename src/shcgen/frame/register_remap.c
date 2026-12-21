// The code names each register variable by the register SHCMDL gave it.
// A remap range has SHCPEP put a scratch register in its place, from one
// expression serial to another.
#include "shcgen_frame.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_r0.h"
#include "shcgen_reg_file.h"

// The first FPR a call preserves: the first past the argument FRs from FR4.
#define FIRST_SAVED_FPR (g_request->extra_reg + SHC_REG_FR4)
#define NO_SCRATCH_REG 0xff

// Whether live lies within gap, a scratch register's free range. VC6 builds
// R04 and later only with live on the left of each comparison.
#define RANGE_FITS(live, gap)                                                  \
    ((live)->start >= (gap)->start && (live)->end <= (gap)->end)
#define SAME_START(live, gap) ((live)->start == (gap)->start)
#define SAME_END(live, gap) ((live)->end == (gap)->end)

void SHC_CDECL remap_register_variables_to_scratch_registers(void)
{
    shcgen_lreg_entry *entry;
    shcgen_lreg_entry *alias;
    const shcgen_reg_range *live;
    shcgen_reg_range *gap;
    shcgen_reg_range **gap_link;
    shcgen_reg_range *right_gap;
    shcgen_remap_range *mapping;
    shcgen_remap_range *tail;
    unsigned char scratch;
    unsigned char var_reg;
    unsigned char selected;
    short fits;

    merge_and_sort_lreg_entries();
    entry = g_lreg_table;

    // A scratch register's last free range is still open, with end 0. It
    // closes at the function's last serial.
    for (scratch = 0; scratch < SHCGEN_REMAP_REG_COUNT; scratch++) {
        if (g_gpr_contents[scratch].free_ranges_tail != 0 &&
            g_gpr_contents[scratch].free_ranges_tail->end == 0) {
            g_gpr_contents[scratch].free_ranges_tail->end = g_stmt_serial;
        }
        if (g_fpr_contents[scratch].free_ranges_tail != 0 &&
            g_fpr_contents[scratch].free_ranges_tail->end == 0) {
            g_fpr_contents[scratch].free_ranges_tail->end = g_stmt_serial;
        }
    }

    for (; entry->lreg != 0; entry++) {
        // Below R8 only an R0 candidate, SHCGEN_LREG_R0_CANDIDATE, may
        // move. No scratch FR and no argument FR moves.
        if (entry->reg < SHC_REG_R8 &&
            (entry->flags & SHCGEN_LREG_R0_CANDIDATE) == 0) {
            continue;
        }
        if (entry->reg >= SHC_REG_FR0 && entry->reg < FIRST_SAVED_FPR) {
            continue;
        }
#if SHC_RELEASE != 5010
        // A DR is a pair of FRs, which no one scratch FR holds.
        if (entry->reg >= SHC_REG_DR0) {
            continue;
        }
#endif

        fits = 0;
        selected = NO_SCRATCH_REG;
        var_reg = (unsigned char)entry->reg;

        // selected is the lowest scratch register whose free ranges hold
        // each live range, when fits is 1. The search changes no range.
        for (scratch = 0; scratch < SHCGEN_REMAP_REG_COUNT && !fits;
             scratch++) {
            for (live = entry->live_ranges; live != 0; live = live->next) {
                if (var_reg >= FIRST_SAVED_FPR) {
                    gap = g_fpr_contents[scratch].free_ranges;
                } else {
                    gap = g_gpr_contents[scratch].free_ranges;
                }
                for (; gap != 0; gap = gap->next) {
                    if (RANGE_FITS(live, gap)) {
                        fits = 1;
                        selected = scratch;
                        break;
                    }
                    fits = 0;
                }
                if (!fits) {
                    break;
                }
            }
        }

        if (fits == 1 && (entry->flags & SHCGEN_LREG_R0_CANDIDATE) != 0 &&
            selected != 0) {
            // R0 doesn't fit. A parameter or local in an argument register
            // (R4..R7) moves only into R0. Any other R0 candidate moves and
            // gives R0 up.
            //
            // The copy through original_reg leaves var_reg unchanged. VC4.1
            // builds the originals before R04 only with this local. Without it,
            // 9 of R26's 1049 bytes differ. R10's function has 1034 bytes, not
            // 1039. No count of names above the function makes it match. VC6
            // builds the later ones either way.
            signed char original_reg = (signed char)var_reg;
            if ((SHCGEN_REG_BIT(original_reg) &
                 (unsigned int)SHCGEN_ARG_GPR_MASK) != 0) {
                var_reg = (unsigned char)original_reg;
                fits = 0;
            } else {
                // The variable still needs R0 at its r0_serials. They leave
                // R0's free ranges before the next search.
                entry->flags &= (unsigned char)~SHCGEN_LREG_R0_CANDIDATE;
                reserve_r0_at_serials(entry->r0_serials);
            }
        }

        if (fits == 1) {
            for (live = entry->live_ranges; live != 0; live = live->next) {
                mapping = alloc_zeroed(sizeof *mapping);
                mapping->var_reg = var_reg;
                if (var_reg >= FIRST_SAVED_FPR) {
                    mapping->scratch_reg =
                        (unsigned char)(selected + SHC_REG_FR0);
                } else {
                    mapping->scratch_reg = selected;
                }
                mapping->start = live->start;
                mapping->end = live->end;
                mapping->next = 0;
                if (g_current_aux_record->remap_list != 0) {
                    tail = g_current_aux_record->remap_list;
                    while (tail != 0 && tail->next != 0) {
                        tail = tail->next;
                    }
                    tail->next = mapping;
                } else {
                    g_current_aux_record->remap_list = mapping;
                }
                g_current_aux_record->remap_count++;

                // A parameter that moves into R0 arrives in var_reg.
                // r0_var_reg has SHCPEP copy it into R0 on entry.
                if (var_reg < FIRST_SAVED_FPR && selected == 0 &&
                    (entry->flags & SHCGEN_LREG_PARAMETER) != 0) {
                    g_current_aux_record->r0_var_reg = var_reg;
                }

                // The bank test repeats for gap and gap_link. With one test
                // setting both, VC4.1 builds this function 34 bytes shorter
                // than the originals, and VC6 18 bytes shorter.
                if (var_reg >= FIRST_SAVED_FPR) {
                    gap = g_fpr_contents[selected].free_ranges;
                } else {
                    gap = g_gpr_contents[selected].free_ranges;
                }
                if (var_reg >= FIRST_SAVED_FPR) {
                    gap_link = &g_fpr_contents[selected].free_ranges;
                } else {
                    gap_link = &g_gpr_contents[selected].free_ranges;
                }
                for (; gap != 0; gap_link = &gap->next, gap = gap->next) {
                    if (!RANGE_FITS(live, gap)) {
                        continue;
                    }
                    // Take live's serials out of gap. gap is freed where
                    // they match it, loses the end they share, or else
                    // splits around them.
                    if (SAME_START(live, gap)) {
                        if (SAME_END(live, gap)) {
                            *gap_link = gap->next;
                            pool_free(gap, sizeof *gap);
                        } else {
                            gap->start = live->end + 1;
                        }
                    } else if (SAME_END(live, gap)) {
                        gap->end = live->start - 1;
                    } else {
                        right_gap = alloc_zeroed(sizeof *right_gap);
                        if (right_gap == 0) {
                            report_stage_message(SHCGEN_MSG_REG_ALLOC, 1, 0, 0,
                                                 0);
                        }
                        right_gap->start = live->end + 1;
                        right_gap->end = gap->end;
                        right_gap->next = gap->next;
                        gap->end = live->start - 1;
                        gap->next = right_gap;
                    }
                    break;
                }
            }

            // DB2 gives each logical register its entry's reg. Every entry
            // of var_reg names the scratch register now, those that
            // merge_and_sort_lreg_entries left without ranges included.
            if (g_request->debug_enabled != 0) {
                for (alias = g_lreg_table; alias->lreg != 0; alias++) {
                    if (alias->reg != var_reg) {
                        continue;
                    }
                    if (var_reg >= FIRST_SAVED_FPR) {
                        alias->reg = (short)(selected + SHC_REG_FR0);
                    } else {
                        alias->reg = selected;
                    }
                }
            }

            // The scratch register counts as used and var_reg no longer
            // does. end_function_code saves registers by these masks.
            if (var_reg >= FIRST_SAVED_FPR) {
                g_used_fpr_mask |= (unsigned short)SHCGEN_REG_BIT(selected);
                g_used_fpr_mask &=
                    (unsigned short)~SHCGEN_REG_BIT(var_reg - SHC_REG_FR0);
            } else {
                g_used_gpr_mask |= (unsigned short)SHCGEN_REG_BIT(selected);
                g_used_gpr_mask &= (unsigned short)~SHCGEN_REG_BIT(var_reg);
            }
        } else if ((entry->flags & SHCGEN_LREG_R0_CANDIDATE) != 0) {
            entry->flags &= (unsigned char)~SHCGEN_LREG_R0_CANDIDATE;
            reserve_r0_at_serials(entry->r0_serials);
        }
    }
}
