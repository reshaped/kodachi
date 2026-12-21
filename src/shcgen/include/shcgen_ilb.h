// ILB, the IL tree that SHCMDL writes for SHCGEN: the pool its nodes come
// from, the reader of its records, and the rules that attach each record's
// node to the tree.
#ifndef SHCGEN_ILB_H
#define SHCGEN_ILB_H

#include "shcgen_state.h"

// The node pool's free list, from head to tail. Allocation never takes the
// tail: it calls g_node_exhausted_handler instead. g_node_size is each node's
// size in bytes.
extern shcgen_node *g_node_free_head;
extern shcgen_node *g_node_free_tail;
extern int g_node_size;
extern void(SHC_CDECL *g_node_exhausted_handler)(void);

// The node that the next record's node attaches to, and its depth.
// shcgen_node.h describes g_ilb_operand_counts.
extern shcgen_node *g_ilb_cursor;
extern int g_ilb_depth;
extern int *g_ilb_operand_counts;

// A node's count in g_ilb_operand_counts once an end record has closed its
// list.
#define SHCGEN_ILB_LIST_CLOSED (-1)

// Each opcode's count of operands. FILE, BLOCK and ARG have
// SHCGEN_ILB_VARIABLE_ARITY: they take operands until an end record. A value
// that is no IL opcode has SHCGEN_ILB_INVALID_ARITY.
#define SHCGEN_ILB_VARIABLE_ARITY (-1)
#define SHCGEN_ILB_INVALID_ARITY (-2)
extern signed char g_il_op_arity[];

// The record being read.
#define SHCGEN_ILB_BUFFER_BYTES 32
extern unsigned char g_ilb_record_buffer[SHCGEN_ILB_BUFFER_BYTES];
// The parent of the node unlink_and_free_subtree is freeing.
extern shcgen_node *g_unlink_parent;

// The pool.

// Allocate count zeroed nodes of node_size bytes for the free list, and
// g_ilb_operand_counts. Return 0, or -1 for a failed allocation, a count below
// 1 or a node_size that stops short of desc. A failure frees nothing that was
// allocated before it.
short SHC_CDECL init_node_pool(short node_size, short count);

// Set g_node_exhausted_handler to handler. Return 0, or -1 for null.
short SHC_CDECL set_node_exhausted_handler(void(SHC_CDECL *handler)(void));

// Take the free list's head node, with op's low byte as its opcode and a null
// next. Its other fields stay as free_node or init_node_pool left them, 0.
// Where only g_node_free_tail is left, call g_node_exhausted_handler and return
// null. That node stays on the list until free_node appends another, so a pool
// of N nodes lends at most N - 1 at a time.
shcgen_node *SHC_CDECL alloc_node(unsigned char op);

// Give node back to the pool, at the end of the free list, with every field 0.
// The old g_node_free_tail can then be lent. node's links and desc are lost,
// and the descriptor isn't freed, so a caller reads them first.
void SHC_CDECL free_node(shcgen_node *node);

// Free node and the nodes below it. node's parent and siblings still point to
// it. Freeing a FILE root clears g_ilb_cursor, and freeing the cursor moves it
// to g_unlink_parent.
void SHC_CDECL free_node_subtree(shcgen_node *node);

// Unlink node from its parent's operands, and free it and the nodes below it.
// Its later siblings stay linked. If g_ilb_cursor was in the subtree, it moves
// to node's parent, or to null for a root. Under a parent, g_ilb_depth then
// becomes the parent's depth. g_ilb_operand_counts stays as it is.
// g_unlink_parent holds the parent while the subtree is freed, and 0 after. A
// null node does nothing.
void SHC_CDECL unlink_and_free_subtree(shcgen_node *node);

// The tree. The path is the nodes from the root down to g_ilb_cursor.

// Return 1 when node, at depth on the path, can take no more operands, and 0
// when it can. A node is full once an end record closes its list, or once it
// has the operands that g_il_op_arity gives its opcode. An opcode of
// SHCGEN_ILB_INVALID_ARITY reports SHCGEN_MSG_NO_IL_ARITY and ends the run
// with SHCGEN_EXIT_INTERNAL.
short SHC_CDECL ilb_node_operands_full(shcgen_node *node,
                                       int depth);

// Attach node, the record just read from ILB, to the tree by its opcode's
// rule below. The rule makes node the cursor and returns node. Where no node
// up to the root can take it, a BLOCK ends the run, and any other returns
// null. With g_ilb_cursor null, node becomes the root at depth 0 whatever its
// opcode, and every count goes to 0.
shcgen_node *SHC_CDECL attach_ilb_node(shcgen_node *node);

// Make node, a FILE record, the root of a new tree and the cursor, and return
// it. A set g_ilb_cursor first climbs to a FILE or to depth 0, and the subtree
// there is freed whole. A null g_ilb_cursor, as a failed attach_ilb_file_end
// leaves it, frees nothing. Every count in g_ilb_operand_counts goes to 0.
shcgen_node *SHC_CDECL begin_ilb_file(shcgen_node *node);

// Each attach_ilb_ function below climbs the path to the nearest node that
// takes node and isn't full. It makes node that node's last operand and the
// cursor, and returns node. The counts of the levels left behind go to 0.
// Where no node takes node, the function returns null, with g_ilb_depth 0 and
// g_ilb_cursor at the root. attach_ilb_block reports
// SHCGEN_MSG_BLOCK_OUTSIDE_FUNCTION instead, and ends the run with
// SHCGEN_EXIT_INTERNAL.

// A BLOCK, or a statement, goes into a FUNC or into a statement that holds
// others: a BLOCK, a label, an IF, a SWITCH or a loop. The root takes
// neither.
shcgen_node *SHC_CDECL attach_ilb_block(shcgen_node *node);
shcgen_node *SHC_CDECL attach_ilb_statement(shcgen_node *node);
// EMPTY, BREAK, CONTINUE or GOTO goes only into a statement that holds
// others.
shcgen_node *SHC_CDECL attach_ilb_nested_statement(shcgen_node *node);
// An ID or a CONST, or any other operator, goes into any node but the root.
shcgen_node *SHC_CDECL attach_ilb_leaf_operand(shcgen_node *node);
shcgen_node *SHC_CDECL attach_ilb_operator(shcgen_node *node);
// An ARG goes into a CALL, which takes the callee and one ARG list.
shcgen_node *SHC_CDECL attach_ilb_argument(shcgen_node *node);
// An E_BLOCK goes into a BLOCK, and an E_ARG into an ARG, whose list it
// closes. An E_BLOCK that closes a FUNC's body closes the FUNC's list too.
shcgen_node *SHC_CDECL attach_ilb_block_end(shcgen_node *node);
shcgen_node *SHC_CDECL attach_ilb_argument_end(shcgen_node *node);

// Attach node, a FUNC or ASM record, after the path's nearest FUNC or ASM
// below the root, and return it. With none, node's parent is the root, and
// node joins the root's operands only if the root is a FILE. Either way node
// becomes the cursor, and its parent's count rises to at most
// SHCGEN_ILB_COUNT_MAX.
shcgen_node *SHC_CDECL attach_ilb_function(shcgen_node *node);

// Attach node, an E_FILE record, to the nearest FILE on the path, the root
// included, even one whose list is closed. node goes last among the FILE's
// operands, and the FILE's list closes. Return node, or null when no FILE is on
// the path. g_ilb_cursor is then null, and g_ilb_depth -1.
shcgen_node *SHC_CDECL attach_ilb_file_end(shcgen_node *node);

// The reader. A failed read, or a short one inside a record, reports
// SHCGEN_MSG_READ_FAILED and ends the run with SHCGEN_EXIT_FATAL. An unknown
// opcode reports SHCGEN_MSG_BAD_ILB_OPCODE and ends it with
// SHCGEN_EXIT_INTERNAL.

// Read the next record from in into a pool node, attach it by attach_ilb_node
// and return it. Return SHCGEN_ILB_EOF when in ends before an opcode. Return
// null when the pool is out of nodes, having read only the opcode. Return null
// too when no node takes the new one. That node then belongs to no tree, and
// never returns to the free list.
shcgen_node *SHC_CDECL read_ilb_node(shcgen_file *in);

// Read records until the subtree at node is complete: node and each last
// operand below it can take no more operands. When node is null, read the root
// first, and that read must yield a node. Return the root, or the null or
// SHCGEN_ILB_EOF of the read that stopped the walk.
shcgen_node *SHC_CDECL read_ilb_tree(shcgen_node *node,
                                     shcgen_file *in);

// Read in's records, building no tree, up to the next FUNC, ASM or E_FILE
// opcode. Then seek back over that opcode, and return in. The end of in where
// an opcode should start reports SHCGEN_MSG_ILB_ENDS_IN_FUNCTION, and a failed
// seek SHCGEN_MSG_ILB_SEEK_FAILED. Each ends the run with
// SHCGEN_EXIT_INTERNAL.
shcgen_file *SHC_CDECL skip_ilb_function(shcgen_file *in);

// Each reader below takes the rest of node's record from in. The opcode is
// already read, and so is the type byte of every record that has one, but for
// a B_QUALIFY's and those of PRI to POD. Each record holds the fields that its
// reader names, in that order, and then the source position, into filn, line
// and listno.

// A record without a type byte or fields. Outside the MDL phase an E_BLOCK's
// adds the block's flag byte after the position, into val, as a BLOCK's
// does.
void SHC_CDECL read_ilb_untyped_node(shcgen_node *node,
                                     shcgen_file *in);

// A bit of a BLOCK's flag byte, in val. It keeps the block's BBGN and BEND
// records out of the PSD.
#define SHCGEN_BLOCK_OMITS_MARKERS 1

// A record that names a symbol: the symbol's number, into symx. Outside the
// MDL phase a BLOCK's adds its flag byte after the position, into val, and an
// ID's its logical register, into lreg. In the GEN phase the ID's FR0 flag
// follows, a byte, into val3.
void SHC_CDECL read_ilb_symbol_node(shcgen_node *node,
                                    shcgen_file *in);

// An operator's record has no other fields. A structure's or array's has its
// size in bytes, into val. In the GEN phase an operator that
// SHCGEN_ILB_HAS_FR0_FLAG names adds its FR0 flag byte after the position, into
// val3.
void SHC_CDECL read_ilb_typed_node(shcgen_node *node,
                                   shcgen_file *in);
void SHC_CDECL read_ilb_aggregate_node(shcgen_node *node,
                                       shcgen_file *in);

// A CALL's record: the parameter count, a signed byte, into call_param_count,
// and the flags, a byte, into val3. A structure's or array's has its size in
// bytes before them, into val.
void SHC_CDECL read_ilb_call_node(shcgen_node *node,
                                  shcgen_file *in);
void SHC_CDECL read_ilb_aggregate_call_node(shcgen_node *node,
                                            shcgen_file *in);

// A QUALIFY's record: the member's byte offset, into val2. A structure or
// array member's has its size in bytes before it, into val.
void SHC_CDECL read_ilb_qualify_node(shcgen_node *node,
                                     shcgen_file *in);
void SHC_CDECL read_ilb_aggregate_qualify_node(shcgen_node *node,
                                               shcgen_file *in);

// A B_QUALIFY's record: the type byte, the byte offset, into val2, and a byte
// each for the bit offset and the bit width.
void SHC_CDECL read_ilb_bit_qualify_node(shcgen_node *node,
                                         shcgen_file *in);

// A constant's record: its raw words, the first into val, the second into val2
// and the third into val3. An integer and a float have one word, a double two
// and a long double three.
void SHC_CDECL read_ilb_word_const_node(shcgen_node *node,
                                        shcgen_file *in);
void SHC_CDECL read_ilb_double_const_node(shcgen_node *node,
                                          shcgen_file *in);
void SHC_CDECL read_ilb_long_double_const_node(shcgen_node *node,
                                               shcgen_file *in);

// A pointer constant's record: a symbol number, into lreg, and a byte offset,
// into val. The number is the low 16 bits of SHCMDL's val2, without
// SHCGEN_SYMBOL_BIAS. val2 stays 0, so prepare_constant_node, which tests val2
// for a symbol, takes the constant for a plain number.
void SHC_CDECL read_ilb_pointer_const_node(shcgen_node *node,
                                           shcgen_file *in);

// A PRI's, PRD's, POI's or POD's record: the type byte and the step, into val.
// A pointer's step is its whole stride in bytes, not a count of elements.
void SHC_CDECL read_ilb_incdec_node(shcgen_node *node,
                                    shcgen_file *in);

// An ASM's record has no type byte: the body's offset, into val, and its size
// in bytes, into val2.
void SHC_CDECL read_ilb_asm_node(shcgen_node *node,
                                 shcgen_file *in);

#endif // SHCGEN_ILB_H
