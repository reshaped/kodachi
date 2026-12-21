// Reads REG, the logical registers SHCMDL gives each function it optimizes.
#include "shcgen_crt.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_r0.h"
#include "shcgen_reg_file.h"
#include "shcgen_request.h"

// The entries g_lreg_table has room for, and one more for the zero lreg that
// ends a table. Nothing checks a table's length against it.
#if SHC_RELEASE == 5010
#define SHCGEN_LREG_SLOTS (0x1000 + 1)
#else
#define SHCGEN_LREG_SLOTS (0x2000 + 1)
#endif

// The bytes of an lreg's array of count symbol numbers. alloc_zeroed takes only
// multiples of four, so an odd count's array takes four bytes a symbol and an
// even count's two. It ends the run for an array past
// SHCGEN_POOL_CHUNK_BYTES.
#define LREG_SYMBOL_BYTES(count)                                               \
    ((((short)(count) * sizeof(short)) % sizeof(void *)) != 0                  \
         ? (short)(count) * (int)sizeof(void *)                                \
         : (short)(count) * 2)

// Read a field of REG, and report a short read. The original's test for a
// failed one never holds: got is unsigned, so -1 isn't below the field's size.
// The symbol array's check below compares signed, and reports both.
#define READ_REG_FIELD(field)                                                  \
    {                                                                          \
        got = read_file_bytes(g_reg_file, &(field), sizeof(field));            \
        if (got < sizeof(field)) {                                             \
            if (got == (unsigned int)-1) {                                     \
                report_stage_message(SHCGEN_MSG_READ_FAILED, 1, 0, 0, 0);      \
            } else {                                                           \
                report_stage_message(SHCGEN_MSG_SHORT_LREG, 1, 0, 0, 0);       \
            }                                                                  \
        }                                                                      \
    }

void SHC_CDECL read_reg_file_lreg_table(void)
{
    short function_symbol;
    short trailer_symbol;
    unsigned char no_alloc;
    shcgen_lreg_entry *entry;
    shcgen_reg_range *range;
    shcgen_reg_range *next_range;
    shcgen_serial_block *use_blk;
    shcgen_serial_block *next_use;
    unsigned int got;
    int bytes;

    if (g_lreg_table == 0) {
        g_lreg_table = stock_malloc(SHCGEN_LREG_SLOTS * sizeof *g_lreg_table);
        if (g_lreg_table == 0) {
            report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
        }
        zero_words(g_lreg_table,
                   SHCGEN_LREG_SLOTS * (int)(sizeof(shcgen_lreg_entry) / 4));
    } else {
        for (entry = g_lreg_table; entry->lreg != 0; entry++) {
            if (entry->symbols != 0) {
                bytes = LREG_SYMBOL_BYTES(entry->count);
                pool_free(entry->symbols, bytes);
            }
            for (range = entry->live_ranges; range != 0; range = next_range) {
                next_range = range->next;
                pool_free(range, sizeof *range);
            }
            entry->flags = 0;
            for (use_blk = entry->r0_serials; use_blk != 0;
                 use_blk = next_use) {
                next_use = use_blk->next;
                pool_free(use_blk, sizeof *use_blk);
            }
        }
    }
    entry = g_lreg_table;
    READ_REG_FIELD(function_symbol);
    READ_REG_FIELD(no_alloc);
    READ_REG_FIELD(g_no_reg_ranges);
    READ_REG_FIELD(entry->lreg);
    while (entry->lreg != 0) {
        READ_REG_FIELD(entry->reg);
        READ_REG_FIELD(entry->type);
        READ_REG_FIELD(entry->count);
        if (entry->count != 0) {
            bytes = LREG_SYMBOL_BYTES(entry->count);
            entry->symbols = alloc_zeroed(bytes);
            if (entry->symbols == 0) {
                report_stage_message(SHCGEN_MSG_REG_ALLOC, 1, 0, 0, 0);
            }
            // symbols keeps SYM's numbers without SHCGEN_SYMBOL_BIAS.
            // mark_arg_register_lregs_holding_parameters adds it to each.
            got = read_file_bytes(g_reg_file, entry->symbols,
                                  (unsigned int)((short)entry->count * 2));
            if ((int)got < (short)entry->count * 2) {
                if (got == (unsigned int)-1) {
                    report_stage_message(SHCGEN_MSG_READ_FAILED, 1, 0, 0, 0);
                } else {
                    report_stage_message(SHCGEN_MSG_SHORT_LREG, 1, 0, 0, 0);
                }
            }
        } else {
            entry->symbols = 0;
        }
        entry->live_ranges = read_reg_file_range_list();
        entry->r0_serials = 0;
        g_lreg_entry_count++;
        entry++;
        READ_REG_FIELD(entry->lreg);
    }
    entry->symbols = 0;
    entry->live_ranges = 0;
    READ_REG_FIELD(trailer_symbol);
}

#undef READ_REG_FIELD

shcgen_reg_range *SHC_CDECL read_reg_file_range_list(void)
{
    short remaining;
    unsigned int bounds[2];
    unsigned int got;
    shcgen_reg_range *list;
    shcgen_reg_range *cur;
    shcgen_reg_range *new_range;

    list = 0;
    got = read_file_bytes(g_reg_file, &remaining, 2);
    // As in READ_REG_FIELD, a failed read goes unreported, and leaves
    // remaining unset.
    if (got < 2) {
        if (got == (unsigned int)-1) {
            report_stage_message(SHCGEN_MSG_READ_FAILED, 1, 0, 0, 0);
        } else {
            report_stage_message(SHCGEN_MSG_SHORT_RANGE, 1, 0, 0, 0);
        }
    }
    if (remaining > 0) {
        cur = alloc_zeroed(sizeof *cur);
        if (cur == 0) {
            report_stage_message(SHCGEN_MSG_REG_ALLOC, 1, 0, 0, 0);
        }
        list = cur;
        while (remaining > 0) {
            got = read_file_bytes(g_reg_file, bounds, 8);
            if ((int)got < 8) {
                if (got == (unsigned int)-1) {
                    report_stage_message(SHCGEN_MSG_READ_FAILED, 1, 0, 0, 0);
                } else {
                    report_stage_message(SHCGEN_MSG_SHORT_RANGE, 1, 0, 0, 0);
                }
            }
            cur->start = bounds[0];
            cur->end = bounds[1];
            remaining--;
            if (remaining == 0) {
                cur->next = 0;
            } else {
                new_range = alloc_zeroed(sizeof *new_range);
                if (new_range == 0) {
                    report_stage_message(SHCGEN_MSG_REG_ALLOC, 1, 0, 0, 0);
                }
                cur->next = new_range;
                cur = new_range;
            }
        }
    }
    return list;
}
