#include "shcgen_r0.h"
#if defined(SHC_SATURN)
#include "shcgen_v4_rules.h"
#endif

void SHC_CDECL mark_node_clobbering_r0(shcgen_node *node)
{
    const shcgen_node *right;
    const shcgen_node *left;

    if ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_FLOATING) {
        if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&
            SHCGEN_FPU_LEVEL() != 0) {
            return;
        }
        if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE &&
            SHCGEN_DOUBLE_IN_REGS(g_request)) {
            return;
        }
        node->desc->selection_flags |= SHCGEN_MAY_CLOBBER_R0;
    } else {
        switch ((signed char)node->op) {
        case SHCGEN_IL_ASTER:
#if defined(SHC_SATURN)
            if (shcgen_read_r0(node)) {
                node->desc->selection_flags |= SHCGEN_MAY_CLOBBER_R0;
            }
#endif
            break;
        case SHCGEN_IL_CALL:
        case SHCGEN_IL_B_QUALIFY:
        case SHCGEN_IL_DIV:
        case SHCGEN_IL_MOD:
        case SHCGEN_IL_A_DIV:
        case SHCGEN_IL_A_MOD:
            node->desc->selection_flags |= SHCGEN_MAY_CLOBBER_R0;
            break;
        case SHCGEN_IL_B_AND:
        case SHCGEN_IL_B_XOR:
        case SHCGEN_IL_B_OR:
        case SHCGEN_IL_A_AND:
        case SHCGEN_IL_A_XOR:
        case SHCGEN_IL_A_OR:
            if ((node->child->op == SHCGEN_IL_CONST ||
                 SHCGEN_SECOND_CHILD(node)->op == SHCGEN_IL_CONST)
#if defined(SHC_SATURN)
                && !shcgen_bit_r0()
#endif
            ) {
                node->desc->selection_flags |= SHCGEN_MAY_CLOBBER_R0;
            }
            break;
        case SHCGEN_IL_EQ:
        case SHCGEN_IL_NE:
        case SHCGEN_IL_LT:
        case SHCGEN_IL_LE:
        case SHCGEN_IL_GT:
        case SHCGEN_IL_GE:
            // The originals repeat the test above. VC4.1 builds them only so.
            // With one body for both groups, the function is 36 bytes shorter.
            // VC6 builds them from either.
            if (node->child->op == SHCGEN_IL_CONST ||
                SHCGEN_SECOND_CHILD(node)->op == SHCGEN_IL_CONST) {
                node->desc->selection_flags |= SHCGEN_MAY_CLOBBER_R0;
            }
            break;
        case SHCGEN_IL_SL:
        case SHCGEN_IL_SR:
        case SHCGEN_IL_A_SL:
        case SHCGEN_IL_A_SR:
            if (g_request->cpu < SHCGEN_CPU_SH3) {
                right = SHCGEN_SECOND_CHILD(node);
                if (right->op != SHCGEN_IL_CONST) {
                    node->desc->selection_flags |= SHCGEN_MAY_CLOBBER_R0;
                }
            }
            break;
        case SHCGEN_IL_MUL:
        case SHCGEN_IL_A_MUL:
            if (g_request->cpu < SHCGEN_CPU_SH2) {
                left = node->child;
                right = SHCGEN_SECOND_CHILD(node);
                if (right->op != SHCGEN_IL_CONST &&
                    left->op != SHCGEN_IL_CONST) {
                    node->desc->selection_flags |= SHCGEN_MAY_CLOBBER_R0;
                }
            }
            break;
        }
    }
}
