#include "shcgen_call.h"

int SHC_CDECL call_arguments_use_stack(shcgen_node *arg)
{
    int uses_stack;
    shcgen_node *operand;
    shcgen_node_desc *desc;

    // The originals return 1 from the loop and keep the other answer in
    // uses_stack. With a return for each, VC4.1's function has 111 bytes, not
    // 120, in R26. VC6's function has 103, not 102.
    uses_stack = 0;
    if (arg != 0 && arg->op == SHCGEN_IL_ARG) {
        if (!SHCGEN_INDIRECT_DOUBLE(arg->parent) &&
            (arg->parent->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_STRUCT) {
            for (operand = arg->child; operand->op != SHCGEN_IL_E_ARG;
                 operand = operand->next) {
                desc = operand->desc;
                if ((desc->eval_flags & SHCGEN_PUSH_RESULT) != 0 &&
                    desc->target_regs == 0 && desc->ftarget_regs == 0) {
                    return 1;
                }
            }
        } else {
            uses_stack = 1;
        }
    }
    return uses_stack;
}
