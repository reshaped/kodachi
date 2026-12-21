// Move an operator's operands, and their addresses, out of the way of a sibling
// or of the template. A move plans a transfer to another register, the stack or
// a frame slot, and charges the registers to the operand it moves. A move to a
// register adds it to g_used_gpr_mask or g_used_fpr_mask, and one onto the
// stack sets g_stmt_pushed_operand.
#ifndef SHCGEN_REG_MOVE_H
#define SHCGEN_REG_MOVE_H

#include "shcgen_state.h"

// Move node's operands out of each other's way before node's template runs.
// Return 1 if anything moved, which calls for a fresh template lookup, else 0.
//
// left's saved value leaves right's temporaries. left, or its address, leaves
// them too, and the registers the template excludes for left. Where GPRs alone
// clash, evaluating right first can spare that move. right leaves the
// registers the template excludes for it, and one that a reload of left's
// address needs. With no GPR for that reload, the compilation ends with
// SHCGEN_MSG_NO_RELOAD_REGISTER. Each operand's busy masks become node's with
// the operand's own registers added. right may be null unless left must move
// to a new register, since that move reads right.
short SHC_CDECL resolve_operand_register_conflicts(shcgen_node *node,
                                                   shcgen_node *left,
                                                   shcgen_node *right);

// Put the address of left, an operand used as a location, out of reach of
// right's evaluation. It goes to a new GPR, which mem_ea then reads through.
// The GPR avoids excluded, right's registers and left's saved value, and at
// first result_reg_exclusion_mask(node) too, whose R0 to R3 a second try
// allows. Failing that, the address goes onto the stack or into a four-byte
// frame slot. Return the new GPR's bit, or 0 after a push or a slot. left's
// value becomes the address, with SHCGEN_EA_ADDRESS set. right may be null.
short SHC_CDECL load_operand_address_into_new_register(shcgen_node *node,
                                                       shcgen_node *left,
                                                       shcgen_node *right,
                                                       unsigned short excluded);

// After a 0 from the load, give left's address a GPR again. The reload comes
// after right's code, which frees right's temporaries for it. The GPR avoids
// excluded, right's result and left's saved value. A first try avoids
// result_reg_exclusion_mask(node) too. mem_ea then reads through the GPR. With
// none free, the compilation ends with SHCGEN_MSG_BAD_REGISTER_SPEC. right may
// be null.
void SHC_CDECL reload_operand_address_into_register(shcgen_node *node,
                                                    shcgen_node *left,
                                                    shcgen_node *right,
                                                    short excluded);

// Move left (which 0) or right (which 1) to a new register. The general
// move takes a GPR, and the float move an FR, or a DR for a double. Bit n
// of excluded keeps the operand from Rn, or from FRn. The move also avoids
// the other operand's registers and result_reg_exclusion_mask(node). A
// second try allows that mask's R0 to R3, or FR0 to FR3. With no register
// free, the operand goes onto the stack. A four-byte frame slot takes it if
// the other operand has pushed. Both operands must be present.
// SHCGEN_RESULT_EA then reads where the operand went.
void SHC_CDECL move_operand_to_new_general_register(shcgen_node *node,
                                                    shcgen_node *left,
                                                    shcgen_node *right,
                                                    int which,
                                                    unsigned short excluded);

void SHC_CDECL move_operand_to_new_float_register(shcgen_node *node,
                                                  shcgen_node *left,
                                                  shcgen_node *right,
                                                  short which,
                                                  unsigned short excluded);

// Copy left's saved_ea, its operand from before a later move, to a new GPR.
// The GPR avoids excluded, left's registers and those right reads from the
// cache. The GPR also avoids result_reg_exclusion_mask(node), whose R0 to R3
// a second try allows. With no GPR free, the copy goes onto the stack. A
// four-byte frame slot takes it if right has pushed. Return the new GPR's
// bit, or 0. SHCGEN_SAVED_EA then reads the copy. right must be present.
short SHC_CDECL move_saved_value_to_new_register(shcgen_node *node,
                                                 shcgen_node *left,
                                                 shcgen_node *right,
                                                 unsigned short excluded);

// Keep the three operands of node, a multiply-add, from losing their values to
// one another. The walk goes back from operands[2], the last evaluated. An
// operand moves when a later one's temporary holds its value and no variable
// owns that register. It also moves when it sits in FR0 without preferring
// FR0, which FMAC takes for itself. It moves to a free FR, or else onto the
// stack, where a location's address always goes. node's masks take in the
// operands'. Its busy masks become its exclusions and the results' registers.
// From R31 on, occupied is the GPRs of R0..R3 cached after operands[0], which
// a move avoids. Before R03 the caller finds them only for a location, and
// else passes 0.
#if SHC_RELEASE < 5031
void SHC_CDECL protect_fmac_operand_registers(shcgen_node *node,
                                              shcgen_node **operands);
#else
void SHC_CDECL protect_fmac_operand_registers(shcgen_node *node,
                                              shcgen_node **operands,
                                              unsigned int occupied);
#endif

#endif // SHCGEN_REG_MOVE_H
