// The single-definition pass over a whole function, the DAG's numbering of a
// memory reference, the sharing within one block that the DAG pass asks for,
// and the tree comparison both use.
#include "shcmdl_driver.h"
#if defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

void SHC_CDECL common_subexpression_elimination(void)
{
    // VC6 emits these stores in the order written.
    g_cse_stmt_depth = 0;
    g_cse_cond_depth = 0;
    g_cse_has_goto_or_label = 0;
    g_in_builtin_call = 0;
    g_value_number = 0;
    cse_mark_unchained_blocks();
    cse_number_statements(g_func_node);
    cse_replace_in_blocks();
    cse_free_hash_tables();
}

void SHC_CDECL cse_mark_unchained_blocks(void)
{
    bblock *blk;
    node_list *stmt;

    for (blk = g_bn_chain; blk != 0; blk = blk->bn_next) {
        if (blk->f_next == 0 && blk->b_next == 0) {
            for (stmt = blk->ilnode; stmt != 0; stmt = stmt->next) {
                cse_mark_subtree_skipped(stmt->node);
            }
        }
    }
}

void SHC_CDECL cse_mark_subtree_skipped(il_node *node)
{
    il_node *child;

    for (child = node->child; child != 0; child = child->next) {
        cse_mark_subtree_skipped(child);
    }
    node->flag2 |= CSE_SKIPPED;
}

void SHC_CDECL cse_number_statements(il_node *node)
{
    il_node *stmt;

    for (stmt = node->child; stmt != 0; stmt = stmt->next) {
        switch (stmt->op) {
        case IL_BLOCK:
            cse_number_statements(stmt);
            break;
        case IL_NULL:
            break;
        default:
            cse_number_expression(stmt);
            break;
        }
    }
}

void SHC_CDECL cse_number_expression(il_node *node)
{
    il_node *child;
    char saved_builtin;

    if ((node->flag2 & CSE_SKIPPED) != 0) {
        return;
    }
    if (node->op == IL_GOTO || node->op == IL_GLABEL) {
        g_cse_has_goto_or_label = 1;
    }
    if (node->op == IL_IF || node->op == IL_FOR || node->op == IL_WHILE ||
        node->op == IL_DO || node->op == IL_SWITCH) {
        g_cse_stmt_depth++;
        for (child = node->child; child != 0; child = child->next) {
            cse_number_expression(child);
        }
        g_cse_stmt_depth--;
        return;
    }
    if ((g_op_class[(int)node->op] & OP_CONDITIONAL) != 0) {
        cse_number_conditional(node);
        return;
    }
    for (child = node->child; child != 0; child = child->next) {
        saved_builtin = g_in_builtin_call;
        if (!g_in_builtin_call && node->op == IL_CALL &&
            node->child->op == IL_ID && node->child->symx >= 0 &&
            is_builtin_name(g_symtab[node->child->symx].name)) {
            g_in_builtin_call = 1;
        }
        cse_number_expression(child);
        g_in_builtin_call = saved_builtin;
    }
    switch ((signed char)g_op_class[(int)node->op]) {
    case OP_CONSTANT:
        if (g_in_builtin_call) {
            cse_clear_value_number(node);
        } else {
            cse_number_constant(node);
        }
        break;
    case OP_VARIABLE:
        cse_number_identifier(node);
        break;
    case OP_ORDERED:
    case OP_COMMUTATIVE:
        // A MULTIPLY_CAST stays on its multiply, for the SuperH's 16-bit
        // multiply. A logical ! is never shared.
        if (node->op == IL_NOT || MULTIPLY_CAST(node)) {
            cse_clear_value_number(node);
        } else {
            cse_number_operator(node);
        }
        break;
    case OP_MEMORY:
        // An IL_ASTER of array type gives an address. A load from one address
        // can give a different value on the next use.
        if (node->op == IL_ASTER && TY_IS_ARRAY(node->type)) {
            cse_number_operator(node);
        } else {
            cse_clear_value_number(node);
        }
        break;
    default:
        cse_clear_value_number(node);
        break;
    }
}

void SHC_CDECL cse_number_conditional(il_node *node)
{
    il_node *child;

    child = node->child;
    cse_number_expression(child);
    g_cse_cond_depth++;
    for (child = child->next; child != 0; child = child->next) {
        cse_number_expression(child);
    }
    g_cse_cond_depth--;
    cse_clear_value_number(node);
}

void SHC_CDECL cse_number_constant(il_node *node)
{
    il_node *head;

    head = cse_find_constant(node);
    if (head != 0) {
        cse_join_value_class(head, node);
    } else if (g_cse_cond_depth) {
        cse_clear_value_number(node);
    } else {
        cse_new_value_number(node);
        cse_add_constant(node);
    }
}

void SHC_CDECL cse_number_identifier(il_node *node)
{
    il_node *parent;
    il_node *head;

    parent = node->parent;
    if (parent->op == IL_AMPER || TY_IS_STRUCT(node->type) ||
        (node->type & TY_VOLATILE) != 0 ||
        (g_leaf_table[node->nleaf].flag &
         (LF_STATIC | LF_CNDASS | LF_IMPVOL)) != 0) {
        cse_clear_value_number(node);
        return;
    }
    if ((g_op_class[(int)parent->op] & OP_DEFINES_LEAF) != 0 &&
        parent->child == node) {
        if (g_leaf_table[node->nleaf].lastnd != 0) {
            cse_count_leaf_redefinition(node);
            cse_clear_value_number(node);
        } else {
            cse_new_value_number(node);
            g_leaf_table[node->nleaf].lastnd = node;
            cse_record_leaf_definition(node);
        }
    } else {
        head = g_leaf_table[node->nleaf].lastnd;
        if (head != 0) {
            cse_join_value_class(head, node);
        } else if (!g_cse_stmt_depth && !g_cse_cond_depth &&
                   g_cse_has_goto_or_label != 1) {
            cse_new_value_number(node);
            g_leaf_table[node->nleaf].lastnd = node;
            cse_record_leaf_definition(node);
        } else {
            cse_clear_value_number(node);
        }
    }
}

void SHC_CDECL cse_number_operator(il_node *node)
{
    il_node *child;
    il_node *head;
    char operands_numbered;

    operands_numbered = 1;
    for (child = node->child; child != 0; child = child->next) {
        if (child->pp == 0) {
            operands_numbered = 0;
            break;
        }
    }
    if (operands_numbered) {
        head = cse_find_expression(node);
        if (head != 0) {
            cse_join_value_class(head, node);
        } else if (!g_cse_stmt_depth && !g_cse_cond_depth &&
                   g_cse_has_goto_or_label != 1) {
            cse_new_value_number(node);
            cse_add_expression(node);
        } else {
            cse_clear_value_number(node);
        }
    } else {
        cse_clear_value_number(node);
    }
}

void SHC_CDECL cse_clear_value_number(il_node *node)
{
    // VC6 emits these stores in the order written.
    node->cse_head = 0;
    node->cse_next = 0;
    node->refcnt = 0;
    node->pp = 0;
}

// In R04 to R13 the linker folds this function and cse_join_class into one, so
// the two must compile alike.
void SHC_CDECL cse_join_value_class(il_node *head, il_node *node)
{
    node->cse_head = head;
    node->cse_next = head->cse_next;
    head->cse_next = node;
    node->refcnt = 0;
    if (head->pp != 0) {
        node->pp = head->pp;
    } else if (node->cse_next != 0) {
        node->pp = node->cse_next->pp;
    } else {
        g_value_number++;
        node->pp = (unsigned short)g_value_number;
    }
    if (!TY_IS_STRUCT(head->type)) {
        head->refcnt++;
    }
}

void SHC_CDECL cse_new_value_number(il_node *node)
{
    // VC6 emits these stores in the order written.
    node->cse_head = node;
    node->cse_next = 0;
    node->refcnt = 1;
    g_value_number++;
    node->pp = (unsigned short)g_value_number;
}

void SHC_CDECL cse_add_constant(il_node *node)
{
    int h;
    node_cell *cell;

    h = SHCMDL_CONST_HASH_REMAINDER(node->val, node->val2, node->val3.word);
    if (h < 0) {
        h = -h;
    }
    cell = (node_cell *)pool_alloc(sizeof(node_cell));
    if (cell == 0) {
        cse_abort_out_of_memory();
    }
    cell->node = node;
    cell->next = g_cse_const_hash[h];
    g_cse_const_hash[h] = cell;
}

void SHC_CDECL cse_record_leaf_definition(il_node *node)
{
    struct leaf_def_cell *cell;
    // From a short h VC6 sign-extends h again before the index.
    int h;

    cell = (struct leaf_def_cell *)pool_alloc(sizeof(struct leaf_def_cell));
    if (cell == 0) {
        cse_abort_out_of_memory();
    }
    cell->nleaf = node->nleaf;
    h = node->nleaf % LEAF_DEF_HASH_BUCKETS;
    cell->next = g_leaf_def_hash[h];
    g_leaf_def_hash[h] = cell;
    cell->count = 1;
}

void SHC_CDECL cse_count_leaf_redefinition(il_node *node)
{
    short nleaf;
    // From a short h VC6 sign-extends h again before the index.
    int h;
    struct leaf_def_cell *cell;

    nleaf = node->nleaf;
    h = nleaf % LEAF_DEF_HASH_BUCKETS;
    for (cell = g_leaf_def_hash[h]; cell != 0; cell = cell->next) {
        if (cell->nleaf == nleaf) {
            cell->count++;
            break;
        }
    }
}

void SHC_CDECL cse_add_expression(il_node *node)
{
    il_node *left;
    il_node *right;
    int right_number;
    int bucket;
    node_list *cell;

    left = node->child;
    right = left->next;
    right_number = (right != 0) ? (int)(short)right->pp : 0;
    bucket =
        ((short)left->pp + (int)node->op + right_number) % EXPR_HASH_BUCKETS;
    cell = (node_list *)pool_alloc(sizeof(node_list));
    if (cell == 0) {
        cse_abort_out_of_memory();
    }
    cell->node = node;
    cell->next = g_expr_hash[bucket];
    g_expr_hash[bucket] = cell;
}

void SHC_CDECL cse_replace_in_blocks(void)
{
    bblock *blk;

    for (blk = g_f_chain->f_next; blk != 0; blk = blk->f_next) {
        cse_replace_in_block(blk);
    }
}

void SHC_CDECL cse_replace_in_block(bblock *block)
{
    node_list *stmt;

    for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
        stmt->node = cse_replace_in_tree(stmt->node, stmt, block);
    }
}

il_node *SHC_CDECL cse_replace_in_tree(il_node *node, node_list *stmt,
                                       bblock *block)
{
    il_node *child;

    for (child = node->child; child != 0; child = child->next) {
        child = cse_replace_in_tree(child, stmt, block);
    }
    return cse_check_common_expression(node, stmt, block);
}

short SHC_CDECL cse_single_definition_status(il_node *node)
{
    short status;
    short nleaf;
    // From a short h VC6 sign-extends h again before the index.
    int h;
    struct leaf_def_cell *cell;
    il_node *child;

    status = 0;
    if (node->op == IL_ID) {
        nleaf = node->nleaf;
        h = nleaf % LEAF_DEF_HASH_BUCKETS;
        for (cell = g_leaf_def_hash[h]; cell != 0; cell = cell->next) {
            if (cell->nleaf == nleaf) {
                status = cell->count;
                break;
            }
        }
    } else if (node->op == IL_CONST) {
        status = 1;
    } else {
        for (child = node->child; child != 0; child = child->next) {
            status = cse_single_definition_status(child);
            if (status != 1) {
                break;
            }
        }
    }
    return status;
}

il_node *SHC_CDECL cse_replace_with_temporary(il_node *node, node_list *origin,
                                              bblock *blk)
{
    int rank_dst;
    int rank_src;
    char ok;
    char ty;
    int tmp_ty;
    il_node *asgn;
    il_node *tmp_id;
    il_node *cur;
    il_node *next_nd;
    il_node *copy;
    // VC4.1 builds R32's, R01's and R03's originals only with b declared
    // first, and R10's and R26's only with stmt first. In the other order b
    // and stmt swap ECX and EDX.
#if SHC_VC4 && SHC_RELEASE < 5031
    node_list *stmt;
    bblock *b;
#else
    bblock *b;
    node_list *stmt;
#endif
    char replaced;

    (void)origin;
    if (node->op == IL_CAST) {
        rank_dst = node_type_rank(node);
#if defined(SHC_SF3)
        rank_src = shcmdl_cast_operand_rank(node->child);
#else
        rank_src = node_type_rank(node->child);
#endif
        // VC4.1 builds R01's original only with rank_src on the left. With
        // rank_dst there, it swaps cmp's operands.
#if SHC_VC4 && SHC_RELEASE == 5101
        if (rank_src < rank_dst || rank_src == FLOAT_RANK) {
#else
        if (rank_dst > rank_src || rank_src == FLOAT_RANK) {
#endif
            ok = 1;
        } else {
            ok = 0;
        }
    } else {
        ok = 1;
    }
    if (ok != 0) {
        ty = node->type;
        if ((ty & TY_KIND_MASK) == TY_INTEGER ||
            (ty & TY_BASE_MASK) == TY_FLOAT ||
            (ty & TY_BASE_MASK) == TY_POINTER || TY_IS_ARRAY(ty)) {
            // VC6 builds R04 to R13 only with refcnt read from node each time.
            // From VC4.1's spelling, 238 of VC6's 351 bytes differ. VC4.1
            // builds R10 to R03 only with refcnt in rcnt and the tests nested.
            // With VC6's spelling, VC4.1 has 379 bytes, not 380. Without
            // the second rcnt >= 2, VC4.1 has 370 bytes.
#if SHC_VC6
            if (node == node->cse_head) {
                il_node *par;
                par = node->parent;
                if ((node->refcnt >= 2 && node->refcnt > par->refcnt) ||
                    (node->refcnt >= 2 && par->op >= IL_A_ADD &&
                     par->op <= IL_ASSIGN)) {
#else
            if (node->cse_head == node) {
                il_node *par;
                unsigned short rcnt;
                rcnt = node->refcnt;
                par = node->parent;
                if (rcnt >= 2 &&
                    (par->refcnt < rcnt || (rcnt >= 2 && par->op >= IL_A_ADD &&
                                            par->op <= IL_ASSIGN))) {
#endif
                    g_cse_changed = 1;
                    ty = node->type;
                    if (TY_IS_ARRAY(ty)) {
                        tmp_ty = TY_POINTER;
                    } else {
                        tmp_ty = (char)ty;
                    }
                    asgn = new_node(IL_ASSIGN, tmp_ty);
                    asgn->filn = node->filn;
                    asgn->line = node->line;
                    asgn->listno = node->listno;
                    tmp_id = new_temp_id(tmp_ty);
                    insert_parent(node, asgn);
                    insert_before(node, tmp_id);
                    cur = node->cse_next;
                    while (cur != 0) {
                        copy = copy_tree(COPY_NODE, tmp_id);
                        next_nd = cur->cse_next;
                        replace_operand(cur->parent, copy, operand_index(cur));
                        replaced = 0;
                        for (b = blk; b != 0; b = b->f_next) {
                            for (stmt = b->ilnode; stmt != 0;
                                 stmt = stmt->next) {
                                if (stmt->node == cur) {
                                    replaced = 1;
                                    stmt->node = copy;
                                    break;
                                }
                            }
                            if (replaced != 0) {
                                break;
                            }
                        }
                        cur = next_nd;
                    }
                    node = asgn;
                }
            }
        }
    }
    return node;
}

il_node *SHC_CDECL cse_find_constant(il_node *node)
{
    int h;
    node_cell *cell;

    h = SHCMDL_CONST_HASH_REMAINDER(node->val2, node->val3.word, node->val);
    if (h < 0) {
        h = -h;
    }
    for (cell = g_cse_const_hash[h]; cell != 0; cell = cell->next) {
        if (constants_equal(node, cell->node) != 0) {
            break;
        }
    }
    if (cell != 0) {
        return cell->node;
    }
    return 0;
}

il_node *SHC_CDECL cse_find_expression(il_node *node)
{
#if SHC_VC4
    // VC4.1 builds R01's original only with node's type copied to a local
    // inside the loop. Reading node->type directly gives
    // VC4.1 two extra bytes, 296 instead of 294.
#if SHC_RELEASE == 5101
    unsigned char node_type;
#define QUERY_TYPE node_type
#else
    il_node *current;
#define QUERY_TYPE (node->type)
#endif
    il_node *rhs;
    int lhs_number;
    int hash;
    node_list *entry;
    // VC4.1 keeps rhs_number and match in adjacent stack slots, as R10 to R03
    // have them, only when one structure holds both.
    struct {
        int rhs_number;
        il_node *match;
    } lookup;
    int candidate_lhs;
    unsigned char candidate_type;
    int candidate_rhs;
#if SHC_RELEASE == 5101
    il_node *current;
#endif

    current = node->child;
    lookup.match = 0;
    rhs = current->next;
    if (current->cse_head != current && (rhs == 0 || rhs->cse_head != rhs)) {
        hash =
            ((rhs != 0 ? (short)rhs->pp : 0) + (short)current->pp + node->op) %
            EXPR_HASH_BUCKETS;
        lhs_number = (short)current->pp;
        lookup.rhs_number = rhs != 0 ? (short)rhs->pp : 0;
        for (entry = g_expr_hash[hash]; entry != 0; entry = entry->next) {
            current = entry->node;
            candidate_lhs = (short)current->child->pp;
            candidate_rhs =
                current->child->next != 0 ? (short)current->child->next->pp : 0;
            if (current->op == node->op) {
#if SHC_RELEASE == 5101
                node_type = node->type;
#endif
                candidate_type = current->type;
                if (SAME_VALUE_TYPE(QUERY_TYPE, candidate_type)) {
                    if ((candidate_lhs == lhs_number &&
                         candidate_rhs == lookup.rhs_number) ||
                        (candidate_rhs == lhs_number &&
                         candidate_lhs == lookup.rhs_number &&
                         (g_op_class[(int)node->op] & OP_COMMUTATIVE) != 0)) {
                        lookup.match = current;
                        break;
                    }
                }
            }
        }
    }
    return lookup.match;
#undef QUERY_TYPE
#else
#include "cse_expr_lookup.inc"
#endif
}

void SHC_CDECL cse_abort_out_of_memory(void)
{
    cse_free_hash_tables();
    abort_function_optimization();
}

void SHC_CDECL cse_free_hash_tables(void)
{
    int i;
    struct leaf_def_cell *ld;
    struct leaf_def_cell *ld_cur;
    node_cell *cc;
    node_cell *cc_cur;
    node_list *ec;
    node_list *ec_cur;

    for (i = 0; i < LEAF_DEF_HASH_BUCKETS; i++) {
        ld = g_leaf_def_hash[i];
        while (ld != 0) {
            g_leaf_table[ld->nleaf].lastnd = 0;
            ld_cur = ld;
            ld = ld->next;
            pool_free(ld_cur, sizeof(*ld_cur));
        }
        g_leaf_def_hash[i] = 0;
    }
    for (i = 0; i < CONST_HASH_BUCKETS; i++) {
        cc = g_cse_const_hash[i];
        while (cc != 0) {
            cc_cur = cc;
            cc = cc->next;
            pool_free(cc_cur, sizeof(*cc_cur));
        }
        g_cse_const_hash[i] = 0;
    }
    for (i = 0; i < EXPR_HASH_BUCKETS; i++) {
        ec = g_expr_hash[i];
        while (ec != 0) {
            ec_cur = ec;
            ec = ec->next;
            pool_free(ec_cur, sizeof(*ec_cur));
        }
        g_expr_hash[i] = 0;
    }
}

void SHC_CDECL dag_indirection(il_node *node)
{
#if !SHC_VC6
    il_node *child;
#endif
    node_list *cell;
    int found;

    if (node->parent->op == IL_AMPER || (node->type & TY_VOLATILE) != 0) {
        clear_common_links(node);
        return;
    }
    // VC6 builds R04 to R13 only with node->child read where it is used, and
    // node written first in each comparison. From VC4.1's spelling, 5 of its
    // 217 bytes differ. VC4.1 builds R10, R26, R01 and R03 only with the
    // operand in child. From VC6's, it has 259 bytes for 258. R32, which R28
    // links, builds from either.
#if SHC_VC6
    if ((g_op_class[(int)node->parent->op] & OP_DEFINES_LEAF) != 0 &&
        node == node->parent->child) {
        return;
    }
    if (node->child->pp != 0) {
        found = 0;
        for (cell = g_memory_refs; cell != 0; cell = cell->next) {
            if (node->op == cell->node->op &&
                ((cell->node->type ^ node->type) & TY_UNQUALIFIED_MASK) == 0 &&
                node->child->pp == cell->node->child->pp) {
#else
    if ((g_op_class[(int)node->parent->op] & OP_DEFINES_LEAF) != 0 &&
        node->parent->child == node) {
        return;
    }
    child = node->child;
    if (child->pp != 0) {
        found = 0;
        for (cell = g_memory_refs; cell != 0; cell = cell->next) {
            if (cell->node->op == node->op &&
                ((cell->node->type ^ node->type) & TY_UNQUALIFIED_MASK) == 0 &&
                cell->node->child->pp == child->pp) {
#endif
                found = 1;
                if (node->op == IL_ASTER) {
                    break;
                }
                // VC4.1 builds R32's original, which R28 links, only with the
                // rejection written as a continue. From the others' nested
                // tests, 9 of its 258 bytes differ.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
                if (node->val != cell->node->val ||
                    node->val2 != cell->node->val2) {
                    found = 0;
                    continue;
                }
                if (node->op != IL_B_QUALIFY ||
                    (node->boff == cell->node->boff &&
                     node->bsiz == cell->node->bsiz)) {
                    break;
                }
#else
                if (node->val == cell->node->val &&
                    node->val2 == cell->node->val2) {
                    if (node->op != IL_B_QUALIFY) {
                        break;
                    }
                    if (node->boff == cell->node->boff &&
                        node->bsiz == cell->node->bsiz) {
                        break;
                    }
                }
#endif
                found = 0;
            }
        }
        if (found != 0) {
            link_common_chain(cell->node, node);
            return;
        }
        if (g_cse_cond_depth != 0) {
            clear_common_links(node);
            return;
        }
        start_common_chain(node);
        add_memory_reference(node);
    } else {
        clear_common_links(node);
    }
}

il_node *SHC_CDECL common_expression_to_temp(il_node *head, node_list *stmt,
                                             bblock *blk)
{
    // VC4.1 builds R32's original only with src_rank declared ahead of
    // dst_rank, or 2 of its 811 bytes differ. It builds R10's only with
    // first_use ahead of use, or 1 of its 811 differs. It builds R32's and
    // R01's only with next_use ahead of copy, or 7 of R32's 811 bytes and of
    // R01's 823 differ.
    char eligible;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    int src_rank;
    int dst_rank;
#else
    int dst_rank;
    int src_rank;
#endif
    int temp_type;
#if SHC_VC4 && SHC_RELEASE == 5010
    il_node *first_use;
    il_node *use;
#else
    il_node *use;
    il_node *first_use;
#endif
    il_node *assignment;
    il_node *temp;
#if SHC_VC4 &&                                                                 \
    (SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5101)
    il_node *next_use;
    il_node *copy;
#else
    il_node *copy;
    il_node *next_use;
#endif
    char parent_op;
    node_list *entry;

    (void)stmt;

    first_use = 0;
    eligible = 0;
    switch (head->op) {
#if SHC_RELEASE >= 5101
    case IL_QUALIFY:
        // From R01 on, a member access is shared only once the aggregate
        // pass has run.
        if (g_aggregate_pass_done != 0) {
            eligible = 1;
        }
        break;
#endif
    case IL_CAST:
        dst_rank = node_type_rank(head);
#if defined(SHC_SF3)
        src_rank = shcmdl_cast_operand_rank(head->child);
#else
        src_rank = node_type_rank(head->child);
#endif
        if (dst_rank > src_rank || src_rank == FLOAT_RANK ||
            src_rank == DOUBLE_RANK || src_rank == LDOUBLE_RANK) {
            eligible = 1;
        }
        break;
    case IL_PLUS:
    case IL_MINUS:
    case IL_ASTER:
    case IL_CMPL:
#if SHC_RELEASE < 5101
    case IL_QUALIFY:
#endif
    case IL_ADD:
    case IL_SUB:
    case IL_MUL:
    case IL_DIV:
    case IL_MOD:
    case IL_SL:
    case IL_SR:
    case IL_B_AND:
    case IL_B_XOR:
    case IL_B_OR:
        eligible = 1;
        break;
    }
    if (eligible != 0 &&
        ((head->type & TY_KIND_MASK) == TY_INTEGER ||
         (head->type & TY_BASE_MASK) == TY_FLOAT ||
         (head->type & TY_BASE_MASK) == TY_POINTER ||
         TY_IS_ARRAY(head->type)) &&
        head == head->cmnexp) {
        parent_op = head->parent->op;
        // link_common_chain inserts each new use right after head, so refchn
        // runs from head to the latest use, then back to the earliest.
        // first_use ends as the earliest use after head that is not a
        // MULTIPLY_CAST. With no such use, first_use is head, or null when
        // head is a MULTIPLY_CAST too.
        for (use = head; use != 0; use = use->refchn) {
            if (MULTIPLY_CAST(use)) {
                head->refcnt--;
            } else {
                first_use = use;
            }
        }
        // The originals test head->refcnt in each arm. With one shared test,
        // VC4.1 has 12 to 16 bytes fewer, and VC6 has 736, not 739.
        if ((head->refcnt >= 2 && head->refcnt > head->parent->refcnt) ||
            (head->refcnt >= 2 && parent_op >= IL_A_ADD &&
             parent_op <= IL_ASSIGN)) {
            if (TY_IS_ARRAY(head->type)) {
                temp_type = TY_POINTER;
            } else {
                temp_type = (char)head->type;
            }
            if (MULTIPLY_CAST(head)) {
                if (first_use != 0 &&
                    is_conditionally_evaluated(first_use) != 0) {
                    return head;
                }
                assignment = new_node(IL_ASSIGN, temp_type);
                assignment->filn = first_use->filn;
                assignment->line = first_use->line;
                assignment->listno = first_use->listno;
                temp = new_temp_id(temp_type);
                insert_parent(first_use, assignment);
                insert_before(first_use, temp);
            } else {
                assignment = new_node(IL_ASSIGN, temp_type);
                assignment->filn = head->filn;
                assignment->line = head->line;
                assignment->listno = head->listno;
                temp = new_temp_id(temp_type);
                insert_parent(head, assignment);
                insert_before(head, temp);
                first_use = 0;
            }
            for (use = head->refchn; use != 0; use = next_use) {
                if (first_use != use && !MULTIPLY_CAST(use)) {
                    copy = copy_tree(COPY_NODE, temp);
                    unlink_from_common_expression_chains(use);
                    next_use = use->refchn;
                    replace_operand(use->parent, copy, operand_index(use));
                    for (entry = blk->ilnode; entry != 0; entry = entry->next) {
                        if (entry->node == use) {
                            entry->node = copy;
                        }
                    }
                } else {
                    next_use = use->refchn;
                }
            }
            head = assignment;
        }
    }
    return head;
}

int SHC_CDECL trees_differ(il_node *a, il_node *b)
{
    int diff;
    il_node *ca;
    il_node *cb;

    diff = 0;
    if (a->op != b->op) {
        return 1;
    }
    if (a->boff != b->boff) {
        return 1;
    }
    if (a->bsiz != b->bsiz) {
        return 1;
    }
    if (a->type != b->type) {
        return 1;
    }
    if (a->symx != b->symx) {
        return 1;
    }
    if (a->val != b->val || a->val2 != b->val2 ||
        a->val3.word != b->val3.word) {
        return 1;
    }
    if (a->child != 0 && b->child != 0) {
        diff = trees_differ(a->child, b->child);
        if (a->child->next != 0 && b->child->next != 0) {
            diff |= trees_differ(a->child->next, b->child->next);
            if (a->child->next->next != 0 && b->child->next->next != 0) {
                ca = a->child->next->next;
                cb = b->child->next->next;
                while (ca != 0 && cb != 0) {
                    diff |= trees_differ(ca, cb);
                    if (diff != 0) {
                        break;
                    }
                    ca = ca->next;
                    cb = cb->next;
                }
            }
        }
    }
    return diff;
}
