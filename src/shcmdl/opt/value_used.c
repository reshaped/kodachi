// Which values are used, and the expressions whose values go unused.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_io.h"
#include "shcmdl_opt.h"
#include "shcmdl_tree.h"

// Bit i retains the operand at zero-based index i.
#define KEEP_LEFT 1
#define KEEP_RIGHT 2

void SHC_CDECL set_value_used_flag(il_node *node)
{
    int position;
    il_node *parent;

    position = operand_index(node);
    node->flag &= ~IL_VALUE_USED;
    parent = node->parent;
    switch (parent->op) {
    case IL_BLOCK:
    case IL_GLABEL:
    case IL_CLABEL:
    case IL_DLABEL:
        break;
    case IL_FOR:
        if (position == 4) {
            node->flag |= IL_VALUE_USED;
        }
        break;
    case IL_SWITCH:
        if (position == 1) {
            node->flag |= IL_VALUE_USED;
        }
        break;
    case IL_IF:
        if (position == 1) {
            node->flag |= IL_VALUE_USED;
        }
        break;
    case IL_WHILE:
    case IL_DO:
        if (position != 1) {
            node->flag |= IL_VALUE_USED;
        }
        break;
    case IL_AND:
    case IL_OR:
    case IL_COND:
        node->flag |= IL_VALUE_USED;
        break;
    case IL_COMMA:
        if (position != 1) {
            node->flag |=
                (unsigned short)((parent->flag & IL_VALUE_USED) ? IL_VALUE_USED
                                                                : 0);
        }
        break;
    default:
        // VC6 builds R04's to R13's originals only with the volatile test
        // joined to the others: apart, it has 420 bytes, not 408. VC4.1 builds
        // R10's to R03's only with it apart: joined, 452 bytes, not 464.
        if ((parent->op >= IL_CALL && parent->op <= IL_POD) ||
            (parent->op >= IL_A_ADD && parent->op <= IL_ASSIGN) ||
#if SHC_VC6
            parent->op < IL_CAST || (parent->type & TY_VOLATILE) != 0) {
#else
            parent->op < IL_CAST) {
            node->flag |= IL_VALUE_USED;
        } else if ((parent->type & TY_VOLATILE) != 0) {
#endif
            node->flag |= IL_VALUE_USED;
        } else {
            node->flag |=
                (unsigned short)((parent->flag & IL_VALUE_USED) ? IL_VALUE_USED
                                                                : 0);
        }
        break;
    }
    if ((g_debug_flags & SHCMDL_DEBUG_VALUE_USED) != 0 && g_opt_exp_pass == 0) {
        // VC6 builds R04's to R13's originals only with the parent read again
        // here: from the local, 227 of 408 bytes differ.
        printf(TRACE_FATHER_POSITION, g_op_names_upper[(int)node->parent->op],
               (node->parent->flag & IL_VALUE_USED) ? 1 : 0,
               operand_index(node), g_op_names_upper[(int)node->op],
               (node->flag & IL_VALUE_USED) ? 1 : 0);
    }
}

il_node *SHC_CDECL discard_unused_values(il_node *node)
{
    il_node *result;
    il_node *child;
    int keep;
    int index;

    result = node;
    if (((node->flag & IL_VALUE_USED) == 0 || node->op == IL_COMMA) &&
        !(node->op >= IL_CALL && node->op <= IL_POD) &&
        !(node->op >= IL_A_ADD && node->op <= IL_ASSIGN) &&
        (node->type & TY_VOLATILE) == 0) {
        keep = 0;
        child = node->child;
        index = 0;
        while (child != 0) {
            if ((child->flag & IL_HAS_SIDE_EFFECT) != 0 ||
                (child->flag & IL_HAS_VOLATILE) != 0) {
                keep |= (1 << index);
            }
            child = child->next;
            index++;
        }
        keep |= ((node->flag & IL_VALUE_USED) != 0 ? KEEP_RIGHT : 0);
        if (keep == 0) {
            // The line last reported is not reported again.
            if ((signed char)g_cmn_info->message_all == 1 && node->line != 0 &&
                node->op != IL_NULL && g_suppress_no_effect_warning == 0 &&
                node->line != g_last_warned_line) {
                g_last_warned_line = node->line;
                report_message(SHCMDL_MSG_NO_EFFECT, node, 0);
            }
            result = new_node(IL_NULL, node->type & TY_UNQUALIFIED_MASK);
            replace_and_free_node(node, result);
        } else if (node->op != IL_AND && node->op != IL_OR &&
                   node->op != IL_COND) {
            // &&, || and ?: stay as they are: as a comma, their later operands
            // would always run.
            if ((keep & KEEP_LEFT) != 0 && (keep & KEEP_RIGHT) != 0) {
                node->op = IL_COMMA;
            } else {
                result = copy_tree(COPY_SUBTREE, (keep & KEEP_LEFT) != 0
                                                     ? node->child
                                                     : node->child->next);
                replace_node(node, result);
                free_tree(node);
            }
        }
    }
    // Where result replaced node, node is free and these two bits are lost.
    // The copy holds its operand's flags already, and an IL_NULL needs
    // neither.
    node->flag |=
        (unsigned short)(((result->op >= IL_CALL && result->op <= IL_POD) ||
                          (result->op >= IL_A_ADD && result->op <= IL_ASSIGN))
                             ? IL_HAS_SIDE_EFFECT
                             : 0);
    node->flag |= (unsigned short)(((char)result->type & TY_VOLATILE) != 0
                                       ? IL_HAS_VOLATILE
                                       : 0);
    for (child = result->child; child != 0; child = child->next) {
        result->flag |= (unsigned short)((child->flag & IL_HAS_SIDE_EFFECT)
                                             ? IL_HAS_SIDE_EFFECT
                                             : 0);
        result->flag |=
            (unsigned short)((child->flag & IL_HAS_VOLATILE) ? IL_HAS_VOLATILE
                                                             : 0);
    }
    return result;
}
