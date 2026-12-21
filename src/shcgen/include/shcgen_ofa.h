// OFA, the records SHCASM lays out the code from when optimization is off
// (ofa_writer.c). Most records are the opcode, a byte of
// compute_record_code_size's estimate, which counts no pool, and the fields
// each writer below names. In them lc is the section's location before the
// record, and pool_size the bytes reserved for a literal pool after it, of
// which a record keeps the low 16 bits. A failed write reports
// SHCGEN_MSG_WRITE_FAILED, which ends the run.
#ifndef SHCGEN_OFA_H
#define SHCGEN_OFA_H

#include "shcgen_state.h"

// The stream write_ofa_record writes to, its fp argument.
extern shcgen_file *g_ofa_cur_fp;

// Write rec's OFA record to fp, which g_ofa_cur_fp keeps for the writers
// below. An opcode that has no writer writes nothing.
void SHC_CDECL write_ofa_record(shcgen_file *fp, shcgen_psd *rec, int lc,
                                short pool_size);

// MOV_LOC's record holds rec->flg's bits, a flags byte, the frame offset and
// rec->sptravel. The flags byte holds rec->misc's top two bits,
// SHCGEN_MOV_LOC_STORE among them, and the flags of the register moved. A
// store has its frame slot in the second operand, and a load in the first.
void SHC_CDECL write_ofa_mov_loc_record(shcgen_psd *rec);

// MOVA_LC's record holds a flags byte, rec->flg's bits and whether the
// destination is R0. The frame offset and rec->sptravel follow.
void SHC_CDECL write_ofa_mova_lc_record(shcgen_psd *rec);

// A MOVI's or FMOV_IMM's record holds a flags byte, then the value, disp with
// its labels. A MOVI's flags are rec->flg's bits. An FMOV_IMM's are
// SHCGEN_IN_DELAY_SLOT and whether its work register isn't R0.
void SHC_CDECL write_ofa_immediate_record(shcgen_psd *rec);

// This writer takes CALL, JUMPT, JUMPF, MOVA_PC and MOVA_FC. A conditional
// jump's rec->misc follows the size byte. lc and the target, disp with its
// labels, come next.
void SHC_CDECL write_ofa_label_operand_record(shcgen_psd *rec,
                                              int lc);

// A RETURN's or JUMP's record holds lc and the first operand, disp with its
// labels, then pool_size.
void SHC_CDECL write_ofa_jump_record(shcgen_psd *rec, int lc, short pool_size);

// A label's record holds first.label, with no size byte.
void SHC_CDECL write_ofa_label_record(shcgen_psd *rec);

// CASEJMP's record holds lc, then rec->filno, rec->linno, rec->first.value and
// rec->second.value. emit_switch_jump_table fills them with the switch's .swi
// key, the default label, the lowest case and the entry count.
void SHC_CDECL write_ofa_casejmp_record(shcgen_psd *rec, int lc);

// CTBL's record holds the table's size, four bytes for each of rec->filno
// entries, then lc. The record has no size byte.
void SHC_CDECL write_ofa_ctbl_record(shcgen_psd *rec, int lc);

// An RTE's, BRA's, JMP's or RTS's record holds lc and pool_size, then
// rec->flg's SHCGEN_IN_DELAY_SLOT bit.
void SHC_CDECL write_ofa_transfer_record(shcgen_psd *rec, int lc,
                                         short pool_size);

// ENTER's record holds the opcode and the size byte alone.
void SHC_CDECL write_ofa_enter_record(shcgen_psd *rec);

// EXIT's record holds lc, then pool_size.
void SHC_CDECL write_ofa_exit_record(shcgen_psd *rec, int lc, short pool_size);

// ASM's record holds lc and rec->second.asm_size, the body's size or 0 when
// unknown, with no size byte. SUA's record locates the body's text.
void SHC_CDECL write_ofa_asm_record(shcgen_psd *rec, int lc);

// The record of R10's FADD, FSUB, FMUL or FDIV holds the size byte, then lc.
// From R26 the writer serves FPRSET, opcode 0x2e, with rec->flg's bits in
// place of lc.
void SHC_CDECL write_ofa_fp_record(shcgen_psd *rec, int lc);

#endif // SHCGEN_OFA_H
