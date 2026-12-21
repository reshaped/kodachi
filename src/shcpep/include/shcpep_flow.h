// The flow graph borrows the blocks on g_current_node_list. Branches
// have edges. Fall-through follows the order of the blocks.
#ifndef SHCPEP_FLOW_H
#define SHCPEP_FLOW_H

#include "shcpep_types.h"

// A scan past labels also skips line and scope markers. With
// SHCPEP_FLOW_TARGET_LABEL and SHCPEP_FLOW_IGNORED grouped separately
// VC4.1 emits six fewer bytes in scan_conditional_skips.
#define SHCPEP_FLOW_SKIP(op)                                                   \
    ((op) == SHC_OP_LABEL || (op) == SHC_OP_DLABEL || (op) == SHC_OP_CLABEL || \
     (op) == SHC_OP_DUMMY || (op) == SHC_OP_LINE || (op) == SHC_OP_BBGN ||     \
     (op) == SHC_OP_BEND)

// Include shcpep_mask.h to save a common mask. Both arguments are
// arrays and neither can be null. Under VC4.0 and VC4.1, in R10 to R03,
// switching to COPY_REGISTER_MASK with its two address tests shortens
// delete_matched_target_prefix by 14 bytes, or by 18 in R10.
#if SHC_VC4
#define SHCPEP_SAVE_MASK(dst, src)                                             \
    do {                                                                       \
        if ((src) != 0) {                                                      \
            (dst)[0] = (src)[0];                                               \
            (dst)[1] = (src)[1];                                               \
        }                                                                      \
    } while (0)
#else
#define SHCPEP_SAVE_MASK COPY_REGISTER_MASK
#endif

extern shcpep_flow_block *g_flow_blocks;

// Simplify branches, remove prefixes the predecessors already ran and
// eliminate repeated loads of a constant into R0. R10 and releases from
// R31 on also fold conditional skips. Only a flush may leave the node
// list empty on entry. An empty list after a flush needs no work.
//
// Free the graph before returning, even if an allocation stopped the
// pass early. The changes already made to the node list stand.
void SHC_CDECL optimize_flow_graph(void);

// Build g_flow_blocks from the nonempty node list. Scan each retained
// block for flags. An opening FLABEL gives the block a predecessor of
// unknown origin. So does a CLABEL except on the first block.
//
// After a branch to a label with no fall-through, free the unlabeled
// blocks up to the next label and drop their target references. The
// first ASM stops the deletion. Its block stays, but before the ASM
// only LINE, BBGN, BEND, SWBGN, SWEND and CASEJMP survive.
//
// Return 1 on success. Allocation failure returns 0 with the partial
// graph still in g_flow_blocks.
char SHC_CDECL build_flow_blocks(void);

// Resolve each target_labno to a block and append the branch to that
// block's preds. Only an edge before the last can prevent a duplicate.
// A CASEJMP names its default label in linno. Prepend an edge of unknown
// origin there. Drop empty neighbors as the walk advances.
//
// Return 1 even if a label was absent. On allocation failure, return 0
// with the links made so far intact.
char SHC_CDECL link_flow_block_targets_and_preds(void);

// Free a detached block, its predecessor edges and its code. With a
// null argument, free the entire graph and clear g_flow_blocks. In
// that case the code stays on g_current_node_list.
void SHC_CDECL free_flow_block(shcpep_flow_block *block);

// Return the last node in the block containing node. Follow next only.
// Pass a nonnull node.
shcpep_node *SHC_CDECL find_last_node_of_block(shcpep_node *node);

// Read every slot, even past psd_count, and delete each ADD #0 with
// no label. Accumulate flags on top of any already set. Only
// SHCPEP_FLOW_LABEL_ONLY can clear as the scan passes a label and
// meets code. With compute_regs nonzero, rebuild live_in and defs.
// Otherwise leave both masks alone. A null block does nothing.
void SHC_CDECL scan_flow_block_records(shcpep_flow_block *block,
                                       char compute_regs);

// Return the next or previous neighbor, or null for a null block or a
// missing neighbor. Unlink and free empty neighbors until one must stay.
// An empty block has no label, target label or flags and contains only
// records SHCPEP_FLOW_IGNORED accepts. Even then, a first block or one
// with predecessors stays and is returned.
shcpep_flow_block *SHC_CDECL
next_flow_block_dropping_empty(shcpep_flow_block *block);
shcpep_flow_block *SHC_CDECL
prev_flow_block_dropping_empty(shcpep_flow_block *block);

// Detach the first edge from block in its target's preds and return 1.
// The caller must keep the edge to reuse or free it. A null block,
// missing target, zero target label or absent edge returns 0. A block
// with a target must have code. The detached edge keeps its next link.
char SHC_CDECL unlink_from_target_preds(shcpep_flow_block *block);

// Append the chain edges to block's preds and return 1. Return 0 without
// taking the chain if block is null or unlabeled, edges is null or the
// first source is unknown or already in preds. Only that source is
// checked. A nonnull block must have code.
char SHC_CDECL append_pred_edges(shcpep_flow_block *block,
                                 shcpep_flow_edge *edges);

// Redirect block's branch to new_target. Pass its label as new_labno.
// Only the low 16 bits count. Pass zero and a null target to delete the
// branch and let block fall through. A null branch_rec selects the
// block's final record, which must exist if target_labno is set.
//
// JUMP, JUMPT, JUMPF, RETURN, BF, BT, BRA, BSR, BT_S and BF_S qualify.
// Return 0 for a null block, missing code or target label, another op
// or a label that disagrees with new_target. Leave the block intact
// on failure. Return 1 on success and detach the old edge. Only when
// it was found does the old label lose a reference. The caller keeps
// the old edge, supplies the new edge and counts the new reference.
char SHC_CDECL retarget_block_branch(shcpep_flow_block *block,
                                     shcpep_psd *branch_rec, short new_labno,
                                     shcpep_flow_block *new_target);

// Unlink block from both lists and return 1 for the caller to free it.
// Return 0 without changes for a null block, the first block, a block
// with predecessors or one holding inline assembly. A fall-through
// path is the caller's responsibility.
//
// Free the edge from block to its target and drop the target reference.
// If no predecessor edges remain, simplify that target. Free each block
// this unlinks and simplify its successor in turn, stopping at block.
char SHC_CDECL unlink_unreferenced_flow_block(shcpep_flow_block *block);

// Remove branches to the next block. Invert a conditional branch over
// a lone jump to take the jump's target directly. With no incoming
// edges, drop a block that nothing falls into or that holds only labels.
// A block still needed for fall-through loses its label instead.
//
// Redirect known branches past a block of labels to the next block,
// or past a label followed by JUMP to the jump's target. Either needs
// a different nonzero label. Drop the block of labels. In the JUMP
// case simplify the new target.
//
// Return 1 if block itself was unlinked, for the caller to free. Free
// any other blocks unlinked here. Return 0 if block stays, always for
// a null block, the first block or a block without code.
char SHC_CDECL simplify_flow_block(shcpep_flow_block *block);

extern char g_fmt_opeq_start[];
extern char g_fmt_opeq_ea1[];
extern char g_fmt_opeq_ea2[];
extern char g_fmt_opeq_end[];
extern char g_fmt_cmea_start[];
extern char g_fmt_cmea_ea1[];
extern char g_fmt_cmea_ea2[];
extern char g_fmt_cmea_end[];

// Both comparisons return 1 for two null operands. Otherwise both
// operands must be present and agree in base, index, displacement and
// the sequence of lab0 and lab1 pairs. Neither comparison tests misc.
//
// For a peephole, compare all bits of mode except 0x20. Return 1 for
// a match and 0 otherwise. Pre-decrement and post-increment compare
// unequal even to themselves. The trace dumps ea1 under both titles.
char SHC_CDECL operands_equal(shcpep_ea *ea1, shcpep_ea *ea2);

// For code shared by two paths, compare all eight bits of mode, even
// for pre-decrement and post-increment. Return 1 for a match, else 0.
short SHC_CDECL common_code_ea_equal(shcpep_ea *ea1,
                                     shcpep_ea *ea2);

#define SHCPEP_RECORDS_ALIKE 0
#define SHCPEP_RECORDS_DIFFER 1
#define SHCPEP_BRANCHES_DIFFER 2

// Alike records agree in op, flg, misc, sp_travel and tmp. Labels and
// LINE also compare their two data words. CTBL, CENT, CASEJMP and ASM
// compare those words and the file and line numbers. SWBGN and SWEND
// compare no further fields. Other records compare both operands by
// common_code_ea_equal. R10 rejects barriers in this last group.
//
// Return SHCPEP_RECORDS_ALIKE for a match. Two JUMPs, two JUMPTs or
// two JUMPFs differing only in operands or tmp give SHCPEP_BRANCHES_DIFFER.
// Any other mismatch or either record missing gives SHCPEP_RECORDS_DIFFER.
char SHC_CDECL compare_psd_records(shcpep_psd *rec1,
                                   shcpep_psd *rec2);

#define SHCPEP_PREFIX_DEPENDENCE (-1)
#define SHCPEP_NO_PREFIX 0
#define SHCPEP_PREFIX_MATCHED 1
#define SHCPEP_PREFIX_TO_BRANCH 2

// Try the prefix at target_start against each record of pred_code in
// order, skipping empty slots, LINE, BBGN and BEND. SHCPEP_NO_PREFIX
// leaves the outputs unchanged. Otherwise the first match leaves the
// first unmatched pair in out_ends and the run's masks in
// g_common_use_mask and g_common_def_mask.
//
// Return SHCPEP_PREFIX_DEPENDENCE when the masks overlap. Repeating
// the run could then change its result. Otherwise return
// SHCPEP_PREFIX_TO_BRANCH for a pair giving SHCPEP_BRANCHES_DIFFER,
// even on the first pair, or SHCPEP_PREFIX_MATCHED for any other end.
char SHC_CDECL match_leading_records(shcpep_node *target_code,
                                     shcpep_psd *target_start,
                                     shcpep_node *pred_code,
                                     shcpep_psd **out_ends);

// Use the masks from match_leading_records. out_ends[0] ends the target
// prefix and out_ends[1] the predecessor's match, each exclusive and
// null at chain end. Return 1 after deleting the prefix. Keep LABEL,
// CLABEL and DLABEL and the records delete_psd_record preserves.
//
// Return 0 without deletion if a nonnull out_ends[0] lies outside
// target_code or the prefix contains a volatile record. The rest of
// pred_code must contain no CASEJMP, register barrier or write to a
// register in either mask. In R10, SHCPEP_R10_BARRIER also stops the
// deletion in either part. The scan can replace both global masks.
char SHC_CDECL delete_matched_target_prefix(shcpep_node *target_code,
                                            shcpep_node *pred_code,
                                            shcpep_psd **out_ends);

// Match from the first record after an opening LABEL, CLABEL or DLABEL.
// When only one predecessor enters block, delete a prefix it already
// ran and rebuild both masks. A match spanning up to three blocks can
// instead redirect the predecessor's branch to the last target, moving
// its edge and counting the reference. Skip unknown predecessors. Stop
// at block itself, a predecessor without code or SHCPEP_PREFIX_DEPENDENCE.
void SHC_CDECL
remove_target_prefix_executed_by_preds(shcpep_flow_block *block);

// Walk backward by branches and fall-through until origin. Return the
// number of intervening blocks in out_blocks, zero if origin alone
// enters target. Among direct predecessors only repeats of the first
// are suppressed. Other duplicates count toward max_count. Later
// steps check each candidate against every entry.
//
// Null arguments, identical blocks or max_count below one return -1
// before writing. Otherwise clear the array first. Return -1 on an
// unknown predecessor, the first block, a block with no way in, a full
// array needing another entry or a walk that misses origin. A partial
// list remains. If there are intervening blocks the walk must reach
// origin through one of them, even if origin also enters target.
int SHC_CDECL collect_pred_blocks_back_to_origin(
    shcpep_flow_block *origin, shcpep_flow_block *target,
    shcpep_flow_block **out_blocks, int max_count);

// Delete a MOVI to R0 when R0 still holds the same constant. Keep
// volatile loads and loads feeding a stack add. Keep a final load if
// its source has no labels. If a constant survives the block, carry it
// to successors and clear the walk's marks on every block afterward.
//
// In R10 a barrier forgets a known constant. If the barrier is itself
// a MOVI to R0 the original reads through the cleared pointer. Native
// R10 skips that load.
void SHC_CDECL
delete_repeated_r0_constant_loads(shcpep_flow_block *block);

// origin loaded movi_rec's constant and cur leaves it in R0. Remove
// repeats in successors under the same rules and rebuild the masks of
// blocks that lost loads. At a join the first load waits for a walk
// back to origin through at most ten predecessors. An unknown entry or
// a different write to R0 stops propagation on that path.
//
// Only a block whose defs include R0 is scanned for R10 barriers.
// Thus FRCHG alone in an intervening block lets the constant through.
// The caller clears visit_flags after the walk.
void SHC_CDECL propagate_r0_constant_to_successors(
    shcpep_flow_block *origin, shcpep_flow_block *cur,
    shcpep_psd *movi_rec);

#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
// Try every JUMPT and JUMPF in block, even past a transfer. From R31
// on, also try fold_movt_test_branch at every MOVT.
void SHC_CDECL scan_conditional_skips(shcpep_flow_block *block);

// Replace a JUMPT or JUMPF with MOVT Rn if each arm loads Rn with T's
// value on that path. The arms must be the next two blocks in order,
// entered only from block. The first ends in a JUMP or RETURN to the
// block after the second. Use only nonvolatile MOVIs of immediates.
// Keep the branch's location and take the second arm's register operand.
// Free both arms, including earlier MOVIs of other values in the first
// arm, even when their results are live. Other shapes stay intact.
//
// If nothing branches to the join and it opens with a nonvolatile
// TST Rn,Rn followed by JUMPT or JUMPF, delete the test and invert
// that branch.
void SHC_CDECL fold_conditional_skip(shcpep_flow_block *block,
                                     shcpep_psd *branch);
#endif

#endif // SHCPEP_FLOW_H
