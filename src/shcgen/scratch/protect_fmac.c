#include "shcgen_addr.h"
#include "shcgen_memory.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_move.h"
#include "shcgen_template_plan.h"

// Masks of both banks: FR0, where FMAC takes a factor, and registers 4 to 15
// of each.
#define FMAC_FR0_BIT SHCGEN_FPRS_IN_BOTH(SHCGEN_FR0_MASK)
#define ABOVE_CACHE_REGS 0xfff0fff0U

#if SHC_RELEASE >= 5031
void SHC_CDECL protect_fmac_operand_registers(shcgen_node *node,
                                              shcgen_node **operands,
                                              unsigned int occupied)
#else
void SHC_CDECL protect_fmac_operand_registers(shcgen_node *node,
                                              shcgen_node **operands)
#endif
{
    int live_regs;
    int later_temps;
    int later_fpr_reads;
#if SHC_RELEASE >= 5031
    int later_gpr_reads;
#endif
    int busy_regs;
    int i;
    // Nothing reads opdesc. VC4.1 builds R32's original only with it declared,
    // and the other releases' only without.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    shcgen_node_desc *opdesc;
#endif
    short new_reg;
    unsigned short macro;
    shcgen_ea *transfer_dst;
    signed char transfer_type;
    unsigned int input_regs;
    shcgen_node_desc *desc;
    short tmp_regs;

    live_regs = 0;
#if SHC_RELEASE == 5113
    // R13 counts FMAC's own FR0 as a later temporary from the start. Even
    // operands[2] then moves out of FR0, unless a variable holds it there.
    later_temps = FMAC_FR0_BIT;
#else
    later_temps = 0;
#endif
    later_fpr_reads = 0;
#if SHC_RELEASE >= 5031
    later_gpr_reads = 0;
#endif
#if SHC_RELEASE == 5010
    // R10 starts the busy registers from node's exclusions past R0..R3 and
    // FR0..FR3.
    busy_regs = result_reg_exclusion_mask(node) & ABOVE_CACHE_REGS;
#else
    busy_regs = result_reg_exclusion_mask(node);
#endif
    for (i = 2; i >= 0; i--) {
#if SHC_RELEASE >= 5031
        // From R31 on, a location's registers stay out of live_regs, which a
        // restored address's GPR must avoid. They still count in the conflict
        // test below. Each arm reads the mask, as the originals do. With one
        // read above the test, VC4.1's function is 14 bytes shorter from R31 to
        // R03. VC6's is 12 to 15 bytes shorter.
        if (operands[i]->desc->usage == SHCGEN_USE_LOCATION) {
            input_regs = ea_register_mask(&operands[i]->desc->value);
        } else {
            input_regs = ea_register_mask(&operands[i]->desc->value);
            live_regs |= input_regs;
        }
#else
        input_regs = ea_register_mask(&operands[i]->desc->value);
        live_regs |= input_regs;
#endif
        if ((operands[i]->desc->eval_flags & SHCGEN_HAS_DEREF) != 0) {
            node->desc->eval_flags |= SHCGEN_HAS_DEREF;
        }
        // The multiply under FMAC has no dispatch of its own. node takes
        // each operand's cached and reused registers here instead.
        node->desc->cached_regs |= operands[i]->desc->cached_regs;
        node->desc->reused_regs |= operands[i]->desc->reused_regs;
        node->desc->fcached_regs |= operands[i]->desc->fcached_regs;
        node->desc->freused_regs |= operands[i]->desc->freused_regs;
#if SHC_RELEASE >= 5103
        // From R03 on, node's frame_low rises to an operand's higher one.
        // Before R03 an operand's frame_low drops to node's lower one.
        if (node->desc->frame_low < operands[i]->desc->frame_low) {
            node->desc->frame_low = operands[i]->desc->frame_low;
        }
#else
        if (node->desc->frame_low < operands[i]->desc->frame_low) {
            operands[i]->desc->frame_low = node->desc->frame_low;
        }
#endif
        if ((operands[i]->desc->emit_flags & SHCGEN_NO_DEFER_POST) != 0) {
            node->desc->emit_flags |= SHCGEN_NO_DEFER_POST;
        }
        // VC6 builds R04 and later only from the complement of both masks
        // joined, and VC4 the earlier releases only from one of each.
#if SHC_VC6
        if (((~SHCGEN_BOTH_BANKS(g_var_gpr_mask, g_var_fpr_mask) & input_regs) &
             later_temps) != 0 ||
#else
        if (((SHCGEN_GPRS_IN_BOTH(~g_var_gpr_mask) &
              ~SHCGEN_FPRS_IN_BOTH(g_var_fpr_mask) & input_regs) &
             later_temps) != 0 ||
#endif
            ((operands[i]->desc->fpref_regs & SHCGEN_FR0_MASK) == 0 &&
             (input_regs & FMAC_FR0_BIT) != 0)) {
            if (operands[i]->desc->usage == SHCGEN_USE_LOCATION) {
                new_reg = -1;
            } else {
                new_reg = choose_float_register(
                    ((int)later_temps >> 16) | later_fpr_reads,
                    (short)operands[i]->desc->fpref_regs);
            }
            if (new_reg != -1) {
                macro = SHCGEN_MACRO_LOAD_REGISTER;
                fill_ea(&operands[i]->desc->dest, SHC_EA_REG, new_reg, -1, 0, 0,
                        0);
                operands[i]->desc->ftemp_regs |=
                    (unsigned short)(1 << (new_reg - SHC_REG_FR0));
                transfer_dst = &operands[i]->desc->dest;
            } else {
                macro = SHCGEN_MACRO_PUSH;
                transfer_dst = &g_ea_push;
                operands[i]->desc->eval_flags |= SHCGEN_PUSH_RESULT;
                g_stmt_pushed_operand = 1;
            }
            desc = operands[i]->desc;
            if (desc->usage == SHCGEN_USE_LOCATION) {
                // A location spills its address, a pointer. The restore below
                // pops it into a GPR, and mem_ea becomes the memory there.
                transfer_type = SHCGEN_TY_POINTER;
                desc->value.type |= SHCGEN_EA_ADDRESS;
            } else {
                transfer_type =
                    (signed char)(operands[i]->type & SHCGEN_TY_BASE_MASK);
            }
#if SHC_RELEASE >= 5031
            // From R31 on, the transfer also avoids the GPRs in occupied
            // that later operands read from the cache.
            later_gpr_reads &= occupied;
#endif
            plan_operand_transfer(
                &operands[i]->desc->value, transfer_dst, SHCGEN_SLOT_TRANSFER,
                operands[i], macro, transfer_type,
            // R31 to R01 retry with the same mask, as R10 to R28 do. R03 and
            // later retry with later_gpr_reads alone.
#if SHC_RELEASE >= 5103
                result_reg_exclusion_mask(operands[i]) | later_gpr_reads,
                later_gpr_reads, operands[i]);
#elif SHC_RELEASE >= 5031
                result_reg_exclusion_mask(operands[i]) | later_gpr_reads,
                result_reg_exclusion_mask(operands[i]) | later_gpr_reads,
                operands[i]);
#else
                    result_reg_exclusion_mask(operands[i]),
                    result_reg_exclusion_mask(operands[i]), operands[i]);
#endif
            if (new_reg == -1) {
                operands[i]->desc->opnd_class = SHCGEN_OPND_OTHER;
            } else {
                if ((~(int)(short)g_var_fpr_mask &
                     (1 << (new_reg - SHC_REG_FR0))) != 0) {
                    operands[i]->desc->opnd_class = SHCGEN_OPND_TEMP;
                } else {
                    operands[i]->desc->opnd_class = SHCGEN_OPND_FIXED;
                }
            }
            if (operands[i]->desc->usage == SHCGEN_USE_LOCATION) {
                new_reg = choose_general_register(
                    (int)live_regs, (short)operands[i]->desc->pref_regs, 0);
                operands[i]->desc->busy_regs |= (unsigned short)(1 << new_reg);
                g_used_gpr_mask |= operands[i]->desc->busy_regs;
                operands[i]->desc->temp_regs |= (unsigned short)(1 << new_reg);
                operands[i]->desc->addr_reg_ea =
                    alloc_zeroed(sizeof(shcgen_ea));
                fill_ea(operands[i]->desc->addr_reg_ea, SHC_EA_REG, new_reg, -1,
                        0, 0, 0);
                plan_operand_transfer(&g_ea_pop, operands[i]->desc->addr_reg_ea,
                                      SHCGEN_SLOT_ADDRESS, operands[i],
                                      SHCGEN_MACRO_LOAD_REGISTER,
                                      SHCGEN_TY_POINTER, live_regs, live_regs,
                                      operands[i]);
                operands[i]->desc->mem_ea =
                    copy_ea(operands[i]->desc->addr_reg_ea);
                // VC6 loads operands[i]->desc and the mask again after the
                // store, as the originals from R04 on do, only with this
                // signed char store.
                *(signed char *)&operands[i]->desc->mem_ea->type =
                    (signed char)SHCGEN_DEREF_REGISTER(
                        operands[i]->desc->mem_ea->type);
            }
        }
        desc = operands[i]->desc;
        busy_regs |= ea_register_mask(SHCGEN_RESULT_EA(desc));
        later_fpr_reads |= (short)operands[i]->desc->freused_regs;
#if SHC_RELEASE >= 5031
        later_gpr_reads |= (short)operands[i]->desc->reused_regs;
#endif
        tmp_regs = (short)operands[i]->desc->temp_regs;
        later_temps |=
            SHCGEN_FPRS_IN_BOTH(operands[i]->desc->ftemp_regs) | (int)tmp_regs;
#if SHC_RELEASE != 5010
        node->desc->temp_regs |= (unsigned short)tmp_regs;
        node->desc->ftemp_regs |= operands[i]->desc->ftemp_regs;
#endif
    }
    node->desc->busy_regs = (unsigned short)busy_regs;
    node->desc->fbusy_regs = (unsigned short)(busy_regs >> 16);
}
