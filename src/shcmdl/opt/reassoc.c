// Reassociation: chains of +, *, &, | and ^ flattened, sorted and rebuilt.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_driver.h"
#include "shcmdl_opt.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

il_node *SHC_CDECL reassociate_expression(il_node *expr)
{
    short kind;
    il_node *result;
    char parent_op;
    il_node *placeholder;
    short filn;
    unsigned short line;
    short listno;

    kind = REASSOC_NONE;
    result = expr;
    parent_op = expr->parent->op;
    // VC6 lays a switch's cases out in source order. It builds R04's to R13's
    // originals only with the cases here and in collect_reassociation_terms
    // in this order: from R10's, this function has 598 bytes, not 594, and
    // 43 of the collector's 1074 differ. VC4.1 takes either.
    switch (expr->op) {
    case IL_ADD:
    case IL_SUB:
        if (parent_op != IL_ADD && parent_op != IL_SUB &&
            parent_op != IL_MINUS) {
            kind = REASSOC_ADD;
        }
        break;
    case IL_MUL:
        if (parent_op != IL_MUL && parent_op != IL_MINUS &&
            !(parent_op == IL_SL && expr->parent->child->next->op == IL_CONST &&
              !is_const_value(expr->child->next, 0,
                              (int)(char)expr->child->next->type))) {
            kind = REASSOC_MUL;
        }
        break;
    case IL_MINUS:
        if ((expr->child->op == IL_ADD || expr->child->op == IL_SUB) &&
            parent_op != IL_ADD && parent_op != IL_SUB) {
            kind = REASSOC_ADD;
        } else if (expr->child->op == IL_MUL && parent_op != IL_MUL) {
            kind = REASSOC_MUL;
        }
        break;
    case IL_B_AND:
        if (parent_op != IL_B_AND) {
            kind = REASSOC_AND;
        }
        break;
    case IL_B_OR:
        if (parent_op != IL_B_OR) {
            kind = REASSOC_OR;
        }
        break;
    case IL_B_XOR:
        if (parent_op != IL_B_XOR) {
            kind = REASSOC_XOR;
        }
        break;
    }
    if (kind != REASSOC_NONE) {
        if ((g_debug_flags & SHCMDL_DEBUG_REASSOCIATION) != 0) {
            dump_tree(expr, 1, "level_road");
        }
        g_term_list = 0;
        g_released_nodes = 0;
        g_negation_count = 0;
        g_reassoc_side_effect = 0;
        if ((expr->flag & IL_HAS_SIDE_EFFECT) != 0) {
            g_reassoc_side_effect = 1;
        }
#if defined(SHC_SATURN) || defined(SHC_SF3)
        shcmdl_iv_literal_kept_set(expr);
#endif
        if (collect_reassociation_terms(expr, kind, 0, (int)expr->op,
                                        operand_index(expr)) ==
            REASSOC_NO_MEMORY) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
            g_shcmdl_iv_literal_kept = 0;
#endif
            free_term_list();
        } else {
#if defined(SHC_SATURN) || defined(SHC_SF3)
            g_shcmdl_iv_literal_kept = 0;
#endif
            placeholder = new_const_node(
                (unsigned char)(expr->type & TY_UNQUALIFIED_MASK), 0);
            result = placeholder;
            filn = expr->filn;
            line = expr->line;
            listno = expr->listno;
            replace_node(expr, placeholder);
            free_released_nodes();
            if (g_term_list != 0) {
                if (g_term_list->op == IL_SUB && g_reassoc_side_effect == 0) {
                    move_positive_term_first();
                }
                result = build_tree_from_terms();
                replace_and_free_node(placeholder, result);
            }
            result->filn = filn;
            result->line = line;
            result->listno = listno;
        }
        if ((g_debug_flags & SHCMDL_DEBUG_REASSOCIATION) != 0) {
            dump_tree(result, 1, TRACE_LEVEL_LOAD_CHANGE);
        }
    }
    return result;
}

void SHC_CDECL move_positive_term_first(void)
{
    reassoc_term *prev;
    reassoc_term *cur;

    // prev is null while cur is the second term. Each arm below unlinks cur
    // and pushes it, as in the originals. With one arm and prev starting at
    // the head, VC4.1 has 50 bytes, not 78 or 79. VC6 has 64, not 76.
    prev = 0;
    for (cur = g_term_list->next; cur != 0; prev = cur, cur = cur->next) {
        if (cur->op == IL_ADD) {
            if (prev != 0) {
                prev->next = cur->next;
                cur->next = g_term_list;
                g_term_list = cur;
            } else {
                g_term_list->next = cur->next;
                cur->next = g_term_list;
                g_term_list = cur;
            }
            return;
        }
    }
}

void SHC_CDECL free_term_list(void)
{
    reassoc_term *cur;
    reassoc_term *next;

    for (cur = g_term_list; cur != 0; cur = next) {
        if (cur->node->op == IL_CONST) {
            free_node(cur->node);
        }
        next = cur->next;
        pool_free(cur, sizeof(reassoc_term));
    }
}

void SHC_CDECL free_released_nodes(void)
{
    il_node *cur;
    il_node *next;

    for (cur = g_released_nodes; cur != 0; cur = next) {
        next = cur->cmnexp;
        if ((g_debug_flags & SHCMDL_DEBUG_SHIFT_CHAIN) != 0 ||
            (g_debug_flags & SHCMDL_DEBUG_REASSOCIATION) != 0) {
            printf(TRACE_RELNODE_NAME, (unsigned int)(unsigned long)cur,
                   g_op_names_upper[(int)cur->op]);
        }
        free_node(cur);
    }
}

il_node *SHC_CDECL optimize_shift_chain(il_node *node)
{
    il_node *inner;
    il_node *shift;
    char op;
    il_node *parent;
    il_node *placeholder;
    il_node *count;

    inner = node;
    shift = node;
    op = node->op;
    parent = node->parent;
    if ((op == IL_SL || op == IL_SR) && parent->op != op &&
        node->child->op == op && (node->flag & IL_HAS_SIDE_EFFECT) == 0) {
        if ((g_debug_flags & SHCMDL_DEBUG_SHIFT_CHAIN) != 0) {
            dump_tree(node, 1, "opt_shift");
        }
        g_term_list = 0;
        g_released_nodes = 0;
        while (shift->op == op) {
            if (collect_reassociation_terms(shift->child->next, REASSOC_ADD, 0,
                                            IL_ADD, 1) == REASSOC_NO_MEMORY) {
                free_term_list();
                return node;
            }
            inner = shift;
            shift = shift->child;
            if (shift->op == op) {
                inner->cmnexp = g_released_nodes;
                g_released_nodes = inner;
            }
        }
        placeholder = new_const_node(
            (unsigned char)(inner->child->next->type & TY_UNQUALIFIED_MASK), 0);
        replace_node(inner->child->next, placeholder);
        replace_node(node, inner);
        free_released_nodes();
        if (g_term_list != 0) {
            if (g_term_list->op == IL_SUB) {
                move_positive_term_first();
            }
            count = build_tree_from_terms();
            replace_and_free_node(placeholder, count);
            apply_pattern_rule(count);
        }
        if ((g_debug_flags & SHCMDL_DEBUG_SHIFT_CHAIN) != 0) {
            dump_tree(inner, 1, TRACE_OPT_SHIFT_CHANGE);
        }
    }
    return inner;
}

int SHC_CDECL collect_reassociation_terms(il_node *node, short kind, short neg,
                                          char parent_op, int pos)
{
    char op;
    unsigned char type;
    reassoc_term *term;
    reassoc_term *cur;
    reassoc_term *prev;
    il_node *copy;
    il_node *listed;
    il_node *incoming;
    int cls;
    short cur_kind;
    reassoc_term *next;
    int negative;
    int zero[3];

    (void)pos;
    cur_kind = REASSOC_NONE;
    op = node->op;
    switch (op) {
    case IL_ADD:
    case IL_SUB:
        cur_kind = REASSOC_ADD;
        break;
    case IL_MUL:
        cur_kind = REASSOC_MUL;
        break;
    case IL_MINUS:
        if (kind == REASSOC_ADD) {
            cur_kind = REASSOC_ADD;
        } else if (kind == REASSOC_MUL) {
            cur_kind = REASSOC_MUL;
            g_negation_count++;
        }
        break;
    case IL_B_AND:
        cur_kind = REASSOC_AND;
        break;
    case IL_B_OR:
        cur_kind = REASSOC_OR;
        break;
    case IL_B_XOR:
        cur_kind = REASSOC_XOR;
        break;
    }

    if (kind == cur_kind) {
        if (collect_reassociation_terms(node->child, kind,
                                        op == IL_MINUS ? 1 - neg : neg, op,
                                        1) == REASSOC_NO_MEMORY) {
            return REASSOC_NO_MEMORY;
        }
        if (node->child->next != 0) {
            if (collect_reassociation_terms(node->child->next, kind,
                                            op == IL_SUB ? 1 - neg : neg, op,
                                            2) == REASSOC_NO_MEMORY) {
                return REASSOC_NO_MEMORY;
            }
        }
        node->cmnexp = g_released_nodes;
        g_released_nodes = node;
        return REASSOC_COLLECTED;
    }

    term = (reassoc_term *)pool_alloc(sizeof(reassoc_term));
    if (term == 0) {
        return REASSOC_NO_MEMORY;
    }
    if (kind == REASSOC_ADD) {
        term->op = (char)(neg == 0 ? IL_ADD : IL_SUB);
    } else if (kind == REASSOC_MUL) {
        term->op = IL_MUL;
    } else {
        term->op = parent_op;
    }
    term->node = node;

    if (node->op == IL_CONST) {
        copy = new_const_node((unsigned char)(node->type & TY_UNQUALIFIED_MASK),
                              0);
        term->node = copy;
        copy->val = node->val;
        copy->val2 = node->val2;
        node->cmnexp = g_released_nodes;
        g_released_nodes = node;
        if (term->op == IL_SUB) {
            // Read through a volatile pointer, copy->type's byte load stays
            // apart from the mask. VC4.1 builds R10's to R03's originals and
            // VC6 R04's to R13's only from that read. Without it, about 620
            // of VC4.1's 1134 bytes differ, and VC6's has 1082 bytes, not
            // 1074.
            type = ((const volatile il_node *)copy)->type;
            type = (unsigned char)(type & TY_UNQUALIFIED_MASK);
            cls = type_arith_class(type);
            shcmdl_fold_unary(IL_MINUS, cls, &copy->val, &copy->val);
            convert_constant((signed char)copy->type, (signed char)copy->type,
                             &copy->val, &copy->val);
            term->op = IL_ADD;
        }
        if (term->op == IL_MUL) {
            negative = 0;
            zero[2] = 0;
            zero[1] = 0;
            zero[0] = 0;
            cls = type_arith_class(
                (unsigned char)(copy->type & TY_UNQUALIFIED_MASK));
            shcmdl_fold_binary(IL_LT, cls, &copy->val, zero, &negative);
            if (negative != 0) {
                g_negation_count++;
                shcmdl_fold_unary(IL_MINUS, cls, &copy->val, &copy->val);
                convert_constant((signed char)copy->type,
                                 (signed char)copy->type, &copy->val,
                                 &copy->val);
            }
        }
    }

    if (g_term_list == 0) {
        g_term_list = term;
        return REASSOC_COLLECTED;
    }

    prev = 0;
    for (cur = g_term_list; cur != 0; prev = cur, cur = cur->next) {
        incoming = term->node;
        listed = cur->node;
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (listed->op == IL_CONST && incoming->op != IL_CONST &&
            g_shcmdl_iv_literal_kept != 0) {
            continue;
        }
#endif
        if (g_reassoc_side_effect == 0) {
            if ((signed char)incoming->nodes > (signed char)listed->nodes ||
                (incoming->op == IL_ID && listed->op == IL_ID &&
                 incoming->symx < listed->symx)) {
                if (prev != 0) {
                    prev->next = term;
                } else {
                    g_term_list = term;
                }
                term->next = cur;
                break;
            }
            if (incoming->op == IL_ID && (incoming->type & TY_VOLATILE) == 0 &&
                listed->op == IL_ID && (listed->type & TY_VOLATILE) == 0 &&
                incoming->symx == listed->symx) {
                if ((kind == REASSOC_ADD && term->op != cur->op) ||
                    kind == REASSOC_XOR) {
                    incoming->cmnexp = g_released_nodes;
                    g_released_nodes = incoming;
                    pool_free(term, sizeof(reassoc_term));
                    if (prev != 0) {
                        prev->next = cur->next;
                    } else {
                        // Both arms store cur->next, as the originals do.
                        // With one store, VC4.1 has 1118 bytes, not 1134.
                        // VC6 has 1078, not 1074.
                        if ((next = cur->next) != 0) {
                            g_term_list = next;
                        } else {
                            g_term_list = 0;
                        }
                    }
                    listed->cmnexp = g_released_nodes;
                    g_released_nodes = listed;
                    pool_free(cur, sizeof(reassoc_term));
                    break;
                }
                if (kind == REASSOC_AND || kind == REASSOC_OR) {
                    incoming->cmnexp = g_released_nodes;
                    g_released_nodes = incoming;
                    pool_free(term, sizeof(reassoc_term));
                    break;
                }
            }
        }
        if (listed->op == IL_CONST) {
            if (incoming->op == IL_CONST) {
                cls = type_arith_class((signed char)incoming->type);
                shcmdl_fold_binary((int)term->op, cls, &listed->val,
                                   &incoming->val, &listed->val);
                convert_constant((signed char)listed->type,
                                 (signed char)listed->type, &listed->val,
                                 &listed->val);
                incoming->cmnexp = g_released_nodes;
                g_released_nodes = incoming;
                pool_free(term, sizeof(reassoc_term));
            } else {
                if (prev != 0) {
                    prev->next = term;
                } else {
                    g_term_list = term;
                }
                term->next = cur;
            }
            break;
        }
    }
    if (cur == 0) {
        prev->next = term;
    }
    return REASSOC_COLLECTED;
}

il_node *SHC_CDECL build_tree_from_terms(void)
{
    reassoc_term *cur;
    reassoc_term *next;
    unsigned char type;
    il_node *root;
    short filn;
    short listno;
    unsigned short line;
    il_node *product;

    root = g_term_list->node;
    // VC6 builds R04's to R13's originals only with filn and line read through
    // g_term_list and listno through root: from three reads through root, 6 of
    // 297 bytes differ. VC4.1 builds R10's only so too: from root, 2 of its
    // 302 bytes differ. It builds R26's to R03's from either.
    filn = g_term_list->node->filn;
    line = g_term_list->node->line;
    listno = root->listno;
    root->next = 0;
    if (g_term_list->op == IL_SUB) {
        root = make_node(
            IL_MINUS,
            (unsigned char)(g_term_list->node->type & TY_UNQUALIFIED_MASK),
            g_term_list->node, 0, 0);
    }
    cur = g_term_list;
    next = cur->next;
    while (next != 0) {
        pool_free(cur, sizeof(*cur));
        filn = root->filn;
        line = root->line;
        listno = root->listno;
        if (next->op == IL_ADD && TY_IS_ARRAY(root->type)) {
            type = (unsigned char)(root->type & TY_UNQUALIFIED_MASK);
        } else {
            type = (unsigned char)(next->node->type & TY_UNQUALIFIED_MASK);
        }
        root = make_node(next->op, (signed char)type, root, next->node, 0);
        root->filn = filn;
        root->line = line;
        root->listno = listno;
        cur = next;
        next = next->next;
    }
    pool_free(cur, sizeof(*cur));
    if (root->op == IL_MUL && (g_negation_count % 2) != 0) {
        product = root;
        root = make_node(IL_MINUS,
                         (unsigned char)(root->type & TY_UNQUALIFIED_MASK),
                         root, 0, 0);
        apply_pattern_rule(product);
    }
    root->filn = filn;
    root->line = line;
    root->listno = listno;
    return root;
}
