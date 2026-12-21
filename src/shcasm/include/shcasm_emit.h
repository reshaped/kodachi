// The final pass. It reads the backend's records, has the pseudo-ops expanded
// and the instructions scheduled, and writes each record out as an object
// record, assembly source and listing text.
#ifndef SHCASM_EMIT_H
#define SHCASM_EMIT_H

#include "shcasm_types.h"

// The header of an .asl block. text_len counts the bytes of text after it. The
// file packs these fields into ten bytes. Only this struct pads text_len to a
// boundary of 4.
typedef struct shcasm_emit_inline_hdr {
    short file_no;
    short line_no;
    short list_no;
    short pad_06;
    int text_len;
} shcasm_emit_inline_hdr;

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcasm_emit_inline_hdr) == 0x0c &&
                      SHC_OFFSETOF(shcasm_emit_inline_hdr, text_len) == 0x08,
                  shcasm_emit_inline_hdr_layout);
#endif

// Write out the relocations staged so far once the section's object data is
// within SHCASM_RELOC_FLUSH_MARGIN bytes of SHCASM_RELOC_FLUSH_LIMIT.
#define FLUSH_LONG_SECTION_DATA()                                              \
    do {                                                                       \
        if (g_section_data_bytes + SHCASM_RELOC_FLUSH_MARGIN >                 \
            SHCASM_RELOC_FLUSH_LIMIT) {                                        \
            flush_reloc_records();                                             \
        }                                                                      \
    } while (0)

// Append value to the object file in the target's byte order, and advance the
// location past it. size is an SHC_SIZE_ code, and swapped an unsigned int to
// swap the bytes in.
#define APPEND_TARGET_VALUE(value, swapped, size)                              \
    do {                                                                       \
        if ((char)g_request->little_endian == 0) {                             \
            CURRENT_LOCATION +=                                                \
                append_sized_value_to_data_record(&(value), (size));           \
        } else {                                                               \
            byte_swap_value(&(swapped), &(value), (size));                     \
            CURRENT_LOCATION +=                                                \
                append_sized_value_to_data_record(&(swapped), (size));         \
        }                                                                      \
    } while (0)

// g_backend_record_input holds .sua or .sub while g_backend_stream_stage is 0,
// and .sud once it is 1. g_text_aux_input is .asl, which only assembly output
// opens.
extern int g_backend_stream_stage;
extern shc_file *g_text_aux_input;
// The entry of g_expand_queue that read_next_backend_record returns next.
extern int g_expand_read_idx;
// 1 while a scheduler reads the records.
extern int g_sched_active;
// Nothing reads g_sched_block_state.
extern int g_sched_block_state;
// 1 when the last record read was a branch with a delay slot.
extern int g_prev_was_branch;
// 1 from an inline block with text to the next label or section. A second
// block before either gets a label of its own.
extern int g_inline_consecutive;
// The last constant that a MOVI put in a register. An ADD or SUB of a register
// to R15 is taken to move R15 by it.
extern int g_debug_sp_delta;
// An int of 0, the item that a DZ record fills with.
extern int g_zero_const_value;
// The position of the last LINE record. A function's label takes it.
extern short g_last_stmt_file;
extern unsigned short g_last_stmt_line;

// The instruction that waits for the branch whose delay slot it fills. A second
// one waits while a scheduler still holds the first one's branch.
extern shcasm_inst_record g_delay_slot_rec;
extern shcasm_inst_record g_delay_slot_next;
// The section record that ended a scheduler's input. Once the scheduler has no
// more to give, read_next_backend_record returns it.
extern shcasm_inst_record g_deferred_section_rec;

// A section's type for .SECTION, by its kind.
extern char *g_section_type_names[];
// The comment beside a label, by the LABEL_COMMENT_ numbers of
// record_stream.c.
extern char *g_label_comment_prefixes[];
// The comment of a LINE record, by its statement kind.
extern char *g_stmt_comment_names[];
// A runtime routine's name, by its bit in an aux record's rtlib_bits.
extern char *g_rtlib_names[];
// Where SHCASM_TRACE_SCHEDULER writes the SH-4 scheduler's trace.
extern const char g_debug_file_name[];

// Directives and the other text the pass writes. Every g_str_hex_ string is
// "H'". Each place that writes one has its own.
extern char g_str_rb[];
extern char g_str_section[];
extern char g_str_end[];
extern char g_str_rtlib_header[];
extern char g_str_space_underscore[];
extern char g_str_frame_size[];
extern char g_str_file_comment[];
extern char g_str_line_comment[];
extern char g_str_line_dir[];
extern char g_str_comma_space[];
extern char g_str_comma_zero[];
extern char g_str_res[];
extern char g_str_data[];
extern char g_str_datab[];
extern char g_str_data_b_0[];
extern char g_str_data_b_1[];
extern char g_str_sdata[];
extern char g_str_align_0[];
extern char g_str_align_1[];
extern char g_str_align4[];
extern char g_str_align8[];
extern char g_str_align16[];
extern char g_str_align32[];
extern char g_str_hex_0[];
extern char g_str_hex_1[];
extern char g_str_hex_2[];
extern char g_str_hex_3[];
extern char g_str_hex_4[];
extern char g_str_hex_5[];
extern char g_str_hex_6[];
extern char g_str_hex_7[];
extern char g_str_hex_8[];
extern char g_str_hex_9[];
extern char g_str_hex_10[];
extern char g_str_hex_11[];

// Write out the rest of the record stream, then close the pass's inputs. The
// caller has opened them and g_output_channels. Each section's numbers and
// counters end up in its shcasm_section_obj.
//
// SHCASM_TRACE_SCHEDULER traces the SH-4 scheduler for the whole pass, into
// g_debug_file_name from R31 on. A failed open or close of that file goes
// unnoticed, and the trace is then written through a null stream. R26 and R28
// never open one, so theirs always is.
void SHC_CDECL emit_final_record_stream(void);

// Fill rec with the next record to emit and return rec, or return null at the
// end. The emitter passes bypass_sched 0. An optimizing run's code then comes
// from a scheduler, unless -extra=asm's SHCASM_NO_SCHEDULING is set. The
// scheduler calls back with bypass_sched 1 for its input. From R26 on it is the
// SH-4's own for that CPU, and any other has the pipeline scheduler.
//
// A pseudo-op is returned as the instructions it expands into, one a call. An
// instruction for a delay slot waits in g_delay_slot_rec, and the next record
// is returned in its place. Its branch finds a NOP there when nothing waits. An
// optimizing run skips LINE, BBGN, BEND, SWBGN and SWEND records. A section
// record ends the scheduler's input with null, and the emitter's call returns
// it later. .sud follows .sua or .sub without a break.
//
// The caller clears rec first. Reading a CASEJMP leaves its table in the
// stream for expand_switch_jump.
shcasm_inst_record *SHC_CDECL read_next_backend_record(
    shcasm_inst_record *rec, int bypass_sched);

// Switch to the section whose kind number is rec's file_no, in the part that
// rec's opcode names: PROGRAM, CONST, DATA or BSS. The GBR sections take DATA
// whatever the opcode, and rec's opcode then becomes DATA. The old section's
// numbers and counters go to its shcasm_section_obj, and the new one's come
// from its own. Assembly output gets a .SECTION directive with the section's
// alignment.
void SHC_CDECL handle_section_change_record(shcasm_inst_record *rec);

// Define the label of rec's label_id. Code is first padded to the label's
// address, which layout set. The listing or the assembly output gets the label
// and a comment for its kind. A function's comment has its name, its frame's
// size in bytes and the runtime routines it calls. A frame whose size
// overflows an int reports SHCASM_MSG_FRAME_OVERFLOW, which exits.
void SHC_CDECL emit_label_definition(shcasm_inst_record *rec);

// Write a DZ record, which the stream holds as a size and a count of zero
// items. Object output puts more than one item in a repeat record. A count of
// 0 still writes one item there, and the location doesn't advance. What
// follows then lies one item past its address. rec is not used.
void SHC_CDECL emit_zero_fill_data(shcasm_inst_record *rec);

// Write a DC record, which the stream holds as a size, a count, and that many
// items. Each item has a value and the labels to add to it. Only a long can
// hold labels in object output. A byte or a word with labels reports
// SHCASM_MSG_NARROW_RELOC_DATA, which exits. rec is not used.
void SHC_CDECL emit_initialized_data(shcasm_inst_record *rec);

// Read count labels of an item from the stream into the list at head, two to a
// node. The nodes after head come from pool_alloc,
// and the caller frees them.
void SHC_CDECL read_data_label_refs(short count, shcasm_label_ref *head);

// Reserve the space of a DS record, which the stream holds as a size and a
// count of items. Object output writes nothing for it. rec is not used.
void SHC_CDECL emit_reserve_space_data(shcasm_inst_record *rec);

// Write a DSTR record, which the stream holds as a length and that many bytes.
// In text, printable characters go into .SDATA strings and the others into
// .DATA.B lists. A string that fills its line goes on in a new .SDATA, and a
// quote inside a string is doubled. rec is not used.
void SHC_CDECL emit_string_data(shcasm_inst_record *rec);

// Advance the code by pad_bytes, with NOPs in object output and .ALIGN
// align_val in text. pad_bytes must be 1 to 31, or 1 to 15 in R10. Any other
// value reports SHCASM_MSG_BAD_ALIGNMENT_FILL, which exits. Before R04 each NOP
// goes out as a short in the host's byte order, so a little-endian host writes
// 0x0900 for the target's 0x0009.
void SHC_CDECL emit_alignment_fill(int align_val, int pad_bytes);

// Write "; File name, Line n" and rec's statement kind as a comment. It goes to
// assembly output, or to an object listing that shows no source. An optimizing
// run writes it only with SHCASM_SOURCE_COMMENTS. A file_no of 0 writes
// nothing.
void SHC_CDECL emit_source_line_comment(shcasm_inst_record *rec);

// Write .LINE "path",line_no to the assembly output. The path of file_no's file
// is made absolute when that takes at most 224 characters.
void SHC_CDECL emit_line_directive(int file_no, int line_no);

// Copy rec's block of inline assembly from .asl into the assembly output, and
// advance the code past it. Object output reports
// SHCASM_MSG_INLINE_ASM_IN_OBJECT, which exits. .ALIGN 4 follows the text. A
// block whose size the source doesn't declare counts as SHCASM_ASM_RESERVE
// bytes.
void SHC_CDECL emit_inline_block(shcasm_inst_record *rec);

#endif // SHCASM_EMIT_H
