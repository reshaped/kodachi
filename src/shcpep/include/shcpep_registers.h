// Register queries, movement constraints and liveness in the PSD stream.
#ifndef SHCPEP_REGISTERS_H
#define SHCPEP_REGISTERS_H

#include "shcpep_types.h"

// Indexed by opcode. A destination of 1 or 2 selects the written
// operand. A macro has its own rules for the whole expansion.
extern short g_op_dest_operand[256];
extern short g_op_is_macro[256];

// Indexed by the runtime helper's label number.
extern unsigned char g_runtime_call_reads_r0[];
extern unsigned char g_runtime_call_reads_r1[];
extern unsigned char g_runtime_call_changes_r0[];

// Register queries read the low byte of each register number as a
// signed char. An operand matches overlapping registers. DR0 overlaps
// FR1. Only R10 treats XMTRX as overlapping XF0 through XF15.

// Return 1 if the operand selected by which names reg directly or
// uses it as a base or index. Otherwise return 0.
// PC and GBR count in addresses relative to them. Operand 1 of FMAC
// includes FR0. A missing operand or an immediate returns 0.
// Labels, CTBL, CENT, LINE, BBGN, BEND, ASM, SWBGN and SWEND return 0
// for either operand. A macro tests its whole expansion. Both cases
// ignore which. Otherwise any number except 1 or 2 is fatal.
char SHC_CDECL operand_uses_register(shcpep_psd *rec, signed char reg,
                                     signed char which);

// Return 1 if rec writes reg. A predecrement or postincrement writes
// the address register. Implicit writes include MACL for MUL, SR for
// DT and RTE, PC for transfers and PR for BSR and JSR. Only R10 counts
// FPSCR for FRCHG and FSCHG. Labels and directives return 0.
char SHC_CDECL record_changes_register(shcpep_psd *rec, signed char reg);

// Return 1 if rec writes the register, base or index of ea, or if a
// MOV, FMOV, AND, OR or XOR writes an operand equal to ea. The register
// test skips predecrement and postincrement addresses.
char SHC_CDECL record_changes_operand(shcpep_ea *ea,
                                      shcpep_psd *rec);

// Return 1 if the expansion writes reg. CALL and the three JUMP macros
// write tmp, PC and PR. CALL also counts its helper's clobbers. CASEJMP
// writes just R0 and R1. EXIT and RETURN count PR but omit PC.
char SHC_CDECL macro_record_changes_register(shcpep_psd *rec, signed char reg);

// Return 1 if the expansion names reg. This can include a destination
// or scratch register read by a later instruction. CALL counts tmp and
// the helper's inputs. A possible literal load counts PC, even if
// SHCASM can build the value without one. MOVI of an unlabeled signed
// byte needs no literal. EXIT and RETURN can exclude R1 and SP under
// the global register test.
char SHC_CDECL macro_record_references_register(shcpep_psd *rec,
                                                int reg);

// Classify reg at a call or trap. A runtime helper returns 1 for a
// read or write and 0 otherwise. Other calls return 1 for a temporary,
// but require record_changes_register to report a write when
// check_write is nonzero.
//
// Return -1 for an argument register, FPUL, FPSCR or a callee-saved
// register reserved by global_register. MACH and MACL also return -1
// without macsave. TRAPA follows the call rules except R0 returns -1.
// Return 0 in all other cases, including a non-call. Zero permits
// further scanning. It says nothing about writes to PR or memory.
char SHC_CDECL call_register_effect(shcpep_psd *rec, signed char reg,
                                    int check_write);

// Given a write of reg, return rec if it replaces the old value, or
// null if the write may still depend on it. Address updates, helper
// arguments and read-modify-write destinations need the old value.
// With a register operand, writes to operand 1 fail the test except
// FLDI0 and FLDI1. This rejects even MOVT Rn. CASEJMP, MOV_LOC writing
// R0 and, from R26 on, FPRSET also fail. The caller must still check
// whether a separate source operand names reg.
shcpep_psd *SHC_CDECL psd_overwrites_register(shcpep_psd *rec, signed char reg);

// Scan from rec inclusive for a replacement of reg. Return that record
// or null at the end, TRAPA, an R10 barrier, a write that may need reg
// or a call that may take it as input. check_call_write passes through
// to call_register_effect. If stopped is supplied, set it to 1 on entry
// and clear it only when advancing past the end of the chain.
shcpep_psd *SHC_CDECL find_register_overwrite(shcpep_node *node,
                                              shcpep_psd *rec, signed char reg,
                                              signed char check_call_write,
                                              char *stopped);

// Return 1 if either operand names reg strictly between start and end.
// At end itself count only the first operand, read before the write.
// An immediate there never counts. A null end scans the rest of the
// chain. Otherwise find_next_psd_record must reach end from start.
char SHC_CDECL register_referenced_between(shcpep_node *node, shcpep_psd *start,
                                           shcpep_psd *end, signed char reg);

// Rename exact matches of old_reg in this record's operand bases only.
// Indices and aliases stay as written. Return 1 on a redefinition,
// which permits renaming only operand 1 when operand 2 is written.
// Otherwise return 0 and consider both operands.
char SHC_CDECL rename_register_until_redefined(shcpep_psd *rec,
                                               signed char old_reg,
                                               signed char new_reg);

// Scan from rec inclusive. Return 0 if a write or call affecting
// source_reg is followed by a reference to copy_reg, or if the scan
// meets an R10 barrier. A read in the clobbering instruction precedes
// its write and does not count against it. Otherwise return 1.
char SHC_CDECL no_use_after_register_clobbered(shcpep_node *node,
                                               shcpep_psd *rec,
                                               signed char copy_reg,
                                               signed char source_reg);

// Each mask has two unsigned words, with the layout in shcpep_mask.h.
// SR stands for T and one bit represents all memory. When checking
// movement, count most writes as uses too, so two writes conflict.
// The flow analysis below keeps only uses of incoming values.
extern unsigned int g_common_use_mask[2];
extern unsigned int g_common_def_mask[2];

// Replace the common masks with the effects of rec for movement.
// Return 1 to stop the scan, 0 to continue. Null, SLEEP and ASM stop
// it with empty masks. Empty records, labels, directives and ADD #0
// without a label let it continue with empty masks.
char SHC_CDECL compute_record_register_masks(shcpep_psd *rec);

// Return 1 for LDC to SR or VBR, TRAPA, SLEEP or a record excluded by
// SHCPEP_R10_BARRIER in R10. Return 0 for every other record.
char SHC_CDECL is_register_scan_barrier(shcpep_psd *rec);

// Add the registers of operand 1 or 2 to the common masks. The selected
// operand must exist. Any other which adds nothing. An unknown mode is
// fatal. The caller accounts for accesses to memory.
void SHC_CDECL accumulate_operand_register_masks(shcpep_psd *rec,
                                                 int which);

// Add SR to the common masks for uses and definitions of T. SHCPEP
// omits DIV1 even though it reads and writes T.
void SHC_CDECL accumulate_t_bit_masks(shcpep_psd *rec);

// Add MACL to both common masks for MUL, MULS, MULU, MAC and CLRMAC.
// MAC and CLRMAC also add MACH. Test other records for effects on T.
void SHC_CDECL accumulate_special_register_masks(shcpep_psd *rec);

// Replace use and def with the incoming values read and the registers
// written by rec. The common masks serve as scratch. Return 1 for a
// barrier, including TRAPA, ASM and SLEEP. ASM and SLEEP set every bit
// in both masks. Return 0 for any other record. A null argument returns
// 0 without touching either output.
char SHC_CDECL compute_record_register_use_def(shcpep_psd *rec,
                                               unsigned int *use,
                                               unsigned int *def);

// Add the incoming values needed even though rec also writes them,
// including updated arithmetic destinations and the carry in T.
void SHC_CDECL add_implicit_register_uses(shcpep_psd *rec,
                                          unsigned int *use);

// Add the current function's saves or restores for ENTER, EXIT or
// RETURN. EXIT reads the global registers it leaves unrestored.
// A RETURN with at least two saves jumps to the epilogue instead.
// Other records add nothing.
void SHC_CDECL collect_enter_exit_register_masks(shcpep_psd *rec,
                                                 unsigned int *use,
                                                 unsigned int *def);

// Add the effects of CALL, BSR, JSR, BSRF or TRAPA. Each reads and
// writes SP, PC and memory and writes PR. Ordinary calls count FR4
// through FR11 as inputs even when -extra=reg selects fewer. For a
// non-helper call or TRAPA the current function's block list supplies
// its label. The two STRCMP1 helpers replace the first word of each
// mask. Other opcodes leave both masks alone.
void SHC_CDECL compute_call_register_use_def(shcpep_psd *rec,
                                             unsigned int *use,
                                             unsigned int *def);

// Compare the two chains in step. A null starting record selects the
// first record that find_next_psd_record would count in that chain.
// A null node, a null pair or a first comparison of 1 returns 0 and
// leaves the pair and common masks alone.
//
// Otherwise return compare_psd_records' first nonzero result. Store the
// first differing records in pair[0] and pair[1], null at a chain end.
// The common masks describe the matching run's incoming values and
// writes. A memory read after a write counts as an incoming use if
// the reading record or any later one writes memory again.
// A first comparison of 2 gives an empty run with SR alone in the
// use mask, even for an unconditional JUMP.
char SHC_CDECL match_common_record_run(shcpep_node *node1,
                                       shcpep_psd *rec1,
                                       shcpep_node *node2,
                                       shcpep_psd *rec2,
                                       shcpep_psd **pair);

// Trace strings for the individual register and operand queries.
extern char g_fmt_check_regno[];
extern char g_fmt_memchgchk_end[];
extern char g_fmt_memchgchk_start[];
extern char g_fmt_opuse_end[];
extern char g_fmt_opuse_reg[];
extern char g_fmt_opuse_start[];
extern char g_fmt_regchgchk_end[];
extern char g_fmt_regchgchk_start[];
extern char g_str_mcrrfchk_end[];
extern char g_str_mcrrgchk_end[];
extern char g_str_mcrrgchk_start[];

#endif // SHCPEP_REGISTERS_H
