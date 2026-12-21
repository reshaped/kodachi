// Check an operand's registers, evaluate a sum of labels, and free an
// operand.

#include "shcasm_listing.h"
#include "shcasm_literals.h"
#include "shcasm_platform.h"
#include "shcasm_relax.h"
#include "shcasm_state.h"

int SHC_CDECL evaluate_label_expression(int val, shcasm_label_ref *labels)
{
    shcasm_label_ref *node;
    int sum;

    sum = val;
    for (node = labels; node != 0; node = node->next) {
        if (node->sym1 > 0) {
            sum += find_symbol_by_id(node->sym1)->addr.value;
        } else if (node->sym1 != 0) {
            sum -= find_symbol_by_id(node->sym1)->addr.value;
        }
        if (node->sym2 > 0) {
            sum += find_symbol_by_id(node->sym2)->addr.value;
        } else if (node->sym2 != 0) {
            sum -= find_symbol_by_id(node->sym2)->addr.value;
        }
    }
    return sum;
}

#define REFUSE_OPERAND()                                                       \
    report_message_at_source_line(0, 0, SHCASM_MSG_BAD_OPERAND, 0, 0)

// Change op's mode, one under 16 to another, and keep its other bits.
#define CHANGE_MODE(op, mode)                                                  \
    ((op)->mode_flags = (char)(((op)->mode_flags & 0xf0) | (mode)))

void SHC_CDECL check_operand_registers(shcasm_ea_operand *op)
{
    switch (SHCASM_EA_MODE(op)) {
    case SHC_EA_NONE:
    case 13:
        REFUSE_OPERAND();
        break;
    case SHC_EA_REG:
        if (op->reg < 0 || op->reg > SHC_REG_XMTRX) {
            REFUSE_OPERAND();
        }
#if SHC_RELEASE == 5010
        if (op->reg >= SHC_REG_XF0 && op->reg < SHC_REG_XMTRX) {
            CHANGE_MODE(op, SHC_EA_XD_REG);
        }
#endif
        break;
    case SHC_EA_INDIRECT:
    case SHC_EA_PREDEC:
    case SHC_EA_POSTINC:
        if (op->reg < 0 || op->reg > SHC_REG_SP) {
            REFUSE_OPERAND();
        }
        break;
    case SHC_EA_CONTROL:
        if (op->reg < SHC_REG_SR || op->reg > SHC_REG_VBR) {
            REFUSE_OPERAND();
        }
        break;
    case SHC_EA_SYSTEM:
        if (op->reg < SHC_REG_MACH || op->reg > SHC_REG_PR) {
            REFUSE_OPERAND();
        }
        break;
    case SHC_EA_IMMEDIATE:
        break;
    case SHC_EA_DISP:
        if (op->reg < 0 || op->reg > SHC_REG_SP) {
            REFUSE_OPERAND();
        }
        if (op->offset == 0 && op->labels == 0) {
            CHANGE_MODE(op, SHC_EA_INDIRECT);
        }
        break;
    case SHC_EA_INDEXED:
        if (op->reg < 0 || op->reg > SHC_REG_SP ||
            op->index_reg != SHC_REG_R0) {
            REFUSE_OPERAND();
        }
        break;
    case SHC_EA_PC_REL:
        if (op->reg != SHC_REG_PC) {
            REFUSE_OPERAND();
        }
        break;
    case SHC_EA_GBR_REL:
        if (op->reg != SHC_REG_GBR) {
            REFUSE_OPERAND();
        }
        break;
    case SHC_EA_GBR_INDEXED:
        if (op->reg != SHC_REG_GBR || op->index_reg != SHC_REG_R0) {
            REFUSE_OPERAND();
        }
        break;
    case SHC_EA_FPUL:
        if (op->reg != SHC_REG_FPUL) {
            REFUSE_OPERAND();
        }
        break;
    case SHC_EA_FPSCR:
        if (op->reg != SHC_REG_FPSCR) {
            REFUSE_OPERAND();
        }
        break;
    default:
        REFUSE_OPERAND();
        break;
    }
}

void SHC_CDECL free_ea_operand(shcasm_ea_operand *op)
{
    shcasm_label_ref *next_term;
    shcasm_label_ref *term;

    if (op != 0) {
#if SHC_RELEASE >= 5031
        if (SHCASM_EA_MODE(op) != 0x0e) {
#endif
            for (term = op->labels; term != 0; term = next_term) {
                next_term = term->next;
                pool_free(term, sizeof(shcasm_label_ref));
            }
#if SHC_RELEASE >= 5031
        }
#endif
        pool_free(op, sizeof(shcasm_ea_operand));
    }
}
