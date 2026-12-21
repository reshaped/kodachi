// The pseudo-op expanders, and the queue of instructions they fill. Each
// expander queues the machine instructions that replace its record, and
// read_next_backend_record then returns them in the record's place.
//
// Layout has already chosen among the forms an op can take. Its choices, and
// the numbers of the labels it made, are in the spool, a byte stream. Each
// expander reads there what layout wrote for its op, in the same order. So an
// op must be expanded once, and in its turn.
//
// An expander also enters the literals its instructions load in the pool's
// tables. The one that enters a pool's first literal reads the number of the
// pool's label from the spool.
//
// A pseudo-op in a delay slot leaves only its last instruction there. The
// others go ahead of the branch. The expanders of MOVA_PC and MOVA_FC don't
// look for a delay slot. An expander may move rec's operands into the queue.
//
// EXIT, RETURN and JUMP each end a stretch of code, where a literal pool can
// stand. A byte of g_lit_input says whether one follows. If it does, the last
// instruction queued gets SHCASM_EMIT_POOL_AFTER. An op that another op expands
// into is given that flag, and then no byte is read for it.
#ifndef SHCASM_EXPAND_H
#define SHCASM_EXPAND_H

#include "shcasm_types.h"

#define SHCASM_EXPAND_QUEUE_SIZE 48

// The forms that layout chooses, as bytes in the spool. CALL and JUMP reach
// their target directly, or through a register loaded from the pool. The pool
// holds the target's address or, in position independent code, its distance
// from a label near the branch.
#define SHCASM_FORM_DIRECT 0
#define SHCASM_FORM_ADDRESS 1
#define SHCASM_FORM_DISTANCE 2
// JUMPT and JUMPF branch to their target, or around a JUMP to it. Either
// branch can have a delay slot.
#define SHCASM_FORM_NEAR 0
#define SHCASM_FORM_FAR 1
#define SHCASM_FORM_NEAR_DELAYED 2
#define SHCASM_FORM_FAR_DELAYED 3
// MOVA_PC becomes a MOVA or a load from the pool. SHCASM_FORM_UNQUEUED is for
// a target just past MOVA's reach.
#define SHCASM_FORM_MOVA 0
#define SHCASM_FORM_UNQUEUED 1
#define SHCASM_FORM_LITERAL 2

// The queue, and the count of its entries in use.
extern shcasm_inst_record g_expand_queue[SHCASM_EXPAND_QUEUE_SIZE];
extern int g_expand_write_cnt;
// What each runtime routine adds to R15, by its symbol number. 0 or less.
extern int g_runtime_helper_sp_adj[];
// ".DATA", and R28's own copy of ".RES", which aligns its jump tables. The
// other releases use g_str_dot_res.
extern char g_str_dot_data[];
#if SHC_RELEASE == 5028
extern char g_str_switch_res[];
#endif

// Dispatch a switch on R0, and write it out with its jump table. The cases run
// from switch_min for switch_count values. Any other value goes to the default
// label, which rec's line_no holds. R1 is the scratch register.
//
// Unlike the other expanders, this one empties the queue itself. It assembles
// the instructions, each delay slot filled with a NOP, then writes the pending
// literal pool and the table. SH-1 jumps by JMP. A long entry is its case's
// address there, and a word entry its distance from the table. Other CPUs jump
// by BRAF, and every entry is a distance from the label after it. From R03 on,
// with an IOP file, the function's aux flags get SHC_AUX_HAS_SWITCH.
//
// The debug state sees each instruction here before it is assembled, and not
// after it as elsewhere. So the debug block that follows a BT or BF without a
// delay slot starts two bytes early.
void SHC_CDECL expand_switch_jump(shcasm_inst_record *rec);

// Write the jump table at table_label, from the CTBL record that comes next in
// the stream. Its entries are words if word_entries is 1, and longs if it is 0.
// The table is aligned to 4, but for SH-1's words. base_label is the label that
// the distances count from on CPUs other than SH-1.
void SHC_CDECL emit_switch_jump_table(short table_label, short base_label,
                                      int word_entries);

// Write the next CENT record of the stream as one entry of the table, with
// emit_switch_jump_table's arguments.
void SHC_CDECL emit_switch_table_entry(short table_label, short base_label,
                                       int word_entries);

// Expand a function's entry. Push the registers that the function's aux record
// names, with PR unless its flags have SHC_AUX_NO_PR_SAVE. Then lower R15 by
// the frame's size. An interrupt function with a stack of its own first pushes
// R0, loads the new stack's address into it, and pushes the old R15 there. A
// function with nothing to save and no frame queues nothing.
void SHC_CDECL expand_enter_pseudo(shcasm_inst_record *rec);

// Expand a function's exit. Free the frame and exit_sp_adjust bytes more, pop
// what expand_enter_pseudo pushed, and return by RTS, or by RTE or TRAPA from
// an interrupt function. With optimization, the instruction ahead of RTS goes
// into its delay slot, unless it pops PR.
void SHC_CDECL expand_exit_pseudo(shcasm_inst_record *rec);

// Expand a RETURN as a jump to the function's exit, whose label is rec's op1.
// A function that saves fewer than two registers exits in place instead.
void SHC_CDECL expand_return_pseudo(shcasm_inst_record *rec);

// Expand a CALL: BSR, or a load into scratch_reg and then JSR or BSRF.
void SHC_CDECL expand_call_pseudo(shcasm_inst_record *rec);

// Expand a JUMP: BRA, or a load into scratch_reg and then JMP or BRAF.
void SHC_CDECL expand_jump_pseudo(shcasm_inst_record *rec);

// Expand a JUMPT or JUMPF: BT or BF to the target, with or without a delay
// slot, or the opposite branch around a JUMP. In R10, SHCASM_R10_DELAYED_CONDS
// gives every one a delay slot.
void SHC_CDECL expand_cond_jump_pseudo(shcasm_inst_record *rec);

// Expand a MOV_LOC: load op2's register from op1's frame slot or, with
// SHCASM_MOV_LOC_STORE in flags2, store op1's register in op2's. A slot that
// R15 can't reach by a displacement goes through scratch_reg. R0 takes the
// slot's distance from R15, and any other register the slot's address. FR0 to
// FR15 move by FMOV.
void SHC_CDECL expand_mv_loc_pseudo(shcasm_inst_record *rec);

// Expand a MOVA_LC: put the address of op1's frame slot in op2's register.
void SHC_CDECL expand_mva_lc_pseudo(shcasm_inst_record *rec);

// Expand a MOVA_PC: put the address op1 gives in op2's register, by MOVA or
// from the pool. For SHCASM_FORM_UNQUEUED nothing is queued. rec then goes on
// as it is, and assemble_instruction reports that it has no format. Layout
// chooses that form for a target 0x3ff to 0x47d bytes past the record's address
// plus 4, in a record that had 4 bytes or more.
void SHC_CDECL expand_mva_pc_pseudo(shcasm_inst_record *rec);

// Expand a MOVI: put op1's value in op2's register. A signed byte takes MOV,
// and so does a $G0 symbol less the start of $G0. From R01 on,
// SHCASM_SYNTHESIZE_IMMEDIATE has expand_signed_immediate build any other
// 16-bit constant. Every other value comes from the pool. A 16-bit constant is
// a word there, and so are a 16-bit address and a $G1 symbol less the start of
// $G0. With SHCASM_ZERO_EXTEND in flags2, an EXTU of rec's access size undoes
// the sign extension of a byte or a word. A constant that
// expand_signed_immediate builds gets no EXTU, and stays sign-extended.
void SHC_CDECL expand_movi_pseudo(shcasm_inst_record *rec);

// Expand an FMOV_IMM: put op1's 32 bits in op2's FR register, from a long in
// the pool. R0 as scratch_reg takes the literal's address, for FMOV. Any other
// register takes the literal, which then passes through FPUL.
void SHC_CDECL expand_movif_pseudo(shcasm_inst_record *rec);

// Expand a MOVA_FC: put the address of op1's label in op2's register, in
// position independent code. The pool holds the label's distance from a local
// label. MOVA puts the local label's address in scratch_reg, and ADD adds the
// two. MOVA's address is a multiple of 4, so the local label goes before or
// after the ADD, as the spool says. From R04 on, with an IOP file, the
// function's aux flags get SHC_AUX_HAS_SWITCH.
void SHC_CDECL expand_mva_fc_pseudo(shcasm_inst_record *rec);

#if SHC_RELEASE != 5010
// Expand an FPRSET: set FPSCR's precision through op1's register, with op2's
// for the mask. An access size of SHCASM_SIZE_QUAD sets PR, for double
// precision. Any other clears PR and SZ.
void SHC_CDECL expand_fprset_pseudo(shcasm_inst_record *rec);

// Expand an EXTLD: load the other bank's FR0 to FR15 from the 64 bytes at
// op1's register, which ends 64 higher.
void SHC_CDECL expand_extld_pseudo(shcasm_inst_record *rec);

// Expand an EXTST: store the other bank's FR0 to FR15 in the 64 bytes at op2's
// register, which ends where it began.
void SHC_CDECL expand_extst_pseudo(shcasm_inst_record *rec);
#endif

// Queue rec, a MOV of a register to R0, and a NOP after it. The schedulers move
// nothing across either. read_next_backend_record calls this under
// SHCASM_NOP_AFTER_R0_MOVE for a MOV outside a delay slot, on every CPU. MOV
// R0,R0 is no exception.
void SHC_CDECL expand_mov_to_r0(shcasm_inst_record *rec);

#if SHC_RELEASE >= 5111
// Queue rec, an FDIV or FSQRT, and an FMOV of a register to itself after it.
// That register is the first of FR0 to FR2 that rec doesn't name. The
// schedulers move nothing across either. read_next_backend_record calls this
// on SH-3E, for an instruction outside a delay slot.
void SHC_CDECL expand_sh3e_fp_pseudo(const shcasm_inst_record *rec);
#endif

#if SHC_RELEASE == 5010
// Expand an FADD or FSUB so that its source operand is never the smaller in
// magnitude. SHCASM_R10_EXPAND_FLOAT_OPS asks for this and expand_fmul_fdiv.
void SHC_CDECL expand_fadd_fsub(shcasm_inst_record *rec);

// Put a NOP ahead of an SHAD or SHLD, as SHCASM_R10_PREFIX_SHIFTS asks.
void SHC_CDECL expand_shad_shld(shcasm_inst_record *rec);

// Expand an FMUL or FDIV so that its result is +0 if sixteen times the result
// is still 0.
void SHC_CDECL expand_fmul_fdiv(shcasm_inst_record *rec);
#endif

// Set rec's fields from the arguments. Its operands keep what they held, and so
// do its iop_flags from R03 on.
void SHC_CDECL init_expanded_record(shcasm_inst_record *rec, char opcode,
                                    int flags, char flags2, char scratch_reg,
                                    int stack_adj, int stmt_id, short file_no,
                                    unsigned short line_no);

// As init_expanded_record with a flags2 of 0, but set iop_flags[0], the
// SHCASM_IOP_ bits that collect_iop_instruction reads, to ext_flags. The other
// three iop_flags keep what they held. Releases before R03 have no such field
// and drop ext_flags.
#if SHC_RELEASE >= 5103
void SHC_CDECL init_expanded_record_ext(shcasm_inst_record *rec, int opcode,
                                        int flags, int ext_flags,
                                        int scratch_reg, int stack_adj,
                                        int stmt_id, short file_no,
                                        unsigned short line_no);
#else
#define init_expanded_record_ext(rec, opcode, flags, ext, extra, adj, stmt,    \
                                 file, line)                                   \
    init_expanded_record(rec, opcode, flags, 0, extra, adj, stmt, file, line)
#endif

// Return a new operand from pool_alloc with these fields. A mode without a
// register or an index register takes -1 for it. The operand borrows
// labels.
shcasm_ea_operand *SHC_CDECL alloc_ea_operand(char mode_flags, signed char reg,
                                              signed char index_reg, int offset,
                                              shcasm_label_ref *labels);

#if SHC_RELEASE >= 5101
// Queue the two to four instructions that build value, -32768 to 32767, in
// reg. stmt_id, file_no and line_no go into each one's record.
void SHC_CDECL expand_signed_immediate(int value, int reg, int stmt_id,
                                       short file_no, unsigned short line_no);
#endif

#endif // SHCASM_EXPAND_H
