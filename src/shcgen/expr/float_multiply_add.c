// A float + or += of a product, planned as one FMAC.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_expr.h"
#include "shcgen_memory.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_move.h"
#include "shcgen_template_plan.h"

// FR1 to FR3, the scratch FPRs but FR0: the preference of the operands that
// don't take FR0.
#define FMAC_OTHER_FPRS (SHCGEN_SCRATCH_FPR_MASK & ~SHCGEN_FR0_MASK)

// VC4.1 builds R28 only with node's first operand read from mul_node, which
// holds it, and with the mask kept in other_fprs from its first use to its
// second. From the plain reads, R28 has 1386 bytes for 1382.
#if SHC_VC4 && SHC_RELEASE == 5028
#define FIRST_OPERAND(node) mul_node
#define SET_OTHER_FPRS (other_fprs = FMAC_OTHER_FPRS)
#define OTHER_FPRS other_fprs
#else
#define FIRST_OPERAND(node) (node)->child
#define SET_OTHER_FPRS FMAC_OTHER_FPRS
#define OTHER_FPRS FMAC_OTHER_FPRS
#endif

// val3's FR0 flag, which gives a left factor FR0.
#define FR0_FLAG 0x01

// The registers that address the store of a +='s sum, from R31 on.
#if SHC_RELEASE >= 5031
#define STORE_ADDRESS_REGS address_regs
#else
#define STORE_ADDRESS_REGS 0
#endif

void SHC_CDECL prepare_float_multiply_add(shcgen_node *node)
{
    // VC4.1 gives the locals their registers by the order they are declared in.
    // It builds R28 only from the first order, R32 and R01 only from the
    // second, R03 only from the third, and R10 and R26 only from the last. From
    // the last, 17 of R32's 1474 bytes differ, and 17 of R03's 1464.
    // first_scratch_bit is unsigned for VC6: from an int, 4 of R04's 1493 bytes
    // differ.
#if SHC_VC4 && SHC_RELEASE == 5028
    int addend_slot;
    unsigned short other_fprs;
    int mul_is_right;
    int first_scratch_bit;
    shcgen_node_desc *result_desc;
    shcgen_ea *input_ea;
    shcgen_node *mul_left;
    shcgen_node *mul_node;
    short operand_reg;
    shcgen_node_desc *desc;
    short scratch_reg;
    shcgen_node *addend;
    shcgen_node *operands[3];
    int i;
    unsigned int live_regs;
    shcgen_ea *register_ea;
    shcgen_node *mul_right;
#elif SHC_VC4 && (SHC_RELEASE == 5031 ||                                       \
                  SHC_RELEASE == 5032 || SHC_RELEASE == 5101)
    int first_scratch_bit;
    shcgen_node_desc *result_desc;
    shcgen_node *mul_left;
    shcgen_ea *register_ea;
    short scratch_reg;
    int mul_is_right;
    int i;
    shcgen_node *operands[3];
    int addend_slot;
    shcgen_node_desc *desc;
    shcgen_node *mul_right;
    short operand_reg;
    unsigned int live_regs;
    shcgen_node *mul_node;
    shcgen_ea *input_ea;
    shcgen_node *addend;
#elif SHC_VC4 && SHC_RELEASE == 5103
    int first_scratch_bit;
    shcgen_node_desc *result_desc;
    shcgen_node *mul_right;
    shcgen_ea *register_ea;
    short scratch_reg;
    int mul_is_right;
    shcgen_node_desc *desc;
    shcgen_node *operands[3];
    int addend_slot;
    int i;
    shcgen_node *mul_left;
    short operand_reg;
    unsigned int live_regs;
    shcgen_node *mul_node;
    shcgen_ea *input_ea;
    shcgen_node *addend;
#else
    shcgen_node_desc *desc;
#if SHC_RELEASE != 5010
    unsigned int first_scratch_bit;
    shcgen_node_desc *result_desc;
    short scratch_reg;
#endif
    shcgen_node *mul_right;
    shcgen_ea *register_ea;
    int mul_is_right;
    int i;
    shcgen_node *operands[3];
    int addend_slot;
    shcgen_node *mul_left;
    short operand_reg;
    unsigned int live_regs;
    shcgen_node *addend;
    shcgen_node *mul_node;
    shcgen_ea *input_ea;
#endif
#if SHC_RELEASE >= 5031
    short address_regs = 0;
    unsigned int cached_gprs = 0;
#endif

    SHCGEN_HOST_INIT(addend_slot, 0);
    SHCGEN_HOST_INIT(input_ea, 0);
    mul_node = node->child;
    if (mul_node->op == SHCGEN_IL_MUL) {
        addend = (mul_node != 0) ? mul_node->next : 0;
        mul_is_right = 0;
    } else {
        addend = FIRST_OPERAND(node);
        mul_node = (addend != 0) ? addend->next : 0;
        mul_is_right = 1;
    }
    mul_left = mul_node->child;
    mul_right = (mul_left != 0) ? mul_left->next : 0;
    // FMAC reads one factor from FR0 without naming it: the left one where its
    // val3 has FR0_FLAG, and the right one otherwise. The other factor and the
    // addend prefer FR1 to FR3.
    if ((mul_left->val3 & FR0_FLAG) != 0) {
        mul_left->desc->fpref_regs = SHCGEN_FR0_MASK;
        mul_right->desc->fpref_regs = SET_OTHER_FPRS;
        addend->desc->fpref_regs = OTHER_FPRS;
    } else {
        mul_left->desc->fpref_regs = SET_OTHER_FPRS;
        mul_right->desc->fpref_regs = SHCGEN_FR0_MASK;
        addend->desc->fpref_regs = OTHER_FPRS;
    }
    // The factors are planned here, as operands of node, and their * gets no
    // dispatch of its own. They come first, unless node has side effects and
    // the addend is node's left operand.
    if ((node->desc->eval_flags & SHCGEN_HAS_SIDE_EFFECTS) != 0 &&
        mul_is_right) {
        operands[0] = addend;
        operands[1] = mul_left;
        operands[2] = mul_right;
    } else {
        operands[0] = mul_left;
        operands[1] = mul_right;
        operands[2] = addend;
    }
    SHCGEN_BEGIN_OPERAND(operands[0]->desc, node->desc);
    prepare_node(operands[0]);
#if SHC_RELEASE >= 5031
    // cached_gprs says which of R0..R3 hold a cached constant or variable once
    // operands[0] is planned, for protect_fmac_operand_registers. R32 and R01
    // record it only where operands[0] is a location, and R03 and later
    // always.
#if SHC_RELEASE < 5103
    if (operands[0]->desc->usage == SHCGEN_USE_LOCATION)
#endif
    {
        for (i = 0; i < SHCGEN_CACHE_SLOTS; i++) {
            if (SHCGEN_CACHE_OCCUPIED(g_gpr_contents[i])) {
                cached_gprs |= SHCGEN_REG_BIT(i);
            }
        }
    }
#endif
    for (i = 1; i < 3; i++) {
        SHCGEN_BEGIN_OPERAND(operands[i]->desc, operands[i - 1]->desc);
        prepare_node(operands[i]);
    }
#if SHC_RELEASE >= 5031
    protect_fmac_operand_registers(node, operands, cached_gprs);
#else
    protect_fmac_operand_registers(node, operands);
#endif
    register_ea = alloc_zeroed(sizeof(shcgen_ea));
    live_regs = SHCGEN_UNSIGNED_REG_BIT(SHC_REG_FR0);
    for (i = 0; i < 3; i++) {
        desc = operands[i]->desc;
        input_ea = SHCGEN_RESULT_EA(desc);
        live_regs |= ea_register_mask(input_ea);
    }
    // The loads go last operand first, the order in which the stack returns
    // what evaluation pushed.
    for (i = 2; i >= 0; i--) {
        desc = operands[i]->desc;
        input_ea = SHCGEN_RESULT_EA(desc);
        if (operands[i] != addend) {
            if ((desc->fpref_regs & SHCGEN_FR0_MASK) != 0) {
                operand_reg = SHC_REG_FR0;
            } else if ((input_ea->type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
                operand_reg = input_ea->base;
            } else {
                operand_reg = choose_float_register((int)live_regs >> 16, 0);
            }
            node->desc->template_regs[i] = (signed char)operand_reg;
            fill_ea(register_ea, SHC_EA_REG, operand_reg, -1, 0, 0, 0);
            plan_operand_transfer(input_ea, register_ea,
                                  i | SHCGEN_SLOT_TEMPLATE_MOVE, node,
                                  SHCGEN_MACRO_LOAD_REGISTER,
                                  operands[i]->type & SHCGEN_TY_BASE_MASK,
                                  live_regs, live_regs, node);
        } else {
            // The sum takes the addend's register where that is a
            // temporary, or FIXED and updated by +=.
            if (desc->opnd_class == SHCGEN_OPND_TEMP) {
                operand_reg = input_ea->base;
            } else if (node->op == SHCGEN_IL_A_ADD &&
                       desc->opnd_class == SHCGEN_OPND_FIXED) {
                operand_reg = input_ea->base;
            } else {
                // Otherwise the sum gets a register of its own: node's dest
                // register, where live_regs leaves it free, or node's target
                // FPR, or a free FPR. The target is tested against live_regs by
                // its register number, not its bit. So FR2, 0x12, tests the
                // bits of R1 and R4.
                desc = node->desc;
                if (SHCGEN_EA_MODE_IS(&desc->dest, SHC_EA_REG) &&
                    (live_regs & SHCGEN_REG_BIT(desc->dest.base)) == 0) {
                    operand_reg = desc->dest.base;
                } else if (desc->ftarget_regs != 0 &&
                           (live_regs &
                            (unsigned int)(int)float_mask_to_register(
                                (short)desc->ftarget_regs)) == 0) {
                    operand_reg =
                        float_mask_to_register((short)node->desc->ftarget_regs);
                } else {
                    operand_reg =
                        choose_float_register((int)live_regs >> 16, 0);
                }
            }
            node->desc->template_regs[i] = (signed char)operand_reg;
            fill_ea(register_ea, SHC_EA_REG, operand_reg, -1, 0, 0, 0);
            plan_operand_transfer(input_ea, register_ea,
                                  i | SHCGEN_SLOT_TEMPLATE_MOVE, node,
                                  SHCGEN_MACRO_LOAD_REGISTER,
                                  operands[i]->type & SHCGEN_TY_BASE_MASK,
                                  live_regs, live_regs, node);
            addend_slot = i;
        }
        live_regs ^= ea_register_mask(input_ea);
        SHCGEN_TAKE_TEMP_FR(node->desc, node->desc->template_regs[i]);
        live_regs |= SHCGEN_REG_BIT(node->desc->template_regs[i]);
    }
    fill_ea(&node->desc->value, SHC_EA_REG,
            node->desc->template_regs[addend_slot], -1, 0, 0, 0);
#if SHC_RELEASE >= 5104
    // From R04 on, the register cache forgets the sum's register, which the
    // FMAC overwrites.
    invalidate_register_contents(
        SHCGEN_BANK_BITS(node->desc->template_regs[addend_slot]));
#endif
    desc = node->desc;
    if (((int)(short)g_var_fpr_mask &
         SHCGEN_REG_BIT(node->desc->template_regs[addend_slot] -
                        SHC_REG_FR0)) != 0) {
        desc->opnd_class = SHCGEN_OPND_FIXED;
    } else {
        desc->opnd_class = SHCGEN_OPND_TEMP;
    }
    if (addend->desc->usage == SHCGEN_USE_LOCATION) {
        // For +=, the addend is node's left operand, a location, and so
        // operands[0]. The loads end with it, which leaves its location in
        // input_ea for the store.
        fill_ea(register_ea, SHC_EA_REG, node->desc->template_regs[addend_slot],
                -1, 0, 0, 0);
        plan_operand_transfer(
            register_ea, input_ea,
            SHCGEN_SLOT_TEMPLATE_MOVE | SHCGEN_FMAC_STORE_SLOT, node,
            SHCGEN_MACRO_STORE_REGISTER, addend->type & SHCGEN_TY_BASE_MASK,
            (unsigned int)(int)(short)node->desc->busy_regs, 0, node);
#if SHC_RELEASE >= 5031
        address_regs = (short)ea_register_mask(input_ea);
#endif
    }
    free_ea(register_ea);
#if SHC_RELEASE != 5010
    // FMAC works only in single precision. Where PR may be 1 here,
    // emit_fmac_node_code clears it by an FPRSET, through two scratch GPRs.
    if (SHCGEN_TRACK_PR(g_request) && g_fpscr_pr != SHCGEN_FPSCR_PR_SINGLE) {
        // From R31 on, both choices and their retries keep off the registers
        // that address the += store. In R26 and R28 a retry can take one.
        scratch_reg = choose_general_register(
            (int)result_reg_exclusion_mask(node) | STORE_ADDRESS_REGS, 0, 0);
        if (scratch_reg == -1) {
            scratch_reg = choose_general_register(STORE_ADDRESS_REGS, 0, 0);
        }
        node->desc->template_regs[SHCGEN_FMAC_FPRSET_SLOT] =
            (signed char)scratch_reg;
        node->desc->temp_regs |= (unsigned short)SHCGEN_REG_BIT(scratch_reg);
        first_scratch_bit = SHCGEN_REG_BIT(scratch_reg);
        scratch_reg =
            choose_general_register((int)result_reg_exclusion_mask(node) |
                                        first_scratch_bit | STORE_ADDRESS_REGS,
                                    0, 0);
        if (scratch_reg == -1) {
            scratch_reg = choose_general_register(
                first_scratch_bit | STORE_ADDRESS_REGS, 0, 0);
        }
        node->desc->template_regs[SHCGEN_FMAC_FPRSET_SLOT + 1] =
            (signed char)scratch_reg;
        node->desc->temp_regs |= (unsigned short)SHCGEN_REG_BIT(scratch_reg);
        // Nothing else reads result_desc. VC4.1 builds the originals of R26 to
        // R01 only with it. Without it, 9 to 37 bytes differ. No count of names
        // above the function makes it match.
        result_desc = node->desc;
        result_desc->mode_flags |= SHCGEN_SET_FPSCR_PR;
#if SHC_RELEASE >= 5031
        // From R31 on, g_fpscr_pr records the cleared PR. R26 and R28 leave
        // it as it was.
        g_fpscr_pr = SHCGEN_FPSCR_PR_SINGLE;
#endif
    }
#endif
}
