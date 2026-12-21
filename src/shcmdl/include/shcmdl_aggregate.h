// The functions of r03/aggregate.c and the field table they share. From R01
// on they keep a local structure's float fields in temporaries. From R04 on
// optimize_function runs them only for a request with structreg set.
#ifndef SHCMDL_AGGREGATE_H
#define SHCMDL_AGGREGATE_H

#include "shcmdl_dag.h"

#if SHC_RELEASE >= 5101

// The field table's buckets, which a field picks by its structure's symbol.
#define FIELD_BUCKETS 16
// A float field's size in bytes, and so the stride of a split copy.
#define FLOAT_BYTES 4
// TY_VOLATILE shifted left this far is IL_HAS_VOLATILE.
#define IL_VOLATILE_SHIFT 5

// A float field that split_aggregate_fields may move into a temporary.
typedef struct field_entry field_entry;
struct field_entry {
    // The next entry in its bucket.
    field_entry *next;
    // The field's first IL_QUALIFY access, whose field_next chains the
    // others, and then its temporary.
    il_node *node;
    // The temporary's symbol, and 0 until the field has one.
    short symx;
};

// The field table, emptied by free_aggregate_fields.
extern field_entry *g_aggregate_fields[FIELD_BUCKETS];
// 1 while collect_field_accesses or expand_aggregate_copy walks the operands
// of an IL_AMPER.
extern int g_in_address_expression;
// 0 until optimize_function is past split_aggregate_fields. Only then does
// common_expression_to_temp share an IL_QUALIFY.
extern int g_aggregate_pass_done;

// In every block but the first on g_f_chain, put a structure's address in
// place of each use of a pointer to it. The pointer must be assigned the
// address of a structure that keeps SPLIT_FIELDS, and every use of it must
// dereference it. In those blocks a structure loses SPLIT_FIELDS and
// SPLIT_COPY when it is itself an argument. It loses both too after p = &s if
// some use of p doesn't dereference it. No other use of its address changes
// either bit here.
void SHC_CDECL propagate_aggregate_addresses(void);

// Propagate the addresses in block's statements. The DAG chains and def-use
// tables are built for the walk, and only the def-use tables are freed after
// it. So the chains' cmnexp and refchn links stay in the tree. Set
// g_tree_changed, whatever the walk found.
void SHC_CDECL propagate_block_addresses(bblock *block);

// Walk node's tree in postorder for propagate_aggregate_addresses, and return
// node. At p = &s, with p a pointer identifier and s a structure that keeps
// SPLIT_FIELDS, each use of p becomes &s if every use dereferences it.
// Otherwise s loses SPLIT_FIELDS and SPLIT_COPY, as does a structure passed
// as an argument.
il_node *SHC_CDECL propagate_address_tree(il_node *node);

// Return 1 if some use of node's value is not the operand of an IL_ASTER,
// and 0 otherwise. node is p = &s or a use of p. Its uses are the references
// on its refchn chain, from node itself if it is an IL_ID. The uses its
// definition reaches count too, with their own chains.
int SHC_CDECL has_non_dereference_use(il_node *node);

// Put a new &aggregate in place of each use that has_non_dereference_use
// finds from node, and free the use. aggregate is copied for each.
void SHC_CDECL substitute_aggregate_address(il_node *aggregate,
                                            il_node *node);

// Move into temporaries the float fields of each structure that keeps
// SPLIT_FIELDS. collect_block_fields first splits each block's structure
// copies and records its field accesses. Then replace_block_fields puts a
// temporary in place of each access to a field accessed more than once. Last
// the field table is emptied.
void SHC_CDECL split_aggregate_fields(void);

// Split the structure copies in block's statements, and record their float
// field accesses. g_memory_clobbered and g_in_address_expression start at 0
// for the block.
void SHC_CDECL collect_block_fields(bblock *block);

// Walk node's tree in postorder, splitting structure copies, and return node
// or the chain that replaced it. A split copy becomes one float copy for each
// FLOAT_BYTES of the structure, joined by IL_COMMA. Either side's SPLIT_COPY
// allows the split. A copy stays whole if its value is used or its source is
// a conditional. It stays whole too if either side has a side effect or is
// volatile. So does a copy reached while g_memory_clobbered or
// g_in_address_expression is set. Each of these also clears SPLIT_FIELDS and
// SPLIT_COPY on each side that is a structure identifier. IL_HAS_SIDE_EFFECT
// and IL_HAS_VOLATILE are recomputed on the way up, and IL_VALUE_USED on the
// way down, so node must have a parent.
//
// Four quirks of the original stand:
// 1. size comes only from a side that is a structure identifier, so the
//    originals leave it unset for a copy such as *p = *q. The native build
//    starts it at 0.
// 2. Each field's copy of lhs is made with COPY_SIBLING_LIST, which copies
//    rhs too. That copy of rhs is left in the node pool, unlinked.
// 3. The end of any IL_CALL clears g_memory_clobbered, and the end of any
//    IL_AMPER g_in_address_expression, a nested one's included.
// 4. After replace_operand frees node, the side effect and volatile bits of
//    the result's own operator go into the freed node's flag, not the
//    result's.
il_node *SHC_CDECL expand_aggregate_copy(il_node *node);

// Walk node's tree in postorder. A structure identifier loses SPLIT_FIELDS
// as an operand of an assignment, an argument or a conditional, and inside
// an address expression. A float field access, an IL_QUALIFY of TY_FLOAT on
// a structure that keeps the bit, is recorded. The first access of a field
// gets an entry through add_aggregate_field, and each later one joins the
// field_next chain behind it.
void SHC_CDECL collect_field_accesses(il_node *node);

// Return the entry for the field node accesses, by its structure's symbol
// and its offset in val2, or null.
field_entry *SHC_CDECL find_aggregate_field(il_node *node);

// Make node the first recorded access of its field, in a new entry from
// pool_alloc. A failed allocation abandons the function through
// abort_aggregate_split.
void SHC_CDECL add_aggregate_field(il_node *node);

// Replace the recorded field accesses in block's statements.
void SHC_CDECL replace_block_fields(bblock *block);

// Walk node's tree in postorder. A field's temporary replaces each access on
// its chain, and replace_operand frees the access. That needs two accesses or
// more, and a structure that still keeps SPLIT_FIELDS. A statement in block
// or a later one whose whole tree is an access takes the temporary as its
// tree. Return node, or the temporary that replaced it.
il_node *SHC_CDECL replace_field_accesses(il_node *node,
                                          bblock *block);

// Return a new temporary for entry's field, marked IL_AGGREGATE_TEMP. The
// first call for a field makes the temporary, of node's type, and keeps it in
// entry. Later calls return a copy of it, whatever node's type.
il_node *SHC_CDECL aggregate_field_temp(il_node *node,
                                        field_entry *entry);

// Return every entry of the field table to the pool and empty its buckets.
void SHC_CDECL free_aggregate_fields(void);

// Free the field table and abandon the function's optimization through
// abort_function_optimization, which does not return.
void SHC_CDECL abort_aggregate_split(void);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(field_entry) == 0x0c &&
                      SHC_OFFSETOF(field_entry, node) == 0x04 &&
                      SHC_OFFSETOF(field_entry, symx) == 0x08 &&
                      SHC_OFFSETOF(il_node, field_next) == 0x48 &&
                      SHC_OFFSETOF(symbol_rec, extra_flags) == 0x39,
                  shcmdl_aggregate_layout);
#endif

#endif // SHC_RELEASE >= 5101

#endif // SHCMDL_AGGREGATE_H
