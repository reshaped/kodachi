// The simplifiers of x op x, of &, | and ^ with a constant, of *&x and &*x, and
// of a division by a floating constant. The DAG test they share and the def-use
// tables' release live here too.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_dataflow.h"
#include "shcmdl_driver.h"
#include "shcmdl_opt.h"
#include "shcmdl_tree.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

il_node *SHC_CDECL simplify_identical_operands(il_node *node)
{
    il_node *res;
    il_node *operand;
    char op;

    res = node;
    if (node->child == 0 || node->child->next == 0) {
        return node;
    }
    op = node->op;
    if (IS_ASSIGNMENT(op) &&
        ((node->child->type ^ node->type) & TY_UNQUALIFIED_MASK) != 0) {
        return node;
    }
    if ((node->type & TY_VOLATILE) != 0 ||
        (node->child->type & TY_VOLATILE) != 0 ||
        (node->child->next->type & TY_VOLATILE) != 0) {
        return node;
    }
    if ((g_debug_flags & SHCMDL_DEBUG_PATTERN_MATCH) != 0) {
        dump_tree(node, 1, TRACE_EXP_PATTERN_MATCHING_START);
    }
    // For a NaN, x - x is not 0, so an x that holds a floating value stays.
    if (same_common_expression(node->child, node->child->next) != 0 &&
        tree_has_float(node->child) == 0) {
        switch (op) {
        case IL_SUB:
        case IL_MOD:
        case IL_NE:
            res = copy_tree(COPY_SUBTREE, node->child);
            res = make_node(IL_COMMA, (char)node->type, res,
                            new_const_node(node->type & TY_UNQUALIFIED_MASK, 0),
                            0);
            res->filn = node->filn;
            res->line = node->line;
            res->listno = node->listno;
            unlink_from_common_expression_chains(node);
            replace_and_free_node(node, res);
            break;
        case IL_DIV:
        case IL_EQ:
            res = copy_tree(COPY_SUBTREE, node->child);
            res = make_node(IL_COMMA, (char)node->type, res,
                            new_const_node(node->type & TY_UNQUALIFIED_MASK, 1),
                            0);
            res->filn = node->filn;
            res->line = node->line;
            res->listno = node->listno;
            unlink_from_common_expression_chains(node);
            replace_and_free_node(node, res);
            break;
        case IL_B_AND:
        case IL_B_OR:
            res = copy_tree(COPY_SUBTREE, node->child);
            unlink_from_common_expression_chains(node);
            replace_and_free_node(node, res);
            break;
        case IL_B_XOR:
            res = copy_tree(COPY_SUBTREE, node->child);
            res = make_node(IL_COMMA, (char)node->type, res,
                            new_const_node(node->type & TY_UNQUALIFIED_MASK, 0),
                            0);
            res->filn = node->filn;
            res->line = node->line;
            res->listno = node->listno;
            unlink_from_common_expression_chains(node);
            replace_and_free_node(node, res);
            break;
        // VC6 builds the originals of R04 and later only with these cases
        // here: after the arithmetic assignments, 421 of R04's and R08's 851
        // bytes differ, and R11's and R13's have 1095 bytes for 1091. VC4.1
        // builds its originals from either place.
        case IL_A_AND:
        case IL_A_OR:
        case IL_ASSIGN:
            // x &= x, x |= x and x = x store nothing. R11 and R13 keep both
            // operands' evaluations as (x, x), and the earlier releases keep
            // x alone.
#if SHC_RELEASE >= 5111
            res = copy_tree(COPY_SUBTREE, node);
            res->op = IL_COMMA;
#else
            res = copy_tree(COPY_SUBTREE, node->child);
#endif
            unlink_from_common_expression_chains(node);
            replace_and_free_node(node, res);
            break;
        case IL_A_SUB:
        case IL_A_MOD:
        case IL_A_XOR:
#if SHC_RELEASE >= 5111
            // R11 and R13 keep the right operand's evaluation as (x, x = 0),
            // and the earlier releases rewrite to x = 0.
            res = new_const_node(node->type & TY_UNQUALIFIED_MASK, 0);
            operand = copy_tree(COPY_SUBTREE, node->child);
            res = make_node(IL_ASSIGN, (char)node->type, operand, res, 0);
            operand = copy_tree(COPY_SUBTREE, node->child->next);
            res = make_node(IL_COMMA, (char)node->type, operand, res, 0);
            res->filn = node->filn;
            res->line = node->line;
            res->listno = node->listno;
            unlink_from_common_expression_chains(node);
            replace_and_free_node(node, res);
            break;
        case IL_A_DIV:
            res = new_const_node(node->type & TY_UNQUALIFIED_MASK, 1);
            operand = copy_tree(COPY_SUBTREE, node->child);
            res = make_node(IL_ASSIGN, (char)node->type, operand, res, 0);
            operand = copy_tree(COPY_SUBTREE, node->child->next);
            res = make_node(IL_COMMA, (char)node->type, operand, res, 0);
            res->filn = node->filn;
            res->line = node->line;
            res->listno = node->listno;
            unlink_from_common_expression_chains(node);
            replace_and_free_node(node, res);
            break;
#else
            operand = new_const_node(node->type & TY_UNQUALIFIED_MASK, 0);
            unlink_from_common_expression_chains(node);
            replace_and_free_node(node->child->next, operand);
            node->op = IL_ASSIGN;
            break;
        case IL_A_DIV:
            operand = new_const_node(node->type & TY_UNQUALIFIED_MASK, 1);
            unlink_from_common_expression_chains(node);
            replace_and_free_node(node->child->next, operand);
            node->op = IL_ASSIGN;
            break;
#endif
        }
    } else {
        switch (op) {
        // VC6 builds the originals of R04 and later only with these cases
        // ahead of the shifts: after them, R04's and R08's have 863 bytes for
        // 851, and R11's and R13's 1095 for 1091. VC4.1 builds its originals
        // from either place.
        case IL_B_XOR:
        case IL_B_OR:
            if ((node->child->op == IL_CMPL &&
                 same_common_expression(node->child->child,
                                        node->child->next) != 0) ||
                (node->child->next->op == IL_CMPL &&
                 same_common_expression(node->child,
                                        node->child->next->child) != 0)) {
                res = copy_tree(COPY_SUBTREE, node->child);
                res = make_node(
                    IL_COMMA, (char)node->type, res,
                    new_const_node(node->type & TY_UNQUALIFIED_MASK, -1), 0);
                res->filn = node->filn;
                res->line = node->line;
                res->listno = node->listno;
                unlink_from_common_expression_chains(node);
                replace_and_free_node(node, res);
            }
            break;
        case IL_SL:
        case IL_SR:
            if (node->child->next->cmnexp != 0 &&
                (is_const_value(node->child, 0, (char)node->child->type) != 0 ||
                 (op == IL_SR &&
                  !((node->child->type & TY_KIND_MASK) == TY_INTEGER &&
                    (node->child->type & TY_UNSIGNED) != 0) &&
                  is_const_value(node->child, (unsigned int)-1,
                                 (char)node->child->type) != 0))) {
                res = copy_tree(COPY_SUBTREE, node->child->next);
                res = make_node(IL_COMMA, (char)node->type, res,
                                copy_tree(COPY_SUBTREE, node->child), 0);
#if SHC_RELEASE >= 5111
                res->filn = node->filn;
                res->line = node->line;
                res->listno = node->listno;
#endif
                unlink_from_common_expression_chains(node);
                replace_and_free_node(node, res);
            }
            break;
        }
    }
    if ((g_debug_flags & SHCMDL_DEBUG_PATTERN_MATCH) != 0) {
        dump_tree(res, 1, TRACE_EXP_PATTERN_MATCHING_END);
    }
    return res;
}

il_node *SHC_CDECL simplify_bitand_bitor(il_node *node)
{
    il_node *res;
    short filn;
    unsigned short line;
    short listno;
    unsigned int absorbing;
    unsigned int identity;
    il_node *rhs;
    il_node *lhs_copy;
    int is_short_mask;
    char mask_type;

    res = node;
    filn = node->filn;
    line = node->line;
    listno = node->listno;
    absorbing = (node->op == IL_B_AND) ? 0U : ~0U;
    identity = ~absorbing;
    if (node->child->op == IL_CONST) {
        swap_operands(node);
    }
    if (node->child->op == IL_ID && (node->child->type & TY_VOLATILE) == 0 &&
        node->child->next->op == IL_ID &&
        (node->child->next->type & TY_VOLATILE) == 0 &&
        node->child->symx == node->child->next->symx) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    } else if (is_const_value(node->child->next, absorbing, (char)node->type) !=
               0) {
        node->op = IL_COMMA;
    } else if (is_const_value(node->child->next, identity, (char)node->type) !=
               0) {
        if (is_condition_operand(node) != 0 && node->child->op == IL_CAST &&
            node->child->child->op == IL_B_QUALIFY) {
            res = copy_tree(COPY_SUBTREE, node->child->child);
        } else {
            res = copy_tree(COPY_SUBTREE, node->child);
        }
        replace_and_free_node(node, res);
    } else if (node->op == IL_B_OR) {
        if ((node->child->op == IL_CMPL && node->child->child->op == IL_ID &&
             (node->child->child->type & TY_VOLATILE) == 0 &&
             node->child->next->op == IL_ID &&
             (node->child->next->type & TY_VOLATILE) == 0 &&
             node->child->child->symx == node->child->next->symx) ||
            (node->child->next->op == IL_CMPL && node->child->op == IL_ID &&
             (node->child->type & TY_VOLATILE) == 0 &&
             node->child->next->child->op == IL_ID &&
             (node->child->next->child->type & TY_VOLATILE) == 0 &&
             node->child->symx == node->child->next->child->symx)) {
            res = new_const_node(node->type & TY_UNQUALIFIED_MASK, -1);
            res->filn = filn;
            res->line = line;
            res->listno = listno;
            replace_and_free_node(node, res);
        }
    } else if (node->op == IL_B_AND) {
        // Inside a cast to char or short, a mask with every bit of that
        // width set changes nothing: (char)(x & 0x1ff) becomes (char)x.
        if (node->parent->op == IL_CAST &&
            ((node->parent->type & TY_BASE_MASK) == TY_CHAR ||
             (node->parent->type & TY_BASE_MASK) == TY_SHORT) &&
            is_const_value(node->child->next, identity,
                           (char)node->parent->type) != 0) {
            res = copy_tree(COPY_SUBTREE, node->child);
            replace_and_free_node(node, res);
        } else {
            rhs = node->child->next;
            if (rhs->op == IL_CAST) {
                rhs = rhs->child;
            }
            is_short_mask = is_const_value(rhs, 0xffff, (char)node->type);
            if ((is_short_mask != 0 ||
                 is_const_value(rhs, 0xff, (char)node->type) != 0)
#if defined(SHC_SATURN) || defined(SHC_SF3)
                && shcmdl_mask_to_cast(node, rhs, 1) != 0
#endif
            ) {
                // x & 0xffff becomes (T)(unsigned short)x, and x & 0xff
                // becomes (T)(unsigned char)x. The inner cast clears the high
                // bits, and the outer one restores T, the AND's type.
                lhs_copy = copy_tree(COPY_SUBTREE, node->child);
                mask_type = (char)(is_short_mask != 0 ? TY_USHORT : TY_UCHAR);
                res = make_node(IL_CAST, mask_type, lhs_copy, 0, 0);
                res = make_node(IL_CAST, (char)node->type, res, 0, 0);
                replace_and_free_node(node, res);
            }
#if defined(SHC_SF3)
            else {
                res = shcmdl_mask_drop_cast(node);
            }
#endif
        }
    }
    return res;
}

il_node *SHC_CDECL simplify_bitxor(il_node *node)
{
    il_node *res;
    short filn;
    short listno;
    unsigned short line;

    res = node;
    filn = node->filn;
    line = node->line;
    listno = node->listno;
    if (node->child->op == IL_CONST) {
        swap_operands(node);
    }
    if (node->child->op == IL_ID && (node->child->type & TY_VOLATILE) == 0 &&
        node->child->next->op == IL_ID &&
        (node->child->next->type & TY_VOLATILE) == 0 &&
        node->child->symx == node->child->next->symx) {
        res = new_const_node((char)node->type, 0);
        res->filn = filn;
        res->line = line;
        res->listno = listno;
        replace_and_free_node(node, res);
    } else if (is_const_value(node->child->next, 0, (char)node->type) != 0) {
        res = copy_tree(COPY_SUBTREE, node->child);
        replace_and_free_node(node, res);
    } else if (is_const_value(node->child->next, (unsigned int)-1,
                              (char)node->type) != 0) {
        res = copy_tree(COPY_SUBTREE, node->child);
        res = make_node(IL_CMPL, (char)node->type, res, 0, 0);
        res->filn = filn;
        res->line = line;
        res->listno = listno;
        replace_and_free_node(node, res);
    } else if ((node->child->op == IL_CMPL && node->child->child->op == IL_ID &&
                (node->child->child->type & TY_VOLATILE) == 0 &&
                node->child->next->op == IL_ID &&
                (node->child->next->type & TY_VOLATILE) == 0 &&
                node->child->child->symx == node->child->next->symx) ||
               (node->child->next->op == IL_CMPL && node->child->op == IL_ID &&
                (node->child->type & TY_VOLATILE) == 0 &&
                node->child->next->child->op == IL_ID &&
                (node->child->next->child->type & TY_VOLATILE) == 0 &&
                node->child->symx == node->child->next->child->symx)) {
        res = new_const_node(node->type & TY_UNQUALIFIED_MASK, -1);
        res->filn = filn;
        res->line = line;
        res->listno = listno;
        replace_and_free_node(node, res);
    }
    return res;
}

il_node *SHC_CDECL simplify_deref_address(il_node *node)
{
    il_node *res;
    char want_op;
    il_node *inner;

    res = node;
    want_op = (char)(node->op == IL_ASTER ? IL_AMPER : IL_ASTER);
    if (node->child->op == want_op) {
        if (node->op == IL_ASTER) {
            inner = node->child->child;
            if (node->type != inner->type || node->val != inner->val) {
                if (inner->op == IL_ID) {
                    return node;
                }
                inner->type = node->type;
                node->child->child->val = node->val;
            }
        }
        res = copy_tree(COPY_SUBTREE, node->child->child);
        replace_and_free_node(node, res);
    }
    return res;
}

int SHC_CDECL same_common_expression(il_node *a, il_node *b)
{
    il_node *cur;
    int res;

    res = 0;
    if (a != 0 && b != 0) {
        if (IS_ASSIGNMENT(a->parent->op)) {
            if ((a->op == IL_QUALIFY && b->op == IL_QUALIFY) ||
                (a->op == IL_ASTER && !TY_IS_ARRAY(a->type) &&
                 b->op == IL_ASTER && !TY_IS_ARRAY(b->type))) {
                if (a->op == IL_QUALIFY && b->op == IL_QUALIFY &&
                    a->val2 != b->val2) {
                    return 0;
                }
                a = a->child;
                b = b->child;
            }
        }
        if (a->cmnexp == a) {
            for (cur = a->refchn; cur != 0; cur = cur->refchn) {
                if (cur == b) {
                    res = 1;
                    break;
                }
            }
        } else {
            for (cur = b->refchn; cur != 0; cur = cur->refchn) {
                if (cur == a) {
                    res = 1;
                    break;
                }
            }
        }
    }
    return res;
}

il_node *SHC_CDECL float_div_by_const_to_mul(il_node *node)
{
    il_node *rhs;
    il_node *copy;
    il_node *one;
    il_node *reciprocal;
    il_node *wrap;
    il_node *folded;
    il_node **reciprocal_link;

    rhs = node->child->next;
    if (rhs->op == IL_CONST && (rhs->type & TY_KIND_MASK) == TY_FLOATING) {
        copy = copy_tree(COPY_NODE, rhs);
        one = new_const_node(node->type & TY_UNQUALIFIED_MASK, 1);
        reciprocal = make_node(IL_DIV, (char)node->type, one, copy, 0);
        // The IL_IF gives fold_constants a parent where it can install the
        // reciprocal. VC6 builds the originals of R04 and later only with the
        // IL_IF made in folded first: made in wrap, the function has 160
        // bytes for 162. VC4.1 builds its originals from either.
        folded = make_node(IL_IF, (char)node->type, reciprocal, 0, 0);
        wrap = folded;
        reciprocal_link = &folded->child;
        folded = fold_constants(*reciprocal_link);
        // Subtracting IL_DIV - IL_MUL also takes IL_A_DIV to IL_A_MUL.
        node->op -= IL_DIV - IL_MUL;
        *reciprocal_link = 0;
        folded->parent = 0;
        replace_and_free_node(node->child->next, folded);
        free_node(wrap);
    }
    return node;
}

void SHC_CDECL free_du_tables(void)
{
    node_list *link;
    node_list *link_next;
    short i;
    dutbl *du;
    dutbl *du_next;

    for (du = g_du_tables; du != 0; du = du_next) {
        du_next = du->all_next;
        for (link = du->links; link != 0; link = link_next) {
            link_next = link->next;
            pool_free(link, sizeof(*link));
        }
        du->node->duptr = 0;
        pool_free(du, sizeof(*du));
        if ((g_debug_flags & SHCMDL_DEBUG_DU_TABLES) != 0) {
            printf(TRACE_FREE_DUTBL, (unsigned int)(unsigned long)du);
        }
    }
    g_du_tables = 0;
    // Slot 0 holds no leaf, and new_leaf numbers leaves from 1 to
    // SHCMDL_LEAF_LIMIT. The loop stops below SHCMDL_LEAF_LIMIT, so the last
    // leaf's bit sets are never freed.
    for (i = 0; i < SHCMDL_LEAF_LIMIT; i++) {
        if (g_leaf_table[i].definitions != 0) {
            if ((g_debug_flags & SHCMDL_DEBUG_DU_TABLES) != 0) {
                printf(
                    TRACE_FREE_DPVTP,
                    (unsigned int)(unsigned long)g_leaf_table[i].definitions);
            }
            pool_free(g_leaf_table[i].definitions, sizeof(definition_bits));
            g_leaf_table[i].definitions = 0;
        }
        if (g_leaf_table[i].uses != 0) {
            if ((g_debug_flags & SHCMDL_DEBUG_DU_TABLES) != 0) {
                printf(TRACE_FREE_UPVTP,
                       (unsigned int)(unsigned long)g_leaf_table[i].uses);
            }
            pool_free(g_leaf_table[i].uses, sizeof(use_bits));
            g_leaf_table[i].uses = 0;
        }
    }
}
