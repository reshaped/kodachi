// What SHCASM reads and spools: the symbol stream and the symbols added to it
// (io/sym_stream.c), the backend stream (io/backend_reader.c) and the output
// channels with the spool (io/output_streams.c). The functions below that end
// the run with a message report it through report_message_at_source_line.
#ifndef SHCASM_INPUT_H
#define SHCASM_INPUT_H

#include "shcasm_types.h"

// The symbol stream while load_symbol_stream reads it: the file, a buffer for a
// symbol's first fields, and the block that takes the names. A name starts at
// g_sym_str_ptr if it fits before g_sym_str_end.
extern shc_file *g_sym_file;
extern char g_sym_read_buf[8];
extern char *g_sym_str_buf;
extern char *g_sym_str_ptr;
extern char *g_sym_str_end;
// g_symbol_base again, and the entry that takes the next symbol.
extern shcasm_sym_entry *g_symbol_table_head;
extern shcasm_sym_entry *g_symbol_cur;
// The last function read, or the last symbol with attributes. Nothing but the
// loader reads it.
extern shcasm_sym_entry *g_symbol_last_named;
// The symbols that create_symbol_entry has added.
extern shcasm_sym_chunk *g_created_symbol_chunks;
// The symbols and functions read, and the functions alone. The loader resets
// the second as it returns.
extern int g_sym_order_counter;
extern int g_aux_record_index;
// The count of imports in the stream. count_import_and_export_symbols makes its
// own, and nothing reads this one.
extern short g_import_symbol_header_count;

// The stream that read_backend_record_payload reads, and the layout of each
// opcode's payload, SHCASM_PAYLOAD_*.
extern shc_file *g_backend_stream;
extern short g_backend_record_kind_table[];
extern char g_str_mode_rb[];

// How a backend record's payload is laid out. 0 in the table marks an opcode
// that no record has.
#define SHCASM_PAYLOAD_NONE 1
#define SHCASM_PAYLOAD_CASEJMP 2
#define SHCASM_PAYLOAD_CTBL 3
#define SHCASM_PAYLOAD_CENT 4
#define SHCASM_PAYLOAD_LABEL 5
#define SHCASM_PAYLOAD_LINE 6
#define SHCASM_PAYLOAD_BLOCK 7
#define SHCASM_PAYLOAD_INSTRUCTION 8
#define SHCASM_PAYLOAD_PSEUDO_OP 9
#define SHCASM_PAYLOAD_ENTER_EXIT 10
#define SHCASM_PAYLOAD_ASM 11
#define SHCASM_PAYLOAD_SECTION 12

// sym_stream.c

// Read the symbol stream at path into two new arrays, g_symbol_base with
// req->label_count entries and g_aux_record_table with req->aux_count. Each
// symbol goes to the head of its chain in g_symbol_hash. A function's record
// has an entry of its own, which no chain holds. It gives the function's label
// its name, aux_index and attributes. The stream also sets g_last_label_number,
// g_export_symbol_count and g_runtime_routines_used.
//
// The run ends with SHCASM_MSG_BAD_SYMBOL_ATTR if a function has no label, and
// with SHCASM_MSG_BAD_SYMBOL_RECORD or SHCASM_MSG_UNKNOWN_SYMBOL_KIND on a code
// that the stream can't have. It also ends on a failed open, read, allocation
// or close. Nothing checks the stream against either count. Only an
// SHC_AS_LABEL_COUNT record ends the loop: without one, the first byte of
// g_sym_read_buf is taken again and again at the end of the file.
void SHC_CDECL load_symbol_stream(const char *path,
                                  shc_cmn_info *req);

// Read count bytes of g_sym_file into buf. A failed read ends the run with
// SHC_MSG_READ_FAILED. A short one goes unnoticed and leaves the rest of buf as
// it was.
void SHC_CDECL read_sym_file_bytes(void *buf, int count);

// Read a name, whose length comes first in a byte. Return it with a NUL, in a
// block that is never freed, or null if its length is 0. A failed allocation
// ends the run with SHC_MSG_MEMORY_OVERFLOW.
char *SHC_CDECL read_sym_name_string(void);

// Return the first entry with ID sym_id in its chain of g_symbol_hash, or null.
// A negative sym_id reads before the table, as it does throughout SHCASM.
shcasm_sym_entry *SHC_CDECL find_symbol_entry_by_id(short sym_id);

// Create a symbol of this kind, with scope_flags of attr and ID sym_id, and
// return it. It goes to the end of its chain in g_symbol_hash, its other fields
// are 0, and it is never freed. A failed allocation ends the run with
// SHC_MSG_MEMORY_OVERFLOW.
shcasm_sym_entry *SHC_CDECL create_symbol_entry(char kind, unsigned char attr,
                                                short sym_id);

// backend_reader.c

// Read the rest of a record from stream, once its first byte, tag, has been
// read, and fill in rec, whose opcode the caller has set. stream becomes
// g_backend_stream for the readers below. Return -1 if a read met the end of
// the stream, and 0 or more otherwise. A read that falls short goes unnoticed,
// and so does the -1, by both callers. The run ends with
// SHCASM_MSG_UNKNOWN_RECORD on a tag that no record has, and with
// SHCASM_MSG_NO_SUCH_OPERAND on an instruction of more than two operands.
int SHC_CDECL read_backend_record_payload(shc_file *stream,
                                          shcasm_inst_record *rec,
                                          int tag);

// Read a pseudo-op's payload into rec, as rec->opcode lays it out. Return as
// read_backend_record_payload does. An opcode without a layout ends the run
// with SHCASM_MSG_UNKNOWN_PSEUDO_OP, as FPRSET, EXTLD and EXTST do in R10.
int SHC_CDECL read_pseudo_op_record_payload(shcasm_inst_record *rec);

// Read an operand into a new one, which becomes rec's first or second as
// op_index is 1 or 2. Return the byte count of the last read, or -1 if one met
// the end of the stream, which leaves rec with the operand so far. The run ends
// with SHCASM_MSG_NO_SUCH_OPERAND on any other op_index, and with
// SHCASM_MSG_UNKNOWN_OPERAND_MODE on a mode the stream can't have.
int SHC_CDECL read_operand_descriptor(shcasm_inst_record *rec,
                                      int op_index);

// Read a label's ID into a new first operand of rec, an immediate whose only
// term is that label. Return the read's byte count, or -1 at the end of the
// stream, with rec unchanged.
int SHC_CDECL read_label_operand(shcasm_inst_record *rec);

// Set op->offset to the integer of size bytes at buf, sign-extended. A size
// other than 1, 2 or 4 ends the run with SHCASM_MSG_IMMEDIATE_SIZE.
void SHC_CDECL sign_extend_operand_imm(char *buf,
                                       shcasm_ea_operand *op,
                                       int size);

// Read count label IDs and append them to op->labels, two to a node. The end of
// the stream ends the run with SHCASM_MSG_LABEL_REF_MISSING.
void SHC_CDECL read_operand_label_refs(int count,
                                       shcasm_ea_operand *op);

// Read up to count bytes of g_backend_stream into buf, and return how many
// came, which is 0 at the end of the stream. A failed read ends the run with
// SHC_MSG_READ_FAILED.
int SHC_CDECL read_backend_stream_bytes(void *buf, int count);

// Return the bytes of rec's immediate, 1, 2 or 4, from the access width in
// rec->flags. SHCASM_SIZE_QUAD ends the run with
// SHCASM_MSG_BAD_OPERAND_SIZE.
int SHC_CDECL operand_size_from_flags(const shcasm_inst_record *rec);

// output_streams.c

// The bytes that the assembly source's buffer has past its buf_size, from R01
// on. R01 gives them to every line. From R03 on only emit_line_directive uses
// them, and moves end past them while it writes a .LINE directive.
#define SHCASM_LINE_DIRECTIVE_ROOM 25

// Return the request's path for a channel: its output_path for the object file
// and the assembly source, and its list_path for the listing. Any other channel
// gets null in a native build, and an unset value in the original.
char *SHC_CDECL get_output_stream_path(int stream_id);

// Open channel ch, 1 to 3, and give it a buffer. The channel's entry in
// g_output_channels holds the file's mode and the buffer's size, except for the
// listing, whose size comes from the request's line width. The object file also
// gets its two relocation buffers. The text channels start with a line of
// spaces and share g_column_starts, which the one opened last keeps. A failed
// open or allocation ends the run with its message.
void SHC_CDECL open_output_stream(short ch);

// Close channel ch's file and free its buffers, with whatever they still hold.
// A failed close ends the run with SHC_MSG_CLOSE_FAILED.
void SHC_CDECL close_output_stream(short ch);

// Give the spool an empty buffer. Layout's passes then record a byte for each
// size they decide, and expansion reads the bytes back in order. They stay in
// memory until the buffer fills, and after that in a temporary file too. A
// failed allocation ends the run with SHC_MSG_MEMORY_OVERFLOW.
void SHC_CDECL allocate_spool_buffer(void);

// Append value's low byte to the spool. A full buffer goes to the temporary
// file first, which the first such write opens. A failed open or write ends the
// run with its message.
void SHC_CDECL record_size_decision_byte(int value);

// Turn the spool from recording to reading, from its first byte. A failed write
// or seek ends the run with its message.
void SHC_CDECL rewind_size_decision_stream(void);

// Return the spool's next byte, sign-extended. Nothing tells the caller that it
// has read past the last byte recorded. A failed read ends the run with
// SHC_MSG_READ_FAILED.
short SHC_CDECL read_spool_byte(void);

// Free the spool's buffer. Its temporary file stays until
// close_and_delete_temp_files.
void SHC_CDECL free_size_decision_stream_buffer(void);

#endif // SHCASM_INPUT_H
