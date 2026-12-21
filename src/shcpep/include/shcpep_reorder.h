// The pass over .sua and the local instruction rewrites.
#ifndef SHCPEP_REORDER_H
#define SHCPEP_REORDER_H

#include "shcpep_types.h"

// Start with the stage files open and the .asa symbols loaded. Optimize
// each function in a program section and write the result to .sub.
// When the reader sets g_copy_rest_verbatim, write the record just read
// and copy the remaining bytes unchanged.
//
// Finish .asb with the end-of-code tag, symbols of kinds SHC_AS_CONST_LABEL
// through SHC_AS_FUNCTION, the trailer and the label count. Advance
// g_symbol_records one past g_last_symbol_record. Leave g_sua_eof set
// and g_cur_sua_rec pointing at a freed record. A failed read or write
// here reports 3302 or 3303 and exits with status 9.
void SHC_CDECL run_prep_pass_and_emit_backend_files(void);

// Return the first section of info whose kind equals the low 16 bits
// of section_id taken as a signed short. If none matches, report 4845
// and exit with status 11.
shc_cmn_section *SHC_CDECL find_section_record(shc_cmn_info *info,
                                               short section_id);

// On each rebuild, reset entries 0 through 0x6c to the identity.
// Higher entries keep their values. R10 resets all 128 entries.
extern signed char g_reg_remap_table[128];
extern int g_reg_remap_expno;

// Apply the remap list of g_remap_func_idx to rec, even if rec was
// mapped before. A missing list leaves rec and the map intact. An
// FLABEL or a change of expno rebuilds the map. Ranges include both
// endpoints and compare unsigned. The last match in the list wins.
// The .asa reader prepends items, so the first in the file wins.
// Delete a nonvolatile MOV if both registers end up the same.
//
// The loader replays a record displaced by an R0 argument move.
// A map from R8 to R9 and R9 to R10 would leave that record's R8
// as R10 after the second pass.
void SHC_CDECL apply_function_register_remap(shcpep_psd *rec);

// Both slots must hold operands or null. Map each operand and tmp,
// where 0xff means no scratch register. Set SHCPEP_REMAP_MARK in misc
// if tmp or a base changes, except when the old register carries an
// argument. Changing only the index leaves no mark. An old mark survives.
// defer_movi_add_after_copy and delete_extensions_before_narrow_stores
// use it to select the third argument of call_register_effect.
// defer_add_after_copy does so through find_register_overwrite.
void SHC_CDECL shift_record_registers(shcpep_psd *rec);

// Look up base and index once each, even in modes that ignore them.
// Both must be valid indices. The .sua reader leaves unused fields
// zero. Mapping DR4 leaves FR4 and FR5 alone.
void SHC_CDECL shift_ea_registers(shcpep_ea *operand);

// Pass live records in output order. An unconditional jump or return
// sets g_in_unreachable_code until a label clears it. Between them
// keep class 1 records. Free the operands of the rest and clear each
// record except for extra_04. An opcode missing from the table reports
// 4844 and exits with status 11.
void SHC_CDECL delete_unreachable_record(shcpep_psd *rec);
extern int g_in_unreachable_code;
extern signed char g_op_reachability_class[256];

// Local searches follow node->next within one block. For adjacent
// instructions, skip DUMMY, LINE, BBGN and BEND. Allocation can flush
// leading blocks.

// Fold an unlabeled ADD into a nonvolatile MOV or FMOV through Rn.
// For a store of k bytes, an earlier ADD #-k,Rn gives @-Rn. For a load,
// a later ADD #k,Rn gives @Rn+. Delete the ADD. It must be nonvolatile.
// @(0,Rn) counts as @Rn. The other register must differ from Rn.
// Stop at a use or change of Rn, an unknown register mask, SLEEP,
// TRAPA, ASM, CASEJMP or a call that affects Rn. From R04 on,
// -goptimize stops at every call. R10 also stops at SHCPEP_R10_BARRIER.
void SHC_CDECL
form_predecrement_postincrement_addressing(shcpep_node *node);

// The low two bits of flg select 1, 2, 4 or 0 bytes.
extern signed char g_access_size_bytes[4];

// Combine two nonvolatile immediate ANDs or two ORs with the same
// destination. Keep the earlier record. Stop at a call, TRAPA, SLEEP,
// ASM or a record that reads what the first writes or writes what it
// reads. R10 also stops at SHCPEP_R10_BARRIER. Both this pass and
// address folding use the common use and definition masks as scratch.
void SHC_CDECL merge_repeated_and_or_immediates(shcpep_node *node);

// Look for a nonvolatile load followed by MOV Rn,R0, an immediate
// CMP/EQ or TST on R0 and a jump. Redirect the load to R0 if it leaves
// its address intact. If an EXTU of the load width intervenes, redirect
// the EXTU instead. It may change registers only if the load writes R0.
// Drop the MOV if Rn is the jump's scratch register. Otherwise restore
// Rn with MOV R0,Rn after the test. Before R13 the originals assume a
// record follows the test. R13 and native builds check for one.
void SHC_CDECL load_compare_operand_into_r0(shcpep_node *node);

// Replace MOV Rm,Rn followed by EXTU, EXTS, NOT or NEG of Rn into
// itself with that operation from Rm to Rn. In R10 the scan ends
// at SHCPEP_R10_BARRIER.
void SHC_CDECL fold_register_move_into_unary_op(shcpep_node *node);

// Three passes preserve a later unlabeled MOVI that ends the chain
// or feeds an ADD or SUB on R15. This applies to the repeated MOVI
// search, reuse of an earlier load and derivation of a new constant.
// In R10 each forward search stops at SHCPEP_R10_BARRIER.

// Start a search at a MOVI whose destination mask has no bits in
// common with those already seen. An overlap skips the rest of the
// node. The search resumes in the next node. R15 and the second
// mask word count as seen from the start. A pair skipped here can
// still fold in derive_constant_loads_from_previous later.
void SHC_CDECL rewrite_repeated_movi_per_register(shcpep_node *node);

// Starting at MOVI rec, pair successive MOVIs to its register. Rewrite
// the last pair first so the earlier load of each pair is still a MOVI.
// An intervening write or a call affecting the register rules out that
// pair alone.
void SHC_CDECL rewrite_next_movi_of_register(shcpep_node *node,
                                             shcpep_psd *rec);

// prev and cur must write the same register and prev must reach cur.
// Require two MOVIs that match apart from their values. Keep cur if
// its value fits a signed byte and has no label, since MOV can
// encode it directly. Otherwise try ADD if the 32-bit difference
// fits a signed byte. Equal labels cancel.
// For plain constants try a single logical shift if ADD fails.
void SHC_CDECL rewrite_movi_from_previous_value(shcpep_psd *prev,
                                                shcpep_psd *cur);

// Return operands_equal's result with both displacements set to zero,
// restoring them before return. Return 0 unless both are immediate.
int SHC_CDECL immediates_match_except_value(shcpep_ea *a,
                                            shcpep_ea *b);

// Return the first opcode that shifts v1 to v2, or 0 for none. Try
// SHLL2, SHLL8, SHLL16, SHLR2, SHLR8 and SHLR16 in that order.
unsigned char SHC_CDECL find_shift_op_between_values(unsigned int v1,
                                                     unsigned int v2);
extern unsigned char g_shift_op_for_value_ratio[6];

// Delete repeats of MOVI, FMOV_IMM, register copies, FLDI0, FLDI1
// and FABS. A load or copy to R15 starts no search. For a different
// destination, make a repeated load or copy read the earlier result.
// Keep volatile followers and copies from R0 whose encoding requires it.
// Stop at a write or call affecting the result or the copied source.
// From R04 on, -goptimize stops at any call.
void SHC_CDECL reuse_loaded_constants_and_copies(shcpep_node *node);

// Use the value of a MOVI in Rn to form the first eligible later
// constant. Stop at a use or change of Rn, a call that may change
// it or a CASEJMP. Require matching primary labels with no secondary
// label, or two unlabeled loads with the later value outside a signed
// byte. Stop even if the difference is too large for ADD. Otherwise
// use ADD #difference,Rn, or copy Rn to the new destination and insert
// an ADD there. Insertion can move records and allocate another node.
void SHC_CDECL derive_constant_loads_from_previous(shcpep_node *node);

// Merge nonvolatile ADDs to one register when their sum fits a signed
// byte. Keep the later ADD and its label, if any. Only the first must
// lack a label. A sum out of range ends the search with both ADDs
// intact. For R15, find_next_stack_adjust skips to a candidate ADD
// or EXIT. A merge uses merge_sp_add_flags.
// An EXIT can absorb the ADD in exit_sp_adjust if the frame release
// still fits a signed byte or already exceeded it. For other registers
// stop at a use or write, CASEJMP or a call that may change the value.
// From R04 on, -goptimize stops that search at any call. In R10
// SHCPEP_R10_BARRIER also stops the search at a non-ADD.
void SHC_CDECL fold_add_immediates(shcpep_node *node);

// Supply the AND preceding test_rec outside a volatile region.
// Replace AND #imm,R0 and TST R0,R0 or CMP/EQ #0,R0 with TST #imm,R0.
// Keep the AND's flags and operands. This preserves T but leaves
// R0 unmasked. Neither the caller nor this pass checks for later
// uses of the masked value.
void SHC_CDECL fuse_and_imm_with_zero_test(shcpep_psd *test_rec,
                                           shcpep_psd *and_rec);

#if SHC_RELEASE >= 5031
// movt is a MOVT Rn at slot i of a node in block. A nonvolatile
// TST Rn,Rn right after it in block just inverts T. Delete the TST
// and invert the JUMPT or JUMPF after it. Require a next block with
// no predecessors. Past movt's node, the search resumes at block's
// second node. For a MOVT beyond the first node, that misses a
// TST and jump in subsequent nodes.
void SHC_CDECL fold_movt_test_branch(shcpep_flow_block *block,
                                     shcpep_psd *movt, int i);

// Return the last block of g_current_node_list with a record besides
// DUMMY, LINE, BBGN and BEND, or null if none. A null block or the
// head itself returns null. For any other block, search the whole list.
shcpep_node *SHC_CDECL find_last_block_with_records(shcpep_node *block);

// Supply the record read just beyond the current list. For LABEL or
// FLABEL, drop a final JUMP to it and clear the block's target_labno.
// The symbol must exist. Release the label reference, clear the block
// in a matching head edge and free the first later matching edge.
//
// The search repeats if block_has_code_records rejects a block.
// That test counts FLABEL as code. The search loops forever if the
// last block found lies beyond the head and holds only DUMMY, LINE,
// SWBGN, SWEND, LABEL, CLABEL or DLABEL.
void SHC_CDECL remove_branch_to_following_label(shcpep_psd *lbl_rec);
#endif

// SHCPEP_TRACE_REMAP prints registers before and after a remap.
extern char g_fmt_before_shift_ea1[];
extern char g_fmt_before_shift_ea2[];
extern char g_fmt_after_shift_ea1[];
extern char g_fmt_after_shift_ea2[];
extern char g_fmt_shift_psdop[];
extern char g_fmt_expno[];
extern char g_fmt_tempreg_nl[];
extern char g_fmt_basereg_sp[];
extern char g_fmt_indexreg_sp[];
extern char g_fmt_indexreg_nl[];

// SHCPEP_TRACE_NODES traces lists and SHCPEP_TRACE_SCAN traces records.
extern char g_fmt_cp[];
extern char g_fmt_ncp[];
extern char g_str_prdecea_start_node[];
extern char g_str_prdecea_start_cp[];
extern char g_str_prdecea_end[];
extern char g_str_imandor_start_node[];
extern char g_str_imandor_start_cp[];
extern char g_str_imandor_end[];
extern char g_fmt_imadd_start_node[];
extern char g_fmt_imadd_start_cp[];
extern char g_fmt_imadd_end[];
extern char g_fmt_moviconst_start[];
extern char g_fmt_moviconst_cp[];
extern char g_fmt_moviconst_ncp[];
extern char g_fmt_moviconst_end[];
extern char g_title_tst_record[];

#endif
