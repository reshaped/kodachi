// Narrowing an expression to the char or short type its value is cut to.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_driver.h"
#include "shcmdl_opt.h"

// The odd NARROW_ codes mix signed and unsigned types, under which a division,
// a remainder or a right shift does not narrow.
#define MIXED_SIGNEDNESS(conversion) (((conversion) % 2) != 0)

il_node *SHC_CDECL narrow_expression_size(il_node *node)
{
    // VC4.1 builds R32's code, which R28 takes too, only with these locals in
    // this order and dst_unsigned assigned below: from the others' spelling,
    // no count of names brings it out.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    il_node *ch;
    int dst_unsigned;
    char dst_ty;
    char child_ty;
    char op;
    int conversion;
    il_node *tmp;
    il_node *operand;
    char mid_ty;
    signed char src_ty;
#else
    char op;
    int conversion;
    char dst_ty;
    char child_ty;
    signed char src_ty;
    char mid_ty;
    il_node *operand;
    il_node *ch;
    il_node *tmp;
#if SHC_VC4 && SHC_RELEASE == 5103
    unsigned char code;
    char right_ty;
#endif
#endif

    op = node->op;
    // IL_SL, IL_SR and every comparison return here, so the comparison arm
    // below never runs. VC4.1 still compiles it, in R10 to R03, and VC6 drops
    // it.
    if (op < IL_CAST || (op & IL_GROUP_MASK) == IL_CALL || op >= IL_AND ||
        op == IL_CAST || op == IL_PLUS || op == IL_ASTER || op == IL_AMPER ||
        op == IL_NOT || op == IL_SL || op == IL_SR || IS_COMPARISON(op)) {
        return node;
    }
    if (IS_ASSIGNMENT(op)) {
        if (op == IL_A_SL || op == IL_A_SR || op == IL_ASSIGN) {
            return node;
        }
        operand = node->child->next;
        if (operand->op == IL_CAST) {
            conversion =
                classify_size_conversion((char)node->type, (char)operand->type,
                                         (char)operand->child->type);
            if ((node->op == IL_A_DIV || node->op == IL_A_MOD) &&
                MIXED_SIGNEDNESS(conversion)) {
                return node;
            }
            if (conversion >= NARROW_CHAR_TO_SHORT_MIXED) {
                node->child->next->type = node->type & TY_UNQUALIFIED_MASK;
            } else if (conversion != 0) {
                tmp = node->child->next;
                replace_node(node->child->next, tmp->child);
                free_node(tmp);
            }
            if ((g_debug_flags & SHCMDL_DEBUG_NARROW) != 0) {
                dump_tree(node, 1, TRACE_SHORT_SIZE_CHANGE);
            }
        } else {
            if ((operand->type & TY_BASE_MASK) == TY_CHAR ||
                (operand->type & TY_BASE_MASK) == TY_SHORT) {
                return node;
            }
            node = narrow_compound_assignment(node);
        }
    } else if (IS_COMPARISON(op)) {
        if (node->child->op == IL_CAST && node->child->next->op == IL_CAST) {
            dst_ty = (char)(node->child->child->type & TY_UNQUALIFIED_MASK);
            // VC4.1 builds R03's original only with right_ty read through a
            // volatile pointer, and mid_ty stored through a byte copy below.
            // Without the first it is 1 byte short, and without the second 6
            // of its 1432 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5103
            right_ty =
                (char)(node->child->next->child->type & TY_UNQUALIFIED_MASK);
            if (classify_size_conversion(dst_ty, (char)node->type, right_ty) !=
                0) {
                if (IS_UNSIGNED_INTEGER(dst_ty) !=
                    ((*(const volatile char *)&right_ty & TY_KIND_MASK) ==
                         TY_INTEGER &&
                     (right_ty & TY_UNSIGNED) != 0)) {
                    return node;
                }
                mid_ty = right_ty;
#else
            mid_ty =
                (char)(node->child->next->child->type & TY_UNQUALIFIED_MASK);
            if (classify_size_conversion(dst_ty, (char)node->type, mid_ty) !=
                0) {
                if (IS_UNSIGNED_INTEGER(dst_ty) !=
                    IS_UNSIGNED_INTEGER(mid_ty)) {
                    return node;
                }
#endif
                if (mid_ty <= dst_ty) {
                    tmp = node->child;
                    replace_node(tmp, tmp->child);
                    free_node(tmp);
                } else {
#if SHC_VC4 && SHC_RELEASE == 5103
                    tmp = node->child;
                    code = mid_ty;
                    memcpy(&tmp->type, &code, sizeof(code));
#else
                    node->child->type = mid_ty;
#endif
                }
                if (mid_ty >= dst_ty) {
                    tmp = node->child->next;
                    replace_node(node->child->next, tmp->child);
                    free_node(tmp);
                } else {
                    node->child->next->type = dst_ty;
                }
            }
            if ((g_debug_flags & SHCMDL_DEBUG_NARROW) != 0) {
                dump_tree(node, 1, TRACE_SHORT_SIZE_CHANGE);
            }
        }
    } else if (node->parent->op == IL_CAST) {
        dst_ty = (char)(node->parent->type & TY_UNQUALIFIED_MASK);
        mid_ty = (char)(node->type & TY_UNQUALIFIED_MASK);
        src_ty = -1;
        for (ch = node->child; ch != 0; ch = ch->next) {
            if (ch->op == IL_CAST) {
                if ((node->op == IL_SL || node->op == IL_SR) &&
                    operand_index(ch) == 2) {
                    continue;
                }
                child_ty = (char)(ch->child->type & TY_UNQUALIFIED_MASK);
                if ((((node->op & IL_GROUP_MASK) == IL_CAST ||
                      (node->op & IL_GROUP_MASK) == IL_CALL) &&
                     node->op != IL_CALL) ||
                    node->op == IL_SL || node->op == IL_SR) {
                    if (dst_ty != child_ty) {
                        return node;
                    }
                } else if (((child_ty ^ dst_ty) & TY_BASE_MASK) != 0) {
                    if (src_ty != -1) {
                        return node;
                    }
                    if (node->op != IL_MUL) {
                        src_ty = child_ty;
                    }
                } else if (node->op == IL_DIV || node->op == IL_MOD ||
                           node->op == IL_SR) {
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
                    if (IS_UNSIGNED_INTEGER(child_ty) !=
                        (dst_unsigned = IS_UNSIGNED_INTEGER(dst_ty))) {
#else
                    if (IS_UNSIGNED_INTEGER(child_ty) !=
                        IS_UNSIGNED_INTEGER(dst_ty)) {
#endif
                        return node;
                    }
                }
            } else {
                if (node->op == IL_DIV || node->op == IL_MOD) {
                    return node;
                }
                if ((node->op == IL_SL || node->op == IL_SR) &&
                    operand_index(ch) == 1) {
                    return node;
                }
            }
        }
        conversion = classify_size_conversion(dst_ty, mid_ty, src_ty);
        if (conversion != 0) {
            if (MIXED_SIGNEDNESS(conversion) &&
                (node->op == IL_DIV || node->op == IL_MOD ||
                 node->op == IL_SR)) {
                return node;
            }
            for (ch = node->child; ch != 0; ch = ch->next) {
                if (ch->op == IL_CAST) {
                    child_ty = (char)(ch->child->type & TY_UNQUALIFIED_MASK);
                    if ((node->op == IL_SL || node->op == IL_SR) &&
                        operand_index(ch) == 2) {
                        continue;
                    }
                    if ((node->op != IL_DIV && node->op != IL_MOD &&
                         node->op != IL_SR && dst_ty == child_ty) ||
                        ((node->op == IL_DIV || node->op == IL_MOD ||
                          node->op == IL_SR) &&
                         (dst_ty > src_ty ? dst_ty : src_ty) == child_ty)) {
                        tmp = ch;
                        ch = ch->child;
                        replace_node(tmp, ch);
                        free_node(tmp);
                    } else if (node->op == IL_DIV || node->op == IL_MOD ||
                               node->op == IL_SR) {
                        ch->type = (dst_ty > src_ty ? dst_ty : src_ty);
                    } else {
                        ch->type = dst_ty;
                    }
                } else if (node->op != IL_SL && node->op != IL_SR) {
                    tmp = new_node(IL_CAST, dst_ty);
                    insert_parent(ch, tmp);
                    ch = tmp;
                }
            }
            // A char cast over short / short or short % short must still
            // divide at 16-bit width because the high bytes affect the
            // quotient.
            if (conversion == NARROW_SHORT_TO_CHAR &&
                (node->op == IL_DIV || node->op == IL_MOD ||
                 node->op == IL_SR)) {
                node->type = src_ty;
            } else {
                node->type = dst_ty;
                tmp = node->parent;
                replace_node(tmp, node);
                free_node(tmp);
            }
            if ((g_debug_flags & SHCMDL_DEBUG_NARROW) != 0) {
                dump_tree(node, 1, TRACE_SHORT_SIZE_CHANGE);
            }
        }
    } else if (op == IL_B_AND && is_condition_operand(node) != 0) {
        // VC4.1 builds R32's code only with the first operand in a local:
        // without it, 7 of 1422 bytes differ.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
        operand = node->child;
        if ((operand->op == IL_CAST &&
             (operand->next->op == IL_CAST || operand->next->op == IL_CONST)) ||
            (operand->op == IL_CONST && operand->next->op == IL_CAST)) {
            node = narrow_bit_test_to_char(operand, operand->next);
        }
#else
        if ((node->child->op == IL_CAST &&
             (node->child->next->op == IL_CAST ||
              node->child->next->op == IL_CONST)) ||
            (node->child->op == IL_CONST && node->child->next->op == IL_CAST)) {
            node = narrow_bit_test_to_char(node->child, node->child->next);
        }
#endif
    }
    return node;
}
