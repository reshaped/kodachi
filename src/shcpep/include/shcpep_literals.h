// Records, their SH code sizes and the reach of PC-relative loads.
#ifndef SHCPEP_LITERALS_H
#define SHCPEP_LITERALS_H

#include "shcpep_types.h"

// The previous pool can move forward while its loads stay in reach.
// A code count of 1024 prevents a merge. Each word flag shortens the
// reach even if the corresponding pool has no word literal. The current
// span can also have words in its table with its flag clear.
extern int g_pool_prev_lit_bytes;
extern int g_pool_prev_code_bytes;
extern char g_pool_prev_has_word;
extern char g_pool_cur_has_word;

// A split that reserves no space sets this flag. So does ASM of unknown
// size when it ends a nonempty span with no reservation. The flag blocks
// a merge when a transfer closes the span. ASM ignores it.
extern int g_pool_skip_merge;

extern char g_fmt_nextfind_start[];
extern char g_fmt_nextfind_none[];
extern char g_fmt_nextfind_psd[];
extern char g_fmt_nextfind_node[];

// Find target by address in the chain from node. Return the next record
// other than DUMMY, LINE, BBGN or BEND, or null if either search fails.
// Both searches visit slots past psd_count. Bit 0x02 of g_stage_flags
// traces the search.
shcpep_psd *SHC_CDECL find_next_psd_record(shcpep_node *node,
                                           shcpep_psd *target);

// Return the symbol of the last LABEL, CLABEL or DLABEL in blk's nodes,
// or null if there is no label or the last one names a runtime helper
// or has no symbol. Apart from those three label records, only empty
// slots, LINE, BBGN and BEND are allowed. Even FLABEL returns null.
shcpep_symbol *SHC_CDECL
find_label_symbol_of_label_only_block(shcpep_node *blk);

// Return the closest block before blk in g_current_node_list for which
// find_block_final_record succeeds. Return null for a null blk or no
// such block. A block outside the list counts as following its tail.
// The search then needs g_last_block to name that tail or it loops.
shcpep_node *SHC_CDECL find_preceding_nonempty_block(shcpep_node *blk);

// Move src into dst, releasing dst's operands through free_ea. The move
// transfers ownership of src's operands to dst. Leave src a DUMMY with
// tmp set to 0xff and its other fields clear. Inline data occupies only
// the first four bytes of each union even on a 64-bit host. From R03 on,
// extra_04 stays unchanged in both records. A null pointer or src equal
// to dst does nothing.
void SHC_CDECL move_psd_record(shcpep_psd *src, shcpep_psd *dst);

// Return the number of registers saved on entry to the function at
// g_func_aux_table[(short)aux_idx], excluding PR. Count each GPR and FPR
// bit and the low two bits of the MAC and system masks. An interrupt
// function with an sp= value omits R0 and R15 from this count.
short SHC_CDECL count_frame_saves(short aux_idx);

// Return the byte displacement from SP for frame offset disp in the
// current function. sp_travel counts bytes pushed since the prologue.
// Nonnegative offsets start above the frame and saved registers,
// including PR when saved. Negative offsets start four bytes above the
// top of the frame.
int SHC_CDECL frame_offset_to_sp_displacement(int disp,
                                              int sp_travel);

// The opcode table gives the initial size in bytes. MOV_LOC uses a row
// for its SP displacement range and temporary, and a column for its
// load or store.
extern short g_op_code_size_table[256];
extern signed char g_mov_loc_size_table[8][8];

// Return rec's estimated code bytes before literals for the current
// function and target. ENTER with a symbolic sp= leaves the symbol or
// null in g_current_symbol. A branch includes its delay slot, so a
// record in the slot counts two bytes less.
// An ASM of unknown size counts 4096 bytes. A declared size rounds up
// to even and takes two more bytes that SHCASM may remove.
// MOV_LOC size code 3 leaves the column unset in the original. Native
// builds keep the opcode size without reading either operand, then
// apply the delay slot adjustment.
short SHC_CDECL compute_record_code_size(shcpep_psd *rec);

// Return 1 if entry has value and the same labels, counting duplicates
// in any order. Each node contributes lab0 and any nonzero lab1. Return
// 0 otherwise. The original has two flags per node for up to ten nodes
// in labels. Native builds return 0 for a longer search list.
int SHC_CDECL pool_literal_matches(shcpep_pool_entry *entry,
                                   int value,
                                   shcpep_label_ref *labels);

// Return 1 if any entry in table passes pool_literal_matches, else 0.
// Start with a zeroed table. From R03 on, both lookup and insertion
// ignore mode.
#if SHC_RELEASE >= 5103
int SHC_CDECL find_pool_literal(shcpep_pool_table *table,
                                int value,
                                shcpep_label_ref *labels,
                                int mode);
#else
int SHC_CDECL find_pool_literal(shcpep_pool_table *table,
                                int value,
                                shcpep_label_ref *labels);
#endif

// Append value to the bucket and the table's list even on a duplicate.
// The table owns its copy of labels until cleared. The caller can free
// the original on return. From R03 on, mode goes unread. Allocation
// failure reports message 3021 and ends the run.
#if SHC_RELEASE >= 5103
void SHC_CDECL add_pool_literal(shcpep_pool_table *table,
                                int value,
                                shcpep_label_ref *labels,
                                int mode);
#else
void SHC_CDECL add_pool_literal(shcpep_pool_table *table,
                                int value,
                                shcpep_label_ref *labels);
#endif

// Free the entries and their labels and empty table. If the number
// freed differs from table's count, report message 4850 and exit.
void SHC_CDECL clear_pool_literal_table(shcpep_pool_table *table);

// If the first node of labels has lab1 zero, return the result of
// label_uses_abs16 for lab0, with its usual effect on
// g_current_symbol. A 1 selects a two-byte literal for MOV.W. A
// missing node or nonzero lab1 returns 0. Ignore value and all later
// nodes.
int SHC_CDECL is_word_symbol_literal(int value,
                                     shcpep_label_ref *labels);

// For one node with the .sub marker SHC_LABEL_GBR_BASE in lab1, return
// get_symbol_gbr_bits of lab0 and leave the symbol or null in
// g_current_symbol. Otherwise return 0 without a lookup.
int SHC_CDECL get_marked_symbol_kind(shcpep_label_ref *labels);

// Each span of code between pools has its own set of literals. Frame
// displacements use their original offsets as keys even when SP moves.
extern shcpep_pool_table g_word_pool_table;
extern shcpep_pool_table g_long_pool_table;
extern shcpep_pool_table g_disp_pool_table;

// Each PIC lookup takes the negation of this sequence as lab1 and
// advances it. The sequence starts at -32768.
extern short g_pool_reloc_seq;

// Each nonempty reservation includes room to align the long literals.
#ifndef SHCPEP_POOL_PADDING
#define SHCPEP_POOL_PADDING 2
#endif

// Pass records in output order. Count rec's code and literals into the
// current span. Symbol lookups can change g_current_symbol. Return
// the .ofb reservation in bytes, including two for longword alignment,
// or 0 for none.
//
// RTS, RTE, BRA, JMP, JUMP, EXIT and RETURN close the span and write a
// byte to the .lit stream fp even for a zero reservation. A 1 keeps the
// previous pool in place. A 0 carries its literals into this one, while
// every load still reaches it and g_pool_skip_merge permits it. SHCASM
// skips the first byte, which has no previous pool. A split to keep
// loads in reach closes the span before rec. Splits and ASM of unknown
// size write a byte only when they reserve space. CASEJMP reserves
// 1026 bytes and writes no byte.
//
// A failed write reports 3303. A PIC lookup that finds a shared literal
// reports 4851. Both are fatal, as are allocation and table errors.
#if SHC_RELEASE >= 5104
int SHC_CDECL decide_literal_pool_placement(shcpep_psd *rec,
                                            shc_file *fp);
#else
short SHC_CDECL decide_literal_pool_placement(shcpep_psd *rec,
                                              shc_file *fp);
#endif

// Write a 1 to fp to keep the last pool in place. A failed write reports
// message 3303 and ends the run.
void SHC_CDECL write_final_literal_pool_flag(shc_file *fp);

#endif // SHCPEP_LITERALS_H
