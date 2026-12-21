// The control flow graph of one function: its basic blocks and their edges,
// the tree of its loops, and the records that resolve its labels.
#ifndef SHCMDL_CFG_H
#define SHCMDL_CFG_H

#include "shcmdl_tree.h"

// A label's record lies in the bucket of its number's magnitude, modulo
// CFG_LABEL_BUCKETS. Lookup compares the signed number.
#define CFG_LABEL_BUCKETS 256
// The most loops new_loop makes in one function. One more calls
// cfg_out_of_memory.
#define CFG_LOOP_LIMIT 128
// The bits of an unsigned int, which a dataflow set's word and a block's
// domlst word hold, and the shift that divides a bit's number by them.
#define SHCMDL_WORD_BITS 32
#define SHCMDL_WORD_SHIFT 5

// Operand positions, counting from 1. An IL_FOR's operands are its
// initializer, body, step and test. The condition is an IL_IF's or
// IL_SWITCH's first operand, an IL_WHILE's or IL_DO's second, and an IL_FOR's
// fourth.
#define IL_FOR_INIT 1
#define IL_FOR_STEP 3
#define IL_FOR_TEST 4
#define IL_IF_TEST 1
#define IL_WHILE_TEST 2

// An IL_FOR's body, step and test. mk_cfg_for puts new nodes in the
// initializer's, body's and step's places, so each macro reads the links as
// they stand.
#define FOR_BODY(stmt) ((stmt)->child->next)
#define FOR_STEP(stmt) (FOR_BODY(stmt)->next)
#define FOR_TEST(stmt) (FOR_STEP(stmt)->next)

// A jump with no statement ahead of it opens a block of its own only after a
// label. With CFG_TRACK_PENDING_LABEL 1, any label since the last block opened
// counts, and that includes a label on a compound statement that starts with
// the jump. With 0, the jump's parent must be the IL_GLABEL. R03 and later
// take 1, and R01 and the releases before it take 0.
#if SHC_RELEASE >= 5103
#define CFG_TRACK_PENDING_LABEL 1
#else
#define CFG_TRACK_PENDING_LABEL 0
#endif

// A label's record, made by the first goto or label that names it. target is
// the block the label opens, and pending the blocks that jump to it, a list
// the record owns. build_control_flow_graph gives each pending block its edge
// to target once the whole body is walked, then frees the record.
// cfg_out_of_memory frees it without the edges.
typedef struct label_rec label_rec;
struct label_rec {
    short number;
    bblock *target;
    block_list *pending;
    label_rec *next;
};

// The function's blocks. g_bn_chain links every block in creation order
// through bn_next, the blocks no walk reaches among them. g_f_chain links the
// blocks the entry reaches in reverse postorder through f_next, and g_b_chain
// links the same blocks in postorder through b_next. g_exit_block, the last
// block made, follows every return and the body's end.
extern bblock *g_f_chain;
extern bblock *g_b_chain;
extern bblock *g_bn_chain;
extern bblock *g_exit_block;
// The builder's state. g_cfg_cur_block is the block being filled, and
// g_cfg_next_block the one kept in reserve, which a label or a loop can point
// at before it holds a statement. g_switch_block holds the innermost switch's
// selector. g_cfg_last_stmt is the last cell of the open block, or null with
// no block open. The open block takes the next statement.
extern bblock *g_cfg_cur_block;
extern bblock *g_cfg_next_block;
extern bblock *g_switch_block;
extern node_list *g_cfg_last_stmt;
// Each jump puts its block on the list for its destination: g_cfg_break_jumps,
// g_cfg_continue_jumps, g_return_preds or a label's pending list. Each block
// on g_cfg_pending_jumps waits for its edge to the code after it.
extern block_list *g_cfg_pending_jumps;
extern block_list *g_cfg_break_jumps;
extern block_list *g_cfg_continue_jumps;
extern block_list *g_return_preds;
// The function's first loop, the loop being built, and the loop just closed,
// which the next new_loop takes as its previous sibling.
extern loop_rec *g_loop_tree;
extern loop_rec *g_cfg_cur_loop;
extern loop_rec *g_cfg_last_loop;
extern label_rec *g_label_hash[CFG_LABEL_BUCKETS];
// The blocks and loops made so far, and the last loop number that
// number_loops gave.
extern int g_block_count;
extern short g_loop_count;
extern short g_last_loop_number;
// Whether the innermost switch has a default label.
extern short g_switch_has_default;
// Set when the body holds an IL_GOTO. The loop passes test it.
extern unsigned char g_has_goto;
#if CFG_TRACK_PENDING_LABEL
// Set by a label, and cleared when a block is made.
extern char g_cfg_pending_label;
#endif

// Build the control flow graph of the function body body. Every block goes on
// g_bn_chain, numbered from 1 in creation order, the empty entry block first.
// The blocks the entry reaches also go on g_f_chain and g_b_chain. The last
// block, g_exit_block, takes every return and the body's fall-through.
// Dominators follow, then g_loop_tree, pruned by prune_loops and numbered by
// number_loops. The tree changes too: a loop statement whose parent is no
// IL_BLOCK goes into an IL_BLOCK pair, and mk_cfg_for moves a for's
// initializer and step. More than CFG_BLOCK_LIMIT blocks or CFG_LOOP_LIMIT
// loops, or a failed allocation, abandons the function's optimization.
void SHC_CDECL build_control_flow_graph(il_node *body);

// Link the blocks reachable from block into g_f_chain in reverse postorder and
// g_b_chain in postorder. The walk is depth-first over suclst and skips a
// block with BB_RPO_VISITED set. A block it takes gets BB_RPO_VISITED as its
// whole flag. The caller nulls g_f_chain and clears the bit on every block
// first. g_b_chain starts at the first block to finish, which need not be
// g_exit_block.
void SHC_CDECL link_blocks_reverse_postorder(bblock *block);

// Copy the statements of loop's body block extra_copies times. The copies go
// at the end of both the block's list and the body in the IL tree, which
// gets an IL_BLOCK pair if it has none. The caller passes a loop of two
// blocks, its test's and its body's. A do loop tests after the body, so its
// body block is start. A while or for loop tests first, so its body block is
// exit. IL_EMPTY statements aren't copied, and an empty block is left as it
// is. A failed allocation abandons the function's optimization.
void SHC_CDECL copy_loop_body_blocks(loop_rec *loop,
                                     int extra_copies);

// Add the statement stmt to the graph. A loop, switch or if goes to its
// builder, and a jump or label to its handler. Any other statement goes to
// the open block, or opens the reserved one. An IL_BLOCK adds its statements
// up to its IL_E_BLOCK and makes no block of its own. IL_EMPTY adds nothing.
// An IL_GOTO also sets g_has_goto, and an IL_DLABEL g_switch_has_default.
void SHC_CDECL cfg_add_statement(il_node *stmt);

// Append stmt to the open block. With no block open, stmt opens the reserved
// block, which every pending jump leads into, and a new block goes into
// reserve. A block takes g_cfg_cur_loop as its lptbl when it becomes
// g_cfg_cur_block. A failed allocation calls cfg_out_of_memory.
void SHC_CDECL cfg_append_statement(il_node *stmt);

// Start the reserved block as g_cfg_cur_block with no statement, for a target
// that has none, and put a new block in reserve. Every pending jump leads into
// the started block. With fall_through CFG_FALL_THROUGH, the started block is
// then the one pending jump. The caller must have no block open.
// g_cfg_last_stmt stays null, so the next statement opens the new reserved
// block.
void SHC_CDECL cfg_start_block(int fall_through);

// Add the edge from from to to, at the head of from->suclst and of
// to->prelst. An edge that exists is not added again, as when two case labels
// share a block. A failed allocation calls cfg_out_of_memory.
void SHC_CDECL cfg_add_edge(bblock *from, bblock *to);

// Add an edge from each block on list to to, and free each of list's cells,
// whether its edge is new or not. list may be null.
void SHC_CDECL add_edges_from_list_and_free(block_list *list,
                                            bblock *to);

// Return a new cell for the block item, linked ahead of next. A failed
// allocation calls cfg_out_of_memory.
block_list *SHC_CDECL new_list_cell(block_list *next,
                                    bblock *item);

// Return a new block, numbered from 1 in creation order, with its eight bit
// sets: reach_in, live_out, live_in and the five of block->sets. The block
// follows g_cfg_cur_block, if any, on the creation chain. With
// CFG_TRACK_PENDING_LABEL it also clears g_cfg_pending_label. Once
// CFG_BLOCK_LIMIT blocks exist, or when an allocation fails, it calls
// cfg_out_of_memory.
bblock *SHC_CDECL new_bblock(void);

// Free block with its statement cells, its edge cells and its eight sets. The
// statements stay in the IL tree, which owns them.
void SHC_CDECL free_bblock(bblock *block);

// Free every block on g_bn_chain, which also holds the blocks no walk
// reaches. Then null g_bn_chain and g_f_chain. g_b_chain still points at a
// freed block: the caller must not follow it until build_control_flow_graph
// sets it again.
void SHC_CDECL free_all_bblocks(void);

// Wrap stmt in a new IL_BLOCK, IL_E_BLOCK pair, so that statements can go in
// beside it. The IL_BLOCK takes stmt's place, with stmt and the IL_E_BLOCK as
// its operands. Both take IL_BLOCK_OMITS_MARKERS, since the pair adds no
// scope. alloc_node abandons the function's optimization when no node is
// free.
void SHC_CDECL wrap_in_block_pair(il_node *stmt);

// Free loop, the siblings after it, and every loop inside them. loop may be
// null.
void SHC_CDECL free_loop_tree(loop_rec *loop);

// Append a new cell for item to the end of the list at *head. A failed
// allocation calls cfg_out_of_memory.
void SHC_CDECL append_list_item(node_list **head, il_node *item);

// Put a new cell for item at the head of the list at *head. A failed
// allocation calls cfg_out_of_memory.
void SHC_CDECL push_list_item(node_list **head, il_node *item);

// Abandon the function's optimization. Free every label record with its
// pending list, and the break, continue, return and pending jump lists, and
// null their heads. Then call abort_function_optimization, which frees the
// same lists, finds them null, and doesn't return.
void SHC_CDECL cfg_out_of_memory(void);

// Free every cell of the block list list.
void SHC_CDECL free_list_cells(block_list *list);

// Build an IL_IF's blocks. The condition ends its block, which leads into each
// arm. Both arms' exits stay pending for the block after the if.
void SHC_CDECL mk_cfg_if(il_node *node);

// Build an IL_FOR's blocks. The initializer, if any, moves in front of the
// loop statement, into the preheader, and the IL_FOR takes
// IL_FOR_INIT_MOVED_OUT. The test gets a block of its own, which leads into
// the body and past the loop. The step moves to the body's end, and the
// IL_FOR takes IL_FOR_STEP_MOVED_IN, unless the body has a continue. Then the
// step gets a block of its own, which the continues lead into.
void SHC_CDECL mk_cfg_for(il_node *stmt);

// Build an IL_WHILE's blocks: an empty preheader, the condition's block, then
// the body. The condition's block leads into the body and past the loop. The
// body's end and its continues lead back to the condition.
void SHC_CDECL mk_cfg_while(il_node *stmt);

// Build an IL_DO's blocks: an empty preheader, the body, then the condition's
// block, which leads back to the body's first block and past the loop. With
// an empty body, the condition itself opens that first block.
void SHC_CDECL mk_cfg_do(il_node *stmt);

// Build an IL_SWITCH's blocks. The selector ends its block, g_switch_block,
// which leads into each case and, with no default, past the switch. Breaks
// lead past the switch. The loop around it gets back the LOOP_HAS_BREAK and
// LOOP_HAS_CASE_LABEL it had, and takes LOOP_HAS_SWITCH.
void SHC_CDECL mk_cfg_switch(il_node *stmt);

// Put the blocks the break leaves from on g_cfg_break_jumps, and leave no
// block open. Those are the open block, if any, and the blocks on
// g_cfg_pending_jumps. With no block open, a break that comes first after a
// label leaves from the reserved block instead, which starts empty. The
// pending blocks lead into that block. CFG_TRACK_PENDING_LABEL decides what
// comes first after a label. g_cfg_cur_loop, if any, takes LOOP_HAS_BREAK.
void SHC_CDECL cfg_break(il_node *stmt);

// Put the blocks the continue leaves from on g_cfg_continue_jumps, and leave
// no block open. Those are the open block, if any, and the blocks on
// g_cfg_pending_jumps. A continue that comes first after a label leaves from
// the reserved block instead, as cfg_break's break does. g_cfg_cur_loop takes
// LOOP_HAS_CONTINUE, so it must not be null.
void SHC_CDECL cfg_continue(il_node *stmt);

// Put the blocks the goto leaves from on the pending list of its label's
// record, made if the label has none, and leave no block open. Those are the
// open block, if any, and the blocks on g_cfg_pending_jumps. A goto that comes
// first after a label leaves from the reserved block instead, as cfg_break's
// break does. g_cfg_cur_loop, if any, takes LOOP_HAS_GOTO.
void SHC_CDECL cfg_goto(il_node *stmt);

// Append the return's operand, unless it is IL_NULL, as a statement. Put the
// blocks the return leaves from on g_return_preds, and leave no block open.
// Those are the open block, if any, and the blocks on g_cfg_pending_jumps. A
// bare return that comes first after a label leaves from the reserved block
// instead, as cfg_break's break does. g_cfg_cur_loop, if any, takes
// LOOP_HAS_RETURN.
void SHC_CDECL cfg_return(il_node *stmt);

// Point the label's record, made if it has none, at the reserved block, and
// add the label's statement. The block open before the label, if any, goes on
// g_cfg_pending_jumps. g_cfg_cur_loop, if any, takes LOOP_HAS_LABEL.
void SHC_CDECL cfg_label(il_node *stmt);

// Add a case or default label's statement. Its block is entered from
// g_switch_block, which holds the selector, and from a case above that falls
// through. g_cfg_cur_loop, if any, takes LOOP_HAS_CASE_LABEL.
void SHC_CDECL cfg_case_label(il_node *stmt);

// Return the record of the label numbered labno, or null if it has none.
label_rec *SHC_CDECL find_label_record(short labno);

// Make a record for the label numbered labno and append it to its bucket's
// chain, without looking for one already there. Its target and pending start
// null. A failed allocation calls cfg_out_of_memory.
label_rec *SHC_CDECL new_label_record(short labno);

// Join tail to the end of list, and return the joined list. That is tail when
// list is null.
block_list *SHC_CDECL join_block_lists(block_list *list,
                                       block_list *tail);

// Make a loop record for the loop statement stmt, and make it
// g_cfg_cur_loop. Each builder leaves the loop it closes in g_cfg_last_loop.
// A loop found there is the new loop's previous sibling, and new_loop clears
// it. With none there, the new loop is the first inside g_cfg_cur_loop, or
// the function's first. A loop past CFG_LOOP_LIMIT in one function, or a
// failed allocation, calls cfg_out_of_memory.
loop_rec *SHC_CDECL new_loop(il_node *stmt);

// Return a new IL_GOTO to CFG_ENTRY_LABEL, the label insert_entry_label adds
// for a self tail call to jump to. The common code pass reuses the node as a
// goto to a label of its own. alloc_node abandons the function's
// optimization when no node is free.
il_node *SHC_CDECL make_goto_entry_label(void);

// Prune the sibling list from loop, and the inner lists of the loops it keeps,
// and return the first loop kept. A loop goes if its start block has a null
// b_next: link_blocks_reverse_postorder sets b_next on every block it reaches
// but the entry, which starts no loop. A loop also goes if it has
// LOOP_HAS_LABEL or LOOP_HAS_CASE_LABEL, which it takes from its inner loops
// too. LOOP_HAS_CASE_LABEL marks a case label whose switch lies outside the
// innermost loop around the label, so control could enter that loop past its
// header. A loop that goes is freed with its inner loops, and its blocks get a
// null lptbl.
loop_rec *SHC_CDECL prune_loops(loop_rec *loop);

// Number loop, each sibling after it and every loop inside them, counting on
// from g_last_loop_number. A loop's inner loops come before it, and its later
// siblings before them. nestcnt is the height of a loop's subtree, 1 with no
// inner loop. A chain runs up from a loop while each loop on it is its
// parent's only inner loop, and brc is the number of the chain's top loop.
// For a loop with no next sibling, branch_depth counts the loops above it on
// its chain.
void SHC_CDECL number_loops(loop_rec *loop, int branch_depth);

// Print the operator of each statement on the list stmt.
void SHC_CDECL dump_ilnode_list(node_list *stmt);

// Print the number of each block on the list. cfg_add_edge puts each new edge
// at the head, so prelst and suclst print their newest edge first.
void SHC_CDECL dump_block_list(const block_list *edge);

// Print the loop tree from loop: each loop, then its inner loops, then its
// next sibling. number_loops numbers them in the reverse order, so the numbers
// print from the highest down.
void SHC_CDECL dump_loop_table(loop_rec *loop);

// Print each block of g_bn_chain with its statements, edges, dominators, loop
// and flag, then the blocks of g_f_chain and of g_b_chain.
void SHC_CDECL dump_cfg_blocks(void);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(label_rec) == 0x10 &&
                      SHC_OFFSETOF(label_rec, target) == 0x04 &&
                      SHC_OFFSETOF(label_rec, pending) == 0x08 &&
                      SHC_OFFSETOF(label_rec, next) == 0x0c,
                  shcmdl_cfg_layout);
#endif

#endif // SHCMDL_CFG_H
