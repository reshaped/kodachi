// Branches on the node list. Each label must have a symbol. The head
// of its ref_edges can hold a block that jumped to the label before
// its definition. Entries after the head are candidates for sharing
// the last instructions on two paths to the label.
#ifndef SHCPEP_BRANCHES_H
#define SHCPEP_BRANCHES_H

#include "shcpep_types.h"

extern int g_label_limit_hit;
extern char g_fmt_makelab_start[];
extern char g_fmt_makelab_end[];

// Advance g_max_label_no and return the new number. Return 0 without
// advancing past SHCPEP_LAST_LABEL_NO or if g_label_limit_hit is 1.
// No code sets the flag.
int SHC_CDECL make_new_label_number(void);

extern char g_fmt_copylab_start[];
extern char g_fmt_copylab_src[];
extern char g_fmt_copylab_dst[];
extern char g_fmt_copylab_end[];
extern char g_fmt_copyea_start[];
extern char g_fmt_copyea_src[];
extern char g_fmt_copyea_dst[];
extern char g_fmt_copyea_end[];

// Return an independent copy of src, including the entire label list.
// A null src gives null. Each allocation can flush and free blocks from
// the head of g_current_node_list.
shcpep_label_ref *SHC_CDECL copy_label_ref_list(shcpep_label_ref *src);
shcpep_ea *SHC_CDECL copy_ea(shcpep_ea *src);

extern char g_fmt_endrec_start[];
extern char g_fmt_endrec_end[];

// Return the last record other than an empty slot, LINE, BBGN or BEND,
// or null for none. A branch, jump or return ends the scan of its node.
// The scan resumes at the next node of the same block.
shcpep_psd *SHC_CDECL find_block_final_record(shcpep_node *block);

// Return 1 if any slot in the block holds a record other than DUMMY,
// LINE, SWBGN or SWEND. Return 0 otherwise.
char SHC_CDECL block_has_non_marker_records(shcpep_node *block);

// Return 1 for any record block_has_non_marker_records counts except
// LABEL, CLABEL and DLABEL. Return 0 otherwise. FLABEL, BBGN and BEND
// count as code.
char SHC_CDECL block_has_code_records(shcpep_node *block);

// Zero flags, psd_count, labno and target_labno. Keep byte_size, the
// records and both links. A null block does nothing.
void SHC_CDECL clear_block_flags_and_labels(shcpep_node *block);

extern char g_fmt_delsw_start[];
extern char g_fmt_delsw_del[];
extern char g_fmt_delsw_end[];

// Pair SWBGN with SWEND in g_switch_markers by nesting depth. During
// a flush, g_in_switch_clean makes each incoming marker leave a null
// pointer because the flush will free its block. Ignore CASEJMP. Any
// other record deletes both markers at the current depth if both are
// present and neither has already been deleted.
void SHC_CDECL track_switch_marker(shcpep_psd *rec);

// Pass each SWBGN and SWEND to track_switch_marker. The first
// SWEND in a function sets g_seen_switch_end. Pass every label from
// then on too. Stop each node at its first branch, jump or return.
void SHC_CDECL delete_switch_markers_in_block(shcpep_node *block);

// Scan blocks after g_switch_clean_cursor, or from the list head for
// a null cursor. During a flush scan just one block. Leave the cursor
// on the last block scanned. With none left, clear the cursor, so the
// next call can count the same markers again.
void SHC_CDECL delete_switch_markers_from_cursor(void);

extern int g_switch_marker_dir;
extern char g_fmt_findjmp_hit[];
extern char g_fmt_findjmp_null[];
extern char g_fmt_chklab_no[];
extern char g_fmt_chklab_kind[];
extern char g_fmt_chklab_end[];
extern char g_fmt_chkmove_start[];
extern char g_fmt_chkmove_end[];

// Return the first JUMP to a label. Return null for none or when a
// switch marker or another op that SHCPEP_ENDS_NODE accepts comes
// first. A stop at SWBGN sets g_switch_marker_dir to 1, a stop at
// SWEND to -1. Otherwise it becomes 0. No code reads it.
shcpep_psd *SHC_CDECL find_block_label_jump(shcpep_node *block);

// Read labno as a signed short. It must be nonnegative. Leave its
// symbol in g_current_symbol. Return 1 for every kind. The originals
// test kind != 3 || kind != 4.
short SHC_CDECL check_label_movable(short labno);

// Return 1 if find_block_label_jump finds three JUMPs to distinct
// labels and jump_block jumps to target_block's opening LABEL.
// jump_block's target_labno must equal target_block's labno. Both
// target_block and last_block must have nonzero target_labno.
// Otherwise return 0.
short SHC_CDECL check_block_move_branches(shcpep_node *target_block,
                                          shcpep_node *last_block,
                                          shcpep_node *jump_block);

extern char g_str_str_chg_start[];
extern char g_str_str_chg_end[];
extern char g_str_make_listtbl_node[];
extern char g_str_listtbl_chained_node[];
extern char g_str_clear_node_ptr[];

// An opening LABEL of g_active_block becomes its symbol's def_record.
// A final JUMP or RETURN to an undefined label takes the head slot in
// that label's ref_edges if free. Allocating the head can flush blocks.
// If a flushed block has a target, the new head replaces the entire
// ref_edges list of the last such target instead.
//
// At a JUMP or RETURN, look for an earlier jump to g_active_block in
// its own LABEL's head slot. After switch cleanup, test the move with
// check_block_move_branches. Clear the slot even on rejection.
// A RETURN cannot pass. Other records do nothing.
//
// On success insert g_active_block after the earlier jump and delete
// that jump. Delete branches to the following LABEL, possibly rec.
// Detach the list's last block as the new g_active_block and leave
// g_last_block at its predecessor.
void SHC_CDECL move_target_block_after_jump(shcpep_psd *rec);

extern char g_fmt_delbr_start[];
extern char g_fmt_delbr_del[];
extern char g_fmt_invbr_start[];

// Delete successive final JUMPs, JUMPTs, JUMPFs and RETURNs to label.
// Start at block on g_current_node_list. Back up whenever a block has
// no code. Stop when the head has no code or the ending differs.
//
// Each deletion drops the reference and clears target_labno. Only a
// JUMP removes its block from ref_edges. It clears a matching head
// slot and frees the first match past the head. A RETURN can leave a
// stale entry from find_block_with_common_tail.
void SHC_CDECL delete_trailing_branches_to_label(shcpep_node *block,
                                                 shcpep_psd *label);

// Delete as in delete_trailing_branches_to_label, starting at the
// nearest preceding block with code. A LABEL must open its block.
// Other records do nothing.
void SHC_CDECL delete_branch_to_next_label(shcpep_psd *label);

// Invert a JUMPT or JUMPF over one JUMP or RETURN to take that jump's
// target directly. Pass the LABEL the conditional branch skips to, at
// the start of its block. Ignore empty blocks. The intervening block
// must have a target but no label and hold only the jump and markers.
// A null label or any other shape changes nothing.
//
// Delete the jump and clear its block's target_labno. Its block leaves
// the target's ref_edges. The conditional branch's block gains no entry
// there and stays in the old label's list even as its count drops.
// Its new target_labno prevents find_block_with_common_tail from
// pairing it with another jump to the old label.
void SHC_CDECL invert_cond_branch_over_jump(shcpep_psd *label);

// Both modes share the records before block_a's final JUMP or RETURN.
// In SHCPEP_TAIL_FALLS_IN, block_b falls into the destination. In
// SHCPEP_TAIL_JUMPS_IN, both blocks jump there.
#define SHCPEP_TAIL_FALLS_IN 1
#define SHCPEP_TAIL_JUMPS_IN 2

extern char g_str_dc_cmp_start[];
extern char g_str_dc_cmp_rp_r1[];
extern char g_str_dc_cmp_end[];

// Count matching records backward, excluding the final JUMP or RETURN
// on each path that jumps. Use the fields compare_psd_records compares,
// without R10's barrier test. Stop at a difference, a switch marker or
// an instruction naming the scratch register of the branch that will
// jump to the shared code. That branch belongs to block_a when block_b
// falls through and to block_b otherwise.
//
// Return the count and set *tail_a and *tail_b to the starts of the
// matching runs, both null for none. Return 0 and leave both untouched
// for an unknown mode, a missing final record, a jump path without a
// final JUMP or RETURN to a label, or either op on a fall-through path.
int SHC_CDECL count_common_tail_records(shcpep_node *block_a,
                                        shcpep_node *block_b,
                                        shcpep_psd **tail_a,
                                        shcpep_psd **tail_b,
                                        short mode);

extern shcpep_psd *g_common_tail_a;
extern shcpep_psd *g_common_tail_b;
extern int g_common_tail_count;
extern char g_str_dc_lbchk_end_eq[];
extern char g_str_dc_lbchk_end_eq2[];
extern char g_str_make_listtbl_blkptr[];

// An opening LABEL becomes its symbol's def_record. Try the block
// before it against each block in ref_edges past the head. For a final
// JUMP or RETURN of g_active_block try the block before the target
// first, then the other jumps in ref_edges.
//
// Return the mode of the first match and set *block_a and *block_b.
// Only SHCPEP_TAIL_FALLS_IN sets *label_block to the destination.
// g_common_tail_a and g_common_tail_b point to the first records of
// the match, whose length in records is g_common_tail_count.
//
// With no match, return 0 and leave the output arguments untouched.
// The three globals are valid only on success. A JUMP or RETURN with
// no match can add g_active_block to ref_edges. A zero target_labno
// cuts off all entries past the head without freeing them. Allocations
// can flush blocks, leaving g_current_symbol at a flushed block's target
// and sending the new entry to that symbol's list instead.
short SHC_CDECL find_block_with_common_tail(shcpep_node **block_a,
                                            shcpep_node **block_b,
                                            shcpep_node **label_block,
                                            shcpep_psd *rec);

extern char g_str_make_node_num[];
extern char g_str_node_num[];
extern char g_str_code_counter[];

// Pass the blocks, starts and mode from find_block_with_common_tail.
// Return a detached block with a new label and one copy of the tail.
// Delete both runs except for records delete_psd_record keeps. Each
// copied CALL, MOVI, MOVA_PC or MOVA_FC releases one reference to
// each label in its first operand.
//
// In SHCPEP_TAIL_FALLS_IN put the result after block_b. The result
// falls through and block_a jumps to it. In SHCPEP_TAIL_JUMPS_IN put
// the result after block_a. It takes block_a's final branch and block_b
// jumps to it. In either mode only a JUMP in block_a drops its old
// reference. A RETURN leaves the old count one too high.
//
// Node allocations can flush and free either block. Free the new nodes
// and return null if neither input remains on g_current_node_list.
// A single survivor lets the merge proceed. At a LABEL this can
// leave it deleting records and changing a branch in a freed block.
// Operand copies can flush again after the check. Running out of
// label numbers ends the run with message 3016 and status 9.
shcpep_node *SHC_CDECL make_common_code_block(shcpep_node *block_a,
                                              shcpep_node *block_b,
                                              shcpep_psd *common_a,
                                              shcpep_psd *common_b, short mode);

// Return the absolute difference in bytes between init_sp and the net
// pushes since the last LABEL. Open block with a LABEL. Until then the
// originals leave the count unset and native builds start it at zero.
// Stop each node at its first branch, jump or return.
//
// ADD and SUB of #n to R15 both count as popping n bytes. With a
// register just loaded by MOVI #n, ADD pops n and SUB pushes n.
// A helper CALL adds its g_helper_sptravel_table value. Native builds
// skip a negative helper label where the originals read before the
// table. For ordinary memory operations each @R15+ pops the operand
// size and a second operand @-R15 pushes that size.
int SHC_CDECL compute_block_sptravel_delta(shcpep_node *block,
                                           int init_sp);

extern char g_str_d_comcd_start[];
extern char g_str_d_comcd_end[];

// Try a common tail at an opening LABEL or a final JUMP or RETURN.
// Ignore other records. The search and merge can flush blocks. Where
// block_b falls through, insert the new block before the destination.
// For a LABEL leave g_last_block at the list's end.
//
// Where both jump, g_sp_travel must hold the travel at g_active_block's
// end. Link g_active_block after g_last_block and make it g_last_block.
// Make the new block active. Only the rewrite pass links it in now.
// g_last_block must be the list's last block or, during rewrite, the
// block before g_active_block. Rewriting the first block leaves it null
// and the merge stores through it.
//
// Remove the block now jumping to the shared code from the old target's
// ref_edges. Where both jumped, append the new block there. This needs
// block_b past the head. Otherwise the insertion pointer is unset
// in the originals and null in the native build.
void SHC_CDECL merge_common_block_tails(shcpep_psd *rec);

extern char g_str_br_brchg_start[];
extern char g_str_br_brchg_cp[];
extern char g_str_br_brchg_label_save[];
extern char g_str_br_brchg_end_cp[];
extern char g_str_br_brchg_labelno[];
extern char g_str_br_brchg_wcp[];
extern char g_str_br_brchg_wcp_short[];
extern char g_str_br_brchg_end[];

// Pass the last JUMP, JUMPT, JUMPF or RETURN of g_active_block. Other
// records and transfers without a label have no effect. Follow the
// target's alias_labno links to the last label. Redirect rec and the
// first link there and count the new reference. A RETURN keeps its
// old reference too, leaving the first label's count one too high.
// Merging common tails can now replace rec with a JUMP or delete
// it and make the shared block active.
//
// A surviving JUMP or RETURN can make the preceding LABEL, CLABEL or
// DLABEL and earlier blocks of labels aliases for its target. Redirect
// each final JUMP, JUMPT or JUMPF to such a label by just one link.
// Only the trace uses the end of that walk. The block's target_labno
// and the added reference use g_active_block's target. A JUMP through
// a RETURN becomes a RETURN with R1 as its scratch register.
//
// Each redirected block leaves the old label's ref_edges. Drop branches
// to a following LABEL. A scanned block that keeps its branch becomes
// active temporarily for a tail merge with g_branch_rewrite_pass set
// to 1. Clear that flag after the merge.
void SHC_CDECL rewrite_branch_target_chains(shcpep_psd *rec);

// Run rewrite_branch_target_chains on each such branch in a block with
// a target_labno. Before each call make that block active, put its
// predecessor in g_last_block and set g_branch_rewrite_pass to 1.
// Leave these globals as the call leaves them.
void SHC_CDECL rewrite_branch_targets_for_node_list(void);

// Clean switch markers, then discard unreachable records through each
// node's first surviving branch, jump or return. Drop each deleted
// record's source label reference. If it names the block's target,
// remove the block from ref_edges and clear its flags and labels.
// At each LABEL try sharing a tail and delete branches to that next
// label. End any unreachable run with a dummy LABEL.
void SHC_CDECL clean_records_and_merge_common_code(void);

extern char g_fmt_deadlab_ref[];
extern char g_fmt_deadlab_after[];

// Once g_func_end_flag is 1, reconsider each block label of kind 2 or
// 5 and each of kind 3 or 4 with SHCPEP_SYM_REF_COUNTED. At a definition
// delete branches to the next label and invert branches over lone jumps.
// If the reference count is then zero, delete the definition if present
// and clear the symbol's def_record and the block's labno.
void SHC_CDECL delete_dead_labels_from_node_list(void);

#endif // SHCPEP_BRANCHES_H
