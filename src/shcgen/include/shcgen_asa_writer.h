// ASA, the labels and the function and extern records that SHCGEN writes for
// SHCPEP and SHCASM (asa_writer.c). src/common/shc_backend.h has the
// records' kinds, and shcgen_asa.h what a function's record carries.
//
// Every write here goes through write_bytes_or_fail, so a failed one reports
// SHCGEN_MSG_WRITE_FAILED, which ends the run.
#ifndef SHCGEN_ASA_WRITER_H
#define SHCGEN_ASA_WRITER_H

#include "shcgen_state.h"

// write_asa_record's request for the remaining globals and the trailer.
#define SHCGEN_ASA_FINISH_GLOBALS 16

// The trailer's counts of the symbols the file defines and leaves to
// others.
extern short g_asa_defined_count;
extern short g_asa_external_count;

// Write the ASA records of kind, an SHC_AS_ tag or SHCGEN_ASA_FINISH_GLOBALS.
// symx is the code label for SHC_AS_FUNCTION_LABEL to SHC_AS_NAMED_LABEL, and
// the data symbol for SHC_AS_CONST_LABEL to SHC_AS_BSS_LABEL. No other kind
// reads symx. SHC_AS_END_CODE, SHC_AS_TRAILER and SHC_AS_LABEL_COUNT each write
// the record of that name. SHCGEN_ASA_FINISH_GLOBALS has
// write_asa_global_records write the function and extern records, then the
// trailer. Any other kind reports SHCGEN_MSG_BAD_ASA_KIND, which ends the run:
// SHC_AS_EXTERN_OBJECT, SHC_AS_EXTERN_FUNCTION and SHC_AS_FUNCTION go to
// write_asa_function_or_extern_record alone.
void SHC_CDECL write_asa_record(short kind, short symx);

// Write the ASA record of symbol symx. kind is SHC_AS_FUNCTION for a
// function whose body SHCGEN generated, or SHC_AS_EXTERN_OBJECT or
// SHC_AS_EXTERN_FUNCTION for an extern. A function's record takes its
// frame sizes, register masks and remaps from g_aux_records[func_index].
// It takes end_serial, used_routines and r0_var_reg from there too, and
// from R03 the function's calls. Its sp= and tn= settings come from the
// symbol's interrupt record.
void SHC_CDECL write_asa_function_or_extern_record(short kind, short symx);

// Write the trailer record: kind in one byte, g_asa_defined_count and
// g_asa_external_count in two bytes each, and g_used_routine_bits whole.
// Each bit set in g_used_routine_bits is a runtime routine some function
// uses, and g_asa_external_count gains one for each before it is written.
void SHC_CDECL write_asa_trailer_record(signed char kind);

// Write the ASA label of data symbol symx, of kind SHC_AS_CONST_LABEL,
// SHC_AS_DATA_LABEL or SHC_AS_BSS_LABEL. Its offset is that stream's counter
// in g_current_section, which the SUD writer has aligned. A symbol in either
// GBR base takes data_loc, even as a constant. From R03 on the record also has
// the symbol's type, and the size of a struct or an array.
void SHC_CDECL write_asa_data_label_record(short kind, short symx);

#if SHC_RELEASE >= 5101
// The bits of write_asa_symbol_flags's byte. ASA_REFERENCE is
// SHCGEN_EXTRA_ASA_REFERENCE, and ASA_STRING_INIT SHCGEN_EXTRA_STRING_INIT.
#define ASA_REFERENCE 0x02
#define ASA_ALIGN8 0x04
#define ASA_ALIGN32 0x10
#define ASA_STRING_INIT 0x80

// Write symbol sym_index's flags byte, which follows its attribute byte
// and precedes its reg byte. R01 sets only ASA_ALIGN8 and ASA_ALIGN32.
// R03 and later add ASA_REFERENCE and ASA_STRING_INIT.
void SHC_CDECL write_asa_symbol_flags(int sym_index);
#endif

// Write code label symx as an ASA record of kind, one of
// SHC_AS_FUNCTION_LABEL to SHC_AS_NAMED_LABEL. The record holds
// g_current_section->id and g_current_section->location, SHCGEN's
// estimate of the label's byte offset in the section. A named label's
// record carries its name too. A function label's name comes later, in
// the function's own record.
void SHC_CDECL write_asa_code_label_record(short kind, short symx);

// Write the END_CODE record, kind alone. It separates the code labels
// from the function and extern records. SHCPEP reads on past it, to the
// LABEL_COUNT record that ends ASA.
void SHC_CDECL write_asa_end_code_record(char kind);

// Write the LABEL_COUNT record that ends ASA: kind, then the low 16 bits
// of g_request->label_count.
void SHC_CDECL write_asa_label_count_record(char kind);

// Write name as a length byte, then that many bytes without a NUL. The length
// is the low byte of name's. A null name, which SYM gives a symbol whose name
// is empty, writes a length of 0 alone.
void SHC_CDECL write_asa_symbol_name(const char *name);

// Write attr's low six bits, its GBR, ABS16 and register attributes, as
// one byte. SHCGEN_ATTR_ALIGN8 and SHCGEN_ATTR_SKIP_BODY stay out. From
// R01, write_asa_symbol_flags gives the alignment a byte of its own.
void SHC_CDECL write_asa_attribute_byte(unsigned char attr);

// Write the ASA records write_asa_record passes on. A data label, of kind
// SHC_AS_CONST_LABEL, SHC_AS_DATA_LABEL or SHC_AS_BSS_LABEL, goes to
// write_asa_data_label_record for symbol symx. For SHCGEN_ASA_FINISH_GLOBALS,
// which comes after ILB's last function, each function with a body gets its
// record, and so does each extern but a builtin. The trailer follows.
// g_asa_defined_count counts the global symbols, and g_asa_external_count the
// extern records.
void SHC_CDECL write_asa_global_records(short kind, short symx);

#endif // SHCGEN_ASA_WRITER_H
