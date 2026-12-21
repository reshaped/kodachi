// The symbol table. sym_reader.c builds it from SYM, the symbol file SHCFRT
// writes, with each scope's, function's and interrupt function's lists.
// symbol_attributes.c answers questions about a symbol or a label from it, and
// find_section.c finds a symbol's section.
#ifndef SHCGEN_SYM_IO_H
#define SHCGEN_SYM_IO_H

#include "shcgen_state.h"

// The functions SYM has defined so far. Each takes the next func_index.
extern short g_function_count;
// The block that names are copied into, and the next free byte of it.
extern char *g_string_pool_block;
extern char *g_string_pool_cursor;

// Each list reader below returns a new list in blocks, as shcgen_symbol.h
// describes them, or 0 for an empty one. Running out of memory reports
// SHCGEN_MSG_NO_MEMORY, which ends the run. This one reads a function's
// parameters, which follow its prototype count in SYM. A byte counts them.
// Each is a two-byte symbol number and a byte that is nonzero if its address is
// taken, which also sets the symbol's SHCGEN_SYM_ADDRESS_TAKEN. Frame
// allocation fills the blocks' state and home later.
shcgen_param_block *SHC_CDECL read_parameter_list(void);

// Read the two lists that end scope's record, its child scopes and then its
// locals, into its info and detail.
void SHC_CDECL read_scope_info(shcgen_sym_entry *scope);

// Read a scope's locals as read_parameter_list reads parameters, but for their
// count, which takes two bytes.
shcgen_local_block *SHC_CDECL read_scope_local_list(void);

// Read a scope's child scopes: a two-byte count, then each one's two-byte
// symbol number, whose symbol has the child's own lists.
shcgen_child_block *SHC_CDECL read_scope_child_list(void);

// Read SYM to its end into a new, zeroed g_symbol_table, which has
// g_request->symbol_count + SHCGEN_SYMBOL_BIAS + 1 entries. Entries 1 to
// SHCGEN_SYMBOL_BIAS are the runtime routines', and symbol n takes entry
// n + SHCGEN_SYMBOL_BIAS. No record's number is checked against symbol_count,
// and an entry no record names stays zeroed. A symbol's direct memory operand
// names it by its entry. ILB and the request's inlasm_list keep SYM's numbers.
//
// The count of function definitions goes to g_request->aux_count. A global or
// file-static object named like a builtin or a runtime routine reports
// SHCGEN_MSG_RESERVED_NAME, an error, and the run goes on. Running out of
// memory reports SHCGEN_MSG_NO_MEMORY, which ends the run.
void SHC_CDECL read_symbol_table(void);

// If sym's sym_flags hold SHCGEN_SYMFLAG_INTERRUPT, read its interrupt settings
// from SYM into a new shcgen_interrupt_options. Return that, or 0 for any other
// function. The symbol that sp= names as the stack gets SHCGEN_SYM_REFERENCED.
// ASA then doesn't mark it unreferenced, even where no instruction names it.
// Running out of memory reports SHCGEN_MSG_NO_MEMORY, which ends the run.
shcgen_interrupt_options *SHC_CDECL
read_interrupt_options(const shcgen_sym_entry *sym);

// Read the labels no goto names, which follow a defined function's parameters:
// a two-byte count, then each label's internal number from SHCFRT in two
// bytes. Each number gains SHCGEN_SYMBOL_BIAS, though a label number indexes no
// g_symbol_table entry.
shcgen_label_block *SHC_CDECL read_function_label_list(void);

// Read the rest of function definition sym's record from SYM: the return type
// and prototype count, the parameter list, the label list and the interrupt
// settings. A struct return type is followed by a four-byte size, which is read
// and dropped. sym takes the next index into g_aux_records, which
// generate_ilb_stream allocates once read_symbol_table has counted the
// definitions, and g_function_count counts sym.
void SHC_CDECL read_function_info(shcgen_sym_entry *sym);

// Read a name from SYM, a length byte and that many bytes. Return a copy
// with a NUL, or 0 for a length of 0. The copies share blocks of 256 bytes, and
// one that doesn't fit what is left of the block starts another. No block is
// freed, since its names stay in use. The original reads the name into a buffer
// of 252 bytes, so a name of 253 to 255 bytes overruns it. Running out of
// memory reports SHCGEN_MSG_NO_MEMORY, which ends the run.
char *SHC_CDECL read_symbol_name(void);

// Return the ID g_builtin_table gives name past its "_builtin_" prefix.
// Return 0 for a name without the prefix or not in the table.
// read_symbol_table marks a symbol with a nonzero ID SHCGEN_SYM_BUILTIN.
// R10's table gives set_fpscr and the eleven names after ftrv the same ID,
// 33. Node descriptors take their builtin codes from g_builtin_ids instead.
int SHC_CDECL lookup_builtin_function_id(const char *name);

// Return 1 if symbol sym_index, sign ignored, has a name that no builtin
// and no runtime routine has. Return 0 if its name is one of theirs.
short SHC_CDECL is_unreserved_symbol_name(short sym_index);

// The request's abs16. ALL makes every address 16-bit absolute. RUNTIME, its
// low bit, makes the runtime routines' addresses so.
#define SHCGEN_ABS16_RUNTIME 1
#define SHCGEN_ABS16_ALL 3

// Return 1 if label labno has a 16-bit absolute address, which a pool can hold
// in a word, and 0 if not. Under SHCGEN_ABS16_ALL every label has one. Under
// SHCGEN_ABS16_RUNTIME every labno at most SHCGEN_SYMBOL_BIAS has one. Those
// are the runtime routines' labels and every negative labno, a term that
// subtracts label -labno. Otherwise a label has one if its symbol has
// SHCGEN_ATTR_ABS16, and a negative labno's symbol is -labno's. A generated
// label, numbered past the symbols, has one only under SHCGEN_ABS16_ALL.
int SHC_CDECL label_uses_abs16(short labno);

// Return the GBR attribute of label labno's symbol: SHCGEN_ATTR_GBR_BASE, which
// wins when both are set, SHCGEN_ATTR_GBR_BASE1, or 0. A generated label,
// numbered past the symbols, returns 0. get_displacement_gbr_bits asks this of
// the symbol in a displacement from $G0.
int SHC_CDECL get_symbol_gbr_bits(short labno);

// Return the section in req->section_list whose id is section_no. With none,
// report SHCGEN_MSG_NO_SECTION, which ends the run, through
// report_compiler_message.
shcgen_cmn_section *SHC_CDECL find_section_record(shcgen_cmn_info *req,
                                                  short section_no);

#endif // SHCGEN_SYM_IO_H
