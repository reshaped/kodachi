// The functions of driver and the globals they use. They start and end
// the stage, choose each function's path, run the optimizer's passes in
// order, keep the scratch pool and the IL node pool's nodes, and print the
// debug dumps. This header includes every other header of SHCMDL's passes.
#ifndef SHCMDL_DRIVER_H
#define SHCMDL_DRIVER_H

#include "shcmdl_aggregate.h"
#include "shcmdl_cse.h"
#include "shcmdl_inline.h"
#include "shcmdl_regalloc.h"
#include "shcmdl_request.h"
#include "shcmdl_tailmerge.h"

// The depths g_tree_dump_more covers, and the bytes of g_file_name_buf.
#define SHCMDL_TREE_DUMP_DEPTH 1212
#define SHCMDL_FILE_NAME_BUF_SIZE 136

// A size the scratch pool hands out, on g_pool_size_list in ascending size
// order.
typedef struct shcmdl_pool_bucket shcmdl_pool_bucket;
struct shcmdl_pool_bucket {
    // The bytes of each block.
    short size;
    short pad_02;
    // The freed blocks of this size, chained through each one's first
    // word.
    void **free_list;
    // The bucket of the next larger size.
    shcmdl_pool_bucket *next;
};

// The scratch pool's buckets, and the bytes it has handed out less those it
// has taken back. process_input_functions checks the count at the end of each
// function.
extern shcmdl_pool_bucket *g_pool_size_list;
extern int g_pool_bytes_in_use;
// The IL node pool's nodes, as alloc_pool_nodes allocated them.
extern int g_node_pool_count;
extern void *g_node_pool_ptrs[SHCMDL_NODE_POOL_MAX_BLOCKS];
// The IL_FUNC node of the function being optimized.
extern il_node *g_func_node;
// Nonzero while assign_leaf_numbers walks code that may not run: an arm of
// ?:, or the right operand of && or ||.
extern int g_leaf_cond_depth;
// The IL input's offset of the current function's IL_FUNC record.
extern int g_function_file_pos;
// 1 once abort_function_optimization has run for the current function. While
// it is set, opt_exp doesn't expand unsigned float conversions.
extern int g_function_aborted;
// abort_function_optimization's longjmp target, which process_input_functions
// sets for each function.
#if !defined(_MSC_VER) || defined(_INC_SETJMP)
extern jmp_buf g_error_jmp_buf;
#endif
// source_file_name's result.
extern char g_file_name_buf[SHCMDL_FILE_NAME_BUF_SIZE];
// g_tree_dump_more[d] is 1 while depth d of a tree dump has a sibling still to
// print.
extern short g_tree_dump_more[SHCMDL_TREE_DUMP_DEPTH];
// Nonzero adds each node's filn, line and listno fields to a tree dump.
// Nothing sets it.
extern int g_dump_line_info;

// driver_main.c

// Run the optimizer stage on the request at argv[1], and exit through
// terminate_optimizer: this never returns. Before R01 it first prints
// SHC_CMN_MDL's banner on stderr. argc goes unused.
void SHC_CDECL optimizer_main(int argc, char **argv);

// Ready the stage for process_input_functions. Install the signal handlers,
// read the request at argv[1] into g_cmn_info, open the work files and read
// the symbol table. Then give the IL node pool SHCMDL_INITIAL_NODES nodes. A
// request that lists inline bodies turns expansion on and loads them, and
// expansion goes off again if none loads. Last, copy the IL input's IL_FILE
// node to the IL output. Each failure ends the run, as its function's
// contract says.
void SHC_CDECL initialize_optimizer(char **argv);

// driver_opt.c

// Optimize each function of the IL input into the IL output, and copy each
// IL_ASM. The first other node, the file's end, is copied and ends the loop.
// The path is chosen again at each IL_FUNC, since expansion can switch off
// mid-file. With optimization and expansion off,
// process_function_expressions_only streams the function. With expansion on
// and optimization off, process_function_op0_inline takes it. With
// optimization on, the function is read whole, readied by
// prepare_function_for_optimization and optimize_function, and written by
// write_function_and_free. An abort on either of the last two paths rereads
// the function through process_function_expressions_only.
//
// g_pool_bytes_in_use starts at 0 once a whole function is read, and is
// checked only when the function finishes without an abort. A count above 0
// ends the run with SHCMDL_MSG_POOL_LEAK, and one below 0 with
// SHCMDL_MSG_POOL_OVERFREED, unless g_debug_flags has
// SHCMDL_DEBUG_SKIP_POOL_CHECK.
void SHC_CDECL process_input_functions(void);

// Expand the calls in func, whose IL_FUNC node is read and whose operands are
// not, and simplify its blocks once without optimizing them. Then mark the
// functions still referenced, and write func and free it. This path writes no
// .reg records. A failed operand read abandons the function through
// abort_function_optimization. The pool check is as process_input_functions
// describes.
void SHC_CDECL process_function_op0_inline(il_node *func);

// Reread the current function from g_function_file_pos and copy it to the IL
// output, holding one statement at a time. Unless g_debug_flags has
// SHCMDL_DEBUG_SKIP_OPT_EXP, opt_exp optimizes each expression alone, with its
// value marked used. Statements pass through without blocks, and calls that
// weren't inlined go unreported. The functions each expression references are
// marked, and from R03 on its address-taken symbols. A failed read of an
// expression's operands ends the run with SHC_MSG_READ_FAILED.
void SHC_CDECL process_function_expressions_only(void);

// Expand func's inline calls, then build its control flow graph and number
// its leaves. Expansion runs once for each of the request's nestinline
// passes, from 1, and once at pass 0 when nestinline is 0. A pass that finds
// the symbol or the label limit reached reports the calls through
// warn_uninlined_calls instead. On the first pass that also turns expansion
// off for the later functions. Without expansion each pass reports the calls.
// With optimization on, -speed and SHCMDL_SPECIAL_CHANGE_ENABLED,
// special_change runs before the graph is built.
void SHC_CDECL prepare_function_for_optimization(il_node *func);

// opt_func.c

// Run the full optimizer on the function that
// prepare_function_for_optimization readied. allocate_registers writes the
// function's .reg records here. process_input_functions writes the IL tree
// after this returns. Any pass can abandon the function through
// abort_function_optimization.
void SHC_CDECL optimize_function(void);

// driver_opt.c

// Abandon the current function's optimization and longjmp to g_error_jmp_buf
// with 1: this does not return. It frees build_control_flow_graph's pending
// labels and jumps and every analysis table, and sets g_function_aborted. It
// reports SHCMDL_MSG_OPTIMIZATION_ABORTED for the function, then resets the
// inline state if expansion is ready. With optimization on, it writes the
// function an empty .reg record. Last it calls reset_symbol_leaf_numbers and
// reset_il_node_pool. From R03 on it also clears the function's
// SYM_INLINE_EXPANDED. process_function_expressions_only then rereads the
// function and optimizes only its expressions.
void SHC_CDECL abort_function_optimization(void);

// driver_main.c

// Write func's tree to the IL output and free it. Then clear the symbols'
// leaf numbers, free the blocks and the loop tree, and set g_loop_tree to
// null. If expansion is ready and a scope list changed,
// commit_updated_symbol_info puts each symbol's updated info in place of its
// old. Last, append the switch tables on g_switch_tables to the .swi file and
// free them all.
void SHC_CDECL write_function_and_free(il_node *func);

// End the stage. Write the request back to the .cmn file at argv[1], close the
// work files and free the node pool's nodes. Call write_symbol_file when the
// request lists inline bodies or sets -size, since inlining and tail merging
// can add labels. Call it too when unrolling added a label, or when a pass
// changed a symbol. Exit with SHC_STAGE_EXIT_CODE(g_max_error_level).
void SHC_CDECL terminate_optimizer(char **argv);

// Give each IL_ID in node's subtree its leaf number in nleaf. A symbol gets a
// leaf on first use, kept in its ms_leaf and through remember_leafed_symbol.
// The leaf is LF_STATIC for a global, extern or static symbol, LF_EXPVOL for a
// volatile type, and LF_IMPVOL for a symbol whose address_taken byte is set.
// Temporaries, whose symx is 0 or less, share one leaf for each symx. An
// assignment, increment or decrement of an IL_ID in an arm of ?: or the right
// operand of && or || marks its leaf LF_CNDASS. A leaf past
// SHCMDL_LEAF_LIMIT abandons the function's optimization.
void SHC_CDECL assign_leaf_numbers(il_node *node);

// Push symx onto g_leafed_symbols, in a cell from pool_alloc, so that
// reset_symbol_leaf_numbers clears its ms_leaf. A failed allocation abandons
// the function's optimization.
void SHC_CDECL remember_leafed_symbol(int symx);

// Clear ms_leaf on each symbol in g_leafed_symbols and free the list's cells.
// g_leafed_symbols is left pointing at them. rebuild_cfg_and_leaves and
// optimize_function clear it at once. write_function_and_free and
// abort_function_optimization leave it for process_input_functions, which
// clears it before the next function.
void SHC_CDECL reset_symbol_leaf_numbers(void);

// Rebuild the graph, the loops and the leaf numbers from the edited IL tree.
// The caller frees any def-use tables first.
void SHC_CDECL rebuild_cfg_and_leaves(void);

// pool_alloc.c

// Return a zeroed block of size bytes, reused from size's free list or newly
// allocated, and add size to g_pool_bytes_in_use. A size seen first gets a
// bucket, which stays for the run. A failed allocation frees every free list
// and tries once more. If that fails too, return null with size counted all
// the same. Return null and count nothing if size has no bucket and none can
// be allocated.
void *SHC_CDECL pool_alloc(int size);

// Put ptr, a block of size bytes from pool_alloc, on its size's free list and
// take size off g_pool_bytes_in_use. A size with no bucket leaves ptr as it is
// and counts nothing.
void SHC_CDECL pool_free(void *ptr, int size);

// Free every block on every free list. The buckets stay.
void SHC_CDECL pool_release_free_lists(void);

// Allocate count zeroed blocks of elem_size bytes, one stock_malloc each,
// into g_node_pool_ptrs, and return the first. g_node_pool_count counts the
// blocks allocated. A failed allocation returns null and keeps the blocks
// before it. count must not pass SHCMDL_NODE_POOL_MAX_BLOCKS, which nothing
// checks.
void *SHC_CDECL alloc_pool_nodes(int elem_size, int count);

// Chain the nodes of g_node_pool_ptrs, in order, through their next fields,
// and end the chain with null. g_node_pool_count must be at least 1.
void SHC_CDECL link_pool_nodes(void);

// driver_main.c

// Free the nodes alloc_pool_nodes allocated. g_node_pool_count and the
// pointers keep their values.
void SHC_CDECL free_pool_nodes(void);

// pool_alloc.c

// Set size bytes at dst to 0. size must not be negative.
void SHC_CDECL clear_bytes(char *dst, int size);

// driver_main.c

// Return g_file_name_buf holding the base name of the request's source file
// tagged filn. For a tag file_tags doesn't hold, the buffer keeps what it
// held. The name and its NUL must fit in SHCMDL_FILE_NAME_BUF_SIZE bytes.
char *SHC_CDECL source_file_name(int filn);

// debug_dump.c. Each dump prints to stdout.

// Print node's subtree under a banner naming title, with its root depth
// levels in.
void SHC_CDECL dump_tree(il_node *node, short depth,
                         char *title);

// Print node and its operands' subtrees, node depth levels in, and nothing
// for a null node. A level of g_tree_dump_more that is 1 draws as a bar. A
// node with operands must lie less than SHCMDL_TREE_DUMP_DEPTH - 1 levels
// in.
void SHC_CDECL dump_tree_rec(il_node *node, int depth);

// Print node on a line after depth levels of indent, and flush stdout. The
// line gives its operator, then each other field that applies to it or is
// nonzero. With SHCMDL_DEBUG_DUMP_DETAIL a second line gives the node's
// address and its child, parent and next links, then its cmnexp and refchn if
// set.
void SHC_CDECL dump_tree_node(il_node *node, short depth);

// Print a qualify node's offset, val2, and an IL_B_QUALIFY's bit offset and
// width.
void SHC_CDECL dump_qualify_fields(il_node *node);

// Print an IL_CONST's value. An integer prints in decimal, a floating
// constant's bytes in hex, and a pointer constant's val2 and val. A floating
// type of size 0, or any other type, prints nothing.
void SHC_CDECL dump_constant_value(il_node *node);

// Print count bytes from bytes in hex, in memory order, in brackets.
void SHC_CDECL dump_value_bytes(unsigned char *bytes, int count);

// type_dump.c

// Print type_arg's low byte as " type[...]", for the tree dump.
// Inside the brackets come the type's byte in hex if it has no name, then
// "unsigned " for TY_UNSIGNED, "const " and "volatile ", and the name. Any
// type with TY_FUNCTION's bits set prints as "func", TY_STRUCT_ALIGN2
// included. TY_VOID has TY_POINTER's kind bits and prints as "pointer". Kinds
// 0xa0, 0xc0 and 0xe0 have no name, and a type of theirs prints as "void" when
// its size bits are 0x10. A floating type of size 0 has no name either.
void SHC_CDECL dump_type(int type_arg);

// debug_dump.c

// Print leaves 1 to g_leaf_count of g_leaf_table, a row each. A name is cut
// to 13 characters, and a temporary shows as TEMP and its number. With
// SHCMDL_DEBUG_DUMP_DETAIL a row adds its LF_ flags by name, all but
// LF_NO_BLOCK_REGISTER, then lastnd's subtree and the leaf's definition and
// use sets. lastnd heads the leaf's chain, and the rest of the chain goes
// unprinted.
void SHC_CDECL dump_leaf_table(void);

// Print each block from head along bn_next, the order of creation, under a
// banner naming title. With both bits of SHCMDL_DEBUG_REG_DUMP set a block
// adds its dataflow sets, and with either it adds its statics.
void SHC_CDECL dump_block_table(bblock *head, const char *title);

// Print the numbers of the blocks on list, eleven to a line, and end the
// line.
void SHC_CDECL dump_block_numbers(block_list *list);

// Print the loop tree from loop under a banner naming title.
void SHC_CDECL dump_loop_tree_titled(loop_rec *loop,
                                     const char *title);

// opt/dag_and_dse.c

// Print loop and each loop after it on its next chain, depth levels in, with
// each one's inner loops a level further in. A loop takes two lines: its
// address, nest count, number and flags, then its start, exit and pre blocks,
// none of which may be null.
void SHC_CDECL dump_loop_tree(loop_rec *loop, int depth);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcmdl_pool_bucket) == 0x0c &&
                      SHC_OFFSETOF(shcmdl_pool_bucket, free_list) == 0x04 &&
                      SHC_OFFSETOF(shcmdl_pool_bucket, next) == 0x08,
                  shcmdl_driver_layout);
#endif

#endif // SHCMDL_DRIVER_H
