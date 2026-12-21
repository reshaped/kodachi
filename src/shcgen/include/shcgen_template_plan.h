// Give a chosen template and its moves their registers, and node its
// result.
#ifndef SHCGEN_TEMPLATE_PLAN_H
#define SHCGEN_TEMPLATE_PLAN_H

#include "shcgen_state.h"

// SHCGEN_BANK_BITS, for a release that may choose no DR. R10 decodes no pairs,
// and its -1 gives FR15's bit, 31.
#if SHC_RELEASE == 5010
#define SHCGEN_REG_MASK32(r) SHCGEN_REG_BIT(r)
#else
#define SHCGEN_REG_MASK32(r) SHCGEN_BANK_BITS(r)
#endif

// The old shift by r, which x86 takes modulo 32, gives DRn Rn's bit in
// g_avoid_reg_mask. R31 fixes template slots. R32 fixes transfer slots too.
#if SHC_RELEASE >= 5031
#define SHCGEN_TEMPLATE_GPR_BIT(r) ((unsigned short)SHCGEN_REG_MASK32(r))
#else
#define SHCGEN_TEMPLATE_GPR_BIT(r) ((unsigned short)SHCGEN_REG_BIT(r))
#endif

#if SHC_RELEASE >= 5032
#define SHCGEN_TRANSFER_GPR_BIT(r) ((unsigned short)SHCGEN_REG_MASK32(r))
#else
#define SHCGEN_TRANSFER_GPR_BIT(r) ((unsigned short)SHCGEN_REG_BIT(r))
#endif

// Clear the SHCGEN_OPERAND_SLOTS that g_template_extra_operands uses.
// zero_words counts 32-bit words, one to an x86 pointer. A native pointer can
// be wider.
#if !defined(_MSC_VER)
#define SHCGEN_CLEAR_EXTRA_OPERANDS()                                          \
    memset(g_template_extra_operands, 0,                                       \
           SHCGEN_OPERAND_SLOTS * sizeof(g_template_extra_operands[0]))
#else
#define SHCGEN_CLEAR_EXTRA_OPERANDS()                                          \
    zero_words(g_template_extra_operands, SHCGEN_OPERAND_SLOTS)
#endif

// Give node's operands what its template, node->desc->tmpl, asks of them
// before they are evaluated. The template's push_mode adds push requests to
// their eval_flags, and never clears one. The template's preferences replace
// each operand's pref_regs and fpref_regs, even with a mask of 0. An operand
// that push_mode names must be present.
void SHC_CDECL apply_template_operand_constraints(shcgen_node *node);

// Choose the registers of the group that slot_kind names for tmpl. A TEMPLATE
// or TRANSFER group also takes scratch registers for tmpl's moves, and leaves
// extra0 and extra1 in g_template_extra_operands[0] and [1]. The choosers first
// keep off operand_regs. account_node's temp_regs and ftemp_regs take each
// register chosen and tmpl's clobbers, and g_used_gpr_mask and g_used_fpr_mask
// take the clobbers. The register cache forgets what tmpl writes.
//
// With extra0 null, node->desc takes tmpl's result as its value and class. It
// gets SHCGEN_CONDITION_READY, SHCGEN_NO_DEFER_POST and template labels as
// tmpl's flags ask. The cache then records the operand copies that tmpl leaves,
// and g_avoid_reg_mask is set from node's registers. A transfer passes its
// source as extra0, and node's own result stays. A template that writes or
// clobbers R0 sets g_r0_used, but for a TRANSFER group only from R11 on.
//
// From R26 on, a TEMPLATE group reads the precision that node->desc->tmpl
// needs, and may set SHCGEN_SET_FPSCR_PR in node's mode_flags and
// g_fpscr_pr.
void SHC_CDECL apply_template_to_node(shcgen_node *node,
                                      shcgen_tmpl_header *tmpl,
                                      signed char slot_kind, shcgen_ea *extra0,
                                      shcgen_ea *extra1,
                                      unsigned int operand_regs,
                                      shcgen_node *account_node);

// Fill node's slots of the group that slot_kind names, slot n as
// tmpl->reg_spec[n] requests. A zero request ends them, and the group must hold
// as many slots as come before it. Each register chosen joins account_node's
// temp_regs or ftemp_regs, and the choosers first keep off operand_regs. The
// register cache forgets each register that an OPERAND or REUSE_OPERAND request
// takes. A TEMPLATE may set node's pref_regs and fpref_regs. A request that no
// register meets, or the CONDITION group, reports SHCGEN_MSG_BAD_REGISTER_SPEC,
// which ends the run. From R11 on, a slot that gets R0 sets g_r0_used.
//
// With SHCGEN_TMPL_CHECK_PAIR_OVERLAP, two of node's template_regs may swap.
// Each pair move then clears g_template_extra_operands, and after the second
// its [0] points at a freed operand.
void SHC_CDECL assign_template_slot_registers(
    shcgen_node *node, shcgen_tmpl_header *tmpl, unsigned char slot_kind,
    shcgen_ea *extra0, shcgen_ea *extra1, int operand_regs,
    shcgen_node *account_node);

// Whether slot assignment leaves node's result register to the chooser, with no
// target register. It does only where pref_regs is R0 alone, and node is a MUL,
// an increment, a decrement or an assignment, compound or not. Any but the MUL
// must have integer or pointer type. A MUL by amul005, amul007 or amul008 gives
// 0, since each of those ends with STS MACL into its result slot.
int SHC_CDECL r0_result_left_to_chooser(shcgen_node *node,
                                        shcgen_tmpl_header *tmpl);

// Reserve a new label number for each LABEL entry of tmpl. Reserving them
// before any entry is emitted lets a jump name a label that comes after
// it. The numbers go into a new list at node->desc->template_labels, two to a
// shcgen_label_ref, lab0 and then lab1. free_node_descriptor_tree frees the
// list with the descriptor.
void SHC_CDECL make_template_labels(shcgen_node *node,
                                    shcgen_tmpl_header *tmpl);

// The label number that make_template_labels reserved number-th for node's
// template, counting from 1, or 0 for none. An even number past 2 finds no
// label or a wrong one.
short SHC_CDECL find_template_label(shcgen_node *node, short number);

// Choose a scratch register for each of tmpl's moves that needs one. The
// registers go to the move group that slot_kind names, TEMPLATE_MOVE or
// TRANSFER_MOVE. Each choice first tries to leave operand_regs alone too. Each
// register chosen joins account_node's temp_regs. The register cache forgets
// what each of tmpl's entries writes, in entry order. g_template_extra_operands
// must hold tmpl's operands. Another group, or a move_reg_spec of kind OPERAND
// or FIXED or with REUSE_OPERAND, reports SHCGEN_MSG_BAD_REGISTER_SPEC, which
// ends the run.
void SHC_CDECL assign_move_entry_registers(shcgen_node *node,
                                           shcgen_tmpl_header *tmpl,
                                           unsigned char slot_kind,
                                           shcgen_ea *extra0, shcgen_ea *extra1,
                                           unsigned int operand_regs,
                                           shcgen_node *account_node);

// Choose the scratch GPR for a move of kind op from src to dst, of type
// value_type. The GPR avoids excluded, a mask, and src's registers. A success
// writes it to slot, one of node's, or -1 where the move needs none, and gives
// 1. 0 means that no register was free, and leaves the slot as it was. The
// register joins account_node's temp_regs, whichever node holds the slot. The
// register cache may learn the constant that a register will hold, and forget
// one that the move overwrites. A choice that tries R0 first sets
// g_last_chosen_reg to -1, so that the register chosen last ranks no worse. An
// addressing mode that op can't take reports SHCGEN_MSG_BAD_MOVE_MODE, and an
// unknown op or slot group SHCGEN_MSG_BAD_REGISTER_SPEC.
// Either ends the run.
unsigned short SHC_CDECL choose_move_entry_register(
    shcgen_ea *src, shcgen_ea *dst, unsigned char slot, shcgen_node *node,
    unsigned short op, signed char value_type, unsigned int excluded,
    shcgen_node *account_node);

// The register that a slot may reuse: the base of the operand that spec's reuse
// selector names, or -1. extra0 and extra1 are the operands that the EXTRA0 and
// EXTRA1 selectors name, and the operand named must exist. A TEMP operand's
// base qualifies, and with SHCGEN_SPEC_REUSE_FIXED a FIXED one's. Otherwise the
// base must be a register that no variable holds, or one of R0..R3 that the
// register cache doesn't mark IN_USE. Only a slot whose slot_state is
// SHCGEN_SLOT_STATE_RESULT gets target_reg. No slot gets a register that spec's
// low four bits exclude.
short SHC_CDECL reusable_operand_register(shcgen_node *node, shcgen_ea *extra0,
                                          shcgen_ea *extra1, unsigned int spec,
                                          short target_reg,
                                          signed char slot_state);

// Plan the transfer of src to dst, of kind macro as the operands refine it.
// Nothing is emitted here. A failed choice under excluded is retried under
// excluded_retry. choose_move_entry_register puts its scratch registers in
// node's slot, or apply_template_to_node does for a move, load-address or push.
// A kind that neither function takes reports SHCGEN_MSG_BAD_REGISTER_SPEC,
// which ends the run. On return g_avoid_reg_mask holds the registers that the
// next choice ranks one worse: the R0..R3 bits of src, dst and node's transfer
// slots. Before R32 a DR among them can set a GPR's bit. If all four are set,
// the mask holds src's and dst's bits and at most one more.
void SHC_CDECL plan_operand_transfer(
    shcgen_ea *src, shcgen_ea *dst, signed char slot, shcgen_node *node,
    unsigned short macro, signed char value_type, unsigned int excluded,
    unsigned int excluded_retry, shcgen_node *account_node);

#endif // SHCGEN_TEMPLATE_PLAN_H
