// The IL tree's node allocation and editing, most of it in
// cfg/il_tree_ops.c, and the leaf table. Each run of prototypes names the
// source that defines it. A tree edit that runs out of nodes abandons the
// function's optimization, and one that ends the run with a message calls
// fatal_error with it.
#ifndef SHCMDL_TREE_H
#define SHCMDL_TREE_H

#include "shcmdl_il.h"

// The modes of copy_tree: a node and its operands' subtrees, the node alone,
// or the subtree and every sibling after it with theirs.
#define COPY_SUBTREE 0
#define COPY_NODE 1
#define COPY_SIBLING_LIST 2

// The symbol new_temp_id gave last, counting down from 0 in each function.
extern short g_temp_symx;
// The current function's leaves, numbered from 1 in g_leaf_table.
extern short g_leaf_count;
extern leaf_rec g_leaf_table[SHCMDL_LEAF_TABLE_SIZE];

// il_tree_ops.c

// Take a node from g_node_free_list, zero it and set its nodes count to 1. An
// empty list abandons the function's optimization.
il_node *SHC_CDECL alloc_node(void);

// Take a node as alloc_node does, or return null when the list is empty.
il_node *SHC_CDECL alloc_node_or_null(void);

// Take a node as alloc_node does from the inline bodies' list,
// g_inline_node_free_list, or return null when it is empty.
il_node *SHC_CDECL alloc_inline_node(void);

// Push node alone onto g_node_free_list, leaving its operands as they are.
void SHC_CDECL free_node(il_node *node);

// Free node, its operands' subtrees and every sibling after it on next. To
// free one operand, clear its next first.
void SHC_CDECL free_tree(il_node *node);

// Return a new node of operator op and type over up to three operands, which
// it links under the node. The node has IL_HAS_SIDE_EFFECT for an op of
// IL_CALL to IL_POD or IL_A_ADD to IL_ASSIGN, and IL_HAS_VOLATILE for a
// volatile type. It also takes its operands' IL_HAS_SIDE_EFFECT,
// IL_HAS_VOLATILE and IL_HAS_CALL, and adds their nodes counts to its own in
// 8 bits.
il_node *SHC_CDECL make_node(int op, int type, il_node *op1,
                             il_node *op2, il_node *op3);

// Return a new node of operator op and type, without operands.
il_node *SHC_CDECL new_node(int op, int type);

// Return a new IL_CONST of type with the value val. A floating type converts
// val to its IEEE form, and an array type becomes TY_ULONG. Any other type
// narrows val by its size and unsigned bits as an integer type would. So a
// TY_POINTER keeps only val's low byte, sign-extended.
il_node *SHC_CDECL new_const_node(int type, int val);

// Return a new temporary IL_ID of type, with the next symbol of g_temp_symx
// and a new leaf.
il_node *SHC_CDECL new_temp_id(int type);

// driver/driver_main.c: add a leaf for symbol symno, 0 or less for a
// temporary, to g_leaf_table, and return its number. The leaf starts with no
// flags, definitions, uses or chain. A leaf past SHCMDL_LEAF_LIMIT abandons
// the function's optimization.
short SHC_CDECL new_leaf(short symno);

// il_tree_ops.c

// Return a copy of node in mode, one of the COPY_ modes. Each node copied has
// refchn, duptr, invno and ivno cleared. The top node keeps node's parent.
il_node *SHC_CDECL copy_tree(int mode, il_node *node);

// Put new_nd in old_nd's place among the operands of old_nd's parent, which
// must exist. Nothing changes when the two are the same node. old_nd keeps its
// operands, and its parent and next become null. The parent takes new_nd's
// IL_HAS_SIDE_EFFECT and IL_HAS_VOLATILE, but not its IL_HAS_CALL. new_nd
// takes old_nd's IL_VALUE_USED. A null node ends the run with
// SHCMDL_MSG_BAD_REPLACE_NODE.
void SHC_CDECL replace_node(il_node *old_nd, il_node *new_nd);

// Replace old_node with new_node as replace_node does, then free old_node's
// subtree. The two must not be the same node. A null node ends the run with
// SHCMDL_MSG_BAD_REPLACE_FREE.
void SHC_CDECL replace_and_free_node(il_node *old_node,
                                     il_node *new_node);

// Put new_op in place of parent's operand index, counted from 1, free the
// operand's subtree and return 0. A null node ends the run with
// SHCMDL_MSG_BAD_REPLACE_OPERAND, and an index parent lacks with
// SHCMDL_MSG_REPLACE_POS_RANGE.
int SHC_CDECL replace_operand(il_node *parent, il_node *new_op,
                              int index);

// Insert new_sib just before node among the operands of node's parent. The
// parent takes new_sib's side effect, volatile and call bits, and new_sib's
// IL_VALUE_USED is set again for its place. A null node ends the run with
// SHCMDL_MSG_BAD_INSERT_BEFORE.
void SHC_CDECL insert_before(il_node *node, il_node *new_sib);

// Link node just after pos among the operands of pos's parent, and change no
// flag. A null node ends the run with SHCMDL_MSG_BAD_INSERT_AFTER.
void SHC_CDECL insert_after(il_node *pos, il_node *node);

// Splice the sibling chain from child into parent's operands at position pos,
// counted from 1. A null node or a pos below 1 ends the run with
// SHCMDL_MSG_BAD_INSERT_ARGS. A pos past the last operand ends it with
// SHCMDL_MSG_INSERT_POS_RANGE.
void SHC_CDECL insert_operands(il_node *parent, il_node *child,
                               int pos);

// Insert new_parent, which has no operands, between node and node's parent,
// with node as its one operand. new_parent takes node's IL_VALUE_USED and
// IL_HAS_CALL, and the parent takes new_parent's side effect and volatile
// bits. node's IL_VALUE_USED is set again for its place. A null node ends the
// run with SHCMDL_MSG_BAD_INSERT_PARENT.
void SHC_CDECL insert_parent(il_node *node, il_node *new_parent);

// Unlink parent's operand pos, counted from 1, and free that node alone. Its
// operands are left to the caller. A null parent or one without operands ends
// the run with SHCMDL_MSG_BAD_DELETE_OPERAND, and a pos parent lacks with
// SHCMDL_MSG_DELETE_POS_RANGE.
void SHC_CDECL delete_operand(il_node *parent, int pos);

// Swap node's two operands and return 0. A node without exactly two operands
// stays as it is, and the result is -1.
int SHC_CDECL swap_operands(il_node *node);

// Return node's place among its parent's operands, counted from 1, or -1 if
// the parent doesn't list it. A null node or parent ends the run with
// SHCMDL_MSG_BAD_OPERAND_PARENT.
int SHC_CDECL operand_index(il_node *node);

// Return node's operand n, counted from 1. n must lie from 1 to node's
// operand count.
il_node *SHC_CDECL nth_operand(int n, il_node *node);

// Return node's last operand. A null node or one without operands ends the
// run with SHCMDL_MSG_BAD_LAST_OPERAND.
il_node *SHC_CDECL last_operand(il_node *node);

// opt/value_used.c

// Set or clear IL_VALUE_USED on node by its place in its parent, which must
// exist and be marked first. A block or label ignores its statements' values.
// An if or switch reads operand 1, a for operand 4, and a while or do every
// operand but the first. A comma passes its own mark to every operand but the
// first. Every operand of &&, || and ?: is used. So is every operand of
// IL_CALL to IL_POD, of IL_A_ADD to IL_ASSIGN, of an operator below IL_CAST
// and of a volatile parent. Any other operand takes its parent's mark.
void SHC_CDECL set_value_used_flag(il_node *node);

// Drop the parts of node whose values go unread and that have no side effect
// and nothing volatile, and return what is left. On pass 0 a statement that
// is dropped whole reports SHCMDL_MSG_NO_EFFECT.
il_node *SHC_CDECL discard_unused_values(il_node *node);

// cse/local_cse.c: return 1 when subtrees a and b differ in operator,
// bit field, type, symbol, constant words or an operand at a place both have,
// and 0 otherwise. Operands past the shorter list go uncompared.
int SHC_CDECL trees_differ(il_node *a, il_node *b);

// driver/driver_main.c

// Return the ARITH_ class of an IL type. An unsigned integer or a pointer is
// ARITH_UINT, and a signed integer ARITH_INT. A floating type's size picks
// ARITH_FLOAT, ARITH_DOUBLE or ARITH_LDOUBLE. For any other type the original
// returns an uninitialized int, and the native build ARITH_INT.
int SHC_CDECL type_arith_class(unsigned char type);

// Return 1 << shift for a shift from 0 to 31, and 0 for any other.
int SHC_CDECL shift_to_power_of_two(int shift);

// Return n, from 1 to 32, when val is 1 << (n - 1), and 0 when val has no bit
// or more than one set. With reject_sign_bit nonzero, a val of 1 << 31 returns
// 0 too.
int SHC_CDECL power_of_two_index(int val, int reject_sign_bit);

#endif // SHCMDL_TREE_H
