// The #pragma records in SHCPREP's token stream (output/pragma_output.c,
// r03/pragma_aligndata32.c) and the assembly bodies in the .asl file
// (directive/pragma_inline.c).
#ifndef SHCPREP_PRAGMA_OUTPUT_H
#define SHCPREP_PRAGMA_OUTPUT_H

#include "shcprep_pragma.h"

// A kind byte follows 'p' in every pragma record. These kinds differ
// from the keyword codes the parser dispatches on.
#define SHCPREP_PRAGMA_REC_TAG 'p'
#define SHCPREP_PRAGMA_REC_INTERRUPT 1
#define SHCPREP_PRAGMA_REC_ASM 2
#define SHCPREP_PRAGMA_REC_SECTION 3
#define SHCPREP_PRAGMA_REC_INLINE 4
#define SHCPREP_PRAGMA_REC_INLINE_ASM 5
#define SHCPREP_PRAGMA_REC_GBR_BASE 6
#define SHCPREP_PRAGMA_REC_GBR_BASE1 7
#define SHCPREP_PRAGMA_REC_NOREGSAVE 8
#define SHCPREP_PRAGMA_REC_NOREGALLOC 9
#define SHCPREP_PRAGMA_REC_REGSAVE 10
#define SHCPREP_PRAGMA_REC_ABS16 11
#define SHCPREP_PRAGMA_REC_INLINE_ASM_BODY 12
#define SHCPREP_PRAGMA_REC_GLOBAL_REGISTER 13
#define SHCPREP_PRAGMA_REC_ALIGNDATA8 14
#if SHC_RELEASE >= 5101
#define SHCPREP_PRAGMA_REC_ALIGNDATA32 15
#endif

extern char g_pragma_rec_tag[];

// Multibyte fields use host byte order. Each list writer borrows the
// nodes from head through the last link. It counts them in a signed short
// and flushes one record if the count is positive.
//
// The 2-byte count precedes the entries in list order. Before R31, each
// name is a 2-byte identifier. From R31 on a name starts with a 2-byte
// part count followed by a 2-byte identifier for each part. Only
// inline_asm keeps a single identifier without a part count.

// The interrupt record stores one sp code, even when several option bits
// describe the operand.
#define SHCPREP_SP_CODE_NONE 0
#define SHCPREP_SP_CODE_NUMBER 2
#define SHCPREP_SP_CODE_SYMBOL 4
#define SHCPREP_SP_CODE_ADDRESS 5

// Write the interrupt functions. After each name a 1-byte sp code
// selects no operand (SHCPREP_SP_CODE_NONE), a 4-byte integer
// (SHCPREP_SP_CODE_NUMBER), a 2-byte ID (SHCPREP_SP_CODE_SYMBOL) or its
// address (SHCPREP_SP_CODE_ADDRESS, also two bytes). A 1-byte tn flag
// follows the operand. A set flag adds a 4-byte value.
void SHC_CDECL
emit_pragma_interrupt_list(shcprep_pragma_interrupt *head);

// Append g_input_line_buf to the asm body in g_asm_stream and add its
// byte count to g_asmb_body_len. A zero g_asmb_size_pos starts a block.
// Take the header numbers from g_asmb_tail and leave g_asmb_size_pos
// at the length field for the caller to fill in at the block's end.
void SHC_CDECL write_asm_source_line(void);

// Append an inline_asm line by the same rule, taking the header numbers
// from g_cur_inlasm. The first line requires a current function.
// Replace the first g_inlasm_col_offset bytes, which precede the body,
// with spaces. Then clear the offset and, if a function is current,
// clear its in_first_line flag.
void SHC_CDECL write_inlasm_source_line(void);

// Write the .asl byte offset at #pragma asm and the declared size in
// bytes, or zero for an omitted size. Both fields take four bytes. An
// empty block still gets this record but has no header at body_offset.
void SHC_CDECL emit_pragma_asm_block(int body_offset,
                                     int declared_size);

// Write the functions named by #pragma inline.
void SHC_CDECL emit_pragma_inline_list(shcprep_pragma_name *head);

// Write the inline_asm functions. Each identifier carries its declared
// size in four bytes, zero when omitted. Each body's offset comes later,
// in emit_inlasm_body_offset's record under the same identifier.
void SHC_CDECL emit_pragma_inlasm_list(shcprep_inline_asm *head);

// Write the low two bytes of sym_id and the 4-byte .asl offset of the
// 10-byte header before its inline_asm body.
void SHC_CDECL emit_inlasm_body_offset(int sym_id, int body_offset);

// Write the variables for gbr_base or gbr_base1. The low 16 bits of
// mode select gbr_base at SHCPREP_GBR_BASE and gbr_base1 at
// SHCPREP_GBR_BASE1. Any other value reports SHCPREP_MSG_BAD_GBR_MODE
// and ends the run with SHC_STAGE_STATUS_INTERNAL even for an empty
// list.
void SHC_CDECL emit_pragma_gbr_list(shcprep_pragma_gbr *head, short mode);

// Write the functions for noregsave, noregalloc or regsave. The low
// byte of attr must hold exactly one of their SHCPREP_ATTR bits. Any
// other value reports SHCPREP_MSG_BAD_REGISTER_ATTRIBUTE and ends the
// run with SHC_STAGE_STATUS_INTERNAL even for an empty list.
void SHC_CDECL emit_pragma_attr_list(shcprep_pragma_attr *head, char attr);

// Write the variables named by #pragma abs16.
void SHC_CDECL emit_pragma_abs16_list(shcprep_pragma_name *head);

// Write each global variable's name followed by its 1-byte register
// code.
void SHC_CDECL
emit_pragma_global_registers(shcprep_global_register *head);

// Write the variables named by #pragma aligndata8.
void SHC_CDECL emit_pragma_aligndata8_list(shcprep_pragma_name *head);

#if SHC_RELEASE >= 5101
// Write the variables named by #pragma aligndata32.
void SHC_CDECL emit_pragma_aligndata32_list(shcprep_pragma_name *head);
#endif

#endif // SHCPREP_PRAGMA_OUTPUT_H
