// SHCGEN's .asa symbol table and .sua instruction stream.
#ifndef SHCPEP_INPUT_H
#define SHCPEP_INPUT_H

#include "shcpep_types.h"

extern shc_file *g_asa_fp;
extern unsigned char g_asa_read_buffer[256];
#if SHC_RELEASE < 5104
// From R04 on, the loader keeps the string block private.
extern char *g_asa_str_base;
extern char *g_asa_str_cur;
extern char *g_asa_str_end;
#endif
extern shcpep_symbol *g_symbol_record_base;
// Sequence numbers start at 1 and include function records.
extern int g_symbol_sequence_counter;
// The next index into g_func_aux_table. The loader resets it on return.
extern int g_aux_record_count;

// Open path, read through the label count and close the file. The request
// must allow one slot per symbol or function plus a spare in label_count,
// and one per function in aux_count. Both kinds occupy successive slots
// at g_symbol_record_base. Each symbol joins the head of its hash chain.
// A function also gets a g_func_aux_table entry and sets the name, index
// and attributes of an earlier symbol for its label.
//
// g_last_symbol_record marks the last function or symbol with attributes,
// or the first slot if neither occurred. The .asb writer stops there.
// g_max_label_no takes the label count. A trailer supplies two words
// and a 32-byte block to the .asb writer. A tag above 14, a function
// without a symbol or an invalid sp= kind is fatal. So are open,
// allocation and close failures.
//
// The label count must terminate the stream. At EOF the tag read
// leaves g_asa_read_buffer[0] unchanged. Low five bits of 0, 6 or 14
// can repeat forever. Values 1 to 5 and 7 to 11 can exhaust the
// symbol slots and 12 the function slots. No bounds check stops
// either write. Only 13 ends the loop normally. Larger values than
// 14 report message 4892.
void SHC_CDECL load_symbol_aux_record_stream(const char *path,
                                             shc_cmn_info *req);

// Read up to len bytes of g_asa_fp into buf. No count reaches the caller.
// A short read leaves the rest of buf unchanged, even on error. A read
// of zero bytes ends the run with message 3302 except at clean EOF.
void SHC_CDECL read_asa_bytes(void *buf, int len);

// Read a one-byte length and that many bytes from g_asa_fp. Return null
// for zero length. Otherwise return a NUL-terminated string in a shared
// 256-byte block. If the string and NUL need a new block, the old
// block's tail goes unused. Strings live until exit. Allocation
// failure ends the run with message 3021.
char *SHC_CDECL read_asa_counted_string(void);

// Indexed by the opcode byte. The record type selects what to do with
// the record. The class selects how to read its body. A zero in either
// table is invalid for that operation. Only a keep value of 1 advances
// the node's slot.
extern short g_sua_rec_type_table[256];
extern short g_sua_op_class_table[256];
extern short g_sua_keep_op_table[256];
extern shc_file *g_sua_read_fp;
// The last LINE supplies the position of an FLABEL.
extern short g_cur_filno;
extern unsigned short g_cur_linno;

// Read one record from g_sua_fp. Reset both operand pointers without
// freeing them. A successful read returns 0. EXPORT and IMPORT count
// their label and go straight to .sub. CASEJMP pins the symbol whose
// label is in linno so that dead-label deletion cannot remove it.
// Data directives leave their body unread and set g_copy_rest_verbatim
// to pass the rest of .sua unchanged to .sub. A section other than
// PROGRAM also sets that flag, leaves the program section and holds
// the record.
//
// Return -1 at a clean end before the opcode, on a body result of -1
// or on an error reading an EXPORT or IMPORT label. A clean end at that
// label writes the record with label zero. An opcode read error
// dispatches byte zero and ends the run with message 4750 for an
// invalid type instead of 3302 for a read failure. A failed write
// is fatal.
char SHC_CDECL read_sua_record(shcpep_psd *rec);

// Set g_sua_read_fp to fp and read the body selected by the low byte of
// op. rec must have its opcode and two null operand slots. Return 0 for
// an empty body or the last field's read count. A label list contributes
// the read count of its four-byte length alone. EOF within the list is
// fatal. Elsewhere EOF returns -1 and can leave operands attached.
// A positive short read can leave the record in the stream with the
// rest of the field taken from the old buffer contents. An unknown
// class, an invalid operand count or a read error with no bytes is
// fatal.
int SHC_CDECL read_sua_record_body(shc_file *fp, shcpep_psd *rec,
                                   int op);

// Read up to count bytes from g_sua_read_fp into buf. Return how many
// arrived, even when an error cut the read short. Zero means clean
// EOF. A read of nothing for any other reason ends the run with
// message 3302.
int SHC_CDECL read_sua_bytes(void *buf, int count);

// Read a pseudo-instruction's position, expression number and operands.
// rec->op selects the layout. Return a count or -1 at EOF as in
// read_sua_record_body. An unknown layout ends the run with message
// 4895. R10 has no FPRSET, EXTLD or EXTST layout.
int SHC_CDECL read_sua_pseudo_instruction(shcpep_psd *rec);

// Install a new operand in slot 1 or 2 before reading its mode. Return
// the last field's read count as in read_sua_record_body. An EOF result
// of -1 leaves the operand attached. A displacement is a byte offset.
// An invalid slot ends the run with message 4894 and an unknown
// mode with 4896. See read_sua_label_refs for EOF within a list.
// Allocation failure is fatal.
int SHC_CDECL read_sua_operand(shcpep_psd *rec, int slot);

// Read a label word and install an immediate bearing that label as the
// first operand of rec. Return the positive read count, or -1 at EOF
// with rec unchanged. Allocation failure is fatal.
int SHC_CDECL read_sua_label_operand(shcpep_psd *rec);

// Append count label words to ea. Pass a nonnegative count. Each pair
// shares a reference, filling a zero lab1 in the last reference before
// allocating another. A word read of zero bytes ends the run with
// message 4899. Allocation failure is fatal.
void SHC_CDECL read_sua_label_refs(int count, shcpep_ea *ea);

// Store the signed value at bytes in ea->disp. The source can be
// unaligned. A size other than 1, 2 or 4 bytes ends the run with
// message 4898.
void SHC_CDECL set_ea_disp_sign_extended(const void *bytes,
                                         shcpep_ea *ea, int size);

// g_node_psd_count counts kept records across the block's nodes. The
// loader holds the record that reaches SHCPEP_BLOCK_RECORD_LIMIT for
// the next block.
#define SHCPEP_BLOCK_RECORD_LIMIT 240
extern int g_node_psd_count;
extern int g_node_block_end;
extern shcpep_node *g_cur_block_head;
extern shcpep_node *g_last_node_in_block;
// Reset at each block. Only a final instruction loaded with
// g_node_block_end already set adds its size here.
extern int g_block_code_bytes;
#if SHC_RELEASE >= 5113
extern shcpep_node *g_previous_loaded_node;
#endif

// Advance the lookahead in g_cur_sua_rec. At g_sua_eof do nothing.
// A held record stays in place and loses its hold. Otherwise restore
// g_pending_sua_rec before reading another .sua record.
//
// A label or section ends the block and waits for the next one. FLABEL
// also ends the function and selects the new function's register map.
// g_cur_func_idx changes only when the loader takes the FLABEL. A
// section ends the function too. PROGRAM enters the program section.
// Any other section sets g_sua_eof. A branch, jump, return or inline
// assembly ends the block as its last record. End of input sets
// g_sua_eof and closes both the block and the function.
//
// Count all kept records. Except on section records, remap their
// registers. A pending copy from one of R4 through R7 to R0 replaces
// the first remapped record with nonzero expno. Count and remap that
// record a second time when it returns.
void SHC_CDECL advance_sua_record_stream(void);

// Load a block starting with g_cur_sua_rec before g_sua_eof. Its nodes
// link through next. The head holds the block's label, target and
// flags. Every label needs a symbol. Return g_active_block, which
// a branch rewrite can change. The driver appends that block after
// g_last_block through next_block.
shcpep_node *SHC_CDECL load_next_code_node_list(void);

// Allocate and return the next node. The first becomes g_cur_block_head
// and g_active_block. Stop when full or at the end of the block,
// function or input. As records load, update stack travel and label
// counts. Unless disabled by the stage flags, LABEL, JUMP, JUMPT, JUMPF
// and RETURN can rewrite preceding blocks.
//
// A transfer or inline assembly sets the head's psd_count to the
// number of kept records in this node alone. A block cut by a label
// keeps zero there. The driver adds these counts when merging blocks.
shcpep_node *SHC_CDECL load_next_code_node(void);

// Update g_sp_travel in bytes below the current frame. Labels restore
// their saved travel. MOV_LOC and MOVA_LC take the current travel.
// Pushes, pops and helper calls adjust it. For ADD or SUB to SP, a
// register source counts only when the preceding instruction is a MOVI
// that writes it. Its immediate can have labels. For either opcode
// subtract a direct immediate from the travel.
//
// Normal output searches from the block head. An early flush searches
// from the node being written. It can miss a MOVI in the preceding
// node and change the travel recorded for later MOV_LOC, MOVA_LC
// and literal pools. R13 also checks g_previous_loaded_node for the
// first slot of node.
//
// A helper call requires a nonnegative label on Windows. Native builds
// skip a negative one. Raise max_frame to cover frame_size plus travel.
// A sum above INT_MAX ends the run with message 3204.
void SHC_CDECL track_stack_pointer_travel(shcpep_node *node,
                                          shcpep_psd *rec);

// Formats for the function register map and stack adjustment search.
extern char g_fmt_func_name[];
extern char g_fmt_start_exp[];
extern char g_fmt_hex_num[];
extern char g_fmt_end_exp[];
extern char g_fmt_hex_num_nl[];
extern char g_fmt_before_reg[];
extern char g_fmt_after_reg[];
#if SHC_RELEASE >= 5113
extern char g_fmt_exprefind_end_node[];
extern char g_fmt_exprefind_start[];
#endif

#endif // SHCPEP_INPUT_H
