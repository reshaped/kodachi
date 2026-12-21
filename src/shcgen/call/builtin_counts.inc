// The MAC builtins' cases of select_builtin_template, which includes them.
// They choose an unrolled template or a loop by the count of products. The
// count is the third C argument. It comes first in the reversed operand list,
// or second behind macwl's and macll's address mask. The first choice unrolls
// any constant count. The final one keeps that only for a number from 0 to
// MAC_UNROLL_LIMIT.
#define MAC_UNROLLED 0
#define MAC_LOOP 1
#define MAC_UNROLL_LIMIT 32U

case SHCGEN_BUILTIN_MACW:
case SHCGEN_BUILTIN_MACL:
if (before_operands == 1) {
    if (args->child->op == SHCGEN_IL_CONST) {
        return BUILTIN_TEMPLATES[MAC_UNROLLED];
    }
    return BUILTIN_TEMPLATES[MAC_LOOP];
}
desc = args->child->desc;
operand = SHCGEN_RESULT_EA(desc);
if ((operand->type & SHC_EA_MODE_MASK) == SHC_EA_IMMEDIATE &&
    operand->labels == 0 && (unsigned int)operand->disp <= MAC_UNROLL_LIMIT) {
    return BUILTIN_TEMPLATES[MAC_UNROLLED];
}
return BUILTIN_TEMPLATES[MAC_LOOP];
case SHCGEN_BUILTIN_MACWL:
case SHCGEN_BUILTIN_MACLL:
if (before_operands == 1) {
    second_arg = NEXT_ARGUMENT(args->child);
    if (second_arg->op == SHCGEN_IL_CONST) {
        return BUILTIN_TEMPLATES[MAC_UNROLLED];
    }
    return BUILTIN_TEMPLATES[MAC_LOOP];
}
first_arg = args->child;
operand = SHCGEN_RESULT_EA(NEXT_ARGUMENT(first_arg)->desc);
if ((operand->type & SHC_EA_MODE_MASK) == SHC_EA_IMMEDIATE &&
    operand->labels == 0 && (unsigned int)operand->disp <= MAC_UNROLL_LIMIT) {
    return BUILTIN_TEMPLATES[MAC_UNROLLED];
}
return BUILTIN_TEMPLATES[MAC_LOOP];
