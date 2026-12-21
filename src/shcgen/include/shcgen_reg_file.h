// REG, the logical registers SHCMDL gives a function it optimizes, with their
// inclusive live ranges (reg_file_reader.c), and what the register passes ask
// and change of the ranges.
#ifndef SHCGEN_REG_FILE_H
#define SHCGEN_REG_FILE_H

#include "shcgen_state.h"

// Read the next function's table from REG into g_lreg_table, first freeing
// the lists the last table's entries own. An entry holds lreg, reg and type,
// then a count and that many SYM numbers, without SHCGEN_SYMBOL_BIAS. Its range
// list follows. The entries keep REG's order up to one whose lreg is 0. SHCMDL
// omits unassigned logical registers, so an entry's index needn't be its lreg.
// Each entry adds 1 to g_lreg_entry_count, which this function never resets.
// REG's byte for a function SHCMDL gave up on goes to g_no_reg_ranges, and the
// two function symbols and a byte between them are dropped.
//
// A short read reports SHCGEN_MSG_SHORT_LREG, and an entry with more symbols
// than alloc_zeroed has room for SHCGEN_MSG_NO_MEMORY. Either ends the run. A
// failed read is reported only for the symbols, as SHCGEN_MSG_READ_FAILED.
// Nothing checks that g_lreg_table has room for every entry.
void SHC_CDECL read_reg_file_lreg_table(void);

// Read a REG live range list. It holds a signed 16-bit count, then that
// many ranges of expression serials. Each range is its start, then its end,
// both inclusive. Return the list, or null for a count of zero or less. A short
// read reports SHCGEN_MSG_SHORT_RANGE, a failed read of a range
// SHCGEN_MSG_READ_FAILED and running out of memory SHCGEN_MSG_NO_MEMORY, and
// each ends the run. A failed read of the count goes unreported, and the count
// is then whatever the stack held.
shcgen_reg_range *SHC_CDECL read_reg_file_range_list(void);

// Mark SHCGEN_LREG_PARAMETER on each REG entry in R4..R7 holding a register
// parameter of the current function. REG's symbol numbers lack
// SHCGEN_SYMBOL_BIAS, which the lookup needs added.
void SHC_CDECL mark_arg_register_lregs_holding_parameters(void);

// Return the register REG gives the logical register |lreg|. It is negative
// for a frame slot. -1 also means lreg is 0 or REG has no entry for it.
short SHC_CDECL find_lreg_register(short lreg);

// Order g_lreg_table, the function's REG entries, for
// remap_register_variables_to_scratch_registers. Entries that share a
// physical register merge into the first of them. Each entry's live_length
// becomes the number of serials its ranges cover. The R0 candidates come
// first, and the rest follow by live_length, shortest first. That sort
// passes over an entry without live ranges. R0 is reserved at the R0 uses of
// every entry left without candidacy.
void SHC_CDECL merge_and_sort_lreg_entries(void);

// Return 1 if a range of left overlaps a range of right, else 0. A shared
// endpoint overlaps, and ranges that only adjoin don't.
int SHC_CDECL live_range_lists_overlap(shcgen_reg_range *left,
                                       shcgen_reg_range *right);

// Merge two lists sorted by start, which share no node, and return one that
// owns them both. Ranges that overlap or adjoin become one, and the nodes
// they absorb go back to the pool. Of two equal starts, right's comes
// first. If either list is empty, the other is returned as it was.
shcgen_reg_range *SHC_CDECL merge_live_range_lists(
    shcgen_reg_range *left, shcgen_reg_range *right);

// Update the free ranges in contents, one bank of the cache, once statement
// g_stmt_serial is done. Bits 0 to 3 of used_mask stand for the bank's
// registers 0 to 3 that the statement used. An unused register's open range
// goes on, or a new one opens at this statement. A used register's open range
// closes at the statement before. An end of 0 keeps a range open. A closed last
// range that ends at or after g_stmt_serial ends the run with
// SHCGEN_MSG_RANGE_ORDER. Nothing changes unless the request optimizes and
// g_no_reg_ranges is clear.
void SHC_CDECL update_free_ranges_after_statement(unsigned short used_mask,
                                                  shcgen_reg_content *contents);

// Take serial and every later serial out of reg's free ranges in contents.
// Ranges starting at serial or later go back to the pool, even when serial
// falls between two ranges. A cache hit passes as serial the stamp of the
// write it reuses, since the register is busy from that write to the current
// use. A range that ends at serial and starts before it leaves the list whole
// and unfreed, so the register loses its earlier serials too. Nothing changes
// unless the request optimizes and g_no_reg_ranges is clear.
void SHC_CDECL
truncate_free_ranges_at_serial(short reg, unsigned int serial, shcgen_reg_content *contents);

// Take serial out of the free ranges of each of R0 to R3 that mask names.
// A range around serial splits in two, and one that starts or ends at
// serial shrinks. A range goes back to the pool if serial was all of it.
// An open range (end 0) reaches only through g_stmt_serial, so taking out
// the current serial leaves no suffix. Nothing changes unless the request
// optimizes and g_no_reg_ranges is clear.
void SHC_CDECL remove_serial_from_free_ranges(unsigned short mask,
                                              unsigned int serial);

#endif // SHCGEN_REG_FILE_H
