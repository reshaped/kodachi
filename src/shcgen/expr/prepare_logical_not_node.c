// The handler for !.
#include "shcgen_addr.h"
#include "shcgen_expr.h"
#include "shcgen_fold.h"
#include "shcgen_reg_choice.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"

// n->op as a signed char, which no IL opcode makes negative. VC4.1 and VC6 then
// load the child's op after its dispatch with the originals' MOVSX.
#define SIGNED_OP(n) (*(signed char *)&(n)->op)

// Whether a node of op and descriptor d gives its result by branching. A ! of
// such a node swaps the node's exits and needs no instruction.
#define CAN_SWAP_EXITS(op, d)                                                  \
    ((op) == SHCGEN_IL_NOT ||                                                  \
     ((op) >= SHCGEN_IL_EQ && (op) <= SHCGEN_IL_OR) ||                         \
     ((op) == SHCGEN_IL_CALL &&                                                \
      ((d)->builtin == SHCGEN_BUILTIN_GBR_TST_BYTE ||                          \
       (d)->builtin == SHCGEN_BUILTIN_TAS)))

void SHC_CDECL prepare_logical_not_node(shcgen_node *node)
{
    shcgen_node *child;
    shcgen_node_desc *desc;
    shcgen_ea *dest;
    unsigned char ea_kind;
    short reg;
    unsigned char operand_class;
    signed char usage;
    signed char op;

    child = node->child;
    // A condition's exits come from its parent. Any other ! whose parent
    // isn't ! makes a new true_label, even for an unused value.
    if (node->desc->usage != SHCGEN_USE_CONDITION && node->parent != 0 &&
        node->parent->op != SHCGEN_IL_NOT) {
        node->desc->true_label = make_new_label_number();
    }
    child->desc->true_label = node->desc->false_label;
    child->desc->false_label = node->desc->true_label;
    if ((usage = node->desc->usage) != SHCGEN_USE_DISCARD) {
        op = child->op;
        if (CAN_SWAP_EXITS(op, child->desc)) {
            if (usage == SHCGEN_USE_VALUE) {
                dest = &node->desc->dest;
                ea_kind = (unsigned char)(dest->type & SHC_EA_MODE_MASK);
                if (SHCGEN_MODE_IS(ea_kind, SHC_EA_REG)) {
                    copy_ea_into(&child->desc->dest, dest);
                } else if (node->desc->target_regs != 0) {
                    reg = mask_to_register((int)(short)node->desc->target_regs);
                    fill_ea(&child->desc->dest, SHC_EA_REG, (int)reg, -1, 0, 0,
                            0);
                }
            }
        } else {
            select_node_template(node, &g_not_select, SHCGEN_SELECT_TYPE, 1,
                                 &node->desc->tmpl);
            apply_template_operand_constraints(node);
        }
    }
    SHCGEN_BEGIN_SIBLING(child->desc, node->desc);
    if (node->desc->tmpl != 0) {
        child->desc->busy_regs &=
            (unsigned short)(~(unsigned short)node->desc->tmpl->clobbers);
    }

    prepare_node(child);
    if ((child->desc->eval_flags & SHCGEN_CONDITION_READY) != 0) {
        node->desc->eval_flags |= SHCGEN_CONDITION_READY;
    }
    if (node->desc->usage != SHCGEN_USE_CONDITION) {
        if ((operand_class = (desc = child->desc)->opnd_class) ==
            SHCGEN_OPND_CONSTANT) {
            fold_constant_node(node);
            return;
        }
        // Planning the child may have rewritten it, so it is tested again. The
        // template chosen before could tell only constants from the rest. This
        // choice reads the class the child has now.
        if (node->desc->usage != SHCGEN_USE_DISCARD &&
            !CAN_SWAP_EXITS(SIGNED_OP(child), desc)) {
            select_node_template(node, &g_not_select, SHCGEN_SELECT_TYPE, 0,
                                 &node->desc->tmpl);
            apply_template_to_node(node, node->desc->tmpl, SHCGEN_SLOT_TEMPLATE,
                                   0, 0, result_reg_exclusion_mask(node), node);
            return;
        }
        if (node->desc->usage == SHCGEN_USE_VALUE) {
            // VC6 builds R04 to R13 only with the child's class read from
            // operand_class, which it knows isn't CONSTANT here. It then drops
            // the test that SHCGEN_INHERIT_REGS makes of the class. From
            // SHCGEN_TAKE_RESULT the function has 711 bytes for 670.
#if SHC_VC6
            SHCGEN_INHERIT_REGS(node->desc, child->desc, operand_class,
                                node->desc->emit_flags);
            node->desc->frame_top = child->desc->frame_top;
            copy_ea_into(&node->desc->value, SHCGEN_RESULT_EA(child->desc));
            node->desc->opnd_class = child->desc->opnd_class;
#else
            SHCGEN_TAKE_RESULT(node->desc, child->desc);
#endif
        }
        // VC4.1 and VC6 build the originals' two exits only with this return.
        // It repeats the code below it. Without it, VC4.1's function is 16
        // bytes shorter. In VC6's, 234 of its 670 bytes differ.
        SHCGEN_EMIT_OPERANDS_ONLY(node->desc);
        return;
    }
    // As a condition, ! emits nothing but the child, which branches to the
    // swapped exits.
    SHCGEN_EMIT_OPERANDS_ONLY(node->desc);
}
