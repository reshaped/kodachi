// The registers an operand uses, and those an operator's result must avoid.
#include "shcgen_reg_choice.h"

unsigned int SHC_CDECL ea_register_mask(shcgen_ea *operand)
{
    unsigned int mask;
    short base;

    mask = 0;
    switch ((signed char)operand->type & SHC_EA_MODE_MASK) {
    case SHC_EA_INDEXED:
    case SHC_EA_GBR_INDEXED:
        mask = SHCGEN_R0_MASK;
        // fall through
    case SHC_EA_REG:
    case SHC_EA_INDIRECT:
    case SHC_EA_PREDEC:
    case SHC_EA_POSTINC:
    case SHC_EA_DISP:
        base = operand->base;
        if (base >= 0 && base <= SHC_REG_FR15) {
            mask |= 1U << base;
        } else if (base >= SHC_REG_DR0 && base <= SHC_REG_DR14) {
#if SHC_RELEASE == 5010
            // R10 shifts by the register's own number: 0x20 + n for DRn and
            // 0x30 + n for FVn. x86 takes a shift's count mod 32. DRn
            // therefore sets the bits of Rn and R(n+1), not of FRn and
            // FR(n+1): DR0 gives 0x3. FVn still lands on FRn to FR(n+3).
            // SHCGEN_REG_BIT does the same natively.
            mask |= SHCGEN_REG_BIT(base) | SHCGEN_REG_BIT(base + 1);
#else
            mask |= (unsigned int)SHCGEN_DR_PAIR_BITS(base) << 16;
#endif
        } else if (base >= SHC_REG_FV0 && base <= SHC_REG_FV12) {
#if SHC_RELEASE == 5010
            mask |= SHCGEN_REG_BIT(base) | SHCGEN_REG_BIT(base + 1) |
                    SHCGEN_REG_BIT(base + 2) | SHCGEN_REG_BIT(base + 3);
#else
            mask |= (unsigned int)((1 << (base - (SHC_REG_FV0 - 3))) |
                                   (1 << (base - (SHC_REG_FV0 - 2))) |
                                   (1 << (base - (SHC_REG_FV0 - 1))) |
                                   (1 << (base - SHC_REG_FV0)))
                    << 16;
#endif
        }
        break;
    default:
        break;
    }
    return mask;
}

// R0's bit if ea names a symbol with a GBR attribute, else 0. ea may be null.
// Only R0 loads or stores through GBR. ea names a symbol as direct memory, or
// as an immediate with labels, by its first label. Direct memory without
// labels names symbol 0.
#define GBR_R0_MASK(ea)                                                        \
    ((ea) != 0 &&                                                              \
             (SHCGEN_EA_MODE(ea) == SHCGEN_EA_DIRECT_MEMORY ||                 \
              (SHCGEN_EA_MODE(ea) == SHC_EA_IMMEDIATE &&                       \
               (ea)->labels != 0)) &&                                          \
             (g_symbol_table[SHCGEN_ABS_INDEX(SHCGEN_EA_LAB0(ea))].attr &      \
              SHCGEN_ATTR_GBR_MASK) != 0                                       \
         ? SHCGEN_R0_MASK                                                      \
         : 0)

unsigned int SHC_CDECL result_reg_exclusion_mask(shcgen_node *node)
{
    shcgen_node *left;
    shcgen_node *right;
    shcgen_node_desc *desc;
    shcgen_ea *operand;
    unsigned int busy_mask;
    unsigned int left_temps;
    unsigned int right_temps;
    unsigned int left_r0;
    unsigned int right_r0;

    // Unlike SHCGEN_BOTH_BANKS, these joins don't sign-extend the GPR word.
    left_temps = left_r0 = right_temps = right_r0 = 0;
    busy_mask = ((unsigned int)(short)node->desc->fbusy_regs << 16) |
                (unsigned int)node->desc->busy_regs;
    left = node->child;
    if (left != 0) {
        desc = left->desc;
        operand = SHCGEN_RESULT_EA(desc);
        left_temps = ((unsigned int)(short)desc->ftemp_regs << 16) |
                     (unsigned int)desc->temp_regs;
        left_r0 = GBR_R0_MASK(operand);
        right = SHCGEN_SECOND_CHILD(node);
        if (right != 0) {
            desc = right->desc;
            operand = SHCGEN_RESULT_EA(desc);
            right_temps = ((unsigned int)(short)desc->ftemp_regs << 16) |
                          (unsigned int)desc->temp_regs;
            right_r0 = GBR_R0_MASK(operand);
        }
    }
    // VC4.1 builds R28 from the plain expression, as VC6 does R04 and later.
    // It builds R01 only with right_temps gathering the rest, and the other
    // releases only with right_r0 taking right_temps first.
#if SHC_VC4 && SHC_RELEASE == 5101
    right_temps |= left_r0;
    right_temps |= left_temps;
    right_temps |= right_r0;
    busy_mask &= ~right_temps;
#elif SHC_VC4 && SHC_RELEASE != 5028
    right_r0 |= right_temps;
    busy_mask &= ~(right_r0 | left_r0 | left_temps);
#else
    busy_mask &= ~(right_r0 | right_temps | left_r0 | left_temps);
#endif
    busy_mask |= (((unsigned int)(short)g_var_fpr_mask << 16) |
                  (unsigned int)g_var_gpr_mask);
    return busy_mask;
}
