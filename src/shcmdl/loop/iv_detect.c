// Strength reduction of g_cur_loop's induction variables: the search for the
// basic ones and their derived uses, and the edits that reduce them in the
// live tree.
#include "shcmdl_driver.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

// insert_induction_increment sets these il_node.flag bits on the increment it
// builds and on the comma that holds it. What the original means by them
// there is unknown.
#define IL_IV_UPDATE_FLAGS                                                     \
    (IL_PARAM_SELF_ASSIGN | IL_VALUE_USED | IL_HAS_VOLATILE | IL_LAST_LOCAL_USE)

#define IV_UPDATE_UNMARKED(n)                                                  \
    (((n)->flag & IL_REDEFINITION) == 0 && ((n)->flag & IL_IV_MARKED) == 0)

void SHC_CDECL optimize_loop_induction(loop_rec *loop)
{
    bblock *test_block;
    il_node *bound;
    il_node *operand;
    bblock *block;
    node_list *stmt;

    if (loop->child != 0) {
        optimize_loop_induction(loop->child);
    }
    if (loop->next != 0) {
        optimize_loop_induction(loop->next);
    }
    g_cur_loop = loop;
    g_iv_count = 1;
    g_iv_update_stmt = 0;
    g_iv_reduced_count = 0;
    g_iv_tested_count = 0;
    g_iv_copy_list = 0;
    if ((loop->flag & LOOP_TEST_AT_ENTRY) != 0) {
        test_block = loop->start;
    } else {
        test_block = loop->exit;
    }
    g_loop_test = test_block->ilnode->node;
    if (g_loop_test->op != IL_LT && g_loop_test->op != IL_GT &&
        g_loop_test->op != IL_LE && g_loop_test->op != IL_GE &&
        g_loop_test->op != IL_NE) {
        return;
    }
    bound = g_loop_test->child->next;
    operand = (bound->op == IL_CAST) ? bound->child : bound;
    if (bound->invno == 0) {
        if (operand->op != IL_ID || operand->symx <= 0 ||
            g_symtab[operand->symx].sclass > SYM_BLOCK_STATIC) {
            return;
        }
    }
    // A block reached once the table is full sets LOOP_IV_SCAN_LIMIT, which
    // skips the loop's strength reduction. A table that fills in the loop's
    // last block leaves the flag clear.
    for (block = loop->start; block != g_cur_loop->exit->bn_next;
         block = block->bn_next) {
        if (g_iv_count < IV_TABLE_SIZE) {
            find_basic_induction_vars(block);
        } else {
            g_cur_loop->flag |= LOOP_IV_SCAN_LIMIT;
        }
    }
    // VC6 builds the originals of R04 to R13 only with the flag cast to an
    // int. Without the cast, each has 396 bytes, not 392.
    if (((int)g_cur_loop->flag & LOOP_IV_SCAN_LIMIT) == 0) {
        for (block = g_cur_loop->start; block != g_cur_loop->exit->bn_next;
             block = block->bn_next) {
            g_iv_cur_block = block;
            find_derived_induction_vars(block->ilnode);
        }
        strength_reduce_induction_vars();
    }
    for (block = g_cur_loop->start; block != g_cur_loop->exit->bn_next;
         block = block->bn_next) {
        for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
            clear_induction_numbers(stmt->node);
            clear_induction_marks(stmt->node);
        }
    }
    free_induction_tables();
}

void SHC_CDECL mark_induction_variable(il_node *def_node)
{
    int all_inside;
    node_list *link;
    loop_rec *lp;
    il_node *ref;

    all_inside = 1;
    for (link = def_node->duptr->links; link != 0; link = link->next) {
        lp = link->node->duptr->block->lptbl;
        if (lp == 0 || lp->lpnumber > g_cur_loop->lpnumber) {
            all_inside = 0;
            break;
        }
        if (lp->lpnumber < g_cur_loop->lpnumber &&
            loop_tree_contains(g_cur_loop->child, lp->lpnumber) == 0) {
            all_inside = 0;
            break;
        }
    }
    if (all_inside != 0) {
        for (ref = def_node->refchn; ref != 0; ref = ref->refchn) {
            ref->ivno = (short)g_iv_count;
        }
        for (link = def_node->duptr->links; link != 0; link = link->next) {
            for (ref = link->node; ref != 0; ref = ref->refchn) {
                ref->ivno = (short)g_iv_count;
            }
        }
        g_iv_count++;
    }
}

void SHC_CDECL find_basic_induction_vars(bblock *block)
{
    il_node *id_node;
    il_node *rhs SHCMDL_NATIVE_INIT(0);
    node_list *stmt;
    il_node *node;
    il_node *tmp;
    il_node *inner;
    int step;

    for (stmt = block->ilnode; stmt != 0 && g_iv_count < IV_TABLE_SIZE;
         stmt = stmt->next) {
        node = stmt->node;
        if (node->child != 0 && node->child->next != 0) {
            rhs = node->child->next;
        }
        id_node = 0;
        if ((node->type & TY_BASE_MASK) == TY_FLOAT ||
            (node->type & TY_BASE_MASK) == TY_DOUBLE) {
            continue;
        }
        switch (node->op) {
        case IL_ASSIGN:
            // id_node takes the first IL_ID operand of the sum or difference.
            // So i = j + i is rejected when j is also an identifier.
            if (rhs->op == IL_ADD || rhs->op == IL_SUB) {
                if (rhs->child->op == IL_ID) {
                    id_node = rhs->child;
                } else if (rhs->child->next->op == IL_ID) {
                    id_node = rhs->child->next;
                }
            }
            if (node->cmnexp != 0 && node->cmnexp->duptr != 0 && id_node != 0 &&
                node->child->nleaf == id_node->nleaf &&
                IV_UPDATE_UNMARKED(node) &&
                is_sole_def_in_loop(id_node->cmnexp->duptr, node) != 0) {
                if (rhs->op == IL_ADD &&
                    (rhs->child->invno != 0 || rhs->child->next->invno != 0)) {
                    g_iv_table[g_iv_count].step_node = copy_tree(
                        COPY_SUBTREE,
                        rhs->child->invno != 0 ? rhs->child : rhs->child->next);
                } else if (rhs->op == IL_SUB && rhs->child->next->invno != 0) {
                    tmp = copy_tree(COPY_SUBTREE, rhs->child->next);
                    g_iv_table[g_iv_count].step_node =
                        make_node(IL_MINUS, (signed char)tmp->type, tmp, 0, 0);
                }
                // With no invariant operand, step_node keeps what the slot
                // held: the step of a candidate that mark_induction_variable
                // didn't commit, or null, which check_induction_entry
                // refuses.
                inner = g_iv_table[g_iv_count].step_node;
                if (inner != 0) {
                    if (inner->op == IL_MINUS) {
                        inner = inner->child;
                    }
                    if ((inner->type & TY_BASE_MASK) == TY_CHAR &&
                        (inner->type & TY_UNSIGNED) != 0) {
                        g_iv_table[g_iv_count].step_node->type = TY_CHAR;
                        inner->type = TY_CHAR;
                    }
                    if ((inner->type & TY_BASE_MASK) == TY_SHORT &&
                        (inner->type & TY_UNSIGNED) != 0) {
                        g_iv_table[g_iv_count].step_node->type = TY_SHORT;
                        inner->type = TY_SHORT;
                    }
                }
                // The originals mark node through the table's copy, here
                // and in the two cases below. Through node->flag, VC4.1 has
                // 1008 bytes, not 1024. VC6 has 1104, not 1112.
                g_iv_table[g_iv_count].update_stmt = node;
                g_iv_table[g_iv_count].block = block;
                g_iv_table[g_iv_count].update_stmt->flag |= IL_IV_MARKED;
                mark_induction_variable(node);
                clear_induction_marks(node);
                clear_induction_marks(g_loop_test);
            }
            break;

        case IL_PRI:
        case IL_PRD:
            if (node->cmnexp != 0 && node->cmnexp->duptr != 0 &&
                IV_UPDATE_UNMARKED(node) &&
                is_sole_def_in_loop(node->child->cmnexp->duptr, node) != 0) {
                g_iv_table[g_iv_count].update_stmt = node;
                g_iv_table[g_iv_count].block = block;
                g_iv_table[g_iv_count].update_stmt->flag |= IL_IV_MARKED;
                if ((node->type & TY_BASE_MASK) == TY_POINTER) {
                    step = node->val;
                } else {
                    step = 1;
                }
                if (node->op == IL_PRI) {
                    g_iv_table[g_iv_count].step_node =
                        new_const_node(TY_ULONG, step);
                } else {
                    tmp = new_const_node(TY_ULONG, step);
                    g_iv_table[g_iv_count].step_node =
                        make_node(IL_MINUS, (signed char)tmp->type, tmp, 0, 0);
                }
                mark_induction_variable(node);
                clear_induction_marks(node);
                clear_induction_marks(g_loop_test);
            }
            break;

        case IL_A_ADD:
        case IL_A_SUB:
            if (node->cmnexp != 0 && node->cmnexp->duptr != 0 &&
                rhs->invno != 0 && IV_UPDATE_UNMARKED(node) &&
                is_sole_def_in_loop(node->child->cmnexp->duptr, node) != 0) {
                g_iv_table[g_iv_count].update_stmt = node;
                g_iv_table[g_iv_count].block = block;
                g_iv_table[g_iv_count].update_stmt->flag |= IL_IV_MARKED;
                if (node->op == IL_A_ADD) {
                    g_iv_table[g_iv_count].step_node =
                        copy_tree(COPY_SUBTREE, rhs);
                } else {
                    tmp = copy_tree(COPY_SUBTREE, rhs);
                    // VC6 builds the originals of R04 and later only with the
                    // negation made in tmp first: from the one assignment,
                    // find_basic_induction_vars has 1088 bytes for 1112.
                    // VC4.1 builds its originals from either.
                    tmp =
                        make_node(IL_MINUS, (signed char)tmp->type, tmp, 0, 0);
                    g_iv_table[g_iv_count].step_node = tmp;
                }
                // Retype unsigned char and unsigned short steps (and any outer
                // negation) to signed char or short.
                inner = g_iv_table[g_iv_count].step_node;
                if (inner->op == IL_MINUS) {
                    inner = inner->child;
                }
                if ((inner->type & TY_BASE_MASK) == TY_CHAR &&
                    (inner->type & TY_UNSIGNED) != 0) {
                    g_iv_table[g_iv_count].step_node->type = TY_CHAR;
                    inner->type = TY_CHAR;
                }
                if ((inner->type & TY_BASE_MASK) == TY_SHORT &&
                    (inner->type & TY_UNSIGNED) != 0) {
                    g_iv_table[g_iv_count].step_node->type = TY_SHORT;
                    inner->type = TY_SHORT;
                }
                mark_induction_variable(node);
                clear_induction_marks(node);
                clear_induction_marks(g_loop_test);
            }
            break;
        }
    }
}

int SHC_CDECL is_sole_def_in_loop(dutbl *use, il_node *update)
{
    node_list *link;
    il_node *def;
    loop_rec *owner;
    int sole;
    int number;

    sole = 1;
    for (link = use->links; link != 0; link = link->next) {
        def = link->node;
        owner = def->duptr->block->lptbl;
        if (owner != 0) {
            number = owner->lpnumber;
            if ((int)g_cur_loop->lpnumber > number) {
                sole = 0;
                break;
            }
            if ((int)g_cur_loop->lpnumber == number && update != def) {
                sole = 0;
                break;
            }
        }
    }
    return sole;
}

void SHC_CDECL find_derived_induction_vars(node_list *statements)
{
    node_list *cell;
    il_node *copy;
    node_list *stmt;

    for (stmt = statements; stmt != 0; stmt = stmt->next) {
        g_iv_negated_count = 0;
        copy = copy_tree_unlinked(COPY_SUBTREE, stmt->node);
        cell = (node_list *)pool_alloc(sizeof(*cell));
        if (cell == 0) {
            free_induction_tables();
            abort_function_optimization();
        }
        cell->node = copy;
        cell->next = g_iv_copy_list;
        g_iv_copy_list = cell;
        scan_derived_induction_expr(stmt->node, copy);
    }
}

int SHC_CDECL loop_tree_contains(loop_rec *first, int lpnum)
{
    loop_rec *loop;
    int found = 0;

    for (loop = first; loop != 0 && !found; loop = loop->child) {
        if (loop->lpnumber != lpnum) {
            found = loop_tree_contains(loop->next, lpnum);
        } else {
            found = 1;
        }
    }
    return found;
}

void SHC_CDECL link_derived_induction(il_node *expr, il_node *child,
                                      il_node *copy_expr, il_node *copy_child)
{
    expr->ivno = child->ivno;
    g_iv_table[expr->ivno].uses->expr = expr;
    copy_expr->ivno = copy_child->ivno;
    g_iv_table[expr->ivno].uses->copy_expr = copy_expr;
}

void SHC_CDECL add_induction_factor(il_node *iv_node, il_node *factor)
{
    iv_use *use;
    node_list *cell;

    use = g_iv_table[iv_node->ivno].uses;
    cell = (node_list *)pool_alloc(sizeof(node_list));
    if (cell == 0) {
        free_induction_tables();
        abort_function_optimization();
    }
    cell->node = copy_tree(COPY_SUBTREE, factor);
    cell->next = use->factors;
    use->factors = cell;
}

void SHC_CDECL strength_reduce_induction_vars(void)
{
    int i;

    for (i = 1; i < IV_TABLE_SIZE; i++) {
#if SHC_RELEASE >= 5103
        g_test_replace_ok = 1;
#elif defined(SHC_SATURN) || defined(SHC_SF3)
        if (SHCMDL_SPECIAL_CHANGE_ENABLED(g_cmn_info) ||
            shcmdl_iv_test_replace() != 0) {
            g_test_replace_ok = 1;
        }
#else
        // Through R01, while special_change is off, g_test_replace_ok keeps
        // its value from the loop before.
        if (SHCMDL_SPECIAL_CHANGE_ENABLED(g_cmn_info)) {
            g_test_replace_ok = 1;
        }
#endif
        if (check_induction_entry(&g_iv_table[i])) {
            reduce_induction_variable(&g_iv_table[i]);
            g_tree_changed = 1;
        }
    }
}

int SHC_CDECL check_induction_entry(iv_entry *entry)
{
    iv_use *u;
    int ok;

    ok = 0;
    if (entry->uses != 0 && entry->step_node != 0) {
        ok = 1;
        for (u = entry->uses; u != 0; u = u->next) {
            if (u->base_node == u->expr) {
                ok = 0;
                break;
            }
        }
        if (ok) {
            ok = check_loop_test_replacement(entry);
        }
    }
    return ok;
}

char SHC_CDECL is_conditionally_evaluated(il_node *node)
{
    char conditional;
    char parent_op;

    conditional = 0;
    while (node->parent->op >= IL_CAST) {
        parent_op = node->parent->op;
        if (parent_op == IL_COND || parent_op == IL_AND || parent_op == IL_OR) {
            if (operand_index(node) != 1) {
                conditional = 1;
            }
            break;
        }
        node = node->parent;
    }
    return conditional;
}

void SHC_CDECL set_loop_step(il_node *step_expr)
{
    il_node *wrapper;

    if (step_expr != 0) {
        wrapper = new_node(IL_CONST, TY_INT);
        wrapper->child = copy_tree(COPY_SUBTREE, step_expr);
        wrapper->child->parent = wrapper;
        if (fold_and_check_overflow(wrapper->child) == FOLD_OK) {
            // The original copies val a byte at a time. From a plain
            // assignment VC4.1 builds 113 bytes for 162 and VC6 128 for 163,
            // in every release.
            ((char *)&g_cur_loop->lstep)[0] = ((char *)&wrapper->child->val)[0];
            ((char *)&g_cur_loop->lstep)[1] = ((char *)&wrapper->child->val)[1];
            ((char *)&g_cur_loop->lstep)[2] = ((char *)&wrapper->child->val)[2];
            ((char *)&g_cur_loop->lstep)[3] = ((char *)&wrapper->child->val)[3];
        } else {
            g_cur_loop->lstep = 0;
        }
        free_tree(wrapper);
    } else {
        g_cur_loop->lstep = -1;
    }
}

void SHC_CDECL strip_negations(il_node *node)
{
    il_node *cur;
    il_node *next;
    il_node *child;
    int pos;

    for (cur = node->child; cur != 0; cur = next) {
        next = cur->next;
        strip_negations(cur);
    }
    if (node->op == IL_MINUS) {
        child = node->child;
        pos = operand_index(node);
        child->parent = 0;
        node->child = 0;
        insert_operands(node->parent, child, pos);
        delete_operand(node->parent, operand_index(node));
    }
}

void SHC_CDECL insert_induction_increment(il_node *init_assign, il_node *incr,
                                          iv_entry *entry)
{
    il_node *step_assign;
    il_node *temp;
    il_node *sum;
    node_list *stmt;
    il_node *comma;

    step_assign = copy_tree(COPY_SUBTREE, init_assign);
    step_assign->flag |= IL_IV_UPDATE_FLAGS;
    temp = copy_tree(COPY_NODE, step_assign->child);
    free_tree(step_assign->child->next);
    sum = make_node(IL_ADD, (char)temp->type, temp,
                    make_node(IL_CAST, (char)temp->type, incr, 0, 0), 0);
    sum->parent = step_assign;
    step_assign->child->next = sum;
    for (stmt = entry->block->ilnode; stmt != 0; stmt = stmt->next) {
        if (stmt->node == g_iv_update_stmt) {
            comma = copy_tree(COPY_NODE, g_iv_update_stmt);
            comma->op = IL_COMMA;
            replace_node(g_iv_update_stmt, comma);
            comma->child = g_iv_update_stmt;
            g_iv_update_stmt->parent = comma;
            g_iv_update_stmt->next = step_assign;
            step_assign->parent = comma;
            stmt->node = comma;
            step_assign = comma;
            break;
        }
    }
    g_iv_update_stmt = step_assign;
    g_iv_update_stmt->flag |= IL_IV_UPDATE_FLAGS;
}

void SHC_CDECL replace_loop_test(il_node *init_assign, iv_use *use)
{
    il_node *temp;
    il_node *new_bound;
    il_node *initial_value;

    temp = copy_tree(COPY_SUBTREE, init_assign->child);
    unlink_def_use_links(g_loop_test->child);
    replace_and_free_node(g_loop_test->child, temp);
    new_bound = init_assign->child->next;
    initial_value = copy_tree_unlinked(COPY_SUBTREE, new_bound);
    replace_node(new_bound, initial_value);
    move_def_use_links(use->base_node, initial_value);
    replace_and_free_node(use->base_node, g_loop_test->child->next);
    g_loop_test->child->next = new_bound;
    new_bound->parent = g_loop_test;
    // The original stores new_bound twice. Without the second store VC4.1
    // has 166 bytes, not 178, and VC6 160, not 163.
    g_loop_test->child->next = new_bound;
    g_cur_loop->flag |= LOOP_IV_TEST_REPLACED;
}

void SHC_CDECL record_induction_use(il_node *node, il_node *copy)
{
    iv_use *use;

    if (node->ivno != 0) {
        use = (iv_use *)pool_alloc(sizeof(iv_use));
        if (use == 0) {
            free_induction_tables();
            abort_function_optimization();
        }
        use->next = g_iv_table[node->ivno].uses;
        use->base_node = node;
        use->expr = node;
        use->copy_base = copy;
        use->copy_expr = copy;
        g_iv_table[node->ivno].uses = use;
    }
}

void SHC_CDECL clear_induction_marks(il_node *node)
{
    il_node *cur;

    for (cur = node->child; cur != 0; cur = cur->next) {
        clear_induction_marks(cur);
    }
    node->ivno = 0;
    node->invno = 0;
}

void SHC_CDECL reoptimize_loop_expressions(loop_rec *loop)
{
    bblock *blk;

    if (loop->child != 0) {
        reoptimize_loop_expressions(loop->child);
    }
    if (loop->next != 0) {
        reoptimize_loop_expressions(loop->next);
    }
    for (blk = loop->start; blk != loop->exit->bn_next; blk = blk->bn_next) {
        if (blk->f_next != 0) {
            opt_exp_block(blk);
        }
    }
}

void SHC_CDECL clear_induction_numbers(il_node *node)
{
    il_node *cur;
    node_list *nl;

    for (cur = node->child; cur != 0; cur = cur->next) {
        clear_induction_numbers(cur);
    }
    if (node->duptr != 0) {
        for (nl = node->duptr->links; nl != 0; nl = nl->next) {
            nl->node->ivno = 0;
        }
    }
    node->ivno = 0;
}

il_node *SHC_CDECL expression_root(il_node *node)
{
    il_node *p;

    for (p = node->parent; p->op >= IL_CAST; p = p->parent) {
        node = p;
    }
    return node;
}
