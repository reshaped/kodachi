// The work files: the IL input (.ila) and output (.ilb), the .sym, .reg and
// .swi files, and the IL node pools the IL reader allocates from. Also
// fatal_error, report_error and report_message, which report a diagnostic. A
// function below that ends the run with a message calls fatal_error with it.
// Each run of prototypes names the source that defines it.
#ifndef SHCMDL_IO_H
#define SHCMDL_IO_H

#include "shcmdl_crt.h"
#include "shcmdl_il.h"

// The work files open_work_files opens, from the request's sym_path,
// ila_path, ilb_path, reg_path and swi_path.
extern void *g_sym_file;
extern void *g_tree_in_file;
extern shc_file *g_tree_out_file;
extern shc_file *g_reg_file;
extern void *g_switch_file;

// The allocator read_il_node takes its nodes from: alloc_inline_node while
// load_inline_bodies reads the inline bodies, and alloc_node_or_null after.
extern il_node *(SHC_CDECL *g_alloc_node_fn)(void);
// The IL node pool's first node, and the count of its nodes.
extern il_node *g_il_node_pool;
extern int g_il_node_pool_count;
// The IL node pool's free nodes, chained through next.
extern il_node *g_node_free_list;
// The inline bodies' free nodes, from allocate_il_node_block, chained through
// next. alloc_inline_node takes from it.
extern il_node *g_inline_node_free_list;
#if SHC_RELEASE >= 5026
// What allocate_il_node_block scales a count that failed by.
extern const double g_node_alloc_decay;
#endif
// The highest symbol number g_symtab holds, as read_symbol_table set it.
extern short g_symbol_limit;
// The request's symbol_count before any pass added a symbol.
extern int g_initial_symbol_count;
// 1 once mark_referenced_functions_in_tree has cleared a function's
// ATTR_SKIP_BODY, so that write_symbol_file rewrites the file.
extern char g_symbol_table_modified;
#if SHC_RELEASE >= 5103
// 1 once mark_address_taken_symbols has set a symbol's SYM_ADDRESS_TAKEN, so
// that write_symbol_file rewrites the file to carry it.
extern char g_symbol_flags_modified;
#endif
// The highest errcode / 1000 + 1 that report_message has seen, or 0.
extern int g_max_error_level;

// sym_reader.c

// Open the request's five work files: the .sym file and the IL input to read,
// the IL output and the .reg file to write, and the .swi file to read and
// update. A failed open ends the run with SHC_MSG_OPEN_FAILED.
void SHC_CDECL open_work_files(void);

// Close the five files open_work_files opened. A failed close ends the run
// with SHC_MSG_CLOSE_FAILED.
void SHC_CDECL close_work_files(void);

// il_stream.c

// Allocate count zeroed nodes through alloc_pool_nodes, one allocation each,
// set g_il_node_pool to the first and g_il_node_pool_count to count, and put
// them all on g_node_free_list. A failed allocation ends the run with
// SHC_MSG_MEMORY_OVERFLOW.
void SHC_CDECL init_il_node_pool(int count);

// Put every node of the IL node pool back on g_node_free_list, in the order
// they were allocated. The nodes keep their fields.
void SHC_CDECL reset_il_node_pool(void);

// Allocate count nodes from pool_alloc in one block, link them through next
// and make them g_inline_node_free_list, in place of what it held. count must
// be at least 1. From R26 on a failed allocation tries again while count is
// above 10, with count scaled by g_node_alloc_decay. An allocation that can't
// be had ends the run with SHC_MSG_MEMORY_OVERFLOW.
void SHC_CDECL allocate_il_node_block(int count);

// Read a node and its operands from the IL input. Return the subtree, or null
// when the node allocator runs out. parent goes unused: read_il_operands links
// the subtree in.
il_node *SHC_CDECL read_il_tree(il_node *parent);

// Allocate a node through g_alloc_node_fn and read one IL record into it from
// the IL input: the operator, its fields, then filn, line and listno. Return
// the node, or null when the allocator has none. With no allocator set the
// run ends with SHCMDL_MSG_UNKNOWN_KIND.
//
// An IL_ASM carries its byte offset in the .asl file in val, and the size
// #pragma asm(size=n) gave in val2, or 0. An IL_ID holds a symbol number in
// place of a type and takes its type from g_symtab. From R01 on it takes the
// symbol's size in val too. An IL_CALL's byte of call flags goes in
// call_flags' high byte.
il_node *SHC_CDECL read_il_node(void);

// Read node's operands from the IL input and link them under it.
// g_il_op_operand_count gives their number for node's operator. IL_BLOCK and
// IL_ARG have a count of -1, and read to an IL_E_BLOCK or IL_E_ARG. That marker
// stays as the last operand. Return node, or null when an operand can't be
// allocated.
il_node *SHC_CDECL read_il_operands(il_node *node);

// Return how many bytes of value an IL file holds for an IL_CONST of
// unqualified type type_class: 8 for TY_DOUBLE, 12 for TY_LDOUBLE, and 4 for
// any other type, a char's included. They fill the node from val on.
int SHC_CDECL const_value_size(int type_class);

// Read node's type from the IL input, and for a structure or an array its
// byte size into val.
void SHC_CDECL read_node_type(il_node *node);

// Write node's type to the IL output, and for a structure or an array its
// byte size from val.
void SHC_CDECL write_node_type(il_node *node);

// Read size bytes of the IL input into buf. A read that gets no byte ends the
// run with SHC_MSG_READ_FAILED. The native build fails on a short read too.
void SHC_CDECL read_ila_bytes(unsigned int size, char *buf);

// Write size bytes from buf to the IL output. A failed write ends the run with
// SHC_MSG_WRITE_FAILED.
void SHC_CDECL write_ilb_bytes(unsigned int size, const void *buf);

// Write node's record to the IL output as read_il_node reads it, then the
// fields SHCMDL adds for SHCGEN. An IL_ID adds lreg, and an IL_BLOCK or
// IL_E_BLOCK val's low byte. fr0set follows for an IL_ID, IL_COMMA, IL_ASSIGN,
// IL_A_ADD, IL_A_SUB, IL_A_MUL or IL_A_DIV. An IL_CALL's call_flags is shifted
// back down by IL_CALL_FLAGS_SHIFT for its byte, and the node keeps the
// shifted value.
void SHC_CDECL write_il_node(il_node *node);

// Write node, its following siblings and all their operands to the IL output
// in preorder: each node, then its operands' subtrees,
// then its next sibling.
void SHC_CDECL write_il_tree(il_node *node);

// sym_reader.c

// Read the .sym file into g_symtab, each record at its symbol number, until
// the file ends. The request's initial_symbol_count and
// g_initial_symbol_count keep its symbol_count. g_symbol_limit becomes the
// highest number the table holds: symbol_count, unless the request lists
// inline bodies or sets -size or -speed. Then it is SHCMDL_ADDED_SYMBOL_LIMIT
// more, or max_symbols - 1 if that is lower. A record's number must not pass
// g_symbol_limit, which nothing checks. A failed allocation ends the run with
// SHC_MSG_MEMORY_OVERFLOW, and a failed read with SHC_MSG_READ_FAILED.
//
// A record is the symbol's 2-byte number, its class and the number
// read_symbol_internal_number reads. Then come the name's length and the
// name, the type and the size read_type_size reads, and one byte each of the
// initializer flag, the function flags and attr. extra_flags follows from R01
// on, then the 2-byte section and the register hint. A global or file-static
// function's record ends with its function record, then its interrupt
// options if SYM_INTERRUPT is set. A scope's ends with its scope record, and
// a string's with its 4-byte length.
void SHC_CDECL read_symbol_table(void);

// Each of these reads one byte of the record from g_sym_file and returns
// it.
char SHC_CDECL read_symbol_class(void);

// Return the 2-byte number from the label counter that a file static, a
// block static, a string or a label carries after its class. Return 0 for any
// other class, which carries none.
short SHC_CDECL read_symbol_internal_number(int sclass);

char SHC_CDECL read_symbol_name_length(void);

// sym_writer.c: read a name of len & 0xff characters from g_sym_file.
// Return it as a new NUL-terminated string from stock_calloc, or null for a
// length of 0. A failed allocation ends the run with
// SHC_MSG_MEMORY_OVERFLOW.
char *SHC_CDECL read_symbol_name(unsigned char len);

// sym_reader.c
char SHC_CDECL read_symbol_type(void);

// sym_writer.c: return the 4-byte size that follows type in g_sym_file when
// type's kind is TY_STRUCT or above, a structure's or an array's. Return 0 for
// any other type, which has no size in the file.
int SHC_CDECL read_type_size(unsigned char type);

// sym_reader.c
char SHC_CDECL read_symbol_init_flag(void);

// Read a function's record into a new func_info at sym->info: the return
// type and its size, the prototype count, the parameters and the labels. Each
// parameter is a symbol number and the address_taken byte, which goes on the
// parameter's own symbol. Each list fills from its end, so its last slot holds
// the file's first entry. A failed allocation ends the run with
// SHC_MSG_MEMORY_OVERFLOW.
void SHC_CDECL read_function_info(symbol_rec *sym);

// Read #pragma interrupt's option bits into sym->interrupt_options, then the
// fields they call for. An sp= is a 2-byte symbol or a 4-byte address, in
// interrupt_stack, and a symbol fills only its first two bytes. A tn= is 4
// bytes, in trap_number.
void SHC_CDECL read_interrupt_options(symbol_rec *sym);

// Read a scope's record into a new scope_info at sym->info: its child scopes,
// then its members. Each member is a symbol number and the address_taken
// byte, which goes on the member's own symbol. Both lists fill from the end.
// A failed allocation ends the run with SHC_MSG_MEMORY_OVERFLOW.
void SHC_CDECL read_scope_info(symbol_rec *sym);

// Read size bytes of fp into buf. A read error ends the run with
// SHC_MSG_READ_FAILED. The originals go on after a short read, with buf
// partly filled, or as it was at the end of the file. The native build fails
// on a short read too.
void SHC_CDECL read_or_fail(void *fp, void *buf,
                            unsigned int size);

// Read up to size bytes of fp into buf and return the count, which is 0 at
// the end of the file. A read error ends the run with SHC_MSG_READ_FAILED. The
// native build also fails on a count that is neither 0 nor size.
unsigned int SHC_CDECL read_count_or_fail(void *fp, char *buf,
                                          unsigned int size);

// sym_writer.c

// Rewrite the request's sym_path from g_symtab when the table grew past
// g_initial_symbol_count or g_symbol_table_modified is set, or from R03 on
// g_symbol_flags_modified. Otherwise do nothing. The file opens "wb" as
// g_sym_file, which close_work_files has closed. Each symbol from 1 to
// symbol_count whose sclass is nonzero gets a record, as read_symbol_table
// reads it. A failed open ends the run with SHC_MSG_OPEN_FAILED, a failed
// write with SHC_MSG_WRITE_FAILED and a failed close with
// SHC_MSG_CLOSE_FAILED.
void SHC_CDECL write_symbol_file(void);

// Each of the one-byte writers writes its value's low byte to g_sym_file.
void SHC_CDECL write_symbol_class(int sclass);

// Write number's low 2 bytes for a file static, a block static, a string or
// a label, even when number is 0, and nothing for any other class.
void SHC_CDECL write_symbol_internal_number(int sclass, int number);

void SHC_CDECL write_symbol_name_length(unsigned char len);

// Write the first len & 0xff characters of name, without a NUL.
void SHC_CDECL write_symbol_name(unsigned char len, const char *name);

void SHC_CDECL write_symbol_type(int type);

// Write size in 4 bytes when type's kind is TY_STRUCT or above, and nothing
// for any other type.
void SHC_CDECL write_symbol_aggregate_size(unsigned char type, int size);

void SHC_CDECL write_symbol_init_flag(int value);

// Write sym's func_info as read_function_info reads it. Each parameter
// carries the address_taken byte of its own symbol.
void SHC_CDECL write_symbol_function_info(symbol_rec *sym);

// il_stream.c: write sym's interrupt options as read_interrupt_options reads
// them. An sp= symbol is the first two bytes of interrupt_stack.
void SHC_CDECL write_interrupt_options(symbol_rec *sym);

// Write sym's scope_info as read_scope_info reads it. Each member carries
// the address_taken byte of its own symbol.
void SHC_CDECL write_symbol_scope_lists(symbol_rec *sym);

// Write size bytes from buf to fp, the .sym or the .swi file. A failed write
// ends the run with SHC_MSG_WRITE_FAILED.
void SHC_CDECL write_symbol_bytes(void *fp, const void *buf,
                                  unsigned int size);

// switch_stream.c

// Read switch_no's table from g_switch_file, where the request's
// switch_positions place it, and append it to g_switch_tables. A failed
// allocation ends the run with SHC_MSG_MEMORY_OVERFLOW. For a switch_no that
// switch_positions doesn't hold, the originals seek to an unset offset. There
// the native build ends the run with SHC_MSG_READ_FAILED, as it does for a
// table that isn't switch_no's or has a negative count.
void SHC_CDECL read_switch_table(int switch_no);

// Read count cases, count taken as a short, from g_switch_file into a new
// array at tbl->cases. Each is a 4-byte value and a 2-byte label. A failed
// allocation ends the run with SHC_MSG_MEMORY_OVERFLOW.
void SHC_CDECL read_switch_cases(switch_table *tbl, short count);

// Read 2 bytes of g_switch_file and return them.
short SHC_CDECL read_switch_short(void);

// Append each table on g_switch_tables to the end of g_switch_file, as
// read_switch_table reads it. They are the inliner's copies of its callees'
// tables, under their new numbers. Each also gets a new entry at the head of
// the request's switch_positions, with its number and offset. The original
// leaves label_id as stock_malloc gave it, and write_cmn_switch_list writes it
// to the .cmn file. The native build sets it to 0. A failed allocation ends
// the run with SHC_MSG_MEMORY_OVERFLOW. The native build also ends it with
// SHC_MSG_WRITE_FAILED for a failed seek or an offset past 0x7fffffff.
void SHC_CDECL write_switch_tables(void);

// Write the first count cases of tbl, count taken as a short, as
// read_switch_cases reads them.
void SHC_CDECL write_switch_cases(switch_table *tbl, short count);

// Return switch_no's table on g_switch_tables, switch_no taken as a short, or
// null when none was read.
switch_table *SHC_CDECL find_switch_table(short switch_no);

// Free every table on g_switch_tables with its cases, and empty the list.
void SHC_CDECL free_switch_tables(void);

// il_stream.c

// Report errcode as report_error does, then exit with
// SHC_STAGE_EXIT_CODE(g_max_error_level). report_message has raised that
// level to errcode / 1000 + 1 at least. This never returns, and its int is
// stock_exit's.
int SHC_CDECL fatal_error(int errcode);

// Report errcode through report_message at line 0 of the request's src_file,
// with no text.
void SHC_CDECL report_error(int errcode);

// regalloc/arg_and_param_regs.c: report errcode with text, which may be
// null, through report_cmn_message. A null node puts it at line 0 of the
// request's src_file. Otherwise it goes at node's line, under the base name
// source_file_name gives for node's filn. Raise g_max_error_level to errcode
// / 1000 + 1 if it is lower, whether report_cmn_message records the message
// or not.
void SHC_CDECL report_message(int errcode, il_node *node,
                              char *text);

#endif // SHCMDL_IO_H
