// The block DAG. Within a block, the constants, reads and operators that
// compute one value form a chain. Each member's cmnexp points to the chain's
// head, its first occurrence. The members after the head run newest first from
// head->refchn and share the value's number in pp. A store to a leaf heads a
// new chain for the leaf's later reads. A node outside every chain has pp 0.
//
// Built with def-use records, the DAG also numbers each block's definitions
// and uses, up to MAX_DEFINITIONS and MAX_USES across the function.
#ifndef SHCMDL_DAG_H
#define SHCMDL_DAG_H

#include "shcmdl_dataflow.h"

// The block build_block_dag_chain is building, and whether it makes def-use
// records.
extern bblock *g_dag_block;
extern char g_make_du;
// The last value number given in the block.
extern short g_value_number;
// build_block_dag_chain zeroes both. Nothing reads them.
extern int g_dag_reserved_0;
extern int g_dag_reserved_1;
// The heads of the block's constant and operator chains, which
// build_block_dag_chain empties at the block's end.
extern node_cell *g_const_hash[CONST_HASH_BUCKETS];
extern node_list *g_expr_hash[EXPR_HASH_BUCKETS];
// The memory references that head chains. A store through memory or a call
// empties the list.
extern node_list *g_memory_refs;
// Nonzero while build_dag is inside a builtin call's arguments.
extern char g_in_builtin_call;
// How many conditional operators' later operands build_dag is inside.
extern char g_cse_cond_depth;
// Nonzero once a pass changes the tree, so that the next eliminate_dead_stores
// rebuilds the def-use records first.
extern int g_tree_changed;

// Build every block's DAG in reverse postorder, the entry's included, with
// def-use records if make_du is nonzero. Definitions and uses count from 0
// across the function.
void SHC_CDECL build_dag_chains(int make_du);

// Build block's DAG, with def-use records if make_du is nonzero. The newest
// read in each leaf's last chain gets IL_LAST_LOCAL_USE. Where that chain's
// head is a store and make_du is set, record_definition numbers it, since it
// reaches the block's exit. block->startpp takes the block's first definition
// number, and block->endpp the one past its last. g_defined_leaves, the hash
// tables and g_memory_refs are empty on return, and each listed leaf's lastnd
// is clear. Under SHCMDL_DEBUG_DAG_TRACE the DAG is printed.
void SHC_CDECL build_block_dag_chain(bblock *block, int make_du);

// Put node's subtree into the block's DAG, operands first. A conditional
// operator goes to dag_conditional. A constant among a builtin call's
// arguments stays out. So, in R10 and from R03 on, does a const array that is
// _builtin_strcpy's source. A call ends the chains of the leaves memory can
// change, and empties g_memory_refs.
void SHC_CDECL build_dag(il_node *node);

// Place a conditional operator's subtree. Its first operand always runs. The
// others go in with g_cse_cond_depth raised, where a new constant, operator or
// untracked read heads no chain. node itself stays out.
void SHC_CDECL dag_conditional(il_node *node);

// Join constant node to an equal constant's chain from g_const_hash. Failing
// that, node heads a new chain and enters g_const_hash, or stays out within a
// conditional's later operands.
void SHC_CDECL dag_constant(il_node *node);

// Join read node to its leaf's current chain, g_leaf_table[nleaf].lastnd, or
// start one. A read under &, a volatile read and a read of an LF_CNDASS leaf
// stay out. A store's target is left to dag_assignment. A tracked read that
// starts a chain, or is the first read after a store, gets a def-use record of
// its own, and any other read gets none. With g_make_du set, each read that
// joins or starts a chain also goes to record_block_use. node's last-use flags
// clear in every case.
void SHC_CDECL dag_variable(il_node *node);

// Join operator node to the chain find_equal_operator finds. Failing that,
// node heads a new chain and enters g_expr_hash, or stays out within a
// conditional's later operands. An operator with an operand of pp 0 stays out
// too.
void SHC_CDECL dag_operator(il_node *node);

// Make store node, whose target is leaf x, the head of x's new chain. For a
// plain assignment, the newest read in x's previous chain gets the last-use
// flags, and x itself stays out of the DAG. For op=, ++ and --, x is a read:
// it joins x's previous chain or starts one, and gets the last-use flags. A
// postfix update, or a store of another type than x's, keeps pp 0, so x's
// next read takes a new value number. A store to a scalar x that is neither
// LF_STATIC nor LF_IMPVOL gets a def-use record, and IL_REDEFINITION where a
// store heads x's previous chain. A store to any other leaf empties
// g_memory_refs. A store through memory ends the chains of the leaves memory
// can change, and empties g_memory_refs. A store to a volatile or LF_CNDASS
// leaf stays out of the DAG.
void SHC_CDECL dag_assignment(il_node *node);

// Link node, a memory reference, into the chain of an equal earlier reference
// on g_memory_refs. Failing that, start a chain and push node on
// g_memory_refs. A reference under &, a volatile one, one with an unnumbered
// operand and one with no equal under a conditional operand get no chain. A
// reference its parent stores to is left as it was.
void SHC_CDECL dag_indirection(il_node *node);

// Put node right after head in head's chain, so that head->refchn is always
// the newest member. node takes head's value number. Under a head with pp 0,
// the first member takes a new number, which the later ones share. Each
// member adds 1 to head's refcnt unless head is a structure.
void SHC_CDECL link_common_chain(il_node *head, il_node *node);

// Make node the head of a chain of its own, with refcnt 1 and a new value
// number.
void SHC_CDECL start_common_chain(il_node *node);

// Return the newest constant in g_const_hash that constants_equal finds equal
// to node, or 0.
il_node *SHC_CDECL find_equal_constant(il_node *node);

// Push node on its g_const_hash bucket. Running out of memory abandons the
// function's optimization through free_def_tables_and_abort.
void SHC_CDECL add_constant_to_hash(il_node *node);

// Push node's leaf on g_defined_leaves. Running out of memory abandons the
// function's optimization through free_def_tables_and_abort.
void SHC_CDECL record_defined_leaf(il_node *node);

// Push node on the g_expr_hash bucket that find_equal_operator searches for
// its op and operands' value numbers. Running out of memory abandons the
// function's optimization through free_def_tables_and_abort.
void SHC_CDECL add_operator_to_hash(il_node *node);

// Take node out of the DAG: no chain, no members and no value number.
void SHC_CDECL clear_common_links(il_node *node);

// Take node's subtree out of its chains, operands first. Where node heads a
// chain, its oldest member becomes the head, and takes node's def-use record.
// A member is unlinked from its head's chain. node's own cmnexp stays.
void SHC_CDECL unlink_from_common_expression_chains(il_node *node);

// Push node on g_memory_refs. Running out of memory abandons the function's
// optimization through free_def_tables_and_abort.
void SHC_CDECL add_memory_reference(il_node *node);

// End the chains of the leaves that memory can change: each leaf on
// g_defined_leaves whose symbol is LF_STATIC, LF_IMPVOL or a structure, and
// is no array or function. The newest read in each such chain gets the
// last-use flags. The leaf's lastnd clears and the leaf leaves
// g_defined_leaves.
void SHC_CDECL invalidate_memory_leaf_values(void);

// Return 1 if constants a and b have equal value words and types that
// SAME_VALUE_TYPE accepts, else 0.
int SHC_CDECL constants_equal(il_node *a, il_node *b);

// Return the newest operator in g_expr_hash with node's op, a type that
// SAME_VALUE_TYPE accepts, and its operands' value numbers, in either order
// where the op commutes. Return 0 where none is, and without a search where
// an operand heads its own chain.
il_node *SHC_CDECL find_equal_operator(il_node *node);

// Empty g_memory_refs. The list owns its cells, not the nodes.
void SHC_CDECL free_memory_refs(void);

// Give store node the next definition number, g_def_count, whose bit goes
// into the block's gen set and its leaf's definitions. Only a store to a
// scalar leaf that is neither volatile, LF_STATIC, LF_CNDASS nor LF_IMPVOL
// gets one, and node->nleaf then becomes the leaf's. Running out of numbers
// or memory abandons the function's optimization through
// free_def_tables_and_abort.
void SHC_CDECL record_definition(il_node *node);

// Free g_defined_leaves, both hash tables and g_memory_refs, clearing each
// listed leaf's lastnd. Then abandon the function's optimization through
// abort_function_optimization, which does not return.
void SHC_CDECL free_def_tables_and_abort(void);

// Print a line of DAG fields for each node of node's subtree, node first.
void SHC_CDECL dump_dag_chain_node(il_node *node);

// With g_make_du set, give node a def-use record of its own for g_dag_block,
// on g_du_tables, which free_du_tables releases. Without it node is left as
// it was. Running out of memory abandons the function's optimization through
// free_def_tables_and_abort.
void SHC_CDECL new_web(il_node *node);

// Number read node as a use if it can see its leaf's value at block entry: it
// is tracked, and no store in the block heads its chain. Its number,
// g_use_count, gets a bit in the block's use set and in its leaf's uses. A
// use past MAX_USES, or no memory for the leaf's set, abandons the function's
// optimization through free_def_tables_and_abort.
void SHC_CDECL record_block_use(il_node *node);

// Return the operand that integer store node steps, or 0. For ++, --, += and
// -= that is the first operand. For an assignment it is x in x = x + e,
// x = e + x or x = x - e, matched by nleaf.
il_node *SHC_CDECL get_increment_target(il_node *node);

// Remove the dead stores of every block after the entry. With g_tree_changed
// 1 on entry, build_dag_chains and compute_dataflow first rebuild the def-use
// records. With 0, the current ones serve. On return g_tree_changed is 1 if a
// store went, and the def-use tables are then freed.
void SHC_CDECL eliminate_dead_stores(void);

// Remove the dead stores in node's subtree, operands first, and return what
// then stands in node's place. Each node's IL_VALUE_USED is set from its
// parent before its operands are visited.
il_node *SHC_CDECL eliminate_dead_stores_in_tree(il_node *node);

// If node is a dead store, replace it with the value it computes, and return
// what then stands in its place. The stores are assignments, compound
// assignments, ++ and --. A dead store has a def-use record and no later read
// in its block. Each use its value reaches lies inside node, with no store,
// ++, --, call or field access between them, and with no node between them
// that is the first operand of &&, || or ?:. A store with such uses must also
// have IL_VALUE_USED clear. A dead store sets g_tree_changed. Any other node
// comes back as it was.
il_node *SHC_CDECL eliminate_dead_store(il_node *node);

// Clear ATTR_SKIP_BODY on each function the statements of every block name,
// reachable or not, and from R03 on set SYM_ADDRESS_TAKEN on each symbol
// whose address they take.
void SHC_CDECL mark_referenced_functions(void);

// Clear ATTR_SKIP_BODY on each function named in node's subtree, and set
// g_symbol_table_modified when one clears. A SYM_INLINE_ASM function counts
// only where its name is not a call's operand, since a call expands its body
// in place.
void SHC_CDECL mark_referenced_functions_in_tree(il_node *node);
#if SHC_RELEASE >= 5103
// Set SYM_ADDRESS_TAKEN, and g_symbol_flags_modified, on each symbol in
// node's subtree that is under & or is a function named other than as a
// call's callee.
void SHC_CDECL mark_address_taken_symbols(il_node *node);
#endif

#endif // SHCMDL_DAG_H
