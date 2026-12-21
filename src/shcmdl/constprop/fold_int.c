// The folds of int and unsigned int constants, with the constant lookup that
// propagation reads and the matcher of special_change's comparison.
#include "shcmdl_fp.h"
#include "shcmdl_opt.h"

il_node *SHC_CDECL find_constant_value(il_node *node)
{
    il_node *res;
    il_node *cmn;
    il_node *def;

    res = 0;
    cmn = node->cmnexp;
    if (node->op == IL_ID && cmn != 0) {
        if (cmn->op == IL_ASSIGN && cmn->child->next->op == IL_CONST &&
            ((cmn->child->type ^ cmn->child->next->type) &
             TY_UNQUALIFIED_MASK) == 0) {
            res = cmn->child->next;
        } else if (cmn->op == IL_CONST) {
            res = cmn;
        } else if (cmn->op == IL_ID && cmn->duptr != 0 &&
                   cmn->duptr->links != 0 && cmn->duptr->links->next == 0) {
            // Exactly one definition reaches this use.
            def = cmn->duptr->links->node;
            if (def->op == IL_ASSIGN) {
                def = def->child;
                if (def->next->op == IL_CONST &&
                    ((def->type ^ def->next->type) & TY_UNQUALIFIED_MASK) ==
                        0) {
                    res = def->next;
                }
            }
        }
    }
    return res;
}

short SHC_CDECL fold_int_add(const int *lhs, const int *rhs, int *dst)
{
    *dst = (int)((unsigned int)*rhs + (unsigned int)*lhs);
    return 0;
}

short SHC_CDECL fold_int_sub(const int *lhs, const int *rhs, int *dst)
{
    *dst = (int)((unsigned int)*lhs - (unsigned int)*rhs);
    return 0;
}

short SHC_CDECL fold_int_mul(const int *lhs, const int *rhs, int *dst)
{
    *dst = (int)((unsigned int)*lhs * (unsigned int)*rhs);
    return 0;
}

short SHC_CDECL fold_int_div(const int *lhs, const int *rhs, int *dst)
{
    if (*rhs == 0) {
        *dst = 0;
        return SHCMDL_FP_STATUS_INT_DIV_ZERO;
    }
    *dst = *lhs / *rhs;
    return 0;
}

short SHC_CDECL fold_int_neg(const int *src, int *dst)
{
    *dst = (int)(0U - (unsigned int)*src);
    return 0;
}

// Through R03, the original folds each comparison by testing the operands and
// storing 1 or 0 on either side of a branch. From R04 on, it stores the
// comparison with no branch. VC4.1 builds the branch only from an if: from
// the assigned comparison, it has 21 to 31 bytes where the original has 33 or
// 38. VC6 builds the other only from the assigned comparison: from the if,
// fold_int_not has 37 bytes for 22. Every comparison below, and
// fold_shr_signed's sign fill, is written both ways for that.
short SHC_CDECL fold_int_not(const int *src, int *dst)
{
#if SHC_VC6
    *dst = *src == 0;
#else
    if (*src == 0) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_int_cmpl(const int *src, int *dst)
{
    *dst = ~(*src);
    return 0;
}

short SHC_CDECL fold_int_eq(const int *lhs, const int *rhs, int *dst)
{
#if SHC_VC6
    *dst = *lhs == *rhs;
#else
    if (*lhs == *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_int_ne(const int *lhs, const int *rhs, int *dst)
{
#if SHC_VC6
    *dst = *lhs != *rhs;
#else
    if (*lhs != *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_int_lt(const int *lhs, const int *rhs, int *dst)
{
#if SHC_VC6
    *dst = *lhs < *rhs;
#else
    if (*lhs < *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_int_gt(const int *lhs, const int *rhs, int *dst)
{
#if SHC_VC6
    *dst = *lhs > *rhs;
#else
    if (*lhs > *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_or_signed(const int *lhs, const int *rhs, int *dst)
{
    *dst = *lhs | *rhs;
    return 0;
}

short SHC_CDECL fold_xor_signed(const int *lhs, const int *rhs, int *dst)
{
    *dst = *lhs ^ *rhs;
    return 0;
}

short SHC_CDECL fold_and_signed(const int *lhs, const int *rhs, int *dst)
{
    *dst = *lhs & *rhs;
    return 0;
}

short SHC_CDECL fold_shr_signed(const int *lhs, const int *rhs, int *dst)
{
    int shift;

    shift = *rhs;
    // A count of 32 or more, or a negative one, gives -1 for a negative lhs
    // and 0 otherwise.
    if ((unsigned int)shift >= 32U) {
#if SHC_VC6
        *dst = ((unsigned int)*lhs & 0x80000000U) != 0U ? -1 : 0;
#else
        if (((unsigned int)(*lhs) & 0x80000000U) != 0U) {
            *dst = -1;
            return 0;
        }
        *dst = 0;
#endif
        return 0;
    }
    // The test above takes every negative count, so this never runs.
    if (shift < 0) {
        *dst = (int)((unsigned int)*lhs << -shift);
        return 0;
    }
    *dst = *lhs >> shift;
    return 0;
}

short SHC_CDECL fold_shl_signed(const int *lhs, const int *rhs, int *dst)
{
    int shift;

    shift = *rhs;
    if ((unsigned int)shift >= 32U) {
        *dst = 0;
        return 0;
    }
    // The test above takes every negative count, so this never runs.
    if (shift < 0) {
        *dst = *lhs >> -shift;
        return 0;
    }
    *dst = (int)((unsigned int)*lhs << shift);
    return 0;
}

short SHC_CDECL fold_add_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs + *rhs;
    return 0;
}

short SHC_CDECL fold_sub_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs - *rhs;
    return 0;
}

short SHC_CDECL fold_mul_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs * *rhs;
    return 0;
}

short SHC_CDECL fold_div_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    if (*rhs == 0U) {
        *dst = 0U;
        return SHCMDL_FP_STATUS_INT_DIV_ZERO;
    }
    *dst = *lhs / *rhs;
    return 0;
}

short SHC_CDECL fold_neg_unsigned(const unsigned int *src, unsigned int *dst)
{
    *dst = 0U - *src;
    return 0;
}

short SHC_CDECL fold_lnot_unsigned(const unsigned int *src, unsigned int *dst)
{
#if SHC_VC6
    *dst = *src == 0U;
#else
    if (*src == 0U) {
        *dst = 1U;
        return 0;
    }
    *dst = 0U;
#endif
    return 0;
}

short SHC_CDECL fold_bnot_unsigned(const unsigned int *src, unsigned int *dst)
{
    *dst = ~(*src);
    return 0;
}

short SHC_CDECL fold_eq_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
#if SHC_VC6
    *dst = *lhs == *rhs;
#else
    if (*lhs == *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_lt_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
#if SHC_VC6
    *dst = *lhs < *rhs;
#else
    if (*lhs < *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_le_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
#if SHC_VC6
    *dst = *lhs <= *rhs;
#else
    if (*lhs <= *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_gt_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
#if SHC_VC6
    *dst = *lhs > *rhs;
#else
    if (*lhs > *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_ge_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
#if SHC_VC6
    *dst = *lhs >= *rhs;
#else
    if (*lhs >= *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_xor_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs ^ *rhs;
    return 0;
}

short SHC_CDECL fold_and_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs & *rhs;
    return 0;
}

short SHC_CDECL fold_shr_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    unsigned int shift;

    shift = *rhs;
    if (shift >= 32U) {
        *dst = 0U;
        return 0;
    }
    *dst = *lhs >> shift;
    return 0;
}

short SHC_CDECL fold_shl_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    unsigned int shift;

    shift = *rhs;
    if (shift >= 32U) {
        *dst = 0U;
        return 0;
    }
    *dst = *lhs << shift;
    return 0;
}

short SHC_CDECL fold_int_mod(const int *lhs, const int *rhs, int *dst)
{
    short err;
    int d;

    d = *rhs;
    if (d == 0) {
        err = SHCMDL_FP_STATUS_INT_DIV_ZERO;
    } else {
        *dst = *lhs - (*lhs / d) * d;
        err = 0;
    }
    return err;
}

short SHC_CDECL fold_mod_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    short err;
    unsigned int d;

    d = *rhs;
    if (d == 0U) {
        err = SHCMDL_FP_STATUS_INT_DIV_ZERO;
    } else {
        *dst = *lhs - (*lhs / d) * d;
        err = 0;
    }
    return err;
}

short SHC_CDECL fold_ge_signed(const int *lhs, const int *rhs, int *dst)
{
#if SHC_VC6
    *dst = *lhs >= *rhs;
#else
    if (*lhs >= *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_ne_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
#if SHC_VC6
    *dst = *lhs != *rhs;
#else
    if (*lhs != *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_or_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs | *rhs;
    return 0;
}

int SHC_CDECL match_spec_compare(il_node *node, short sym1, short sym2)
{
    il_node *cond;
    il_node *less;
    il_node *then_block;
    il_node *else_block;
    il_node *result;

    cond = node->child;
    if ((cond->type & TY_BASE_MASK) != TY_INT || cond->child->op != IL_ID ||
        cond->child->symx != sym1 || cond->child->next->op != IL_ID ||
        cond->child->next->symx != sym2) {
        return 0;
    }
    cond = cond->next;
    if (cond->child->op != IL_IF || cond->child->next->op != IL_E_BLOCK) {
        return 0;
    }
    less = cond->child->child;
    if (less->op != IL_LT || (then_block = less->next)->op != IL_BLOCK ||
        (else_block = then_block->next)->op != IL_BLOCK) {
        return 0;
    }
    if ((less->type & TY_BASE_MASK) != TY_INT || less->child->op != IL_ID ||
        less->child->symx != sym1 || less->child->next->op != IL_ID ||
        less->child->next->symx != sym2) {
        return 0;
    }
    result = then_block->child;
    if (result->op != IL_RETURN || result->next->op != IL_E_BLOCK) {
        return 0;
    }
    if (result->child->op != IL_MINUS ||
        (result->child->type & TY_BASE_MASK) != TY_INT ||
        result->child->child->op != IL_CONST ||
        result->child->child->val != 1) {
        return 0;
    }
#if SHC_VC4 && SHC_RELEASE == 5101
    // VC4.1 builds R01's original only with the else block's return in
    // node: in result, 7 bytes differ.
    node = else_block->child;
    if (node->op != IL_RETURN || node->child->op != IL_CONST ||
        (node->child->type & TY_BASE_MASK) != TY_INT || node->child->val != 1 ||
        node->next->op != IL_E_BLOCK) {
#else
    // VC6 builds the originals of R04 and later only with the else block read
    // again, through a volatile pointer: from the plain read, it has 288 bytes
    // for 290.
#if SHC_VC6
    else_block = ((const volatile il_node *)then_block)->next;
#endif
    result = else_block->child;
    if (result->op != IL_RETURN || result->child->op != IL_CONST ||
        (result->child->type & TY_BASE_MASK) != TY_INT ||
        result->child->val != 1 || result->next->op != IL_E_BLOCK) {
#endif
        return 0;
    }
    return 1;
}

short SHC_CDECL fold_int_le(const int *lhs, const int *rhs, int *dst)
{
#if SHC_VC6
    *dst = *lhs <= *rhs;
#else
    if (*lhs <= *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}
