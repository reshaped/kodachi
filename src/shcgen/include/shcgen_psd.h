// PSD records, SHCGEN's pseudo-instructions. A caller fills one (psd_fill.c)
// and passes it to emit_psd_record, or emits an op with its operands through
// emit_psd_for_node or emit_psd_instruction. emit_psd_record drops what can't
// be reached, writes the rest to SUA, ASA and OFA, and advances the section's
// location by compute_record_code_size's estimate.
#ifndef SHCGEN_PSD_H
#define SHCGEN_PSD_H

#include "shcgen_state.h"

// Each PSD opcode's size in bytes before relaxation, its class for
// delete_unreachable_record, and how far a call of each runtime routine moves
// the stack, by the routine's label.
extern short g_op_code_size_table[];
extern signed char g_op_reachability_class[];
extern int g_routine_stack_adjust[];

// 1 between a record that ends reachable code and the next label.
extern int g_in_unreachable_code;
// g_sptravel at the record being considered for a literal pool, from R26 on.
// The label past a pool's branch records it.
extern int g_pool_label_sptravel;
// Whether the function's EXIT or RETURN was dropped as unreachable.
extern signed char g_exit_record_dropped;
extern signed char g_return_record_dropped;

// Fill every field of rec. ea1 and ea2 are taken by reference: nothing is
// allocated or freed. sptravel is kept for every op. tmp, the work register, is
// kept for MOV_LOC, MOVA_LC, CALL, JUMP, JUMPT, JUMPF, MOVA_FC and FMOV_IMM,
// and any other op gets -1.
void SHC_CDECL fill_psd_record(shcgen_psd *rec, unsigned char op,
                               signed char flg, signed char misc,
                               unsigned int expno, short filno,
                               unsigned short linno, shcgen_ea *ea1,
                               shcgen_ea *ea2, int sptravel, signed char tmp);

// Fill rec as op's record, a CASEJMP, for a switch. The record has no
// source position, so filno carries switch_key, the switch's .swi key, and
// linno default_label. first.value gets minimum, the smallest case.
// second.value gets span, the count of values from there to the largest
// case, gaps included. rec's sptravel and tmp keep what they held, since
// SUA's CASEJMP record holds neither.
void SHC_CDECL fill_casejmp_record(shcgen_psd *rec, unsigned char op,
                                   unsigned char flg, unsigned char misc,
                                   unsigned int serial, short switch_key,
                                   unsigned short default_label, int minimum,
                                   int span);

// Fill rec, cleared, as op's record. A CTBL gets count entries and labno as
// its break label. A CENT gets labno as its target.
void SHC_CDECL fill_case_table_record(shcgen_psd *rec, unsigned char op,
                                      short count, short labno);

// Each of these three clears rec and sets op. fill_line_record sets filno,
// linno and first.state, the line's kind. fill_asm_record sets filno, linno,
// first.body_offset and second.asm_size. fill_section_record puts the
// section's ID in filno.
void SHC_CDECL fill_line_record(shcgen_psd *rec, unsigned char op, short filno,
                                unsigned short linno, unsigned char line_kind);
void SHC_CDECL fill_asm_record(shcgen_psd *rec, unsigned char op, short filno,
                               unsigned short linno, int body_offset,
                               int asm_size);
void SHC_CDECL fill_section_record(shcgen_psd *rec, unsigned char op,
                                   short section);

// Fill rec, cleared, as a label record. op is one of SHC_OP_LABEL to
// SHC_OP_FLABEL, and labno goes to first.label. sptravel is the stack travel at
// the label, of which rec keeps the low 16 bits, sign-extended.
void SHC_CDECL fill_label_record(shcgen_psd *rec, unsigned char op, short labno,
                                 short sptravel);

// Emit op with src and dst through emit_psd_instruction, with what node says of
// them. node may be null. A volatile node, or a volatile dest with a mode,
// makes src and dst volatile, each only where it is @Rn or @(disp,Rn). A
// MOV_LOC or a SHCGEN_MACRO_MOV_LOC_ op gets SHCGEN_MOV_LOC_UNSIGNED in misc
// where node's type takes unsigned operations.
void SHC_CDECL emit_psd_for_node(unsigned short op, signed char tmp,
                                 unsigned char nested_release,
                                 unsigned char size, shcgen_ea *src,
                                 shcgen_ea *dst, shcgen_node *node);

// Emit op on src and dst as a PSD record at the statement's source position,
// with work register tmp. A DUMMY, a MOV of a non-volatile operand to itself,
// or an ADD or OR of #0 emits nothing, and leaves src and dst to the caller.
// emit_psd_record takes any other op's.
//
// size is kept for MOV_LOC, FPRSET and MAC. An EXTS or EXTU keeps it unless it
// pops from @R15+ or pushes to @-R15. A MOV keeps it unless it does either, or
// moves a register or an immediate into a register. Where one of them doesn't
// keep size, the record is a long. Any other op gets the size that it or its
// operands give, and a SHCGEN_MACRO_MOV_ or SHCGEN_MACRO_MOV_LOC_ op names its
// own. From R26 on, an FMOV without an FR operand reports
// SHCGEN_MSG_FMOV_WITHOUT_FR, which ends the run.
//
// The record's flg is that size, with SHC_EA_VOLATILE where either operand has
// it and SHCGEN_NESTED_STACK_RELEASE where nested_release is 1. Its misc is
// misc, with SHCGEN_MOV_LOC_STORE for a MOV_LOC from a register and
// SHCGEN_POST_UPDATE while g_template_value_unused is 1. An immediate of AND,
// OR, XOR, TST or TRAPA is cut to its low byte in src.
//
// A runtime routine's call marks it in the function's used_routines. Off the
// SH-4, or in R10 on any CPU, the call charges its g_routine_stack_adjust entry
// to stack travel. That call and a register call clear SHC_AUX_NO_PR_SAVE. Any
// record but a CALL goes to update_stack_travel.
void SHC_CDECL emit_psd_instruction(unsigned short op, signed char tmp,
                                    signed char nested_release,
                                    unsigned char size, unsigned char misc,
                                    shcgen_ea *src, shcgen_ea *dst);

// Emit rec: its OFA record without optimization, its SUA record and, for a
// label, its ASA record. Then advance g_current_section->location past its
// code and pool_size, and free its operands. The system registers rec makes the
// function save go into g_mac_regs_used and g_saved_sys_mask.
//
// pool_size counts the bytes of a literal pool after rec. With pool_size 0 and
// no optimization, a pool may be placed at rec here: after a record that
// control never passes, or else before rec, with a BRA over it. Every caller
// but emit_psd_record itself passes 0.
//
// A record that delete_unreachable_record drops writes nothing, and a dropped
// EXIT or RETURN sets g_exit_record_dropped or g_return_record_dropped.
void SHC_CDECL emit_psd_record(shcgen_psd *rec, int pool_size);

// Return SHCGEN's estimate, before relaxation, of the bytes from rec to
// the next record. A record in a delay slot counts 2 fewer. ENTER and EXIT
// reserve room for register saves even in a leaf with no frame. A literal pool
// isn't counted: emit_psd_record adds it. From R01 on the estimate is an int,
// and before that a short.
SHCGEN_FROM_R01(int, short)
SHC_CDECL compute_record_code_size(shcgen_psd *rec);

// Where rec lies in unreachable code, free its operands and make it a DUMMY,
// which emit_psd_record skips. A label ends unreachable code and stays, and so
// does a record that marks the source, a block or a case table. A JUMP, a
// RETURN or another record that control doesn't pass starts it.
// g_in_unreachable_code carries the state from one record to the next, so pass
// the records in order. An op with no class reports
// SHCGEN_MSG_UNKNOWN_OPCODE, which ends the run.
void SHC_CDECL delete_unreachable_record(shcgen_psd *rec);

#endif // SHCGEN_PSD_H
