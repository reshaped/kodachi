// Common subexpressions, each shared through a temporary.
// common_expression_to_temp shares one within a block, along the DAG's chains.
// The other two passes number values into classes. A class is the nodes of one
// value, linked from its head through cse_next. Each member's cse_head points
// to the head, and its pp holds the class's value number. global_cse shares a
// class from a block that dominates its members.
// common_subexpression_elimination shares one when no leaf under it is stored
// to again.
#ifndef SHCMDL_CSE_H
#define SHCMDL_CSE_H

#include "shcmdl_dag.h"

// g_leaf_def_hash's buckets, which a leaf's number selects.
#define LEAF_DEF_HASH_BUCKETS 128

// How far stmts_modify_expr scans. Every scan stops before a statement that is
// expr. Only CSE_SCAN_TO_USE also stops at a statement that contains expr,
// unless a comma, ?:, && or || lies anywhere in that statement. The other two
// scan on past it and differ only in why: CSE_SCAN_DOMINATOR_TAIL before
// control leaves the dominating block, CSE_SCAN_PAST_USE in a loop or on a
// second visit.
#define CSE_SCAN_TO_USE 1
#define CSE_SCAN_DOMINATOR_TAIL 2
#define CSE_SCAN_PAST_USE 3

// The memory_kind of a variable's class and of a memory reference's, for the
// path checks. Either nonzero kind adds the checks for calls and stores that
// can change memory, and nothing tells the two apart. An operator's kind is 1
// when numbering marked it CSE_MEMORY_DEPENDENT, and 0 otherwise.
#define CSE_MEMORY_VARIABLE 1
#define CSE_MEMORY_REFERENCE 2
// CSE_MEMORY_DEPENDENT's bit number.
#define CSE_MEMORY_DEPENDENT_SHIFT 3

// A leaf's count of stores in g_leaf_def_hash. The leaf's first numbered read
// or store starts it at 1, and each later store adds one.
// cse_single_definition_status needs every leaf under an expression to stay
// at 1.
typedef struct leaf_def_cell leaf_def_cell;
struct leaf_def_cell {
    struct leaf_def_cell *next;
    short nleaf;
    short count;
};

// The single-definition pass's tables beside g_expr_hash: each leaf's count
// of stores, and the constants it has numbered.
extern struct leaf_def_cell *g_leaf_def_hash[LEAF_DEF_HASH_BUCKETS];
extern node_cell *g_cse_const_hash[CONST_HASH_BUCKETS];
// The dominator pass's variables of static duration, newest first.
extern node_list *g_cse_variables;
// The class of uses that cse_find_common_block splits off. Its first member
// waits alone in g_cse_split_first. From the second on, the newest member
// heads the class at g_cse_split_head.
extern il_node *g_cse_split_first;
extern il_node *g_cse_split_head;
// Set by cse_replace_with_temporary for each class it shares. The dominator
// pass leaves it alone.
extern char g_cse_changed;
// Whether an IL_GOTO or IL_GLABEL has been numbered, and the depth of if, for,
// while, do and switch statements around the node being numbered. Either
// stops a read or an operator from starting a class.
extern char g_cse_has_goto_or_label;
extern char g_cse_stmt_depth;
// Set when a call or store that may write memory has been numbered in the
// block. gcse_number_block clears it.
extern int g_memory_clobbered;
// The builtins whose calls write no memory, ending in a null.
extern char *g_memory_safe_builtins[];

// If head is the DAG representative of an expression used again in blk,
// share it through a temporary, and return the temporary's assignment.
// Otherwise return head. The assignment takes head's place, and each later
// use becomes a copy of the temporary. A MULTIPLY_CAST head stays on its
// multiply, and the assignment takes the place of the earliest later use that
// is not one. Nothing is shared when that use may not run. When the
// assignment stands at a later use, optimize_expression_tree goes on from that
// use's siblings, not head's.
//
// Only these operators are shared: a unary + or -, a ~, a dereference, a
// member access, a cast, and a binary + - * / % << >> & ^ or |. Of their
// results, integers, floats, pointers and array addresses are shared, and a
// double or long double stays in place. A cast is shared only when it widens
// or converts from a floating type. From R01 on, an IL_QUALIFY is shared only
// once g_aggregate_pass_done is set. head needs a refcnt of 2 or more, which
// must also exceed its parent's unless the parent is an assignment. Each
// MULTIPLY_CAST on an eligible head's chain lowers head->refcnt, even if too
// few uses remain to share. stmt is unused. When no node is free, it abandons
// the function's optimization.
il_node *SHC_CDECL common_expression_to_temp(il_node *head,
                                             node_list *stmt,
                                             bblock *blk);

// Evaluate each class of equal expressions once, in a temporary, in a block
// that dominates its members. Number the expressions of every block after the
// entry into classes that span blocks, and clear the lastnd of each leaf on
// g_cse_variables. Then pass each of those blocks to cse_global_block, and
// free the pass's tables through cse_free_tables. g_cse_changed stays as it
// was. A failed allocation calls cse_out_of_memory.
void SHC_CDECL global_cse(void);

// Number the expressions of block's statements through gcse_number_tree.
// g_in_builtin_call and g_memory_clobbered start clear, so a possible write
// keeps memory-dependent nodes out of a class only for the rest of its block.
// cse_find_common_block checks the paths between blocks before it shares a
// class.
void SHC_CDECL gcse_number_block(bblock *block);

// Number node and the nodes under it, operands first. A constant goes to
// gcse_number_constant, a variable to gcse_number_variable, an operator to
// gcse_number_arith_expr, and a field or bit-field to gcse_number_memory_ref.
// An assignment goes to cse_note_assignment, and any other node gets no number.
// In a builtin call's arguments, a constant gets no number. A call through a
// pointer, or of a function not in g_memory_safe_builtins, sets
// g_memory_clobbered. A call of a temporary, whose symx is negative, leaves it
// alone, though stmt_clobbers_memory counts that call as a write.
void SHC_CDECL gcse_number_tree(il_node *node, bblock *blk);

// Number the first operand of node, a &&, || or ?:, then the others with
// g_cse_cond_depth raised, since they may not run. node itself gets no
// number.
void SHC_CDECL gcse_number_conditional(il_node *node,
                                       bblock *block);

// Join node to the class of an equal constant in g_const_hash. Failing that,
// start a class and enter node there, unless node is among a conditional
// operator's later operands: then it gets no number. In f(257); f(c ? 257 :
// 273); the second 257 joins the first one's class, and the 273 starts none.
void SHC_CDECL gcse_number_constant(il_node *node, bblock *block);

// Number the variable reference node. The operand of an &, a volatile
// reference and a conditionally assigned leaf get no number. A reference its
// parent stores to is left as it was. Any other reference joins the class in
// its leaf's lastnd, or with none starts one there and goes on
// g_cse_variables. A struct, array or function, or a static or implicitly
// volatile leaf, depends on memory. Such a reference joins no class while
// g_memory_clobbered is set, and starts none among a conditional operator's
// later operands.
void SHC_CDECL gcse_number_variable(il_node *node, bblock *block);

// Return 1 when node or an ancestor up to its statement's root is a &&, || or
// ?:, and 0 otherwise.
int SHC_CDECL in_conditional_operator(il_node *node);

// Return 1 when g_memory_safe_builtins holds name, and 0 otherwise.
int SHC_CDECL is_memory_safe_builtin(char *name);

// Put node after head in head's class. node takes head's value number, or the
// next member's when head has none, or a new one. node's refcnt becomes 0,
// and head's grows by one unless head is a struct.
void SHC_CDECL cse_join_class(il_node *head, il_node *node);

// Make node the head of a new class in block, with a new value number and a
// refcnt of 1.
void SHC_CDECL cse_new_class(il_node *node, bblock *block);

// Push node on g_const_hash, in the bucket of its value, where
// find_equal_constant looks. A failed allocation calls cse_out_of_memory.
void SHC_CDECL cse_hash_constant(il_node *node);

// Push node on g_cse_variables, and set its cse_block. A failed allocation
// calls cse_out_of_memory.
void SHC_CDECL cse_record_variable(il_node *node, bblock *block);

// Zero node's cse_head, cse_next, cse_block, pp and refcnt. No other node
// changes, so a class that holds node still links to it.
void SHC_CDECL cse_clear_node(il_node *node);

// Push node on g_memory_refs, and set its cse_block. A failed allocation
// calls cse_out_of_memory.
void SHC_CDECL cse_record_memory_ref(il_node *node,
                                     bblock *block);

// Push node on g_expr_hash, in the bucket of its operator and operand value
// numbers, and set its cse_block. A failed allocation calls
// cse_out_of_memory.
void SHC_CDECL cse_hash_arith_expr(il_node *node, bblock *blk);

// Number node, a memory reference, once its operand has a number, and give it
// CSE_MEMORY_DEPENDENT. An equal reference on g_memory_refs has node's
// operator, operand value number and type but for qualifiers. Unless node is
// an IL_ASTER, it also has node's val and val2, and an IL_B_QUALIFY also needs
// node's bit field. node joins the class of the first one while
// g_memory_clobbered is clear. With none, node starts a class and goes on
// g_memory_refs, unless it is among a conditional operator's later operands.
// Otherwise node gets no number, as it does under an & or when volatile. A node
// its parent stores to is left as it was.
void SHC_CDECL gcse_number_memory_ref(il_node *node, bblock *blk);

// Number node, an operator, once every operand has a number. node takes
// CSE_MEMORY_DEPENDENT when an operand depends on memory. Such an operand is
// a struct or array, a static, conditionally assigned or implicitly volatile
// leaf, or a node with the flag. node joins the class of the expression
// cse_find_arith_match finds, unless node depends on memory and
// g_memory_clobbered is set. With none, node starts a class and enters
// g_expr_hash, unless it is among a conditional operator's later operands.
// Otherwise node gets no number.
void SHC_CDECL gcse_number_arith_expr(il_node *node, bblock *blk);

// Clear the value numbers of node, an assignment, and of its target. A store
// through memory, or to a static, aggregate, volatile or implicitly volatile
// variable, sets g_memory_clobbered. A store to an ordinary local leaves the
// leaf's class in place: the path checks test its symbol against each operand
// before a match is reused. blk is unused.
void SHC_CDECL cse_note_assignment(il_node *node, bblock *blk);

// Return the first entry of g_expr_hash with node's operator, operand value
// numbers and type, or null. The types may differ in their qualifiers, and
// two integer types wider than short match when their signedness agrees. A
// commutative operator also matches with its operands swapped. An operand
// that heads its own class gives null.
il_node *SHC_CDECL cse_find_arith_match(il_node *node);

// Return 1 when node or a node under it is a temporary, an IL_ID with a
// negative symx, and 0 otherwise.
int SHC_CDECL tree_has_temp_id(il_node *node);

// Return expr when a statement of blk contains it, or null. The block's last
// statement counts only if it is not a control condition.
il_node *SHC_CDECL cse_find_using_stmt(bblock *blk,
                                       il_node *expr);

// Pass each statement of block to cse_global_tree.
void SHC_CDECL cse_global_block(bblock *block);

// Walk node's operands, then node, and pass each candidate with no temporary
// under it to cse_eliminate_node. Return what stands in node's place.
// Candidates are variables of static duration, operators and memory
// references. A constant gives its number to its parent but gets no
// temporary here. After each candidate, every block after the entry loses
// CSE_PATH_VISITED and CSE_EXPR_KILLED.
il_node *SHC_CDECL cse_global_tree(il_node *node, bblock *block);

// Share, over the whole function, each expression none of whose leaves is
// stored to after its first numbered read or store. Mark the blocks off the
// chains so that numbering passes them, number g_func_node's statements, and
// pass every node of each block after the entry to
// cse_check_common_expression. Then free g_leaf_def_hash, g_cse_const_hash
// and g_expr_hash. cse_replace_with_temporary sets g_cse_changed for each
// class it shares. A failed allocation frees the three tables and abandons
// the function's optimization.
void SHC_CDECL common_subexpression_elimination(void);

// Mark with CSE_SKIPPED every node of each block whose f_next and b_next are
// both null, a block the walks from the entry never reached. Numbering passes
// such nodes by.
void SHC_CDECL cse_mark_unchained_blocks(void);

// Set CSE_SKIPPED on node and every node under it.
void SHC_CDECL cse_mark_subtree_skipped(il_node *node);

// Number each statement under node through cse_number_expression. A nested
// IL_BLOCK's statements are numbered too, and IL_NULL is passed by.
void SHC_CDECL cse_number_statements(il_node *node);

// Number node and the nodes under it, operands first. An if, for, while, do or
// switch has only its operands numbered, with g_cse_stmt_depth raised. Under
// one, and after any IL_GOTO or IL_GLABEL, a read or an operator can join a
// class but not start one. A constant and a leaf's first store start one all
// the same. A constant in a builtin call's arguments gets no number. Neither do
// a logical !, a MULTIPLY_CAST, or a memory reference but an IL_ASTER of array
// type. A node that cse_mark_unchained_blocks marked is passed by.
void SHC_CDECL cse_number_expression(il_node *node);

// Number the first operand of node, a &&, || or ?:, then the others with
// g_cse_cond_depth raised, since they may not run. node itself gets no
// number.
void SHC_CDECL cse_number_conditional(il_node *node);

// Join node to the class of an equal constant in g_cse_const_hash. Failing
// that, start a class and enter node there, unless node is among a
// conditional operator's later operands: then it gets no number.
void SHC_CDECL cse_number_constant(il_node *node);

// Number the variable reference node. A struct, the operand of an &, and a
// volatile, static, conditionally assigned or implicitly volatile leaf get no
// number. With no class yet, a store starts the leaf's class. So does a read
// outside nested statements and conditional operands, before any goto or
// label. Any other read with no class gets no number. Once the class exists,
// a store gets no number and adds one to the leaf's count in g_leaf_def_hash.
// A later read still joins the class. The extra count keeps
// cse_check_common_expression from reusing the value.
void SHC_CDECL cse_number_identifier(il_node *node);

// Number the operator node once every operand has a number. node joins the
// class of the expression cse_find_expression finds. Failing that, it starts a
// class and enters g_expr_hash, outside nested statements and conditional
// operands and before any goto or label. Otherwise it gets no number.
void SHC_CDECL cse_number_operator(il_node *node);

// Zero node's cse_head, cse_next, refcnt and pp.
void SHC_CDECL cse_clear_value_number(il_node *node);

// Put node after head in head's class, as cse_join_class does.
void SHC_CDECL cse_join_value_class(il_node *head, il_node *node);

// Make node the head of a new class, with a new value number and a refcnt of
// 1.
void SHC_CDECL cse_new_value_number(il_node *node);

// Push node on g_cse_const_hash, in the bucket of its value, where
// cse_find_constant looks.
// A failed allocation calls cse_abort_out_of_memory.
void SHC_CDECL cse_add_constant(il_node *node);

// Push a cell for node's leaf on g_leaf_def_hash, with a count of 1. A failed
// allocation calls cse_abort_out_of_memory.
void SHC_CDECL cse_record_leaf_definition(il_node *node);

// Add one to the count of node's leaf in g_leaf_def_hash. A leaf with no cell
// changes nothing.
void SHC_CDECL cse_count_leaf_redefinition(il_node *node);

// Enter node in g_expr_hash, in the bucket of its operator and operand value
// numbers, where cse_find_expression looks. A failed allocation calls
// cse_abort_out_of_memory.
void SHC_CDECL cse_add_expression(il_node *node);

// Return the first entry of g_expr_hash that matches node, or null, as
// cse_find_arith_match does.
il_node *SHC_CDECL cse_find_expression(il_node *node);

// Return the first entry of g_cse_const_hash that constants_equal finds equal
// to node, or null.
il_node *SHC_CDECL cse_find_constant(il_node *node);

// Pass each block after the entry, in reverse postorder, to
// cse_replace_in_block.
void SHC_CDECL cse_replace_in_blocks(void);

// Replace each statement of block with
// what cse_replace_in_tree makes of it.
void SHC_CDECL cse_replace_in_block(bblock *block);

// Replace node's operands, then node, with what cse_check_common_expression
// returns. Return node's replacement.
il_node *SHC_CDECL cse_replace_in_tree(il_node *node,
                                       node_list *stmt,
                                       bblock *block);

// Return 1 when every leaf under node has a count of 1, a constant counting
// as 1. Otherwise return the first count that is not 1. A leaf with no cell
// gives 0, as does a node with no operands.
short SHC_CDECL cse_single_definition_status(il_node *node);

// Return node, or what cse_replace_with_temporary makes of it. The
// replacement needs node in g_expr_hash and no leaf under node stored to
// again. Otherwise, when g_expr_hash holds node, the cse_next links from node
// to its class's end are cleared.
il_node *SHC_CDECL cse_check_common_expression(il_node *node,
                                               node_list *stmt,
                                               bblock *blk);

// Evaluate node's class once, in a new temporary, and set g_cse_changed.
// Return the temporary's assignment, which takes node's place. Each later
// member becomes a copy of the temporary, and a statement that was one is
// updated in blk or a block after it on g_f_chain. Return node, unchanged,
// unless node heads its class with a refcnt of 2 or more. That refcnt must
// also exceed the parent's, or the parent must be an assignment. node's type
// must be an integer, float, pointer or array type. A cast must also widen,
// or convert from float. origin is unused. When no node is free, it abandons
// the function's optimization.
il_node *SHC_CDECL cse_replace_with_temporary(il_node *node,
                                              node_list *origin,
                                              bblock *blk);

// Return the nearest block after the entry that dominates both a and b, or
// null when only the entry does. That block's domlst is exactly the
// intersection of a's and b's.
bblock *SHC_CDECL find_common_dominator(bblock *a, bblock *b);

// Return a block that dominates head and the members left in its class, or
// null. A loop's header gives way to its preheader. A member reached through
// a changed operand is split off into a class of its own, which
// cse_reinsert_class enters again. A change on the way to head itself takes
// head out of the class instead, cse_reinsert_class enters the rest again, and
// the result is null. Null also comes when only the entry dominates them, or
// when fewer than 2 members remain. memory_kind goes to the path checks.
bblock *SHC_CDECL cse_find_common_block(il_node *head,
                                        int memory_kind);

// Search cur and its predecessors up to but excluding dom, and return 1 if an
// operand of expr may change on any such path. A store after a use can reach
// the next iteration, so the scan goes past the use if cur's loop starts at
// or after dom. A clean first scan sets CSE_PATH_VISITED, and a failed one
// CSE_EXPR_KILLED. A second visit scans past the use too, without following
// the predecessors again, and only a visited block consults CSE_EXPR_KILLED.
// The caller clears both bits.
int SHC_CDECL cse_paths_kill_expr(bblock *dom, bblock *cur,
                                  il_node *expr, int memory_kind);

// Return 1 if a statement from stmts on may change an operand of expr, as far
// as mode scans. Every mode checks stores to the operands' symbols. A nonzero
// memory_kind also checks calls and stores that can change memory. In a
// CSE_COMMA statement only the branch's test after the comma is checked.
int SHC_CDECL stmts_modify_expr(node_list *stmts, il_node *expr,
                                int memory_kind, int mode);

// Return 1 if stmt may change an operand of expr. A nonzero memory_kind adds
// stmt_clobbers_memory's check at stmt's root. At most two operands of each
// node of expr are followed. At each IL_ID the whole of stmt is searched for a
// store to that symbol, nested assignments included. Only this symbol test
// exempts a CSE_TEMP target. The originals search stmt's operands only from
// an IL_ID. So for an expression with no IL_ID leaf, such as a field at a
// constant address, a call nested in x = f() goes unseen.
int SHC_CDECL stmt_modifies_operands(il_node *stmt, il_node *expr,
                                     int memory_kind);

// Return 1 if stmt's root may write memory, and 0 otherwise. Every call counts
// but a direct call of a name in g_memory_safe_builtins. A store counts only
// with memory_kind nonzero: one through memory, or to a struct, array, static
// or implicitly volatile variable. A store to a volatile variable alone does
// not.
int SHC_CDECL stmt_clobbers_memory(il_node *stmt, int memory_kind);

// When node heads a class with other members, evaluate it once in a
// temporary, in the block cse_find_common_block chooses. Return the node that
// now stands in node's place, which may be node. A cell matched below the
// head of g_cse_variables or g_memory_refs is unlinked and freed. One at the
// head stays until cse_free_tables. block is unused.
il_node *SHC_CDECL cse_eliminate_node(il_node *node,
                                      bblock *block);

// Take head out of its class, and make the class's last member its head, with
// a refcnt one less than head's. head is left in no class, with a refcnt of 0.
// Return the new head.
il_node *SHC_CDECL cse_drop_class_head(il_node *head);

// Add node to the class of uses that cse_find_common_block splits off. The
// first member waits alone in g_cse_split_first. From the second on, the
// newest member heads the class at g_cse_split_head, and its refcnt counts the
// members.
void SHC_CDECL cse_add_to_split_class(il_node *node);

// Enter node, the head of its class, in the table where cse_eliminate_node
// looks. While the head is evaluated only conditionally, cse_drop_class_head
// gives the class a new head, and when a new head's refcnt is below 2 the
// class enters no table. A variable of static duration with no GBR base goes
// on g_cse_variables. A memory reference to other than an array goes on
// g_memory_refs. An operator, or a memory reference to an array, goes into
// g_expr_hash. Any other node enters none.
void SHC_CDECL cse_reinsert_class(il_node *node);

// Return node when node is tree or lies under tree, or null.
il_node *SHC_CDECL tree_contains_node(il_node *tree,
                                      il_node *node);

// Return 1 when tree or a node under tree is a comma, ?:, && or ||, and 0
// otherwise.
int SHC_CDECL tree_has_conditional_op(il_node *tree);

// Evaluate head's class once in a new temporary, and return what now stands
// in head's place. stmt is head when blk holds head, as cse_find_using_stmt
// finds, and null otherwise. With stmt, the assignment to the temporary takes
// head's place. With none, cse_append_temp_assign puts it at the end of blk,
// and a copy of the temporary takes head's place. Each other member becomes a
// copy of the temporary, and a statement that was one is updated in blk or a
// block after it on g_f_chain.
//
// Return head, unchanged, unless it heads its class with a refcnt of 2 or
// more. That refcnt must also exceed the parent's, or the parent must be an
// assignment. A MULTIPLY_CAST member lowers the refcnt and stays on its
// multiply, and a MULTIPLY_CAST head shares nothing. A cast is shared only
// when it widens or converts from float, and an IL_NOT never. The type must
// be an integer, float, pointer or array. From R03 on, an array's IL_ID on
// the right of an array assignment stays in place. A failed allocation
// abandons the function's optimization.
il_node *SHC_CDECL cse_replace_with_temp(il_node *stmt,
                                         il_node *head,
                                         bblock *blk);

// Assign a copy of expr to a new temporary of type at the end of blk, and
// return the assignment. The copy heads a class with expr next, so a walk of
// the class from expr never replaces the copy the temporary takes. When blk
// ends in a branch, the assignment runs before its test, in a comma marked
// CSE_COMMA, and an omitted for (;;) test becomes !0. An empty blk must
// precede a loop, and the assignment goes before the loop's statement. A
// failed allocation abandons the function's optimization.
il_node *SHC_CDECL cse_append_temp_assign(bblock *blk,
                                          il_node *expr, int type);

// Free every cell of g_leaf_def_hash, g_cse_const_hash and g_expr_hash, and
// empty their buckets. Each leaf that had a cell in g_leaf_def_hash is left
// with a null lastnd.
void SHC_CDECL cse_free_hash_tables(void);

// Free every cell of g_expr_hash, g_const_hash, g_cse_variables and
// g_memory_refs, and leave each empty. The leaf of each variable on
// g_cse_variables loses its lastnd.
void SHC_CDECL cse_free_tables(void);

// Free the single-definition pass's tables through cse_free_hash_tables, and
// abandon the function's optimization. The pass's numbering calls this when
// it can't allocate a cell. It does not return.
void SHC_CDECL cse_abort_out_of_memory(void);

// Free the dominator pass's tables through cse_free_tables, and abandon the
// function's optimization. The pass calls this when it can't allocate a cell.
// It does not return.
void SHC_CDECL cse_out_of_memory(void);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(struct leaf_def_cell) == 0x08 &&
                      SHC_OFFSETOF(struct leaf_def_cell, nleaf) == 0x04 &&
                      SHC_OFFSETOF(struct leaf_def_cell, count) == 0x06,
                  shcmdl_cse_layout);
#endif

#endif // SHCMDL_CSE_H
