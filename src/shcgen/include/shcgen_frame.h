// A function from its FUNC node to its EXIT record: the homes of its
// parameters, locals and logical registers, the registers it saves, its frame
// and the travel of its stack.
#ifndef SHCGEN_FRAME_H
#define SHCGEN_FRAME_H

#include "shcgen_state.h"

// g_fpscr_pr's saved values, the last on top.
extern shcgen_fpscr_save *g_fpscr_pr_stack;
// The stack parameters' bytes, from the frame base up.
extern int g_stack_param_offset;

// Return the registers of the logical registers live at serial, an
// expression's number: bit n for Rn, bit 16 + n for FRn, and both FRs' bits
// for a DR. A logical register is live if a range of its REG entry holds
// serial, and in R03 only if the entry's first range does. g_lreg_table must
// hold the function's REG table. An entry in R0 or the frame adds nothing.
#if SHC_RELEASE >= 5103
unsigned int SHC_CDECL live_lreg_mask(unsigned int serial);
#endif

// Give each logical register in g_lreg_table its storage: the register SHCMDL
// gave it, or for a negative reg a frame slot. Entries with the same negative
// reg share the slot that the first of them allocates below g_frame_end. The
// first's type alone sets the slot's size: 8 bytes for a double or long double,
// else 4. Each register joins g_used_gpr_mask or g_used_fpr_mask. A slot whose
// offset wraps to 0 or above ends the run with SHCGEN_MSG_FRAME_OVERFLOW.
void SHC_CDECL assign_lreg_storage(void);

// Push g_fpscr_pr on g_fpscr_pr_stack, for restore_fpscr_pr_state to
// restore at the start of each path of a branch.
void SHC_CDECL push_fpscr_pr_state(void);

// Pop the save on top of g_fpscr_pr_stack, leaving g_fpscr_pr as it is. The
// caller decides what FPSCR.PR is known where the paths join.
void SHC_CDECL pop_fpscr_pr_state(void);

// Finish node's function. Emit its return label if a kept RETURN jumps to it.
// When optimizing without g_no_reg_ranges, remap register variables into
// scratch registers, and count those of R4..R7 in g_function_temp_regs as used.
// Fill g_current_aux_record's end_serial, frame sizes and save masks from the
// registers used and the function's pragmas. OR its used_routines into
// g_used_routine_bits, and emit EXIT. A frame_size or max_frame past INT_MAX
// ends the run with SHCGEN_MSG_FRAME_OVERFLOW.
//
// Where emit_psd_record drops the EXIT as unreachable, the save masks become 0
// and flags gets SHC_AUX_NO_PR_SAVE. From R03 on it gets
// SHCGEN_AUX_DROPPED_EXIT too.
void SHC_CDECL end_function_code(shcgen_node *node);

// Generate the function func. Switch to its section, give it storage, generate
// its body from the ILB file and finish it. g_current_aux_record becomes func's
// record, and messages report func's position. A change of section clears
// g_avoid_reg_mask. func's DB2 records go out when the request asks for debug
// information. A failed ILB read ends the run with SHCGEN_MSG_READ_FAILED.
void SHC_CDECL generate_function(shcgen_node *func);

// Reset the per-function register and frame state for func, the register cache
// included, and when optimizing read its REG table. From R26 on g_fpscr_pr
// starts as SHCGEN_FPSCR_PR_DOUBLE on an SH-4 compiled for double precision,
// and else as SHCGEN_FPSCR_PR_SINGLE. Then give its parameters and locals their
// homes, and its logical registers theirs unless g_no_reg_ranges is set. Frame
// slots go down from SHCGEN_FRAME_START. g_local_frame_size ends as the bytes
// from there down to g_frame_end, which hold the parameters' homes, the locals
// and the logical registers.
void SHC_CDECL assign_function_storage(shcgen_node *func);

// Return 1 if symno is a parameter of g_current_function whose argument
// arrives in a register, wherever its home, else 0. symno includes
// SHCGEN_SYMBOL_BIAS.
int SHC_CDECL is_register_parameter_of_current_function(short symno);

// Give the locals of scope block_symno, and of each scope inside it, their
// homes from frame_offset down. block_symno includes SHCGEN_SYMBOL_BIAS. A home
// goes in the local's storage, with sclass SHCGEN_SCLASS_AUTO for a frame slot,
// and g_assigned_symbol_count counts it. A block static keeps its storage.
// g_frame_end ends at the deepest frame end any scope reached, and
// g_used_gpr_mask and g_used_fpr_mask keep each register taken. g_var_gpr_mask
// and g_var_fpr_mask end as they began.
void SHC_CDECL assign_block_local_storage(short block_symno, int frame_offset);

// Choose where the parameter in blk's slot of func lives, and set its sclass to
// match. A move sets SHCGEN_PARAM_TRANSFER in blk->state[slot] and puts the
// home in blk->home[slot]. A frame slot lowers g_frame_end, and a register is
// taken as alloc_variable_gpr takes one. The symbol's storage keeps where the
// argument arrives, which DB2 records too, until the prologue moves it. An
// inline_asm function's parameters never move. release_reg says whether a moved
// parameter's incoming register leaves g_used_gpr_mask or g_used_fpr_mask. With
// release_reg 0 the function keeps R4..R7
// and the argument FRs for its calls.
void SHC_CDECL assign_parameter_home(shcgen_param_block *blk, short slot,
                                     signed char release_reg,
                                     shcgen_node *func);

// Give each parameter of func the storage its argument arrives in. An integer,
// pointer or software float takes the next of R4..R7. A hardware float takes
// the next argument FR from FR4. From R26 on, an SH-4 double takes the next FR
// pair. The rest, and a variadic function's last named parameter, take
// nonnegative offsets from the frame base. g_stack_param_offset ends past the
// last of them. assign_parameter_home then chooses where each lives, and
// g_assigned_symbol_count counts each. If func saves PR or calls trapa_svc or
// inline assembly, g_used_gpr_mask and g_used_fpr_mask keep the argument
// registers. A func that isn't a FUNC node ends the run with
// SHCGEN_MSG_EXPECTED_FUNCTION. A stack offset that wraps to 0 or below ends it
// with SHCGEN_MSG_FRAME_OVERFLOW.
void SHC_CDECL assign_parameter_storage(shcgen_node *func);

// Emit the prologue's moves for the function node. A parameter whose state has
// SHCGEN_PARAM_TRANSFER moves to its home, the register or frame offset in its
// block's home. It moves from its symbol's storage, where its argument arrives,
// and the symbol's storage then names the home. When the request asks for debug
// information, write_db2_function_locations must have written both places
// already. A type with no move here ends the run with
// SHCGEN_MSG_BAD_PARAMETER_TYPE.
void SHC_CDECL move_parameters_to_storage(shcgen_node *node);

// Place the local whose symbol index is sym_index below frame_offset, the
// frame's current end, and return the local's offset, which is the new end.
// Offsets are bytes from the frame base. The local starts on its type's
// alignment, and an array or struct on four bytes. A result of 0 or more ends
// the run with SHCGEN_MSG_FRAME_OVERFLOW.
int SHC_CDECL allocate_local_frame_offset(int sym_index,
                                          int frame_offset);

// Move register variables into scratch registers, R0..R3 and FR0..FR3,
// where their lives allow. A variable takes the lowest scratch register
// with a free range around each of its live ranges. Each live range goes
// on g_current_aux_record's remap_list and leaves that register's free
// ranges. The register takes the variable's register's place in the used
// masks. A parameter moved into R0 puts its register in
// g_current_aux_record->r0_var_reg. An R0 candidate kept out of R0 has R0
// reserved at its r0_serials. With debug output, each g_lreg_table entry of
// the variable's register names its new one.
void SHC_CDECL remap_register_variables_to_scratch_registers(void);

// Set g_fpscr_pr to the FPSCR.PR state on top of g_fpscr_pr_stack, which
// push_fpscr_pr_state saved where control divides. The save stays on the
// stack. The else of an if or ?: restores it. So does a case label that
// restores the register contents. pop_fpscr_pr_state drops it at the join.
void SHC_CDECL restore_fpscr_pr_state(void);

// The three argument allocators return the lowest eligible register with
// its bits clear in busy, or -1 if none is free. A successful choice sets
// those bits in g_used_gpr_mask or g_used_fpr_mask. The caller tracks busy
// separately so moving a parameter home cannot release its incoming
// register to the next parameter. The general allocator uses R4..R7.
short SHC_CDECL alloc_argument_gpr(short busy);

// The FR allocator takes the argument FRs, FR4 and up.
short SHC_CDECL alloc_argument_fr(short busy);

// The pair allocator takes a pair of argument FRs, DR4 and up. A pair needs
// both its FRs' bits clear in busy, and both go into g_used_fpr_mask.
short SHC_CDECL alloc_argument_fr_pair(short busy);

// Take the highest free register from R14, FR15 or DR14 down to lowest, for a
// variable to live in. A free register's bit is clear in g_var_gpr_mask or
// g_var_fpr_mask. Set its bit there and in g_used_gpr_mask or g_used_fpr_mask,
// and return its number. A DR takes both its FRs' bits. With none free, return
// -1 and change no mask. assign_block_local_storage restores the g_var_ masks
// after each block, so sibling blocks can share a register. The g_used_ masks
// keep it for the function's saves. In R10 nothing takes a DR.
short SHC_CDECL alloc_variable_gpr(int lowest);
short SHC_CDECL alloc_variable_fr(int lowest);
short SHC_CDECL alloc_variable_fr_pair(int lowest);

// Start node's function. Emit its FLABEL record, then ENTER unless it is a
// #pragma inline_asm function. Then move its parameters to their storage. A
// function named like a builtin or a runtime routine gets
// SHCGEN_MSG_RESERVED_NAME, an error, instead. Either way the jump labels and
// g_exit_record_dropped reset, and g_current_function becomes the function's
// symbol. The aux record gets SHC_AUX_NO_PR_SAVE and SHC_AUX_INTERRUPT as the
// symbol's sym_flags ask.
void SHC_CDECL begin_function_code(shcgen_node *node);

// The bytes of the frame slot that a GPR's value or an address takes.
#define SHCGEN_GPR_SLOT_BYTES 4

// Fill out with a new frame slot of size bytes rounded up to four. It lies
// below node->desc->frame_top, which moves down to it. frame_low and
// g_max_temp_frame grow to take it in. A g_max_temp_frame plus size past
// INT_MAX ends the run with SHCGEN_MSG_FRAME_OVERFLOW.
void SHC_CDECL allocate_temp_frame_slot(shcgen_node *node,
                                        int size, shcgen_ea *out);

// Track g_sptravel, the bytes the current statement has pushed below R15's
// level at its start. g_max_sptravel keeps its peak in the function. With
// explicit_delta nonzero, delta is the bytes pushed, negative for bytes popped,
// and rec goes unread. Otherwise rec is the instruction emitted. ADD #imm,R15
// takes imm off. A pop from @R15+ or a push to @-R15 moves it by the access
// size. A g_sptravel below 0 ends the run with SHCGEN_MSG_FRAME_OVERFLOW.
void SHC_CDECL update_stack_travel(int explicit_delta, int delta,
                                   shcgen_psd *rec);

// Return the displacement from SP of operand, a frame operand, as an estimate
// for choosing a template. operand's disp counts from the frame base. A local
// has a negative disp and lies below the base, from SHCGEN_FRAME_START down.
// An argument has a disp of 0 or more. It lies above the saved registers, the
// saved PR and any result pointer.
int SHC_CDECL frame_operand_sp_displacement(shcgen_ea *operand);

#endif // SHCGEN_FRAME_H
