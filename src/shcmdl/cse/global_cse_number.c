// The dominator pass's numbering of expressions, assignments and memory
// references, and its lookups.
#include "shcmdl_driver.h"

void SHC_CDECL gcse_number_tree(il_node *node, bblock *blk)
{
    il_node *child;
    char saved_builtin;

    node->cse_head = 0;
    node->cse_next = 0;
    if ((g_op_class[(int)node->op] & OP_CONDITIONAL) != 0) {
        gcse_number_conditional(node, blk);
        return;
    }
    for (child = node->child; child != 0; child = child->next) {
        saved_builtin = g_in_builtin_call;
#if SHC_VC4
        // VC4.1 merges these four calls into one, as it does the single call.
        // With the call written once it picks other registers for g_symtab's
        // lookup in the OP_CALL case below.
        if (saved_builtin != 0 || node->op != IL_CALL) {
            gcse_number_tree(child, blk);
            g_in_builtin_call = saved_builtin;
        } else if (node->child->op != IL_ID || node->child->symx < 0) {
            gcse_number_tree(child, blk);
            g_in_builtin_call = saved_builtin;
        } else if (is_builtin_name(g_symtab[node->child->symx].name)) {
            g_in_builtin_call = 1;
            gcse_number_tree(child, blk);
            g_in_builtin_call = saved_builtin;
        } else {
            gcse_number_tree(child, blk);
            g_in_builtin_call = saved_builtin;
        }
#else
        if (g_in_builtin_call == 0 && node->op == IL_CALL &&
            node->child->op == IL_ID && node->child->symx >= 0 &&
            is_builtin_name(g_symtab[node->child->symx].name)) {
            g_in_builtin_call = 1;
        }
        gcse_number_tree(child, blk);
        g_in_builtin_call = saved_builtin;
#endif
    }
    switch ((signed char)g_op_class[(int)node->op]) {
    case OP_CONSTANT:
        if (g_in_builtin_call != 0) {
            cse_clear_node(node);
        } else {
            gcse_number_constant(node, blk);
        }
        break;
    case OP_VARIABLE:
        gcse_number_variable(node, blk);
        break;
    case OP_ORDERED:
    case OP_COMMUTATIVE:
        gcse_number_arith_expr(node, blk);
        break;
    case OP_MEMORY:
        // Only fields and bit-fields reach gcse_number_memory_ref. A plain
        // dereference gets no number in this pass.
        if (node->op == IL_ASTER) {
            cse_clear_node(node);
        } else {
            gcse_number_memory_ref(node, blk);
        }
        break;
    case OP_DEFINES_LEAF:
        cse_note_assignment(node, blk);
        break;
    case OP_CALL:
        // A temporary's negative symx names no function to look up, so its
        // call leaves g_memory_clobbered alone.
        if (node->child->op == IL_ASTER) {
            g_memory_clobbered = 1;
        } else if (node->child->op == IL_ID && node->child->symx >= 0 &&
                   is_memory_safe_builtin(g_symtab[node->child->symx].name) ==
                       0) {
            g_memory_clobbered = 1;
        }
        cse_clear_node(node);
        break;
    default:
        cse_clear_node(node);
        break;
    }
}

void SHC_CDECL cse_note_assignment(il_node *node, bblock *blk)
{
    il_node *lhs;
    unsigned char ty;

    (void)blk;
    lhs = node->child;
    if (lhs->op == IL_ID && (lhs->type & TY_VOLATILE) == 0 &&
        (g_leaf_table[lhs->nleaf].flag & LF_CNDASS) == 0) {
        ty = (unsigned char)(lhs->type & TY_ALIGNED_KIND_MASK);
        if (ty == TY_STRUCT || ty == TY_STRUCT_ALIGN4 || ty == TY_ARRAY ||
            ty == TY_ARRAY_ALIGN4 ||
            (g_leaf_table[lhs->nleaf].flag & (LF_STATIC | LF_IMPVOL)) != 0) {
            g_memory_clobbered = 1;
        }
    } else if ((g_op_class[(int)lhs->op] & OP_MEMORY) != 0 ||
               (lhs->op == IL_ID &&
                ((lhs->type & TY_VOLATILE) != 0 || TY_IS_STRUCT(lhs->type) ||
                 TY_IS_ARRAY(lhs->type) ||
                 (g_leaf_table[lhs->nleaf].flag & LF_STATIC) != 0 ||
                 (g_leaf_table[lhs->nleaf].flag & LF_IMPVOL) != 0))) {
        g_memory_clobbered = 1;
    }
    cse_clear_node(lhs);
    cse_clear_node(node);
}

void SHC_CDECL gcse_number_arith_expr(il_node *node, bblock *blk)
{
    il_node *child;
    il_node *match;
    int all_numbered;
    char memory_dependent;

    memory_dependent = 0;
    all_numbered = 1;
    for (child = node->child; child != 0; child = child->next) {
        if (child->pp == 0) {
            all_numbered = 0;
            break;
        }
        if (memory_dependent == 0) {
            if (child->parent->op == IL_AMPER ||
                ((g_leaf_table[child->nleaf].flag & LF_STATIC) != 0 ||
                 (g_leaf_table[child->nleaf].flag & LF_CNDASS) != 0 ||
                 (g_leaf_table[child->nleaf].flag & LF_IMPVOL) != 0) ||
                TY_IS_STRUCT(child->type) || TY_IS_ARRAY(child->type) ||
                (child->flag2 & CSE_MEMORY_DEPENDENT) != 0) {
                memory_dependent = 1;
            }
        }
    }
    if (memory_dependent != 0) {
        node->flag2 |= CSE_MEMORY_DEPENDENT;
    }
    if (all_numbered != 0) {
        match = cse_find_arith_match(node);
        if (match != 0) {
            if ((node->flag2 & CSE_MEMORY_DEPENDENT) == 0) {
                cse_join_class(match, node);
                node->cse_block = blk;
            } else if (g_memory_clobbered == 0) {
                cse_join_class(match, node);
                node->cse_block = blk;
            } else {
                cse_clear_node(node);
            }
        } else if (g_cse_cond_depth != 0) {
            cse_clear_node(node);
        } else {
            cse_new_class(node, blk);
            cse_hash_arith_expr(node, blk);
        }
    } else {
        cse_clear_node(node);
    }
}

void SHC_CDECL gcse_number_memory_ref(il_node *node, bblock *blk)
{
    il_node *parent;
#if !SHC_VC6
    il_node *base_nd;
#endif
    node_list *ref_cell;
    il_node *cand;
    int matched;

    parent = node->parent;
    if (parent->op == IL_AMPER || (node->type & TY_VOLATILE) != 0) {
        cse_clear_node(node);
        return;
    }
    // VC6 builds R04 to R13 only with node->child read where it is used, and
    // node written first in each comparison. From VC4.1's spelling, 5 of its
    // 274 bytes differ. VC4.1 builds R10 to R03 only with the operand in
    // base_nd. From VC6's, R10 to R01 have 299 bytes for 298, and 19 of R03's
    // 298 differ.
#if SHC_VC6
    if ((g_op_class[(int)parent->op] & OP_DEFINES_LEAF) != 0 &&
        node == parent->child) {
        return;
    }
    if (node->child->pp != 0) {
#else
    if ((g_op_class[(int)parent->op] & OP_DEFINES_LEAF) != 0 &&
        parent->child == node) {
        return;
    }
    base_nd = node->child;
    if (base_nd->pp != 0) {
#endif
        matched = 0;
        for (ref_cell = g_memory_refs; ref_cell != 0;
             ref_cell = ref_cell->next) {
            cand = ref_cell->node;
#if SHC_VC6
            if (node->op == cand->op &&
                ((cand->type ^ node->type) & TY_UNQUALIFIED_MASK) == 0 &&
                node->child->pp == cand->child->pp) {
#else
            if (cand->op == node->op &&
                ((cand->type ^ node->type) & TY_UNQUALIFIED_MASK) == 0 &&
                cand->child->pp == base_nd->pp) {
#endif
                matched = 1;
                if (node->op == IL_ASTER) {
                    break;
                }
                // VC4.1 builds R10 to R03 only from the nested tests that fall
                // through to matched = 0. From VC6's tests, it has 302 bytes
                // for 298. VC6 builds R04 to R13 only from the tests that
                // clear matched. From the nested ones, it has 272 bytes for
                // 274.
#if SHC_VC6
                if (node->val != cand->val || node->val2 != cand->val2) {
                    matched = 0;
                } else if (node->op == IL_B_QUALIFY &&
                           (node->boff != cand->boff ||
                            node->bsiz != cand->bsiz)) {
                    matched = 0;
                }
                if (matched != 0) {
                    break;
                }
#else
                if (node->val == cand->val && node->val2 == cand->val2) {
                    if (node->op != IL_B_QUALIFY) {
                        break;
                    }
                    if (node->boff == cand->boff && node->bsiz == cand->bsiz) {
                        break;
                    }
                }
                matched = 0;
#endif
            }
        }
        node->flag2 |= CSE_MEMORY_DEPENDENT;
        if (matched != 0) {
            if (g_memory_clobbered == 0) {
                cse_join_class(ref_cell->node, node);
                node->cse_block = blk;
            } else {
                cse_clear_node(node);
            }
        } else if (g_cse_cond_depth != 0) {
            cse_clear_node(node);
        } else {
            cse_new_class(node, blk);
            cse_record_memory_ref(node, blk);
        }
    } else {
        cse_clear_node(node);
    }
}

il_node *SHC_CDECL cse_find_arith_match(il_node *node)
{
#if SHC_VC4
    il_node *current;
    il_node *rhs;
    int lhs_number;
    int bucket;
    node_list *hash_cell;
    // VC4.1 keeps rhs_number and match in adjacent stack slots, as R10 to R03
    // have them, only when one structure holds both.
    struct {
        int rhs_number;
        il_node *match;
    } lookup;
    int candidate_lhs;
    int candidate_rhs;
    unsigned char query_type;
    unsigned char candidate_type;

    current = node->child;
    lookup.match = 0;
    rhs = current->next;
    if (current != current->cse_head && (rhs == 0 || rhs != rhs->cse_head)) {
        bucket =
            ((rhs != 0 ? (short)rhs->pp : 0) + (short)current->pp + node->op) %
            EXPR_HASH_BUCKETS;
        lhs_number = (short)current->pp;
        lookup.rhs_number = rhs != 0 ? (short)rhs->pp : 0;
        for (hash_cell = g_expr_hash[bucket]; hash_cell != 0;
             hash_cell = hash_cell->next) {
            current = hash_cell->node;
            candidate_lhs = (short)current->child->pp;
            rhs = current->child->next;
            candidate_rhs = rhs != 0 ? (short)rhs->pp : 0;
            if (node->op != current->op) {
                continue;
            }

            // VC4.1 builds R03's original only with node's type read first:
            // it then reloads node before the candidate's type. R10 to R01
            // read the candidate's first.
#if SHC_RELEASE == 5103
            query_type = node->type;
            candidate_type = current->type;
#else
            candidate_type = current->type;
            query_type = node->type;
#endif
            if (((candidate_type ^ query_type) & TY_UNQUALIFIED_MASK) != 0) {
                if ((query_type & TY_KIND_MASK) != TY_INTEGER ||
                    (candidate_type & TY_KIND_MASK) != TY_INTEGER) {
                    continue;
                }
                if ((query_type & TY_BASE_MASK) == TY_CHAR ||
                    (candidate_type & TY_BASE_MASK) == TY_CHAR ||
                    (query_type & TY_BASE_MASK) == TY_SHORT ||
                    (candidate_type & TY_BASE_MASK) == TY_SHORT) {
                    continue;
                }
                if (((candidate_type ^ query_type) & TY_UNSIGNED) != 0) {
                    continue;
                }
            }

            if ((lhs_number == candidate_lhs &&
                 lookup.rhs_number == candidate_rhs) ||
                (lhs_number == candidate_rhs &&
                 lookup.rhs_number == candidate_lhs &&
                 (g_op_class[(int)node->op] & OP_COMMUTATIVE) != 0)) {
                lookup.match = current;
                break;
            }
        }
    }
    return lookup.match;
#else
#include "cse_expr_lookup.inc"
#endif
}

void SHC_CDECL cse_hash_arith_expr(il_node *node, bblock *blk)
{
    // VC4.1 builds R32's original, which R28 links, only with the locals in
    // this order. In the others' order it makes 99 bytes for 98.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    int vn2;
    il_node *op2;
    il_node *op1;
#else
    il_node *op1;
    il_node *op2;
    int vn2;
#endif
    int hash_idx;
    node_list *cell;

    op1 = node->child;
    op2 = op1->next;
    if (op2 != 0) {
        vn2 = (short)op2->pp;
    } else {
        vn2 = 0;
    }
    hash_idx = ((short)op1->pp + (int)node->op + vn2) % EXPR_HASH_BUCKETS;
    cell = (node_list *)pool_alloc(sizeof(node_list));
    if (cell == 0) {
        cse_out_of_memory();
    }
    cell->node = node;
    cell->next = g_expr_hash[hash_idx];
    g_expr_hash[hash_idx] = cell;
    node->cse_block = blk;
}

int SHC_CDECL tree_has_temp_id(il_node *node)
{
    il_node *sub_nd;
    int has_temp;

    has_temp = 0;
    for (sub_nd = node->child; sub_nd != 0; sub_nd = sub_nd->next) {
        has_temp = tree_has_temp_id(sub_nd);
        if (has_temp != 0) {
            return has_temp;
        }
    }
    if (node->op == IL_ID && node->symx < 0) {
        has_temp = 1;
    }
    return has_temp;
}

il_node *SHC_CDECL cse_find_using_stmt(bblock *blk, il_node *expr)
{
    il_node *stmt_hit;
    node_list *sc;

    for (sc = blk->ilnode; sc != 0; sc = sc->next) {
        stmt_hit = tree_contains_node(sc->node, expr);
        if (stmt_hit != 0) {
            if (sc->next == 0 && is_not_control_condition(sc->node) == 0) {
                return 0;
            }
            return stmt_hit;
        }
    }
    return 0;
}
