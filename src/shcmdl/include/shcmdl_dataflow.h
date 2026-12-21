// Dataflow over the control flow graph: the bit sets, the dominators, reaching
// definitions and live uses, and the def-use chains built from them. The tail
// call pass and the inliner's scope edits are declared here too.
#ifndef SHCMDL_DATAFLOW_H
#define SHCMDL_DATAFLOW_H

#include "shcmdl_cfg.h"

// A site is a definition or a use, numbered from zero across the function.
// A dataflow set holds site n at bit 31 - n % 32 of word n / 32.
// g_def_nodes holds the node of each definition site, and g_def_count and
// g_use_count the sites numbered so far. g_du_tables links every def-use
// record through all_next.
extern il_node *g_def_nodes[MAX_DEFINITIONS];
extern dutbl *g_du_tables;
extern short g_def_count;
extern short g_use_count;
// Set when the inliner has edited a record that commit_updated_symbol_info
// must commit.
extern unsigned char g_inline_scopes_changed;

// bitset_and stores in dst the AND of the first words words of left and
// right, and bitset_or their OR. dst may be left or right. Only the low byte
// of words counts, and in R04 to R13 it must not pass 128. Callers pass
// REACH_DEF_WORDS or LIVE_USE_WORDS.
void SHC_CDECL bitset_and(unsigned int *dst, unsigned int *left,
                          unsigned int *right, char words);
void SHC_CDECL bitset_or(unsigned int *dst, unsigned int *left,
                         unsigned int *right, char words);

// Return 1 when the first words words of a and b differ, and 0 otherwise.
// bitsets_differ counts all of words, where bitset_and and bitset_or count
// only its low byte.
int SHC_CDECL bitsets_differ(unsigned int *a, unsigned int *b,
                             int words);

// Print title, then a row of 32 digits for each of words words, bit 31 first,
// to g_stdout_file. Site n prints as digit n % 32 of row n / 32.
void SHC_CDECL dump_bitset(unsigned int *bits, int words,
                           const char *title);

// Set the domlst of each block of g_f_chain to the blocks that dominate it:
// those that every path from the entry to it passes through, itself
// included. Block n is bit (n - 1) % 32 of domlst[(n - 1) / 32], the low bit
// first, unlike the sites of a dataflow set. The entry is the first block of
// g_f_chain. A block off g_f_chain keeps its domlst, which still counts where
// it is a predecessor.
void SHC_CDECL compute_dominators(void);

// Set site's bit in block_set and in leaf_set. When nwords is
// REACH_DEF_WORDS, site is a definition, and g_def_nodes[site] records node
// for link_ud_du_chains to find. record_definition and record_block_use
// number their sites. Only the low 16 bits of site and of nwords count.
void SHC_CDECL add_to_gen_use_sets(unsigned int *block_set, short site,
                                   il_node *node, short nwords,
                                   unsigned int *leaf_set);

// Fill out_set with every site except those of the leaves that the
// definitions [first, last) assign. The sites are definitions when nwords is
// REACH_DEF_WORDS, and uses when it is LIVE_USE_WORDS. The solvers AND the
// set flowing through a block with this mask. Callers pass a block's startpp
// and endpp. out_set must hold zeros on entry.
void SHC_CDECL build_kill_or_def_set(int first, int last,
                                     unsigned int *out_set,
                                     int nwords);

// Link the definitions and uses that build_dag_chains numbered. A block's
// definitions occupy [startpp, endpp) in g_def_nodes, and use sites have
// their own numbering. Every call replaces each block's reach_in and clears
// the five sets of block->sets before it returns. With
// DATAFLOW_WITH_LIVENESS, which only the register allocator passes, it also
// replaces live_in and live_out. DATAFLOW_REACHING_DEFS leaves those two as
// they were, even when the site numbers have changed.
void SHC_CDECL compute_dataflow(char mode);

// Solve reaching definitions over the blocks of g_f_chain. A block's reach_in
// holds the definitions that some path carries to its entry without
// assigning their leaf again. keep_defs is the complement of KILL: IN is the
// union of the predecessors' OUT, and OUT is gen | (IN & keep_defs). Removing
// an edge from suclst alone still lets definitions reach the target through
// prelst.
void SHC_CDECL solve_reaching_definitions(void);

// Solve live uses over the blocks of g_b_chain. A block's live_in holds each
// use that a path from its entry reaches before the leaf is assigned again.
// keep_uses is the complement of DEF: OUT is the union of the successors' IN,
// and IN is use | (OUT & keep_uses). Removing an edge from prelst alone still
// lets uses flow back through the source's suclst.
void SHC_CDECL solve_live_variables(void);

// Link every use in the blocks of g_f_chain to the definitions that reach it,
// through link_ud_du_chains. The records must be fresh from new_web: each
// match prepends a link at both ends, so a second walk would duplicate the
// links. The caller frees them with free_du_tables before it builds the DAG
// again.
void SHC_CDECL build_ud_du_chains(void);

// Link each use in node's tree, a statement of blk, to the definitions in
// blk's reach_in that assign its leaf. A use is an IL_ID of no array,
// function, struct or volatile type, which represents itself in the DAG and
// has a duptr. The use's record takes DU_USE and counts its links. The record
// of each definition's representative takes DU_DEFINITION and a link back. A
// failed allocation abandons the function's optimization.
void SHC_CDECL link_ud_du_chains(bblock *blk, il_node *node);

// Free every def-use record on g_du_tables with its links, and clear its
// node's duptr. Then free the definition and use sets of each leaf below
// SHCMDL_LEAF_LIMIT. new_leaf numbers leaves up to SHCMDL_LEAF_LIMIT itself,
// so the last leaf's sets are not freed. The blocks' sets stay until
// free_bblock.
void SHC_CDECL free_du_tables(void);

// Make step count the other way. A pre- or post-increment becomes the
// matching decrement, += becomes -=, and -= becomes +=. Other operators,
// decrements among them, stay as they were.
void SHC_CDECL negate_step_operator(il_node *step);

// Print each block's gen, keep_defs, reach_in and reach_out sets to
// g_stdout_file, each after its address. The keep_defs set, the complement of
// KILL, prints under the title Kill.
void SHC_CDECL dump_reaching_sets(void);

// Print each block's use, keep_uses, live_in and live_out sets to
// g_stdout_file, each after its address. The keep_uses set, the complement of
// DEF, prints under the title Def.
void SHC_CDECL dump_live_sets(void);

// Print the def-use links of each node with a duptr in the statements of
// g_f_chain's blocks.
void SHC_CDECL dump_du_chains(void);

// Print the def-use links of each node with a duptr in node's tree, operands
// before their parents.
void SHC_CDECL dump_du_chains_in_tree(il_node *node);

// Print node's def-use links to stdout as a table: a title naming node's
// operator, then a row for each link and a rule after it. Only the first row
// fills the leaf, block, name and symbol columns. node is an IL_ID use, or a
// definition whose first operand is the leaf it assigns, and must have a
// duptr. Each row ends with the linked node's address, then node's. A node
// with no links prints nothing.
void SHC_CDECL dump_du_chain(il_node *node);

// Rewrite or mark the tail calls that end the predecessors of g_exit_block. A
// tail call is a block's last statement that is itself an IL_CALL, so return
// f() ends in one and x = f() does not. The condition of a branch or loop is
// none, and the entry block keeps its calls. A function with a non-static
// leaf that has LF_IMPVOL or LF_EXPVOL, or with a leaf for a function named
// setjmp, has none. A tail call gets IL_CALL_TAIL_CANDIDATE unless the
// function has a local aggregate or ATTR_REGSAVE.
//
// A call of the function itself becomes assignments to its parameters and a
// jump to CFG_ENTRY_LABEL instead, when every parameter is an integer, a
// float or a pointer. Otherwise it is marked like any other. Such a self call
// is left alone when its arguments differ in number from the parameters, or
// when one is no integer, floating value or pointer. An argument's type is
// not compared with its parameter's.
void SHC_CDECL optimize_tail_calls(void);

// Move block's edge to g_exit_block onto the first successor of g_bn_chain,
// the entry block. block must be a predecessor of g_exit_block. Then relink
// g_f_chain and g_b_chain from the entry and recompute the dominators. A
// failed allocation abandons the function's optimization.
void SHC_CDECL redirect_block_to_function_entry(bblock *block);

// Insert an IL_GLABEL for CFG_ENTRY_LABEL before stmt and return it. alloc_node
// abandons the function's optimization when no node is free.
il_node *SHC_CDECL insert_entry_label(il_node *stmt);

// Return 0 if node is the condition that controls its parent, and 1 otherwise.
// IL_IF_TEST, IL_WHILE_TEST and IL_FOR_TEST give each statement's condition. A
// node with no parent ends the run with SHCMDL_MSG_BAD_OPERAND_PARENT.
int SHC_CDECL is_not_control_condition(il_node *node);

// Append the outermost blocks below node to info's children, in tree order. A
// block accounts for its own descendants. The first addition sets
// g_inline_scopes_changed. A failed allocation abandons the function's
// optimization.
void SHC_CDECL collect_nested_block_scopes(il_node *node,
                                           scope_info *info);

// scope_symx_arg is a scope copied from an inlined callee, which
// INLINE_BLOCK_MAP maps to the callee's scope. Give the copy the callee
// scope's members, each replaced by its INLINE_SYMBOL_MAP copy. A member with
// no copy is dropped. The list replaces the members in the copy's new_info,
// which is first copied from its info if it has none, and
// g_inline_scopes_changed is set. A callee scope with no members changes
// nothing. A scope with no INLINE_BLOCK_MAP entry ends the run with
// SHCMDL_MSG_UNKNOWN_KIND. A failed allocation abandons the function's
// optimization.
void SHC_CDECL remap_inlined_scope_members(int scope_symx_arg);

// Append member_symx to the members in scope_symx's new_info, which is first
// copied from its info if it has none, and set g_inline_scopes_changed. Only
// the low 16 bits of each symbol number count. A failed allocation abandons
// the function's optimization.
void SHC_CDECL add_member_to_scope(short scope_symx, short member_symx);

// Make block a child of its nearest enclosing IL_BLOCK, in the parent's
// new_info. The parent's new list starts as a copy of its committed children.
// The children now nested inside block leave it, and block joins it. With no
// enclosing IL_BLOCK it ends the run with SHCMDL_MSG_UNKNOWN_KIND. A failed
// allocation abandons the function's optimization.
void SHC_CDECL add_scope_to_enclosing_block(il_node *block);

// Make each symbol's new_info its info, and free the old record with its two
// arrays. When the function's optimization is abandoned, reset_inline_state
// frees the new records instead.
void SHC_CDECL commit_updated_symbol_info(void);

// Return a copy of symbol symx_arg's info, a scope_info for a scope and
// otherwise a func_info, with its own arrays. symx_arg must have an info
// record. On a failed allocation it frees the partial copy and abandons the
// function's optimization.
symbol_info *SHC_CDECL copy_symbol_info(int symx_arg);

#endif // SHCMDL_DATAFLOW_H
