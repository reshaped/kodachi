// Tail merging under -size. Two blocks that end in the same statements keep
// one copy of them: the other block jumps to a label before it. Two whole
// blocks that match go the same way.
#ifndef SHCMDL_TAILMERGE_H
#define SHCMDL_TAILMERGE_H

#include "shcmdl_cfg.h"

// A common_tail_rec's role: its statement takes the label, or a goto to it.
#define COMMON_TAIL_KEEPS 1
#define COMMON_TAIL_JUMPS 2

// A block of a successor group: the blocks after the entry that end at one
// successor, numbered succ_num, or that have an edge to g_exit_block among
// several. The group lives in g_successor_groups[succ_num % MERGE_BUCKETS].
// hash_next links group heads whose successor numbers share a bucket, and
// same_next links the blocks of one group.
typedef struct succ_group succ_group;
struct succ_group {
    succ_group *hash_next;
    succ_group *same_next;
    bblock *block;
    short succ_num;
    short pad0e;
};

// A pair of whole blocks to merge, in g_identical_block_buckets. The bucket
// is pair_id, g_merge_pair_count at insertion, modulo MERGE_BUCKETS, not a
// block's number. pair_id can skip numbers. hash_next links the first records
// of the pairs in a bucket with distinct block_a numbers, and same_next the
// pairs that share block_a.
typedef struct ident_block_rec ident_block_rec;
struct ident_block_rec {
    ident_block_rec *hash_next;
    ident_block_rec *same_next;
    const bblock *block_a;
    const bblock *block_b;
    int pair_id;
};

// One side of a common tail, in g_common_tail_buckets by the higher block
// number. The higher-numbered block's record takes COMMON_TAIL_KEEPS and a
// label before stmt, and heads the bucket entry. Its pair, the other block's
// record, takes COMMON_TAIL_JUMPS and a goto before stmt.
typedef struct common_tail_rec common_tail_rec;
struct common_tail_rec {
    common_tail_rec *hash_next;
    common_tail_rec *pair;
    const bblock *block;
    il_node *stmt;
    int merge_id;
    short block_num;
    unsigned char role;
    unsigned char pad17;
};

// The three merge tables, which free_merge_tables empties.
extern succ_group *g_successor_groups[MERGE_BUCKETS];
extern ident_block_rec *g_identical_block_buckets[MERGE_BUCKETS];
extern common_tail_rec *g_common_tail_buckets[MERGE_BUCKETS];
// How many statement pairs the current backward comparison has matched.
extern int g_merge_match_depth;
// The whole-block matches compare_blocks has counted since
// find_identical_predecessor_blocks began.
extern int g_merge_pair_count;
// Nonzero while find_identical_predecessor_blocks runs, so that
// record_common_tail also takes blocks with several successors.
extern char g_merge_whole_blocks;
// The last merge_id given to a common tail.
extern short g_merge_id;
// Set once merging puts a label or goto in the tree.
extern unsigned char g_code_merged;

// Merge common code: group the blocks by successor, find shared tails and
// identical predecessor blocks, then insert the labels and gotos and free the
// merge tables. Both searches finish before any jump goes in. The statements
// a jump bypasses stay in the tree, for rebuild_cfg_and_leaves to drop.
void SHC_CDECL merge_common_code(void);

// Put each block after the entry that has statements in its successor's
// group: its one successor's, or g_exit_block's where the exit is one of
// several successors.
void SHC_CDECL group_blocks_by_successor(void);

// Put block in the group of successor succ. A block added to an existing
// group becomes its head, and takes over its hash_next link. A new
// successor's group goes first in its bucket. Running out of memory abandons
// the function's optimization through free_merge_tables_and_abort.
void SHC_CDECL add_block_to_successor_group(bblock *block,
                                            const bblock *succ);

// Try each unordered pair of blocks within a successor group for a common
// tail. A block whose last statement is a for loop's step, its third
// operand, is passed over on either side. g_merge_id restarts at 0.
void SHC_CDECL find_common_tails(void);

// Record the tail that the statements ending at s1 in b1 and at s2 in b2
// share. The walk compares backward with trees_differ, and a statement under
// an IL_SWITCH never matches. After a mismatch the tail starts at the next
// statement on each side, and before the first match nothing is recorded. At
// a first operand, both walks step up one level when either parent is a
// switch, if, return or label. A walk that reaches its block's first
// statement or a first operand ends there, and records the tail from there.
// When both reach their blocks' first statements, or both stand at first
// operands, record_common_tail also links the blocks for the predecessor
// search. Only whether g_merge_match_depth is 0 on entry matters: the callers
// zero it, but for match_predecessor_lists, which leaves compare_blocks'
// count in it.
void SHC_CDECL match_statement_tails(il_node *s1, il_node *s2,
                                     bblock *b1, bblock *b2);

// Search the exit's predecessors for blocks to merge whole. For each, walk
// its merge_next chain, and look each block on it up by number among the
// exit's predecessors. A missing number skips that block, and so does a pair
// whose predecessor lists start with one block. Each other pair goes to
// match_predecessor_lists. g_merge_pair_count restarts at 0, and
// g_merge_whole_blocks is set until free_merge_tables clears it.
void SHC_CDECL find_identical_predecessor_blocks(void);

// Search the predecessors of s1 and s2 for more blocks to merge, from cells p1
// and p2 of their prelst lists. s1 and s2 lie on one merge_next chain, s1
// numbered above s2. Return MATCH_NONE where the cells' blocks b1 and b2 are
// numbered apart otherwise than s1 and s2, or one of them has BB_TAIL_MATCH.
// Return MATCH_WHOLE where they are one block, or both have BB_TAIL_MATCH.
// While s1 is numbered above s2, b1 and b2 are never one block once the first
// test has passed. Otherwise compare_blocks compares them. A match stands only
// if both have the same number of successors, fewer than three, and each
// successor of b1 but s1 equals each of b2's but s2 in number, or has it on
// its merge_next chain. A failed match takes b2 off b1's merge_next chain, and
// BB_TAIL_MATCH off both. A whole match goes to record_identical_blocks and
// recurs on b1's and b2's predecessors. A shared tail goes to
// match_statement_tails. The search then goes on to each later pair of cells,
// in step. Return the pair's MATCH_ value, which the callers ignore.
int SHC_CDECL match_predecessor_lists(block_list *p1,
                                      block_list *p2, bblock *s1,
                                      bblock *s2);

// Give each recorded pair a new label before the higher-numbered block's
// first statement, and a goto to it before the other's. Where that statement
// is a condition, both go before the statement it belongs to. A statement
// whose parent is no block is wrapped in one first. Sets g_code_merged.
void SHC_CDECL merge_identical_blocks(void);

// Insert each recorded tail's label and gotos by role, wrapping statements in
// blocks as merge_identical_blocks does. Each head takes a label symbol of
// its own, even where two heads name one statement. Sets g_code_merged.
void SHC_CDECL merge_common_tails(void);

// Put add on head's merge_next chain, which runs by descending number. The
// callers pass the higher-numbered block as head. A block with add's number
// already there leaves the chain as it was.
void SHC_CDECL link_merged_block(bblock *head, bblock *add);

// Compare blocks blk_a and blk_b from their last statements back, through
// compare_statements_backward, and return its MATCH_ value. A block against
// itself returns MATCH_WHOLE, and an empty block MATCH_NONE, and both leave
// the counters alone. Otherwise g_merge_match_depth restarts at 0. A
// MATCH_WHOLE counts in g_merge_pair_count, sets BB_TAIL_MATCH on both, and
// links the lower-numbered block under the higher.
int SHC_CDECL compare_blocks(bblock *blk_a, bblock *blk_b);

// Compare backward from stmt_a in cblk_a and stmt_b in cblk_b, counting in
// g_merge_match_depth each pair trees_differ finds equal, statements under a
// switch excluded. A mismatch returns MATCH_NONE before the first match, and
// MATCH_TAIL after it. At a first operand, both sides step up if either
// parent is a switch, if, return or label. Reaching both blocks' first
// statements together, or both first operands together, returns MATCH_WHOLE,
// and reaching just one MATCH_TAIL. Two null statements return MATCH_WHOLE,
// and one MATCH_NONE.
int SHC_CDECL compare_statements_backward(il_node *stmt_a,
                                          il_node *stmt_b,
                                          bblock *cblk_a,
                                          bblock *cblk_b);

// Return list's last statement, or 0 for an empty list. A goto that follows
// it takes its place, and failing that a label that encloses it.
il_node *SHC_CDECL last_statement_of_list(const node_list *list);

// Return 1 if node's parent is a switch, if, return or label, else 0. node
// must have a parent.
int SHC_CDECL parent_is_control_statement(il_node *node);

// Record the common tail that starts at tail_s1 in tail_b1 and tail_s2 in
// tail_b2. For a return's value, the return itself is recorded. With
// link_flag set, also put the lower-numbered block on the other's merge_next
// chain. Outside find_identical_predecessor_blocks, a block with more than
// one successor is refused. A failed allocation frees the merge tables and
// abandons the function's optimization. When it is the second record's, the
// first is in no table and stays counted in the pool.
void SHC_CDECL record_common_tail(il_node *tail_s1,
                                  il_node *tail_s2,
                                  bblock *tail_b1,
                                  bblock *tail_b2, char link_flag);

// Record id_b1 and id_b2 as a pair to merge whole, under pair_id
// g_merge_pair_count. Running out of memory frees the merge tables and
// abandons the function's optimization.
void SHC_CDECL record_identical_blocks(const bblock *id_b1,
                                       const bblock *id_b2);

// Return the records of the three merge tables to the pool, empty each
// bucket, and clear g_merge_whole_blocks. A second call frees nothing.
void SHC_CDECL free_merge_tables(void);

// free_merge_tables, then abort_function_optimization, which does not
// return.
void SHC_CDECL free_merge_tables_and_abort(void);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(succ_group) == 0x10 &&
                      SHC_OFFSETOF(succ_group, succ_num) == 0x0c &&
                      sizeof(ident_block_rec) == 0x14 &&
                      SHC_OFFSETOF(ident_block_rec, pair_id) == 0x10 &&
                      sizeof(common_tail_rec) == 0x18 &&
                      SHC_OFFSETOF(common_tail_rec, merge_id) == 0x10 &&
                      SHC_OFFSETOF(common_tail_rec, role) == 0x16,
                  shcmdl_tailmerge_layout);
#endif

#endif // SHCMDL_TAILMERGE_H
