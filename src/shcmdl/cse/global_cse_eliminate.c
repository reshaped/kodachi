// The dominator pass's sharing of a class: the checks on the paths between
// its members, the classes it splits, the temporary's assignment, and the
// pass's tables.
#include "shcmdl_driver.h"
#if defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

il_node *SHC_CDECL cse_drop_class_head(il_node *head)
{
    il_node *tail;
    il_node *cur;

    tail = head;
    while (tail != 0 && tail->cse_next != 0) {
        tail = tail->cse_next;
    }
    for (cur = head; cur != 0; cur = cur->cse_next) {
        cur->cse_head = tail;
        if (cur->cse_next == tail) {
            cur->cse_next = 0;
        }
    }
    tail->cse_next = head->cse_next;
    tail->cse_head = tail;
    tail->refcnt = (unsigned short)(head->refcnt - 1);
    head->cse_next = 0;
    head->cse_head = 0;
    head->refcnt = 0;
    return tail;
}

void SHC_CDECL cse_add_to_split_class(il_node *node)
{
    il_node *cur;

    if (g_cse_split_first == 0) {
        g_cse_split_first = node;
        node->refcnt = 1;
        g_cse_split_first->cse_head = g_cse_split_first;
    } else if (g_cse_split_head == 0) {
        g_cse_split_head = node;
        node->cse_next = g_cse_split_first;
        g_cse_split_head->cse_head = g_cse_split_head;
        g_cse_split_first->cse_head = g_cse_split_head;
        g_cse_split_head->refcnt = 2;
        g_cse_split_first->refcnt = 0;
    } else {
        cur = g_cse_split_first;
        while (cur != 0 && cur->cse_next != 0) {
            cur = cur->cse_next;
        }
        cur->cse_next = g_cse_split_head;
        g_cse_split_head->cse_next = 0;
        node->refcnt = (unsigned short)(g_cse_split_head->refcnt + 1);
        g_cse_split_head->refcnt = 0;
        g_cse_split_head = node;
        node->cse_next = g_cse_split_first;
        for (cur = g_cse_split_head; cur != 0; cur = cur->cse_next) {
            cur->cse_head = g_cse_split_head;
        }
    }
}

il_node *SHC_CDECL tree_contains_node(il_node *tree, il_node *node)
{
    il_node *child;
    il_node *found;

    if (node == tree) {
        return tree;
    }
    for (child = tree->child; child != 0; child = child->next) {
        found = tree_contains_node(child, node);
        if (found != 0) {
            return found;
        }
    }
    return 0;
}

int SHC_CDECL tree_has_conditional_op(il_node *tree)
{
    il_node *child;
    int res;

    res = 0;
    for (child = tree->child; child != 0; child = child->next) {
        res = tree_has_conditional_op(child);
        if (res != 0) {
            return res;
        }
    }
    if (tree->op == IL_COMMA || tree->op == IL_COND || tree->op == IL_AND ||
        tree->op == IL_OR) {
        res = 1;
    }
    return res;
}

int SHC_CDECL stmt_clobbers_memory(il_node *stmt, int memory_kind)
{
    il_node *lhs;

    if (stmt->op == IL_CALL) {
        if (stmt->child->op == IL_ID && stmt->child->symx >= 0 &&
            is_memory_safe_builtin(g_symtab[stmt->child->symx].name)) {
            return 0;
        }
        return 1;
    }
    if ((g_op_class[(int)stmt->op] & OP_DEFINES_LEAF) != 0) {
        lhs = stmt->child;
        if (memory_kind != 0 && (g_op_class[(int)lhs->op] & OP_MEMORY) != 0) {
            return 1;
        }
        if (memory_kind != 0 && lhs->op == IL_ID &&
            (TY_IS_STRUCT(lhs->type) || TY_IS_ARRAY(lhs->type) ||
             (g_leaf_table[lhs->nleaf].flag & LF_STATIC) != 0 ||
             (g_leaf_table[lhs->nleaf].flag & LF_IMPVOL) != 0)) {
            return 1;
        }
    }
    return 0;
}

il_node *SHC_CDECL cse_eliminate_node(il_node *node, bblock *block)
{
    // VC4.1 builds R10's original only with the locals in this order. In the
    // others' order, 31 of its 384 bytes differ. It builds R32's and R01's
    // only with the hash scan's own cursor, entry. With the others'
    // declarations, 5 of R32's 384 bytes differ, and R01's has 385 bytes for
    // 384. The others scan with cur, which entry names below.
#if SHC_VC4 && SHC_RELEASE == 5010
    il_node *stmt;
    node_list **pp;
    unsigned char ty;
    node_list *next;
    int i;
    bblock *blk;
    node_list *head;
    node_list *cur;
    int memory_kind;
#elif SHC_VC4 &&                                                               \
    (SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5101)
    node_list *entry;
    node_list **pp;
    node_list *cur;
    node_list *next;
    node_list *head;
    int memory_kind;
    bblock *blk;
    il_node *stmt;
    int i;
    unsigned char ty;
#else
    node_list **pp;
    node_list *cur;
    node_list *head;
    int memory_kind;
    node_list *next;
    bblock *blk;
    il_node *stmt;
    int i;
#if SHC_VC4
    unsigned char ty;
#endif
#endif

    (void)block;
#if defined(SHC_SF3)
    shcmdl_castmul_visit(node);
#endif
    // VC6 builds R04 to R13 only from TY_IS_ARRAY's two tests on node->type.
    // From ty, 10 of its 359 bytes differ. VC4.1 builds R10, R26, R01 and R03
    // only with the masked type in ty. From the two tests, R10, R26 and R03
    // have 385 bytes for 384, and 5 of R01's 384 differ. R32 builds from
    // either.
    if ((node->op == IL_ID && node->symx > 0 &&
         (g_symtab[node->symx].attr & SYM_GBR_MASK) == 0 &&
         g_symtab[node->symx].reg_hint == -1 &&
         g_symtab[node->symx].sclass >= SYM_GLOBAL &&
         g_symtab[node->symx].sclass <= SYM_BLOCK_STATIC) ||
        (g_op_class[(int)node->op] == OP_MEMORY &&
#if SHC_VC4
         (ty = (unsigned char)(node->type & TY_ALIGNED_KIND_MASK)) !=
             TY_ARRAY &&
         ty != TY_ARRAY_ALIGN4)) {
#else
         !TY_IS_ARRAY(node->type))) {
#endif
        if (node->op == IL_ID) {
            pp = &g_cse_variables;
            head = g_cse_variables;
            memory_kind = CSE_MEMORY_VARIABLE;
        } else {
            pp = &g_memory_refs;
            head = g_memory_refs;
            memory_kind = CSE_MEMORY_REFERENCE;
        }
        for (cur = *pp; cur != 0; cur = next) {
            next = cur->next;
            if (node == cur->node) {
                if (node->cse_next != 0) {
                    blk = cse_find_common_block(node, memory_kind);
                    if (blk != 0
#if defined(SHC_SF3)
                        && shcmdl_gcse_block_ok(node, blk)
#endif
                    ) {
                        stmt = cse_find_using_stmt(blk, node);
                        node = cse_replace_with_temp(stmt, node, blk);
                    }
                }
                if (head != cur) {
                    *pp = cur->next;
                    pool_free(cur, sizeof(*cur));
                }
                return node;
            }
            pp = &cur->next;
        }
    } else if (g_op_class[(int)node->op] == OP_ORDERED ||
               g_op_class[(int)node->op] == OP_COMMUTATIVE ||
               g_op_class[(int)node->op] == OP_MEMORY) {
#if !(SHC_VC4 &&                                                               \
      (SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5101))
#define entry cur
#endif
        for (i = 0; i < EXPR_HASH_BUCKETS; i++) {
            for (entry = g_expr_hash[i]; entry != 0; entry = entry->next) {
                // An operator's memory_kind is 1 when numbering marked it
                // CSE_MEMORY_DEPENDENT. VC6 builds R04 to R13 only from the
                // flag shifted down to 0 or 1 as a char. From VC4.1's
                // spelling, 7 of its 359 bytes differ. VC4.1 builds R10 to R03
                // only from the ?:. From VC6's, it has 381 bytes for 384.
#if SHC_VC6
                if (node == entry->node && node->cse_next != 0) {
                    blk = cse_find_common_block(
                        node, ((char)node->flag2 & CSE_MEMORY_DEPENDENT) >>
                                  CSE_MEMORY_DEPENDENT_SHIFT);
#else
                if (entry->node == node && node->cse_next != 0) {
                    blk = cse_find_common_block(
                        node, (node->flag2 & CSE_MEMORY_DEPENDENT) ? 1 : 0);
#endif
                    if (blk != 0
#if defined(SHC_SF3)
                        && shcmdl_gcse_block_ok(node, blk) &&
                        shcmdl_castmul_ok(node)
#endif
                    ) {
                        stmt = cse_find_using_stmt(blk, node);
                        return cse_replace_with_temp(stmt, node, blk);
                    }
                }
            }
        }
#if !(SHC_VC4 &&                                                               \
      (SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5101))
#undef entry
#endif
    }
    return node;
}

void SHC_CDECL cse_reinsert_class(il_node *node)
{
    char op;
    unsigned char ty;

    // VC6 builds R04 to R13 only from the while, and VC4.1 builds R10 to R03
    // only from the if around a do-while. From the other loop VC4.1 makes 183
    // bytes for 197 and VC6 214 for 194.
#if SHC_VC6
    while (is_conditionally_evaluated(node) != 0) {
        node = cse_drop_class_head(node);
        if (node->refcnt < 2) {
            return;
        }
    }
    op = node->op;
    if ((node->op == IL_ID && node->symx > 0 &&
#else
    if (is_conditionally_evaluated(node) != 0) {
        do {
            node = cse_drop_class_head(node);
            if (node->refcnt < 2) {
                return;
            }
        } while (is_conditionally_evaluated(node) != 0);
    }
    op = node->op;
    if ((op == IL_ID && node->symx > 0 &&
#endif
         (g_symtab[node->symx].attr & SYM_GBR_MASK) == 0 &&
         g_symtab[node->symx].sclass >= SYM_GLOBAL &&
         g_symtab[node->symx].sclass <= SYM_BLOCK_STATIC) ||
        (g_op_class[(int)op] == OP_MEMORY &&
         (ty = (unsigned char)(node->type & TY_ALIGNED_KIND_MASK)) !=
             TY_ARRAY &&
         ty != TY_ARRAY_ALIGN4)) {
        if (op == IL_ID) {
            cse_record_variable(node, node->cse_block);
        } else {
            cse_record_memory_ref(node, node->cse_block);
        }
    } else if (g_op_class[(int)op] == OP_ORDERED ||
               g_op_class[(int)op] == OP_COMMUTATIVE ||
               g_op_class[(int)op] == OP_MEMORY) {
        cse_hash_arith_expr(node, node->cse_block);
    }
}

// VC4.1 builds R32's 120-byte original only with the cursor copied from the
// parameter. Walking the parameter itself it makes the other releases' 117
// bytes.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
int SHC_CDECL stmts_modify_expr(node_list *head, il_node *expr,
#else
int SHC_CDECL stmts_modify_expr(node_list *stmts, il_node *expr,
#endif
                                int memory_kind, int mode)
{
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    node_list *stmts;
#endif
    il_node *st;

#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    stmts = head;
#endif
    for (; stmts != 0; stmts = stmts->next) {
        if (stmts->node == expr) {
            break;
        }
        if (mode == CSE_SCAN_TO_USE &&
            tree_has_conditional_op(stmts->node) == 0 &&
            tree_contains_node(stmts->node, expr) != 0) {
            break;
        }
        st = stmts->node;
        // A temporary's assignment precedes a branch's test in a CSE_COMMA.
        // Check just the test after it.
        if ((st->flag2 & CSE_COMMA) != 0) {
            st = st->child->next;
        }
        if (stmt_modifies_operands(st, expr, memory_kind) != 0) {
            return 1;
        }
    }
    return 0;
}

bblock *SHC_CDECL find_common_dominator(bblock *a, bblock *b)
{
    unsigned int common[DOMINATOR_WORDS];
    int i;
    int match;
    bblock *blk;

    for (i = 0; i < DOMINATOR_WORDS; i++) {
        common[i] = a->domlst[i] & b->domlst[i];
    }
    for (blk = g_f_chain->f_next; blk != 0; blk = blk->f_next) {
        match = 1;
        for (i = 0; i < DOMINATOR_WORDS; i++) {
            if (common[i] != blk->domlst[i]) {
                match = 0;
                break;
            }
        }
        if (match != 0) {
            return blk;
        }
    }
    return blk;
}

il_node *SHC_CDECL cse_check_common_expression(il_node *node, node_list *stmt,
                                               bblock *blk)
{
    int i;
    node_list *entry;
    il_node *cand;
    il_node *cur;
    il_node *next_nd;

    for (i = 0; i < EXPR_HASH_BUCKETS; i++) {
        for (entry = g_expr_hash[i]; entry != 0; entry = entry->next) {
            cand = entry->node;
            if (node == cand) {
                if (cse_single_definition_status(cand) == 1) {
                    cand = cse_replace_with_temporary(cand, stmt, blk);
                } else {
                    cur = cand;
                    while (cur->cse_next != 0) {
                        next_nd = cur->cse_next;
                        cur->cse_next = 0;
                        cur = next_nd;
                    }
                }
                return cand;
            }
        }
    }
    return node;
}

int SHC_CDECL stmt_modifies_operands(il_node *stmt, il_node *expr,
                                     int memory_kind)
{
    il_node *child;

    if (memory_kind != 0 && stmt_clobbers_memory(stmt, memory_kind) != 0) {
        return 1;
    }
    if (expr->op == IL_ID) {
        if ((g_op_class[(int)stmt->op] & OP_DEFINES_LEAF) != 0 &&
            stmt->child->symx == expr->symx &&
            (stmt->child->flag2 & CSE_TEMP) == 0) {
            return 1;
        }
        for (child = stmt->child; child != 0; child = child->next) {
            if (stmt_modifies_operands(child, expr, memory_kind) != 0) {
                return 1;
            }
        }
    } else {
        if (expr->child != 0 &&
            stmt_modifies_operands(stmt, expr->child, memory_kind) != 0) {
            return 1;
        }
        if (expr->child != 0 && expr->child->next != 0 &&
            stmt_modifies_operands(stmt, expr->child->next, memory_kind) != 0) {
            return 1;
        }
    }
    return 0;
}

int SHC_CDECL cse_paths_kill_expr(bblock *dom, bblock *cur, il_node *expr,
                                  int memory_kind)
{
    char in_loop;
    block_list *pred;
    short dom_num;
    int res;

    in_loop = 0;
    if ((cur->flag & CSE_PATH_VISITED) == 0) {
        if (cur->lptbl != 0 && dom->number <= cur->lptbl->start->number) {
            in_loop = 1;
        }
        if (stmts_modify_expr(cur->ilnode, expr, memory_kind,
                              in_loop != 0 ? CSE_SCAN_PAST_USE
                                           : CSE_SCAN_TO_USE) != 0) {
            cur->flag |= CSE_EXPR_KILLED;
            return 1;
        }
        cur->flag |= CSE_PATH_VISITED;
        dom_num = dom->number;
        for (pred = cur->prelst; pred != 0; pred = pred->next) {
            if (dom_num != pred->block->number) {
                if (cse_paths_kill_expr(dom, pred->block, expr, memory_kind) !=
                    0) {
                    return 1;
                }
            }
        }
        return 0;
    } else if ((cur->flag & CSE_EXPR_KILLED) != 0) {
        return 1;
    } else {
        res = stmts_modify_expr(cur->ilnode, expr, memory_kind,
                                CSE_SCAN_PAST_USE);
        if (res != 0) {
            cur->flag |= CSE_EXPR_KILLED;
        }
        return res;
    }
}

il_node *SHC_CDECL cse_append_temp_assign(bblock *blk, il_node *expr, int type)
{
    il_node *stmt;
    il_node *assignment;
    il_node *rhs;
    il_node *temp;
    il_node *comma;
    il_node *zero;
    il_node *prefix;
    node_list *tail;

    rhs = copy_tree(COPY_SUBTREE, expr);
    assignment = new_node(IL_ASSIGN, type);
    assignment->filn = 0;
    assignment->line = 0;
    assignment->listno = 0;
    temp = new_temp_id(type);
    temp->flag2 |= CSE_TEMP;
    insert_parent(rhs, assignment);
    insert_before(rhs, temp);
    assignment->child->next->cse_head = assignment->child->next;
    assignment->child->next->cse_next = expr;
    if (blk->ilnode == 0) {
        stmt = blk->suclst->block->lptbl->node;
        if (stmt->parent->op != IL_BLOCK) {
            wrap_in_block_pair(stmt);
        }
        insert_before(stmt, assignment);
        append_list_item(&blk->ilnode, assignment);
        return assignment;
    }
    tail = blk->ilnode;
    while (tail->next != 0) {
        tail = tail->next;
    }
    stmt = tail->node;
    if (is_not_control_condition(stmt) == 0) {
        comma = new_node(IL_COMMA, (char)stmt->type);
        comma->flag2 |= CSE_COMMA;
        if (expr == stmt) {
            assignment->child->next->cse_next = expr;
        }
        if (stmt->op == IL_COMMA && (stmt->flag2 & CSE_COMMA) != 0) {
            prefix = stmt->child;
            insert_parent(prefix, comma);
            insert_after(prefix, assignment);
            return assignment;
        }
        if (stmt->op == IL_NULL) {
            stmt->op = IL_NOT;
            stmt->type = TY_INT;
            comma->type = TY_INT;
            zero = new_const_node(TY_INT, 0);
            insert_operands(stmt, zero, 1);
        }
        insert_parent(stmt, comma);
        insert_before(stmt, assignment);
        tail->node = comma;
        return assignment;
    }
    assignment->next = stmt->next;
    stmt->next = assignment;
    assignment->parent = stmt->parent;
    append_list_item(&blk->ilnode, assignment);
    return assignment;
}

void SHC_CDECL cse_free_tables(void)
{
    int i;
    node_list *nl;
    node_list *next_nl;
    node_cell *nc;
    node_cell *freed_nc;

    for (i = 0; i < EXPR_HASH_BUCKETS; i++) {
        nl = g_expr_hash[i];
        while (nl != 0) {
            next_nl = nl;
            nl = nl->next;
            pool_free(next_nl, sizeof(*next_nl));
        }
        g_expr_hash[i] = 0;
    }
    for (i = 0; i < CONST_HASH_BUCKETS; i++) {
        nc = g_const_hash[i];
        while (nc != 0) {
            freed_nc = nc;
            nc = nc->next;
            pool_free(freed_nc, sizeof(*freed_nc));
        }
        g_const_hash[i] = 0;
    }
    while (g_cse_variables != 0) {
        g_leaf_table[g_cse_variables->node->nleaf].lastnd = 0;
        next_nl = g_cse_variables->next;
        pool_free(g_cse_variables, sizeof(*g_cse_variables));
        g_cse_variables = next_nl;
    }
    while (g_memory_refs != 0) {
        next_nl = g_memory_refs->next;
        pool_free(g_memory_refs, sizeof(*g_memory_refs));
        g_memory_refs = next_nl;
    }
}

void SHC_CDECL cse_out_of_memory(void)
{
    cse_free_tables();
    abort_function_optimization();
}
