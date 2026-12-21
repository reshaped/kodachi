#include "shcgen_addr.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"

// One displacement less another. The native build subtracts as unsigned, so
// that the difference wraps in 32 bits as the original's does.
#if defined(_MSC_VER)
#define DISP_SUB(a, b) ((a) - (b))
#else
#define DISP_SUB(a, b) ((int)((unsigned int)(a) - (unsigned int)(b)))
#endif

// The rules g_sub_fold_kind gives a pair of operand classes, numbered apart
// from the ADD rules, and what each makes of left less right:
//
//   SUB_KEEP_LEFT     left's mode, for a frame slot less a constant or a
//                     constant less a symbol
//   SUB_IMMEDIATE     an immediate, for a symbol less a symbol or a constant
//   SUB_FRAME_PAIR    an immediate, for two frame slots
//   SUB_CANCEL_BASE   an immediate, for two addresses on one register
//   SUB_BASE_OFFSET   @(disp,Rn), for a register address less a constant

#define SUB_IMMEDIATE 1
#define SUB_KEEP_LEFT 2
#define SUB_FRAME_PAIR 3
#define SUB_BASE_OFFSET 4
#define SUB_CANCEL_BASE 5

short SHC_CDECL fold_address_sub(shcgen_node *node, shcgen_node *left,
                                 shcgen_node *right)
{
    short fold_result;
    short left_class;
    short right_class;
    int displacement;
    const shcgen_ea *left_ea;
    const shcgen_ea *right_ea;
    shcgen_label_ref *merged_labels;

    fold_result = 0;
    left_class = classify_address_operand(left);
    right_class = classify_address_operand(right);

    left_ea = SHCGEN_RESULT_EA(left->desc);
    right_ea = SHCGEN_RESULT_EA(right->desc);

    switch ((signed char)g_sub_fold_kind[left_class][right_class]) {
    case SUB_KEEP_LEFT:
        // A frame slot's address folds only if the difference stays on its
        // side of the frame base.
        if (left_class == SHCGEN_ADDR_FRAME &&
            !((left_ea->disp < 0 && DISP_SUB(left_ea->disp, right_ea->disp) <=
                                        SHCGEN_LAST_LOCAL_DISP) ||
              (left_ea->disp >= 0 &&
               DISP_SUB(left_ea->disp, right_ea->disp) >= 0))) {
            break;
        }
        // left_ea already names left's result. Both compilers build the
        // originals only with a fresh read from left->desc. With left_ea
        // instead, VC4.1's function has 600 bytes, not 628. VC6's function has
        // 640, not 724.
        copy_ea_into(&node->desc->value, SHCGEN_RESULT_EA(left->desc));
        node->desc->value.disp =
            DISP_SUB(node->desc->value.disp, right_ea->disp);
        node->desc->value.labels = combine_label_ref_lists(
            left_ea->labels, right_ea->labels, SHCGEN_LABEL_SUBTRACT);
        fold_result = SHCGEN_FOLD_MATCHED;
        break;
    case SUB_FRAME_PAIR:
        // Two frame slots' addresses on one side of the frame base differ
        // by a constant. The test reads only their signs, so offsets -3 to
        // -1, above SHCGEN_LAST_LOCAL_DISP, count as locals'.
        if (!((left_ea->disp >= 0 && right_ea->disp >= 0) ||
              (left_ea->disp < 0 && right_ea->disp < 0))) {
            break;
        }
        fill_ea(&node->desc->value, SHC_EA_IMMEDIATE, -1, -1, 0,
                DISP_SUB(left_ea->disp, right_ea->disp), 0);
        fold_result = SHCGEN_FOLD_MATCHED;
        break;
    case SUB_BASE_OFFSET:
        // right is a constant without labels, so the difference has left's
        // labels alone. The copy shares left's list, and copy_label_ref_list
        // then gives it one of its own. The native build copies the whole
        // operand, which a host's wider label pointer can make larger than
        // SHCGEN_EA_WORDS.
        displacement = DISP_SUB(left_ea->disp, right_ea->disp);
#if defined(_MSC_VER)
        copy_words(&node->desc->value, left_ea, SHCGEN_EA_WORDS);
#else
        node->desc->value = *left_ea;
#endif
        node->desc->value.disp = displacement;
        if (left_ea->labels != 0) {
            node->desc->value.labels = copy_label_ref_list(left_ea->labels);
        }
        node->desc->value.type =
            SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_DISP);
        node->desc->value.type |= SHCGEN_EA_ADDRESS;
        fold_result = SHCGEN_FOLD_MATCHED;
        if (left_ea->disp != 0 && right_ea->disp != 0) {
            fold_result |= SHCGEN_FOLD_SKIP_DISP_CHECK;
        }
        break;
    case SUB_CANCEL_BASE:
        // The classes tell R0 from the other registers, but not those from one
        // another. Only operands on the same register go on to SUB_IMMEDIATE,
        // where the base cancels.
        if (left_ea->base != right_ea->base) {
            break;
        }
        // Fall through.
    case SUB_IMMEDIATE:
        // The difference is an immediate. A common base cancels, and so
        // does a label on both sides. Any labels left stay with the
        // immediate until relocation.
        merged_labels = combine_label_ref_lists(
            left_ea->labels, right_ea->labels, SHCGEN_LABEL_SUBTRACT);
        fill_ea(&node->desc->value, SHC_EA_IMMEDIATE, -1, -1, 0,
                DISP_SUB(left_ea->disp, right_ea->disp), merged_labels);
        fold_result = SHCGEN_FOLD_MATCHED;
        break;
    case SHCGEN_NO_ADDRESS_RULE:
        break;
    default:
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ADDRESS_FOLD);
        break;
    }
    return fold_result;
}
