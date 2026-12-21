// SHCPEP writes code to .sub, layout records to .ofb and symbols to
// .asb. SHCASM reads all three.
#ifndef SHCPEP_OUTPUT_H
#define SHCPEP_OUTPUT_H

#include "shcpep_types.h"

// The record writers borrow the streams, records, operands and labels.
// Multibyte fields go out in host order, little-endian on Windows.
// A failed write reports 3303. Every diagnostic below ends the run
// through report_compiler_message. Earlier writes stand.

// The estimated byte offset within g_cur_section. SHCASM settles the
// actual offsets when it relaxes the layout.
extern int g_location_counter;

// Emit g_current_node_list in block order. Dump the list first under
// SHCPEP_TRACE_NODES. Free each block's nodes after writing it. A
// nonempty list leaves g_current_node_list dangling until the next
// optimize_current_node_list clears it.
//
// Skip empty slots and ADD #0 without labels. Drop unreachable records
// and track stack travel. A pool follows BRA, JMP, RTS, RTE, RETURN,
// EXIT, JUMP, BRAF or CASEJMP. Otherwise place it before the record
// behind a BRA. Write the surviving records to .sub and their layout
// records, where present, to .ofb. A split at BRAF writes the .lit
// split byte and advances the counter past the pool. BRAF has no
// .ofb record to carry its size, and neither pass adds a BRA there.
//
// FLABEL writes a LINE to .sub first. Define labels at their estimated
// offsets. Leave g_location_counter and the section's sizes[0] past the
// last record.
void SHC_CDECL emit_backend_record_streams(void);

// Emit just block and its next chain to make room for an allocation.
// Set g_flushed_flag and advance the section offset as above. The caller
// still owns the nodes. Clear the first saved pointer to each SWBGN or
// SWEND visited. Reachability carries over to the next block.
//
// Stack tracking searches from the record's own node here. The full
// pass searches from the head of the block. Suppose MOVI #n,Rn ends
// one node and ADD Rn,R15 opens the next. The full pass finds the MOVI.
// A flush can miss it, even in R13 where the first slot also checks
// the last node loaded. This changes the stack travel that subsequent
// MOV_LOC and MOVA_LC records and pool branches can see.
void SHC_CDECL flush_block_to_output(shcpep_node *block);

// Zeroed templates for the BRA's operand and its single label.
extern shcpep_ea g_ea_template;
extern shcpep_label_ref g_label_ref_template;

// Reserve pool_bytes before rec. Write a BRA over the pool and define
// its target in the current section with sp_before, the stack travel
// on entry to rec. Its new symbol has kind 2 and goes to .asb.
// Leave g_location_counter at that target. The pool size must fit
// a signed short. If no label number remains, report 3016.
void SHC_CDECL emit_branch_around_literal_pool(shcpep_psd *rec,
                                               short pool_bytes, int sp_before);

// Find the symbol for rec's LABEL, CLABEL, DLABEL or FLABEL. Its label
// number must occur in g_label_hash_table. Leave the symbol in
// g_current_symbol with value set to g_location_counter.
//
// Kinds 1 through 5 write a symbol. Kind 5 adds a name. Kind 6 writes the
// end-of-code tag. Kinds 0 and 7 through 14 write nothing. Higher kinds
// report 4710. Clear kind and def_record on return so the closing
// symbol walk skips this definition.
void SHC_CDECL define_label_at_location_counter(shcpep_psd *rec);

// Write g_current_symbol to g_asb_fp in nine bytes. The kind and flags
// share the first byte, followed by the label, section and value.
void SHC_CDECL write_asb_symbol_record(void);

// Append g_current_symbol's name without a tag or NUL. A null name
// writes a zero length. Only the low byte of the length goes out and
// only that many bytes of the name follow.
void SHC_CDECL write_asb_symbol_name(void);

// Mark the end of code symbols with one byte, tag 6.
void SHC_CDECL write_asb_end_code(void);

// Write tag 14 followed by the two 16-bit fields and 32-byte bitmap
// saved from the .asa trailer.
void SHC_CDECL write_asb_trailer_record(void);

// Write tag 13 and the two-byte g_max_label_no after the trailer.
void SHC_CDECL write_asb_label_count_record(void);

// Write the function record for g_current_symbol through the stack
// switch and TRAPA fields. The caller appends the name and remaining
// fields. The low byte of remap_count must equal the list length.
// Write the remaps in reverse .asa order. SHCASM prepends each one
// as it reads, restoring the original order. Free all the nodes without
// clearing remap_list or remap_count. The closing walk writes each
// function once. Repeating it with remaps would follow freed links.
void SHC_CDECL write_asb_function_aux_record(void);

#if SHC_RELEASE >= 5103
// For kinds 7 through 11, insert storage_class after the label number in
// the nine-byte symbol format. If storage_class & 0xe0 is 0x60 or 0x80,
// the four-byte class_value follows. A function uses the same prefix.
void SHC_CDECL write_asb_extended_symbol_record(void);

// Append the two-byte call_count of g_current_symbol's function and
// the first call_count entries of its calls list, ten bytes each. The
// list must have at least that many nodes. Flush every 20 entries.
// Free the entire list without clearing calls or call_count. The
// closing walk writes each list once. A second write with a positive
// count would read freed records.
void SHC_CDECL write_asb_aux_list(void);
#endif

// A .sub record starts with the opcode alone. Its kind selects the
// writer here and never goes into the stream. Only a machine instruction
// checks its operand count against op_count.
typedef struct shcpep_sub_op_info {
    signed char kind;
    unsigned char op_count;
} shcpep_sub_op_info;

SHC_STATIC_ASSERT(sizeof(shcpep_sub_op_info) == 2, shcpep_sub_op_info_size);

#define SHCPEP_SUB_NONE 0
#define SHCPEP_SUB_MACHINE 1
#define SHCPEP_SUB_CASEJMP 2
#define SHCPEP_SUB_CTBL 3
#define SHCPEP_SUB_CENT 4
#define SHCPEP_SUB_LABEL 5
#define SHCPEP_SUB_LINE 6
#define SHCPEP_SUB_OPCODE_ONLY 7
#define SHCPEP_SUB_PSEUDO 8
#define SHCPEP_SUB_ASM 9
#define SHCPEP_SUB_SECTION 10

// The last two entries fall outside the opcode limit.
#define SHCPEP_SUB_OPCODE_LIMIT 0xf2U
extern shcpep_sub_op_info g_sub_op_table[244];

// Each .sub record starts its diagnostics at file 1, line 0. A writer
// with a source position installs it before writing the body. Calls
// pass a final zero that report_compiler_message never reads.
extern short g_sub_err_filno;
extern unsigned short g_sub_err_linno;
extern short g_sub_err_extra;

// Write rec's opcode and body to out. An opcode outside the limit or
// with kind zero reports 4888 before writing anything. An unknown
// nonzero kind reports 4889 after the opcode. The .sub writers below
// start after that byte.
void SHC_CDECL write_sub_record(shc_file *out,
                                const shcpep_psd *rec);

// Write the serial, .swi key, default label, minimum and table entry
// count. The count includes gaps between cases.
void SHC_CDECL write_sub_casejmp_record(shc_file *out,
                                        const shcpep_psd *rec);

// CTBL carries the entry count and break label. Each CENT that follows
// carries just its target label. Each field takes two bytes.
void SHC_CDECL write_sub_ctbl_record(shc_file *out,
                                     const shcpep_psd *rec);
void SHC_CDECL write_sub_cent_record(shc_file *out,
                                     const shcpep_psd *rec);

// Write the label number followed by the stack travel at the label.
void SHC_CDECL write_sub_label_record(shc_file *out,
                                      const shcpep_psd *rec);

// Write the file and line followed by the one-byte line state.
void SHC_CDECL write_sub_line_record(shc_file *out,
                                     const shcpep_psd *rec);

// Write the two-byte section number held in filno.
void SHC_CDECL write_sub_section_record(shc_file *out,
                                        const shcpep_psd *rec);

// Write the position, offset into .asl and declared assembly size.
void SHC_CDECL write_sub_inline_asm_record(shc_file *out,
                                           const shcpep_psd *rec);

// Write the position, serial and both flag bytes, then the operand
// count and the nonnull operands in slot order. SHCASM reads a lone
// operand into slot one. A count mismatch reports 4880 before the
// count goes out.
void SHC_CDECL write_sub_machine_op_record(shc_file *out,
                                           const shcpep_psd *rec);

// MOV_LOC and MOVA_LC leave the frame offset in this immediate's disp.
extern shcpep_ea g_sub_static_ea;

// Write a pseudo-instruction. ENTER and EXIT carry only a position.
// Other opcodes add the serial and their own operands. RETURN, CALL
// and the jumps require an immediate with a label (4883). All but
// RETURN need a temporary too (4884).
//
// A frame move needs both operands and a MOV_LOC load also needs a
// temporary (4885). A register must pair with a frame slot in either order
// (4886). Other operand errors report 4887. An unsupported opcode reports 4888
// after the serial, including FPRSET in R10.
void SHC_CDECL write_sub_instruction_record(shc_file *out,
                                            const shcpep_psd *rec);

// Write the mode byte and the fields it selects. size_code 0, 1 or 2
// sets the immediate width and displacement unit to 1, 2 or 4 bytes.
// A base displacement takes 0 to 15 units and a PC or GBR displacement
// takes 0 to 255. The stream holds the displacement in bytes.
//
// Immediates and GBR displacements carry label lists. With labels, a
// GBR operand needs exactly one SHC_LABEL_GBR_BASE and the displacement
// goes unchecked. A marker past the first zero still satisfies this
// test, even though write_sub_label_list omits it. For example,
// {X, 0} followed by {0x8000, 0} writes just X with count 1.
// Base and PC displacements reject labels. A range or label error
// reports 4881. Misalignment reports 3100.
void SHC_CDECL write_sub_operand(shc_file *out, const shcpep_ea *ea,
                                 char size_code);

// Count SHC_LABEL_GBR_BASE in both words of every node of refs, even
// past a zero word. Return the count as a signed short.
short SHC_CDECL count_label_ref_markers(const shcpep_label_ref *refs);

// Write the four-byte count of words before the first zero in refs,
// then those two-byte words, lab0 before lab1. A null list writes zero.
void SHC_CDECL write_sub_label_list(shc_file *out,
                                    const shcpep_label_ref *refs);

// Write all size bytes from buf or report 3303 at the current .sub
// position. The stream and buffer must be nonnull and size positive.
void SHC_CDECL write_sub_bytes(shc_file *out, const void *buf,
                               int size);

extern shc_file *g_ofb_cur_fp;

// Select fp as g_ofb_cur_fp even if rec has no .ofb record. Write a
// layout record only for the opcodes below. location is the estimated
// section offset at rec. The low 16 bits of pool_size give the byte
// count of the following literal pool where the format carries one.
void SHC_CDECL write_ofb_record(shc_file *fp, shcpep_psd *rec, int location,
                                short pool_size);

// Each .ofb writer uses g_ofb_cur_fp and includes the opcode. Except
// for labels, CTBL and ASM, the estimated code size follows in one byte.
// Sizing ENTER with a symbolic sp= can change g_current_symbol.

// MOV_LOC takes the frame offset from operand two on a store and
// operand one on a load. MOVA_LC takes it from operand one. Both record
// the stack travel and flag a register operand of R0.
void SHC_CDECL write_ofb_mov_loc_record(shcpep_psd *rec);
void SHC_CDECL write_ofb_mova_lc_record(shcpep_psd *rec);

// Write the flags and immediate of MOVI or FMOV_IMM. Here and in the
// next two writers, the first operand's value takes four bytes. Then
// come a four-byte count and all nonzero label words in list order.
// A zero skips just that word, even inside a pair.
void SHC_CDECL write_ofb_immediate_record(shcpep_psd *rec);

// Write location and the first operand of CALL, JUMPT, JUMPF, MOVA_PC
// or MOVA_FC. Only JUMPT and JUMPF write misc before location.
void SHC_CDECL write_ofb_label_operand_record(shcpep_psd *rec,
                                              int location);

// Write location and the first operand of RETURN or JUMP, followed
// by the pool size.
void SHC_CDECL write_ofb_jump_record(shcpep_psd *rec, int location,
                                     short pool_size);

// Write LABEL, CLABEL, DLABEL or FLABEL with just the label number.
void SHC_CDECL write_ofb_label_record(shcpep_psd *rec);

// Write CASEJMP with location in place of the .sub serial.
void SHC_CDECL write_ofb_casejmp_record(shcpep_psd *rec,
                                        int location);

// Write CTBL's size in bytes, four per entry, followed by location.
void SHC_CDECL write_ofb_ctbl_record(shcpep_psd *rec,
                                     int location);

// Write RTE, BRA, JMP or RTS with location, pool size and just the
// delay-slot bit of flg.
void SHC_CDECL write_ofb_transfer_record(shcpep_psd *rec, int location,
                                         short pool_size);

// ENTER ends after its size. EXIT adds location and pool size.
void SHC_CDECL write_ofb_enter_record(shcpep_psd *rec);
void SHC_CDECL write_ofb_exit_record(shcpep_psd *rec, int location,
                                     short pool_size);

// Write ASM with location and the declared assembly size. Only .sub
// carries the offset into .asl.
void SHC_CDECL write_ofb_inline_asm_record(shcpep_psd *rec,
                                           int location);

// In R10 write FADD, FSUB, FMUL or FDIV with location. Later releases
// write FPRSET here, with the flag bits .sua preserves in place of
// location.
void SHC_CDECL write_ofb_fp_record(shcpep_psd *rec, int location);

#endif // SHCPEP_OUTPUT_H
