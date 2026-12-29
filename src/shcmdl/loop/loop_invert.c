// The passes that change a loop's shape: the countdown to zero, the inversion
// into a do loop under an if, and the lowering to a do loop.
#include "shcmdl_loop.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

// The order in which rewrite_loop_count_down subtracts the test's bound and
// the counter's start. A rising test, < or <=, takes LIMIT_MINUS_START. A
// falling test, > or >=, takes START_MINUS_LIMIT if it is unsigned. A signed
// falling test takes LIMIT_MINUS_START, which gives it a negative span. A
// start already at or past the bound takes NO_SPAN, which leaves the loop as
// it is. An != test takes LIMIT_MINUS_START, or START_MINUS_LIMIT when it is
// unsigned and the step is -1.
#define NO_SPAN 0
#define LIMIT_MINUS_START 1
#define START_MINUS_LIMIT 2

// a - b, wrapped to 32 bits rather than overflowing. An unsigned loop from
// 0x7ffffffe to 0x80000002 has endpoints of opposite sign as ints.
#define WORD_DIFFERENCE(a, b) ((int)((unsigned int)(a) - (unsigned int)(b)))

// |x|, with INT_MIN left as it is. VC4.1 builds the originals' magnitude
// only from abs(): from the two subtractions that VC6's take,
// rewrite_loop_count_down has 634 or 639 bytes for 650. The native arm gets
// the same bits without negating INT_MIN, which C leaves undefined.
#if SHC_VC4
#define COUNT_MAGNITUDE(x) abs(x)
#else
#define COUNT_MAGNITUDE(x) ((x) < 0 ? (int)(0U - (unsigned int)(x)) : (x))
#endif

void SHC_CDECL convert_for_loops_to_do(loop_rec *loop)
{
    il_node *stmt;

    if (loop == 0 || g_has_goto != 0) {
        return;
    }
    if (loop->next != 0) {
        convert_for_loops_to_do(loop->next);
    }
    if (loop->child != 0) {
        convert_for_loops_to_do(loop->child);
    }
    if ((loop->repet != 0 || (loop->flag & LOOP_NE_STEP_REMAINDER) != 0) &&
        (loop->flag & LOOP_INIT_BEFORE_PARENT) == 0) {
        stmt = loop->node;
        if (stmt->op == IL_FOR) {
            delete_operand(stmt, IL_FOR_STEP);
            delete_operand(stmt, IL_FOR_INIT);
        }
        stmt->op = IL_DO;
        loop->flag |= LOOP_DO_CONVERSION;
    }
}

void SHC_CDECL invert_loops_to_guarded_do(loop_rec *loop)
{
    il_node *stmt;
    il_node *cond;
    il_node *lhs;
    il_node *rhs;

    if (loop == 0) {
        return;
    }
    if (loop->next != 0) {
        invert_loops_to_guarded_do(loop->next);
    }
    if (loop->child != 0) {
        invert_loops_to_guarded_do(loop->child);
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (!shcmdl_loop_speed(g_cmn_info->speed != 0, 1)) {
            return;
        }
#else
        if (g_cmn_info->speed == 0) {
            return;
        }
#endif
    }
    if ((loop->repet != 0 || (loop->flag & LOOP_NE_STEP_REMAINDER) != 0) &&
        (loop->flag & LOOP_INIT_BEFORE_PARENT) == 0) {
        return;
    }
    stmt = loop->node;
#if SHC_RELEASE >= 5111
    // From R11 on, a for loop with a step is passed on unless it has a
    // continue. Before, no for loop with a step is.
    if (stmt->op == IL_FOR && (loop->flag & LOOP_HAS_CONTINUE) != 0) {
#else
    if (stmt->op == IL_FOR && stmt->child->next->next->op != IL_NULL) {
#endif
        return;
    }
    if (stmt->op == IL_DO) {
        return;
    }
    if (stmt->op == IL_FOR) {
        cond = stmt->child->next->next->next;
    } else if (stmt->op == IL_WHILE) {
        cond = stmt->child->next;
    } else {
        cond = stmt;
    }
    if (cond->op >= IL_EQ && cond->op <= IL_GE) {
        if (cond->child->op == IL_CAST) {
            lhs = cond->child->child;
        } else {
            lhs = cond->child;
        }
        // VC6 builds the originals of R04 and later only with the cast
        // tested through cond: from rhs, the function has 464 bytes for 484.
        // VC4.1 builds its originals only from rhs: through cond, 14 of 493
        // bytes differ.
#if SHC_VC6
        if (cond->child->next->op == IL_CAST) {
            rhs = cond->child->next->child;
        } else {
            rhs = cond->child->next;
        }
#else
        rhs = cond->child->next;
        if (rhs->op == IL_CAST) {
            rhs = rhs->child;
        }
#endif
        if ((lhs->type & TY_BASE_MASK) != TY_DOUBLE &&
            (rhs->type & TY_BASE_MASK) != TY_DOUBLE) {
            if ((lhs->op == IL_ID && lhs->symx > 0 &&
                 g_symtab[lhs->symx].sclass >= SYM_AUTO &&
                 g_symtab[lhs->symx].sclass <= SYM_REG_PARAM &&
                 (g_leaf_table[lhs->nleaf].flag &
                  (LF_CNDASS | LF_IMPVOL | LF_EXPVOL)) == 0) ||
                (lhs->op == IL_ID && lhs->symx < 0) || lhs->op == IL_CONST) {
                if ((rhs->op == IL_ID && rhs->symx > 0 &&
                     g_symtab[rhs->symx].sclass >= SYM_AUTO &&
                     g_symtab[rhs->symx].sclass <= SYM_REG_PARAM &&
                     (g_leaf_table[rhs->nleaf].flag &
                      (LF_CNDASS | LF_IMPVOL | LF_EXPVOL)) == 0) ||
                    (rhs->op == IL_ID && rhs->symx < 0) ||
                    rhs->op == IL_CONST) {
                    invert_loop_to_guarded_do(loop);
                    return;
                }
#if defined(SHC_SATURN) || defined(SHC_SF3)
                if (shcmdl_loop_speed(g_cmn_info->speed != 0, 8)) {
                    invert_loop_to_guarded_do(loop);
                }
                return;
            }
            if (shcmdl_loop_speed(g_cmn_info->speed != 0, 16)) {
                invert_loop_to_guarded_do(loop);
            }
            return;
        }
        if (shcmdl_loop_speed(g_cmn_info->speed != 0, 4)) {
            invert_loop_to_guarded_do(loop);
        }
        return;
    }
    if (shcmdl_loop_speed(g_cmn_info->speed != 0, 2)) {
        invert_loop_to_guarded_do(loop);
    }
#else
                if (g_cmn_info->speed != 0) {
                    invert_loop_to_guarded_do(loop);
                }
                return;
            }
            if (g_cmn_info->speed != 0) {
                invert_loop_to_guarded_do(loop);
            }
            return;
        }
        if (g_cmn_info->speed != 0) {
            invert_loop_to_guarded_do(loop);
        }
        return;
    }
    if (g_cmn_info->speed != 0) {
        invert_loop_to_guarded_do(loop);
    }
#endif
}

char SHC_CDECL condition_defs_prevent_inversion(loop_rec *loop, il_node *node)
{
    char result;
    // VC6 builds the originals of R04 and later only with the result
    // gathered in out: from result alone, the function has 192 bytes for
    // 203. VC4.1 builds its originals only from result alone: with out, 22
    // of 201 bytes differ, and out moves block_has_no_other_var_ref's ties
    // in R26.
#if SHC_VC6
    char out;
#endif
    char missing;
    int def_count;
    il_node *cur;
    node_list *nl;
    int bit_idx;

    missing = 0;
    def_count = 0;
    result = 0;
    for (cur = node->child; cur != 0; cur = cur->next) {
        result += condition_defs_prevent_inversion(loop, cur);
    }
    if (node->cmnexp != 0 && node->cmnexp->duptr != 0) {
        for (nl = node->cmnexp->duptr->links; nl != 0; nl = nl->next) {
            if (nl->node->duptr->block->number < loop->start->number) {
                def_count++;
                bit_idx = nl->node->duptr->block->number - 1;
                if ((loop->start->domlst[bit_idx / 32] &
                     (1U << (bit_idx % 32))) == 0) {
#if SHC_VC6
                    // VC6 builds the originals of R04 and later only with this
                    // store through a volatile pointer: from the plain store,
                    // the function has 210 bytes for 203.
                    *(volatile char *)&result = 1;
#else
                    result = 1;
#endif
                }
            }
        }
    } else {
        missing = 1;
    }
#if SHC_VC6
    out = def_count < 2 ? result : 0;
    if (!missing && def_count == 0) {
        out = 1;
    }
    return out;
#else
    if (def_count >= 2) {
        result = 0;
    }
    if (missing == 0 && def_count == 0) {
        result = 1;
    }
    return result;
#endif
}

void SHC_CDECL convert_loops_to_decrement_test(loop_rec *loop)
{
    il_node *stmt;

    if (loop->child != 0) {
        convert_loops_to_decrement_test(loop->child);
    }
    if (loop->next != 0) {
        convert_loops_to_decrement_test(loop->next);
    }
    if (loop->repet != 0 && (loop->lstep == 1 || loop->lstep == -1)) {
        g_dt_loop = loop;
        stmt = loop->node;
        if (stmt->op == IL_FOR) {
            g_loop_test = stmt->child->next->next->next;
        } else {
            g_loop_test = stmt->child->next;
        }
        if (g_loop_test->op == IL_NE && loop->lstep == -1 &&
            is_const_value(g_loop_test->child->next, 0,
                           (char)g_loop_test->child->next->type) != 0) {
            return;
        }
        if (g_loop_test->op != IL_LE && g_loop_test->op != IL_GE) {
            convert_loop_to_decrement_test(g_loop_test);
        }
    }
}

char SHC_CDECL tree_has_no_other_var_ref(il_node *node, il_node *step_nd,
                                         il_node *init_nd, il_node *test_var)
{
    il_node *child;
    char ok;

    ok = 1;
    for (child = node->child; child != 0; child = child->next) {
        ok = tree_has_no_other_var_ref(child, step_nd, init_nd, test_var);
        if (ok == 0) {
            break;
        }
    }
    if (node->symx == test_var->symx && node != test_var && node != init_nd &&
        node != init_nd->child && node != step_nd && node != step_nd->child) {
        ok = 0;
    }
    return ok;
}

char SHC_CDECL block_has_no_other_var_ref(bblock *block, il_node *step_def,
                                          il_node *init_def, il_node *test_var)
{
    node_list *stmt;
    char ok;

    ok = COUNTDOWN_LOCAL;
    for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
        ok =
            tree_has_no_other_var_ref(stmt->node, step_def, init_def, test_var);
        if (ok == COUNTDOWN_REJECT) {
            break;
        }
    }
    return ok;
}

void SHC_CDECL assign_final_value_after_loop(il_node *test_copy,
                                             il_node *init_copy)
{
    block_list *successor;
    il_node *loop_node;
    il_node *final_value;

    loop_node = g_dt_loop->node;
    insert_before(loop_node->next, init_copy);
    final_value = copy_tree(COPY_SUBTREE, test_copy->child->next);
    // convert_loops_to_decrement_test passes no IL_LE or IL_GE test, so this
    // adjustment never runs.
    if (test_copy->op == IL_GE || test_copy->op == IL_LE) {
        if (g_dt_loop->lstep > 0) {
            final_value->val = (int)((unsigned int)final_value->val + 1U);
        } else {
            final_value->val = (int)((unsigned int)final_value->val - 1U);
        }
    }
    init_copy->filn = 0;
    init_copy->line = 0;
    init_copy->listno = 0;
    replace_and_free_node(init_copy->child->next, final_value);
    // The block the loop exits to is taken to be the higher-numbered of its
    // first block's two successors, which the CFG builds last.
    successor = g_dt_loop->start->suclst;
    if (successor->next != 0 &&
        successor->block->number < successor->next->block->number) {
        successor = successor->next;
    }
    push_list_item(&successor->block->ilnode, init_copy);
}

void SHC_CDECL rewrite_loop_count_down(il_node *test, il_node *step_def,
                                       il_node *init_def, int mode)
{
    int start;
    int overflow;
    il_node *counter;
    il_node *init_rhs;
    il_node *test_var;
    il_node *constant;
    il_node *limit_node;
    il_node *difference;
    il_node *test_copy;
    il_node *init_copy;
    il_node *count_init;
    int limit;
    int order;
    int span;

    counter = init_def->child;
    init_rhs = counter->next;
    order = NO_SPAN;
    start = init_rhs->val;
    test_var = test->child;
    limit = test_var->next->val;
    // VC6 builds the originals of R04 and later only from the conditional
    // expressions its arm has: from R03's ifs, the function has 640 bytes for
    // 670. VC4.1 builds its originals only from the ifs: from VC6's arm, it
    // has 657 bytes for 650.
    if (test->op == IL_LT || test->op == IL_LE) {
        if ((test_var->type & TY_UNSIGNED) != 0) {
            order = (unsigned int)start < (unsigned int)limit
                        ? LIMIT_MINUS_START
                        : NO_SPAN;
#if SHC_VC6
        } else {
            order = start < limit ? LIMIT_MINUS_START : NO_SPAN;
        }
    } else if (test->op == IL_GT || test->op == IL_GE) {
        if ((test_var->type & TY_UNSIGNED) != 0) {
            if ((unsigned int)start > (unsigned int)limit) {
                order = START_MINUS_LIMIT;
            }
        } else {
            order = start > limit ? LIMIT_MINUS_START : NO_SPAN;
#else
        } else if (start < limit) {
            order = LIMIT_MINUS_START;
        } else {
            order = NO_SPAN;
        }
    } else if (test->op == IL_GT || test->op == IL_GE) {
        if ((test_var->type & TY_UNSIGNED) != 0) {
            order = (unsigned int)limit < (unsigned int)start
                        ? START_MINUS_LIMIT
                        : NO_SPAN;
        } else if (start > limit) {
            order = LIMIT_MINUS_START;
        } else {
            order = NO_SPAN;
#endif
        }
    } else if (test->op == IL_NE) {
        if ((test_var->type & TY_UNSIGNED) != 0 && g_dt_loop->lstep == -1) {
            order = START_MINUS_LIMIT;
        } else {
            order = LIMIT_MINUS_START;
        }
    }
    if (order == NO_SPAN) {
        return;
    }
    if (order == START_MINUS_LIMIT) {
        span = WORD_DIFFERENCE(start, limit);
    } else {
        span = WORD_DIFFERENCE(limit, start);
    }
    // Neither check runs when an endpoint is 0, which makes the span the
    // other endpoint, up to sign.
    overflow = 0;
    if (start != 0 && limit != 0) {
        if ((counter->type & TY_BASE_MASK) == TY_CHAR ||
            (counter->type & TY_BASE_MASK) == TY_SHORT) {
            overflow = check_value_range((signed char)counter->type, span);
        } else {
            constant = new_const_node((signed char)init_rhs->type, start);
            limit_node =
                new_const_node((signed char)test->child->next->type, limit);
            if (order == START_MINUS_LIMIT) {
                difference =
                    make_node(IL_SUB, (signed char)init_def->child->type,
                              constant, limit_node, 0);
            } else {
                difference =
                    make_node(IL_SUB, (signed char)init_def->child->type,
                              limit_node, constant, 0);
            }
            overflow = check_arith_overflow(difference, span);
            free_tree(difference);
        }
    }
    if (overflow != 0) {
        return;
    }
    g_dt_opt_changed = 1;
    // The count takes the counter's signedness, which can differ from the
    // test's. An unsigned counter starts at span, and a signed one at the
    // magnitude of limit - start. From here counter is the count's node.
    if ((init_def->child->type & TY_UNSIGNED) != 0) {
        counter = new_const_node((signed char)init_def->child->type, span);
    } else {
#if SHC_VC6
        // This is COUNT_MAGNITUDE's value, spelled as two subtractions. VC6
        // builds the originals of R04 and later only from this spelling: from
        // COUNT_MAGNITUDE's, 5 of 670 bytes differ.
        counter = new_const_node((signed char)init_def->child->type,
                                 WORD_DIFFERENCE(limit, start) >= 0
                                     ? WORD_DIFFERENCE(limit, start)
                                     : WORD_DIFFERENCE(start, limit));
#else
        counter =
            new_const_node((signed char)init_def->child->type,
                           COUNT_MAGNITUDE(WORD_DIFFERENCE(limit, start)));
#endif
    }
    // test_copy and init_copy keep the test and the initializer as they
    // were, for assign_final_value_after_loop. init_copy is used only for
    // COUNTDOWN_RESTORE with a nonzero bound, and isn't freed otherwise.
    test_copy = copy_tree(COPY_SUBTREE, test);
    init_copy = copy_tree(COPY_SUBTREE, init_def);
    count_init = copy_tree(COPY_SUBTREE, init_def);
    insert_before(g_dt_loop->node, count_init);
    append_list_item(&g_dt_loop->pre->ilnode, count_init);
    // Before R04, the original loads counter from memory again here. VC4.1
    // makes that load only from a volatile read: from counter, the function
    // has 642 or 630 bytes for 650.
#if !SHC_VC4
    replace_and_free_node(count_init->child->next, counter);
#else
    replace_and_free_node(count_init->child->next,
                          *(il_node *volatile *)&counter);
#endif
    if (test->op != IL_NE) {
        test->op = IL_NE;
    }
    if (g_dt_loop->lstep > 0) {
        negate_step_operator(step_def);
    }
    // With a bound of 0, the test's constant is already 0. The rewritten
    // loop then leaves the counter at 0, as the loop did before, so nothing
    // is restored.
    if (limit != 0) {
        constant = new_const_node((signed char)test->child->type, 0);
        replace_and_free_node(test->child->next, constant);
        // mode is a char the caller promotes, and the original compares its
        // low byte alone. Without the cast VC6 has 671 bytes for 670, and 1
        // byte of VC4.1's differs.
        if ((signed char)mode == COUNTDOWN_RESTORE) {
            assign_final_value_after_loop(test_copy, init_copy);
        }
    }
    free_tree(test_copy);
}
