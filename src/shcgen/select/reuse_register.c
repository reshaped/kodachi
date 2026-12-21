// The register that a template's slot may take over from an operand.
#include "shcgen_scratch_reg.h"
#include "shcgen_template_plan.h"
#include "shcgen_tree.h"

// Whether r is none of DR4..DR14. DR0 and DR2 hold FR0..FR3, which the
// register cache tracks. R10 decodes no pairs.
#if SHC_RELEASE == 5010
#define OUTSIDE_PAIR_RANGE(r) 1
#else
#define OUTSIDE_PAIR_RANGE(r) ((r) > SHC_REG_DR14 || (r) <= SHC_REG_DR2)
#endif

short SHC_CDECL reusable_operand_register(shcgen_node *node, shcgen_ea *extra0,
                                          shcgen_ea *extra1, unsigned int spec,
                                          short target_reg,
                                          signed char slot_state)
{
    short reg;
    const shcgen_node *operand;
    const shcgen_ea *opnd_ea;
    const shcgen_node_desc *desc;
    unsigned char ea_kind;
    signed char base_reg;

    SHCGEN_HOST_INIT(operand, 0);
    SHCGEN_HOST_INIT(opnd_ea, 0);
    reg = -1;
    switch (spec & SHCGEN_SPEC_SOURCE_MASK) {
    case SHCGEN_SPEC_LEFT:
        operand = node->child;
        desc = operand->desc;
        opnd_ea = SHCGEN_RESULT_EA(desc);
        break;
    case SHCGEN_SPEC_RIGHT:
        operand = (node->child != 0) ? node->child->next : 0;
        desc = operand->desc;
        opnd_ea = SHCGEN_RESULT_EA(desc);
        break;
    case SHCGEN_SPEC_THIRD:
        operand = nth_operand(node, 3);
        desc = operand->desc;
        opnd_ea = SHCGEN_RESULT_EA(desc);
        break;
    case SHCGEN_SPEC_FOURTH:
        operand = nth_operand(node, 4);
        desc = operand->desc;
        opnd_ea = SHCGEN_RESULT_EA(desc);
        break;
    case SHCGEN_SPEC_EXTRA0:
        operand = 0;
        opnd_ea = extra0;
        break;
    case SHCGEN_SPEC_EXTRA1:
        operand = 0;
        opnd_ea = extra1;
        break;
    }
    if (operand != 0 && operand->desc->opnd_class == SHCGEN_OPND_TEMP) {
        reg = opnd_ea->base;
    } else if ((spec & SHCGEN_SPEC_REUSE_FIXED) == SHCGEN_SPEC_REUSE_FIXED &&
               operand != 0 && operand->desc->opnd_class == SHCGEN_OPND_FIXED) {
        reg = opnd_ea->base;
    } else {
        ea_kind = (unsigned char)(opnd_ea->type & SHC_EA_MODE_MASK);
        if (ea_kind == SHC_EA_REG ||
            ((spec & SHCGEN_SPEC_BLOCK_INDIRECT) !=
                 SHCGEN_SPEC_BLOCK_INDIRECT &&
             (ea_kind == SHC_EA_INDIRECT || ea_kind == SHC_EA_DISP) &&
             (spec & SHCGEN_SPEC_FLOAT_MASK) == 0)) {
            // base_reg holds the base as a signed char for the test below, as
            // in the originals. With reg, VC4.1's function is 6 or 7 bytes
            // longer. VC6's is 1 byte longer.
            base_reg = opnd_ea->base;
            reg = base_reg;
            // R4..R14, FR4..FR15 and from R26 on DR4..DR14 qualify where no
            // variable holds them, and R0..R3 where the register cache
            // doesn't mark them IN_USE. No other does, FR0..FR3 included.
            if (((reg >= SHC_REG_SP || reg <= SHC_REG_R3) &&
                 (reg > SHC_REG_FR15 || reg <= SHC_REG_FR3) &&
                 OUTSIDE_PAIR_RANGE(reg)) ||
                !SHCGEN_IS_TEMP_REG(base_reg)) {
                if (reg > SHC_REG_R3 || reg < SHC_REG_R0 ||
                    (g_gpr_contents[reg].flags & SHCGEN_CACHE_IN_USE) != 0) {
                    reg = -1;
                }
            }
        }
    }
    // The low bits of a floating request mean FR0..FR3 from R31 on. The last
    // test reads them as R0..R3 all the same: an FRn or a DRn shifts by n,
    // its number modulo 32 on x86, less 16 for an FR.
    if (reg != -1 &&
        ((slot_state != SHCGEN_SLOT_STATE_RESULT && target_reg == reg) ||
#if SHC_RELEASE >= 5031
         ((spec & SHCGEN_SPEC_FLOAT) != 0 &&
          (SHCGEN_REG_BIT(reg - SHC_REG_FR0) & spec & SHCGEN_SPEC_LOW_MASK) !=
              0) ||
         ((spec & SHCGEN_SPEC_FLOAT_PAIR) != 0 &&
          (SHCGEN_DR_PAIR_BITS(reg) & spec & SHCGEN_SPEC_LOW_MASK) != 0) ||
#endif
         ((SHCGEN_REG_BIT(reg) & spec & SHCGEN_SPEC_LOW_MASK) != 0))) {
        reg = -1;
    }
    return reg;
}
