// The pattern rules for arithmetic and its assignments.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"
#include "shcmdl_opt.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

il_node *SHC_CDECL apply_pattern_rule(il_node *node)
{
    int op;

    // VC6 builds R04's to R13's originals only with the rule indexed by op at
    // each use. Through a pointer to the entry, it calls [EDI] and has 197
    // bytes, not 194. VC4.1 takes either.
    op = (int)node->op;
    if (g_pattern_rules[op] != 0) {
        if ((g_debug_flags & SHCMDL_DEBUG_PATTERN_MATCH) != 0) {
            dump_tree(node, 1, TRACE_PATTERN_MATCHING_START);
        }
#if SHC_RELEASE == 5010
        if ((node->op == IL_CAST || tree_has_float(node) == 0) &&
            (!IS_ASSIGNMENT(node->op) ||
             ((node->child->type ^ node->type) & TY_UNQUALIFIED_MASK) == 0)) {
#else
        if (node->op != IL_CAST && tree_has_float(node) != 0) {
            if (((unsigned int)g_cmn_info->aggressive &
                 SHCMDL_AGGRESSIVE_RECIPROCAL_DIV) != 0 &&
                (node->op == IL_DIV || node->op == IL_A_DIV) &&
                ((node->child->type ^ node->type) & TY_UNQUALIFIED_MASK) == 0 &&
                ((node->child->next->type ^ node->type) &
                 TY_UNQUALIFIED_MASK) == 0) {
                node = float_div_by_const_to_mul(node);
            }
        } else if (!IS_ASSIGNMENT(node->op) ||
                   ((node->child->type ^ node->type) & TY_UNQUALIFIED_MASK) ==
                       0) {
#endif
            node = g_pattern_rules[op](node);
        }
        if ((g_debug_flags & SHCMDL_DEBUG_PATTERN_MATCH) != 0) {
            dump_tree(node, 1, TRACE_PATTERN_MATCHING_END);
        }
    }
    return node;
}

il_node *SHC_CDECL simplify_self_assign(il_node *node)
{
    il_node *res;

    res = node;
    if (node->child->op == IL_ID && (node->child->type & TY_VOLATILE) == 0 &&
        node->child->next->op == IL_ID &&
        (node->child->next->type & TY_VOLATILE) == 0 &&
        node->child->symx == node->child->next->symx) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    }
    return res;
}

il_node *SHC_CDECL simplify_add_sub_assign(il_node *node)
{
    il_node *res;
    il_node *rhs;
    il_node *tmp;

    res = node;
    if ((node->child->flag & IL_HAS_VOLATILE) == 0 &&
        is_const_value(node->child->next, 0, (char)node->child->next->type) !=
            0) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    } else if (node->child->next->op == IL_MINUS) {
        rhs = node->child->next;
        replace_node(rhs, rhs->child);
        free_node(rhs);
        node->op = (char)(node->op == IL_A_ADD ? IL_A_SUB : IL_A_ADD);
    }
    if (res->op == IL_A_SUB && res->child->op == IL_ID &&
        (res->child->type & TY_VOLATILE) == 0 &&
        res->child->next->op == IL_ID &&
        (res->child->next->type & TY_VOLATILE) == 0 &&
        res->child->symx == res->child->next->symx) {
        tmp =
            new_const_node((unsigned char)(res->type & TY_UNQUALIFIED_MASK), 0);
        replace_and_free_node(res->child->next, tmp);
        res->op = IL_ASSIGN;
    }
    return res;
}

il_node *SHC_CDECL simplify_mul_assign(il_node *node)
{
    il_node *res;
    il_node *tmp;

    res = node;
    if ((g_debug_flags & SHCMDL_DEBUG_PRODUCTS) != 0) {
#if defined(SHC_SF3)
        return shcmdl_mul_one_fold(node);
#else
        return node;
#endif
    }
    if ((node->child->flag & IL_HAS_VOLATILE) == 0 &&
        is_const_value(node->child->next, 0, (char)node->child->next->type) !=
            0) {
        tmp = new_const_node((unsigned char)(node->type & TY_UNQUALIFIED_MASK),
                             0);
        replace_and_free_node(node->child->next, tmp);
        node->op = IL_ASSIGN;
    } else if ((node->child->flag & IL_HAS_VOLATILE) == 0 &&
               is_const_value(node->child->next, 1,
                              (char)node->child->next->type) != 0) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    } else if (node->child->op == IL_ID &&
               (node->child->type & TY_VOLATILE) == 0 &&
               is_const_value(node->child->next, 2,
                              (char)node->child->next->type) != 0) {
        tmp = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node->child->next, tmp);
        node->op = IL_A_ADD;
    } else if ((node->child->flag & IL_HAS_SIDE_EFFECT) == 0 &&
               !IS_UNSIGNED_INTEGER(node->type) &&
               !IS_UNSIGNED_INTEGER(node->child->type) &&
               !IS_UNSIGNED_INTEGER(node->child->next->type) &&
               is_const_value(node->child->next, (unsigned int)-1,
                              (char)node->child->next->type) != 0) {
        tmp = copy_tree(COPY_SUBTREE, node->child);
        tmp = make_node(IL_MINUS, (char)node->type, tmp, 0, 0);
        replace_and_free_node(node->child->next, tmp);
        node->op = IL_ASSIGN;
    }
    return res;
}

il_node *SHC_CDECL simplify_div_assign(il_node *node)
{
    il_node *res;
    il_node *tmp;
    int divisor_bit;

    res = node;
    if (node->child->op == IL_ID && (node->child->type & TY_VOLATILE) == 0 &&
        node->child->next->op == IL_ID &&
        (node->child->next->type & TY_VOLATILE) == 0 &&
        node->child->symx == node->child->next->symx) {
        tmp = new_const_node((unsigned char)(node->type & TY_UNQUALIFIED_MASK),
                             1);
        replace_and_free_node(node->child->next, tmp);
        node->op = IL_ASSIGN;
    } else if ((node->child->flag & IL_HAS_VOLATILE) == 0 &&
               is_const_value(node->child->next, 1,
                              (char)node->child->next->type) != 0) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    } else if (node->child->next->op == IL_CONST &&
               IS_UNSIGNED_INTEGER(node->type) &&
               IS_UNSIGNED_INTEGER(node->child->type) &&
               (node->child->next->type & TY_KIND_MASK) == TY_INTEGER) {
        divisor_bit = power_of_two_index(node->child->next->val, 0);
        if (divisor_bit != 0) {
            node->child->next->val = divisor_bit - 1;
            node->op = IL_A_SR;
        }
    } else if ((node->child->flag & IL_HAS_SIDE_EFFECT) == 0 &&
               !IS_UNSIGNED_INTEGER(node->type) &&
               !IS_UNSIGNED_INTEGER(node->child->type) &&
               !IS_UNSIGNED_INTEGER(node->child->next->type) &&
               is_const_value(node->child->next, (unsigned int)-1,
                              (char)node->child->next->type) != 0) {
        tmp = copy_tree(COPY_SUBTREE, node->child);
        tmp = make_node(IL_MINUS, (char)node->type, tmp, 0, 0);
        replace_and_free_node(node->child->next, tmp);
        node->op = IL_ASSIGN;
    }
    return res;
}

il_node *SHC_CDECL simplify_mod_assign(il_node *node)
{
    unsigned int one;
    il_node *tmp;

    if ((node->child->op == IL_ID && (node->child->type & TY_VOLATILE) == 0 &&
         node->child->next->op == IL_ID &&
         (node->child->next->type & TY_VOLATILE) == 0 &&
         node->child->symx == node->child->next->symx) ||
        is_const_value(node->child->next, 1, (char)node->child->next->type) !=
            0 ||
        (!IS_UNSIGNED_INTEGER(node->type) &&
         is_const_value(node->child->next, (unsigned int)-1,
                        (char)node->child->next->type) != 0)) {
        if ((node->child->flag & IL_HAS_VOLATILE) == 0) {
            tmp = new_const_node(
                (unsigned char)(node->type & TY_UNQUALIFIED_MASK), 0);
            replace_and_free_node(node->child->next, tmp);
            node->op = IL_ASSIGN;
        }
    } else if (IS_UNSIGNED_INTEGER(node->child->type) &&
               IS_UNSIGNED_INTEGER(node->type) &&
               node->child->next->op == IL_CONST &&
               power_of_two_index(node->child->next->val, 0) != 0) {
        one = 1;
        fold_sub_unsigned((unsigned int *)&node->child->next->val, &one,
                          (unsigned int *)&node->child->next->val);
        node->op = IL_A_AND;
    }
    return node;
}

il_node *SHC_CDECL simplify_shift_assign(il_node *node)
{
    il_node *res;

    res = node;
    if ((node->child->flag & IL_HAS_VOLATILE) == 0 &&
        is_const_value(node->child->next, 0, (char)node->type) != 0) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    }
    return res;
}

il_node *SHC_CDECL simplify_and_or_assign(il_node *node)
{
    il_node *res;
    unsigned int absorbing;
    unsigned int identity;
    il_node *rhs;
    il_node *tmp;
    unsigned int is_word;

    res = node;
    absorbing = (node->op == IL_A_AND) ? 0U : 0xffffffffU;
    identity = ~absorbing;
    if (node->child->op == IL_ID && (node->child->type & TY_VOLATILE) == 0 &&
        node->child->next->op == IL_ID &&
        (node->child->next->type & TY_VOLATILE) == 0 &&
        node->child->symx == node->child->next->symx) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    } else if ((node->child->flag & IL_HAS_VOLATILE) == 0 &&
               is_const_value(node->child->next, absorbing, (char)node->type) !=
                   0) {
        tmp = new_const_node((unsigned char)(node->type & TY_UNQUALIFIED_MASK),
                             (int)absorbing);
        replace_and_free_node(node->child->next, tmp);
        node->op = IL_ASSIGN;
    } else if ((node->child->flag & IL_HAS_VOLATILE) == 0 &&
               is_const_value(node->child->next, identity, (char)node->type) !=
                   0) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    } else if (node->op == IL_A_AND) {
        // VC6 builds R04's to R13's originals only with the cast tested on
        // node->child->next. From rhs tested and stepped, it holds the mask
        // 0x40 in BL and has 376 bytes, not 375. VC4.1 takes either.
        if (node->child->next->op == IL_CAST) {
            rhs = node->child->next->child;
        } else {
            rhs = node->child->next;
        }
        if ((node->child->flag & IL_HAS_SIDE_EFFECT) == 0) {
            is_word = is_const_value(rhs, 0xffffU, (char)node->type);
            if ((is_word != 0 ||
                 is_const_value(rhs, 0xffU, (char)node->type) != 0)
#if defined(SHC_SATURN) || defined(SHC_SF3)
                && shcmdl_mask_to_cast(node, rhs, 2) != 0
#endif
            ) {
                char cast_type;

                tmp = copy_tree(COPY_SUBTREE, node->child);
                cast_type = (char)(is_word != 0 ? TY_USHORT : TY_UCHAR);
                tmp = make_node(IL_CAST, cast_type, tmp, 0, 0);
                tmp = make_node(IL_CAST, (char)node->type, tmp, 0, 0);
                replace_and_free_node(node->child->next, tmp);
                node->op = IL_ASSIGN;
            }
        }
    }
    return res;
}

il_node *SHC_CDECL simplify_xor_assign(il_node *node)
{
    il_node *res;
    il_node *tmp;

    res = node;
    if (node->child->op == IL_ID && (node->child->type & TY_VOLATILE) == 0 &&
        node->child->next->op == IL_ID &&
        (node->child->next->type & TY_VOLATILE) == 0 &&
        node->child->symx == node->child->next->symx) {
        tmp = new_const_node((unsigned char)(node->type & TY_UNQUALIFIED_MASK),
                             0);
        replace_and_free_node(node->child->next, tmp);
        node->op = IL_ASSIGN;
    } else if ((node->child->flag & IL_HAS_VOLATILE) == 0 &&
               is_const_value(node->child->next, 0, (char)node->type) != 0) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    }
    return res;
}

il_node *SHC_CDECL simplify_add(il_node *node)
{
    il_node *res;

    res = node;
    if (is_const_value(node->child, 0, (char)node->type) != 0) {
        res = copy_tree(COPY_SUBTREE, node->child->next);
        replace_and_free_node(node, res);
        return res;
    }
    if (is_const_value(node->child->next, 0, (char)node->type) != 0) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
        // VC6 builds R04's to R13's originals only with a return on each path:
        // without this one, it has 96 bytes, not 97. With it, VC4.1 has 125
        // bytes, not 122.
#if SHC_VC6
        return res;
#endif
    }
    return res;
}

il_node *SHC_CDECL simplify_sub(il_node *node)
{
    il_node *res;
    short filn;
    short listno;
    unsigned short line;
    il_node *tmp;

    filn = node->filn;
    line = node->line;
    listno = node->listno;
    res = node;
    if (node->child->op == IL_ID && (node->child->type & TY_VOLATILE) == 0 &&
        node->child->next->op == IL_ID &&
        (node->child->next->type & TY_VOLATILE) == 0 &&
        node->child->symx == node->child->next->symx) {
        res = new_const_node((unsigned char)(node->type & TY_UNQUALIFIED_MASK),
                             0);
        res->filn = filn;
        res->line = line;
        res->listno = listno;
        replace_and_free_node(node, res);
    } else if (is_const_value(node->child, 0, (char)node->type) != 0) {
        tmp = copy_tree(COPY_SUBTREE, node->child->next);
        res = make_node(IL_MINUS, (char)node->type, tmp, 0, 0);
        res->filn = filn;
        res->line = line;
        res->listno = listno;
        replace_and_free_node(node, res);
    } else if (is_const_value(node->child->next, 0, (char)node->type) != 0) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    }
    return res;
}

il_node *SHC_CDECL simplify_mul(il_node *node)
{
    il_node *res;
    short filn;
    short listno;
    unsigned short line;
    il_node *tmp;

    filn = node->filn;
    line = node->line;
    listno = node->listno;
    res = node;
    if ((g_debug_flags & SHCMDL_DEBUG_PRODUCTS) != 0) {
#if defined(SHC_SF3)
        return shcmdl_mul_one_fold(node);
#else
        return node;
#endif
    }
    if (node->parent->op == IL_MUL ||
        (node->parent->op == IL_SL &&
         node->parent->child->next->op == IL_CONST)) {
        return node;
    }
    if (node->child->op == IL_CONST) {
        swap_operands(node);
    }
    if (is_const_value(node->child->next, (unsigned int)-1, (char)node->type) !=
        0) {
        tmp = copy_tree(COPY_SUBTREE, node->child);
        res = make_node(IL_MINUS, (char)node->type, tmp, 0, 0);
        res->filn = filn;
        res->line = line;
        res->listno = listno;
        replace_and_free_node(node, res);
    } else if (is_const_value(node->child->next, 0, (char)node->type) != 0) {
        node->op = IL_COMMA;
    } else if (is_const_value(node->child->next, 1, (char)node->type) != 0) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    }
    return res;
}

il_node *SHC_CDECL simplify_div(il_node *node)
{
    il_node *res;
    short filn;
    short listno;
    unsigned short line;
    il_node *tmp;
    int sh;

    filn = node->filn;
    line = node->line;
    listno = node->listno;
    res = node;
    if (node->child->op == IL_ID && (node->child->type & TY_VOLATILE) == 0 &&
        node->child->next->op == IL_ID &&
        (node->child->next->type & TY_VOLATILE) == 0 &&
        node->child->symx == node->child->next->symx) {
        res = new_const_node((unsigned char)(node->type & TY_UNQUALIFIED_MASK),
                             1);
        res->filn = filn;
        res->line = line;
        res->listno = listno;
        replace_and_free_node(node, res);
    } else if (is_const_value(node->child->next, 1, (char)node->type) != 0) {
        res = copy_tree(COPY_SUBTREE, node->child);
        // VC6 builds R04's to R13's originals only with node's type on the
        // left: from the other order, it compares the byte in memory with AL.
        // VC4.1 takes either.
        if (node->type != node->child->type) {
            res = make_node(IL_CAST, (char)node->type, res, 0, 0);
        }
        replace_and_free_node(node, res);
    } else if (!IS_UNSIGNED_INTEGER(node->child->type) &&
               is_const_value(node->child->next, (unsigned int)-1,
                              (char)node->type) != 0) {
        tmp = copy_tree(COPY_SUBTREE, node->child);
        res = make_node(IL_MINUS, (char)node->type, tmp, 0, 0);
        res->filn = filn;
        res->line = line;
        res->listno = listno;
        replace_and_free_node(node, res);
    } else if (IS_UNSIGNED_INTEGER(node->type) &&
               IS_UNSIGNED_INTEGER(node->child->type) &&
               node->child->next->op == IL_CONST) {
        sh = power_of_two_index((unsigned int)node->child->next->val, 0);
        if (sh != 0) {
            node->child->next->val = sh - 1;
            node->child->next->type = TY_INT;
            node->op = IL_SR;
        }
    } else if (node->child->op == IL_CAST &&
               (node->child->type & TY_KIND_MASK) == TY_INTEGER &&
               node->child->child->op == IL_ID &&
               IS_UNSIGNED_INTEGER(node->child->child->type) &&
               ((node->child->child->type & TY_BASE_MASK) == TY_CHAR ||
                (node->child->child->type & TY_BASE_MASK) == TY_SHORT) &&
               node->child->next->op == IL_CONST) {
        // Integer promotion of an unsigned byte or short stays nonnegative, so
        // shifting needs no toward-zero bias correction.
        sh = power_of_two_index((unsigned int)node->child->next->val, 0);
        if (sh != 0) {
            node->child->next->val = sh - 1;
            node->child->next->type = TY_INT;
            node->op = IL_SR;
        }
    }
    return res;
}

il_node *SHC_CDECL simplify_mod(il_node *node)
{
    il_node *res;
    short filn;
    short listno;
    unsigned short line;
    unsigned int one;

    res = node;
    filn = node->filn;
    line = node->line;
    listno = node->listno;
    if (node->child->op == IL_ID && (node->child->type & TY_VOLATILE) == 0 &&
        node->child->next->op == IL_ID &&
        (node->child->next->type & TY_VOLATILE) == 0 &&
        node->child->symx == node->child->next->symx) {
        res = new_const_node(node->type & TY_UNQUALIFIED_MASK, 0);
        res->filn = filn;
        res->line = line;
        res->listno = listno;
        replace_and_free_node(node, res);
    } else if (is_const_value(node->child->next, 1,
                              (char)node->child->next->type) != 0 ||
               (!IS_UNSIGNED_INTEGER(node->child->type) &&
                is_const_value(node->child->next, (unsigned int)-1,
                               (char)node->child->next->type) != 0)) {
        node->child->next->val = 0;
        node->op = IL_COMMA;
    } else if (IS_UNSIGNED_INTEGER(node->child->type) &&
               node->child->next->op == IL_CONST &&
               power_of_two_index(node->child->next->val, 0) != 0) {
        one = 1;
        fold_sub_unsigned((unsigned int *)&node->child->next->val, &one,
                          (unsigned int *)&node->child->next->val);
        node->op = IL_B_AND;
    }
    return res;
}

il_node *SHC_CDECL simplify_shift(il_node *node)
{
    il_node *res;

    res = node;
    if (is_const_value(node->child->next, 0, (char)node->type) != 0 ||
        (node->op == IL_SR && node->child->next->op == IL_ID &&
         (node->child->next->type & TY_VOLATILE) == 0 &&
         !IS_UNSIGNED_INTEGER(node->child->type) &&
         is_const_value(node->child, (unsigned int)-1, (char)node->type) !=
             0) ||
        (node->child->next->op == IL_ID &&
         (node->child->next->type & TY_VOLATILE) == 0 &&
         is_const_value(node->child, 0, (char)node->type) != 0)) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    }
    return res;
}

int SHC_CDECL count_shift_add_terms(signed char *terms, int val, int is_signed)
{
    int i;
    int limit;
    int run;
    int changed;
    int count;
    signed char next_term;

    if (is_signed != 0 && val < 0) {
        return 0;
    }
    limit = (is_signed != 0) ? 30 : 31;
    for (i = 0; i < 32; i++) {
        terms[i] = (signed char)(((unsigned int)val & (1U << i)) != 0 ? 1 : 0);
    }
    do {
        changed = 0;
        for (i = 0; i < limit; i++) {
            if (terms[i] == 1 && (next_term = terms[i + 1]) != 1) {
                run = 1;
                while (i - run >= 0 && terms[i - run] == 1) {
                    run++;
                }
                // VC6 builds R04's to R13's originals only from this switch,
                // with run counted down in place. From an if chain and an
                // index of its own, it compares run with 1 and 2 and has 304
                // bytes, not 296. VC4.1 takes either.
                switch (run) {
                case 1:
                    break;
                default:
                    run--;
                    terms[i - run] = -1;
                    while (--run >= 0) {
                        terms[i - run] = 0;
                    }
                    terms[i + 1] = (signed char)(terms[i + 1] == -1 ? 0 : 1);
                    changed = 1;
                    break;
                case 2:
                    if (i + 2 < limit &&
                        (terms[i + 2] == 1 || next_term == -1)) {
                        terms[i - 1] = -1;
                        terms[i] = 0;
                        terms[i + 1] =
                            (signed char)(terms[i + 1] == -1 ? 0 : 1);
                        changed = 1;
                    }
                    break;
                }
            }
        }
    } while (changed != 0);
    // VC4.1 and VC6 clear the two in the order written, and the originals
    // clear i first. With for (i = 0; ...), 2 bytes differ in every release.
    i = 0;
    count = 0;
    for (; i < limit + 1; i++) {
        if (terms[i] != 0) {
            count++;
        }
    }
    return count;
}
