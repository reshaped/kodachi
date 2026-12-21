// The free ranges of R0..R3 and FR0..FR3. Each register's cache slot has its
// list, in the order of the serials. An end of 0 leaves the last range open.
//
// Before removal, *link points to the range. For any range but the first, link
// points to the predecessor's next field. Since next is the first field of
// shcgen_reg_range, a cast of link gives the predecessor. Removing the tail
// makes its predecessor, if any, the new tail.
//
// Each loop over the registers tests its index <= SHCGEN_REMAP_REG_COUNT - 1.
// VC4.1 builds the originals only so. With < SHCGEN_REMAP_REG_COUNT, 2 bytes of
// each function differ. VC6 builds them from either.
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_reg_file.h"

void SHC_CDECL update_free_ranges_after_statement(unsigned short used_mask,
                                                  shcgen_reg_content *contents)
{
    unsigned short reg_bit;
    short slot;

    if (g_request->optimize != 0 && g_no_reg_ranges == 0) {
        used_mask &= SHCGEN_REMAP_REG_MASK;
        reg_bit = 1;
        for (slot = 0; slot <= SHCGEN_REMAP_REG_COUNT - 1; slot++) {
            if ((used_mask & reg_bit) != 0) {
                if (contents[slot].free_ranges_tail != 0) {
                    if (contents[slot].free_ranges_tail->end != 0) {
                        if (contents[slot].free_ranges_tail->end >=
                            g_stmt_serial) {
                            SHCGEN_REPORT_HERE(SHCGEN_MSG_RANGE_ORDER);
                        }
                    } else {
                        contents[slot].free_ranges_tail->end =
                            g_stmt_serial - 1;
                    }
                }
            } else {
                if (contents[slot].free_ranges_tail != 0) {
                    if (contents[slot].free_ranges_tail->end != 0) {
                        if (contents[slot].free_ranges_tail->end >=
                            g_stmt_serial) {
                            SHCGEN_REPORT_HERE(SHCGEN_MSG_RANGE_ORDER);
                        } else {
                            contents[slot].free_ranges_tail->next =
                                alloc_zeroed(sizeof(shcgen_reg_range));
                            contents[slot].free_ranges_tail =
                                contents[slot].free_ranges_tail->next;
                            contents[slot].free_ranges_tail->start =
                                g_stmt_serial;
                        }
                    }
                } else {
                    contents[slot].free_ranges =
                        contents[slot].free_ranges_tail =
                            alloc_zeroed(sizeof(shcgen_reg_range));
                    contents[slot].free_ranges_tail->start = g_stmt_serial;
                }
            }
            reg_bit <<= 1;
        }
    }
}

void SHC_CDECL truncate_free_ranges_at_serial(short reg, unsigned int serial,
                                              shcgen_reg_content *contents)
{
    shcgen_reg_range *range;
    shcgen_reg_range **link;
    shcgen_reg_range *to_free;

    if (g_request->optimize != 0 && g_no_reg_ranges == 0) {
        to_free = 0;
        range = contents[reg].free_ranges;
        link = &contents[reg].free_ranges;
        while (range != 0) {
            if (serial > range->start &&
                (serial < range->end || range->end == 0)) {
                to_free = range->next;
                range->next = 0;
                // The originals test the tail before they store it. With the
                // store alone, the function is 5 bytes shorter in VC4's
                // releases. In VC6's, it is 6 bytes shorter.
                if (contents[reg].free_ranges_tail != range) {
                    contents[reg].free_ranges_tail = range;
                }
                range->end = serial - 1;
                break;
            }
            // A range that ends at serial and starts before it leaves the list
            // before it is shortened. It is never freed, so the register loses
            // its earlier serials too.
            if (serial == range->end || serial <= range->start) {
                if (contents[reg].free_ranges == range) {
                    contents[reg].free_ranges_tail = 0;
                    contents[reg].free_ranges = 0;
                } else {
                    contents[reg].free_ranges_tail = (shcgen_reg_range *)link;
                    contents[reg].free_ranges_tail->next = 0;
                }
                if (serial <= range->start) {
                    to_free = range;
                } else {
                    to_free = range->next;
                    range->end = serial - 1;
                }
                break;
            }
            link = &range->next;
            range = range->next;
        }
        while (to_free != 0) {
            range = to_free->next;
            pool_free(to_free, sizeof(shcgen_reg_range));
            to_free = range;
        }
    }
}

void SHC_CDECL remove_serial_from_free_ranges(unsigned short mask,
                                              unsigned int serial)
{
    unsigned short bit;
    short reg_no;
    shcgen_reg_range *range;
    shcgen_reg_range **link;
    shcgen_reg_range *suffix;

    if (g_request->optimize != 0 && g_no_reg_ranges == 0) {
        mask &= SHCGEN_REMAP_REG_MASK;
        bit = 1;
        for (reg_no = 0; reg_no <= SHCGEN_REMAP_REG_COUNT - 1; reg_no++) {
            if ((mask & bit) != 0) {
                range = g_gpr_contents[reg_no].free_ranges;
                link = &g_gpr_contents[reg_no].free_ranges;
                while (range != 0) {
                    if (serial > range->start &&
                        (serial < range->end || range->end == 0)) {
                        if (serial != g_stmt_serial) {
                            suffix = alloc_zeroed(sizeof(shcgen_reg_range));
                            suffix->next = range->next;
                            range->next = suffix;
                            suffix->start = serial + 1;
                            suffix->end = range->end;
                            if (g_gpr_contents[reg_no].free_ranges_tail ==
                                range) {
                                g_gpr_contents[reg_no].free_ranges_tail =
                                    suffix;
                            }
                        }
                        range->end = serial - 1;
                        break;
                    }
                    if (serial == range->end) {
                        if (serial == range->start) {
                            if (g_gpr_contents[reg_no].free_ranges ==
                                g_gpr_contents[reg_no].free_ranges_tail) {
                                g_gpr_contents[reg_no].free_ranges_tail = 0;
                                g_gpr_contents[reg_no].free_ranges = 0;
                            } else {
                                *link = range->next;
                                if (g_gpr_contents[reg_no].free_ranges_tail ==
                                    range) {
                                    g_gpr_contents[reg_no].free_ranges_tail =
                                        (shcgen_reg_range *)link;
                                }
                            }
                            pool_free(range, sizeof(shcgen_reg_range));
                        } else {
                            range->end = serial - 1;
                        }
                        break;
                    }
                    if (serial == range->start) {
                        if (serial == g_stmt_serial) {
                            if (g_gpr_contents[reg_no].free_ranges ==
                                g_gpr_contents[reg_no].free_ranges_tail) {
                                g_gpr_contents[reg_no].free_ranges_tail = 0;
                                g_gpr_contents[reg_no].free_ranges = 0;
                            } else {
                                *link = range->next;
                                if (g_gpr_contents[reg_no].free_ranges_tail ==
                                    range) {
                                    g_gpr_contents[reg_no].free_ranges_tail =
                                        (shcgen_reg_range *)link;
                                }
                            }
                            pool_free(range, sizeof(shcgen_reg_range));
                        } else {
                            range->start = serial + 1;
                        }
                        break;
                    }
                    link = &range->next;
                    range = range->next;
                }
            }
            bit <<= 1;
        }
    }
}
