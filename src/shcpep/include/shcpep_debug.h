// SHCPEP's record and memory dumps go to standard output. The dumps
// borrow their inputs and ignore print errors.
#ifndef SHCPEP_DEBUG_H
#define SHCPEP_DEBUG_H

#include "shcpep_types.h"

// On x86 this covers an entire operand. On a 64-bit host only the
// first four bytes of the label pointer fit.
#define SHCPEP_EA_TRACE_BYTES 12

// The dump indexes these names by the full opcode byte. Even some live
// opcodes print as NON. INPORT is the original spelling of IMPORT.
extern const char *g_psd_op_names[256];
extern char g_fmt_base_next_block[];
extern char g_fmt_base_next_node[];
extern char g_fmt_psd_dump_hdr[];
extern char g_fmt_psdop[];
extern char g_fmt_psdflg[];
extern char g_fmt_psdmisc[];
extern char g_fmt_psdtmp[];
extern char g_fmt_psdsptravel[];
extern char g_fmt_psdexpno[];
extern char g_fmt_psdfilno[];
extern char g_fmt_psdlinno[];

// Follow next_block from block and next within each block. Print all
// 15 slots of every node, including those past psd_count. A dummy shows
// only the common fields. CASEJMP, CTBL, CENT, labels and LINE have
// their own dumps. Every other opcode gives a position and operands.
void SHC_CDECL dump_node_list_debug(shcpep_node *block);

// Print the nonnull operands of rec in slot order. A lone second
// operand prints as operand 1. Return zero.
int SHC_CDECL dump_psd_operands(shcpep_psd *rec);

extern char g_fmt_ea_table[];
extern char g_fmt_ea_non[];
extern char g_fmt_ea_regd[];
extern char g_fmt_ea_idreg[];
extern char g_fmt_ea_prdec[];
extern char g_fmt_ea_poinc[];
extern char g_fmt_ea_cregd[];
extern char g_fmt_ea_sregd[];
extern char g_fmt_ea_imm[];
extern char g_fmt_ea_disp[];
extern char g_fmt_ea_index[];
extern char g_fmt_ea_idpc[];
extern char g_fmt_ea_dspgbr[];
extern char g_fmt_ea_idxgbr[];
extern char g_fmt_ea_abs[];
extern char g_fmt_eabase[];
extern char g_fmt_eaindex[];
extern char g_fmt_eamisc[];
extern char g_fmt_eadisp[];
extern char g_fmt_labtbl_no[];
extern char g_fmt_labno1[];
extern char g_fmt_labno2[];

// Print ea under operand number index. Mode zero prints just its name
// and returns zero. Other modes print the base, index, misc byte,
// displacement and label list. Modes above 13 have no printed name.
// For nonzero modes the original leaves the result unspecified and
// the native build returns zero.
int SHC_CDECL dump_ea_operand(shcpep_ea *ea, int index);

// Number the nodes of ea's label list from 1 and print both words of
// each node, including zeros.
void SHC_CDECL dump_ea_label_list(shcpep_ea *ea);

extern char g_fmt_cas_first[];
extern char g_fmt_cas_deflab[];
extern char g_fmt_cas_min[];
extern char g_fmt_cas_range[];
extern char g_fmt_ctb_caseno[];
extern char g_fmt_ctb_swexit[];
extern char g_fmt_ctb_labno[];
extern char g_fmt_psddmy1[];
extern char g_fmt_psddmy2[];
extern char g_fmt_lin_filno[];
extern char g_fmt_lin_linno[];
extern char g_fmt_lin_state[];
extern char g_fmt_lin_dmy1[];
extern char g_fmt_lin_dmy3[];
extern char g_fmt_lab_labno[];
extern char g_fmt_lab_filno[];

// Print the CASEJMP's .swi key as psdfirst, then its default label,
// minimum and entry count. The text says max-min for a count that
// includes both endpoints and any gaps.
void SHC_CDECL dump_casejmp_record(shcpep_psd *rec);

// Print filno, linno and the label slot for either CTBL or CENT.
// The count and break label belong to CTBL, the target to CENT.
void SHC_CDECL dump_case_table_record(shcpep_psd *rec);

// Print a LINE's position and state or a label's number and position.
// Both dumps include the unused bytes of the inline payload.
void SHC_CDECL dump_line_record(shcpep_psd *rec);
void SHC_CDECL dump_label_record(shcpep_psd *rec);

extern char g_fmt_hex_null_ref[];
extern char g_fmt_hex_addr[];
extern char g_fmt_hex_title[];
extern char g_fmt_hex_byte[];
extern char g_fmt_hex_pad[];
extern char g_fmt_hex_char[];
extern char g_fmt_hex_dot[];
extern char g_fmt_hex_nl[];

// Print ptr and title, then len bytes at 16 per line. A zero length
// gives one padded line. A null ptr prints a notice instead and returns
// zero. Otherwise the original leaves the result unspecified and the
// native build returns zero.
int SHC_CDECL dump_memory_hex(void *ptr, const char *title,
                              int len);

// Print len bytes from ptr in hex, pad to 18 byte positions and print
// the characters. The bytes 0x20 to 0x5f, 0x61 to 0x7d and 0xa1 to
// 0xdf (Shift JIS half-width katakana) print literally. All others
// print as dots, including the backtick and tilde. Return zero.
int SHC_CDECL dump_hex_line(int len, unsigned char *ptr);

#endif // SHCPEP_DEBUG_H
