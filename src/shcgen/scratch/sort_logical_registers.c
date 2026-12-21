#include "shcgen_memory.h"
#include "shcgen_r0.h"
#include "shcgen_reg_file.h"

void SHC_CDECL merge_and_sort_lreg_entries(void)
{
    shcgen_lreg_entry swap_buf;
    shcgen_lreg_entry *entry;
    shcgen_lreg_entry *other;
    const shcgen_reg_range *range;
    unsigned int live_length;

    // SHCPEP, the peephole stage, remaps a physical register as a unit. So the
    // entries that share a physical register merge into the first of them,
    // which takes in the others' live ranges, R0 uses and parameter flag. The
    // others stay in the table for DB2, the debug records, without ranges.
    for (entry = g_lreg_table; entry->lreg != 0; entry++) {
        if (entry->reg > 0 && entry->live_ranges != 0) {
            for (other = entry + 1; other->lreg != 0; other++) {
                if (other->reg > 0 && other->live_ranges != 0 &&
                    entry->reg == other->reg) {
                    entry->live_ranges = merge_live_range_lists(
                        entry->live_ranges, other->live_ranges);
                    other->live_ranges = 0;
                    // The merged entry loses its R0 candidacy if both recorded
                    // R0 uses and either lacks candidacy. It never gains the
                    // other's.
                    if (entry->r0_serials != 0 && other->r0_serials != 0 &&
                        ((entry->flags & SHCGEN_LREG_R0_CANDIDATE) == 0 ||
                         (other->flags & SHCGEN_LREG_R0_CANDIDATE) == 0)) {
                        entry->flags &=
                            (unsigned char)~SHCGEN_LREG_R0_CANDIDATE;
                    }
                    entry->r0_serials = merge_r0_use_lists(entry->r0_serials,
                                                           other->r0_serials);
                    other->r0_serials = 0;
                    if ((other->flags & SHCGEN_LREG_PARAMETER) != 0) {
                        entry->flags |= SHCGEN_LREG_PARAMETER;
                    }
                }
            }
        }
    }

    // live_length counts the serials an entry's ranges cover, both ends
    // included.
    for (entry = g_lreg_table; entry->lreg != 0; entry++) {
        if (entry->live_ranges != 0) {
            live_length = 0;
            for (range = entry->live_ranges; range != 0; range = range->next) {
                live_length += (range->end - range->start) + 1;
            }
            entry->live_length = live_length;
        } else {
            entry->live_length = 0;
        }
    }

    // If two entries have overlapping live ranges and each records an R0 use,
    // neither remains an R0 candidate. R0 is reserved at the uses of each. The
    // test includes entries already ruled out for R0. Neither inner test can
    // fail, but the originals make both. Without them, the function is 10 bytes
    // shorter in VC4.1's releases. In VC6's, it is 3 bytes shorter.
    for (entry = g_lreg_table; entry->lreg != 0; entry++) {
        if (entry->live_length != 0) {
            for (other = entry + 1; other->lreg != 0; other++) {
                if (other->live_length != 0 && entry->r0_serials != 0 &&
                    other->r0_serials != 0 &&
                    live_range_lists_overlap(entry->live_ranges,
                                             other->live_ranges) != 0) {
                    if (entry->r0_serials != 0) {
                        entry->flags &=
                            (unsigned char)~SHCGEN_LREG_R0_CANDIDATE;
                        reserve_r0_at_serials(entry->r0_serials);
                    }
                    if (other->live_ranges != 0) {
                        other->flags &=
                            (unsigned char)~SHCGEN_LREG_R0_CANDIDATE;
                        reserve_r0_at_serials(other->r0_serials);
                    }
                }
            }
        }
    }

    // Move the R0 candidates to the front. The remapper takes entries in order
    // and tries R0 first. Every entry left without candidacy has R0 reserved
    // at its R0 uses. Reserving an entry's uses twice changes nothing, since
    // they have left R0's free ranges already.
    for (entry = g_lreg_table; entry->lreg != 0; entry++) {
        if ((entry->flags & SHCGEN_LREG_R0_CANDIDATE) == 0) {
            if (entry->r0_serials != 0) {
                reserve_r0_at_serials(entry->r0_serials);
            }
            for (other = entry + 1; other->lreg != 0; other++) {
                if ((other->flags & SHCGEN_LREG_R0_CANDIDATE) != 0) {
                    copy_words(&swap_buf, entry, sizeof *entry / 4);
                    copy_words(entry, other, sizeof *entry / 4);
                    copy_words(other, &swap_buf, sizeof *entry / 4);
                    break;
                }
                if (other->r0_serials != 0) {
                    reserve_r0_at_serials(other->r0_serials);
                }
            }
            if (other->lreg == 0) {
                break;
            }
        }
    }

    // Sort the entries after the R0 candidates by live_length, shortest
    // first.
    entry = g_lreg_table;
    while ((entry->flags & SHCGEN_LREG_R0_CANDIDATE) != 0) {
        entry++;
    }
    for (; entry->lreg != 0; entry++) {
        if (entry->live_length != 0) {
            for (other = entry + 1; other->lreg != 0; other++) {
                if (other->live_length != 0 &&
                    entry->live_length > other->live_length) {
                    copy_words(&swap_buf, entry, sizeof *entry / 4);
                    copy_words(entry, other, sizeof *entry / 4);
                    copy_words(other, &swap_buf, sizeof *entry / 4);
                }
            }
        }
    }
}
