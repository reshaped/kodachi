// Strength reduction of an induction variable's uses.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"
#include "shcmdl_loop.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

void SHC_CDECL reduce_induction_variable(iv_entry *entry)
{
    int base_leaf;
    int counter_class;
    int use_class;
    int type;
    il_node **parent_link;
    // VC6 builds R04's to R13's originals only with expr and the increment's
    // target kept in these two: without them, 948 of 1327 bytes differ.
#if SHC_VC6
    il_node *original_expr;
    il_node *increment_id;
#endif
    int counter_step;
    char explicit_step;
#if SHC_RELEASE >= 5103
    node_list *stmt;
    iv_use *use;
    iv_use *test_use;
    il_node *target_id;
    il_node *expr;
#elif SHC_RELEASE >= 5031
    il_node *expr;
    iv_use *test_use;
    iv_use *use;
#else
    iv_use *use;
    iv_use *test_use;
    il_node *expr;
#endif
    il_node *tmp_id;
#if SHC_RELEASE < 5103
    il_node *target_id;
#endif
    il_node *next_ref;
    il_node *root;
    il_node *init;
    il_node *test_init;
    il_node *lhs;
#if SHC_RELEASE >= 5103
    il_node *step;
    int status;
    int test_class;
#else
    node_list *stmt;
    block_list *pre;
#endif
    bblock *header;
    short use_block;

#if SHC_RELEASE >= 5103
    test_class = 0;
#endif
    test_use = 0;
    next_ref = entry->update_stmt;
    g_iv_update_stmt = next_ref;
    base_leaf = next_ref->nleaf;
    if ((g_loop_test->child->type & TY_POINTER) != 0) {
        counter_class = IV_POINTER_CLASS;
    } else {
        counter_class =
            ((signed char)g_loop_test->child->type & IV_INTEGER_CLASS_MASK) >>
            IV_INTEGER_CLASS_SHIFT;
    }
    g_single_iv_use = (char)(entry->uses->next == 0);

    for (use = entry->uses; use != 0 && g_iv_reduced_count < IV_USE_LIMIT;
         use = use->next) {
        expr = use->expr;
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (shcmdl_iv_skip_use(expr)) {
            continue;
        }
#endif
        type = (signed char)expr->type;
        if ((type & TY_KIND_MASK) == TY_ARRAY ||
            (type & TY_BASE_MASK) == TY_POINTER) {
            type = TY_POINTER;
            use_class = IV_POINTER_CLASS;
        } else {
            use_class =
                (type & IV_INTEGER_CLASS_MASK) >> IV_INTEGER_CLASS_SHIFT;
        }
        explicit_step = 0;
#if SHC_VC6
        original_expr = expr;
#endif
        parent_link = &expr->parent;
        if ((*parent_link)->op == IL_ASSIGN &&
            (*parent_link)->child->op == IL_ID &&
            (*parent_link)->child->symx < 0
#if defined(SHC_SATURN) || defined(SHC_SF3)
            && shcmdl_iv_reuse_temp(*parent_link)
#endif
        ) {
            tmp_id = copy_tree(COPY_NODE, (*parent_link)->child);
            counter_step = induction_step(g_iv_update_stmt);
            // An expression stored straight to a compiler temporary, one with
            // a negative symx, reuses that temporary. The switch picks
            // target_id, the reference to the temporary that
            // try_auto_increment_access may advance, by the counter's step.
            // Where it picks none, it sets explicit_step. With a step of 1,
            // target_id is the temporary's next reference. It stays only if
            // the reference after it, or the assignment where none follows,
            // lies in another expression. With a step of -1, target_id is the
            // temporary the assignment stores. From R31 on it stays only if
            // the temporary's last reference lies outside the assignment's
            // expression. Any other step picks none.
            switch (counter_step) {
#if SHC_VC6
            case 1:
                // VC6 builds R04's to R13's originals only from this case 1,
                // ahead of case -1: from the one below, the function has 1312
                // bytes, not 1327. VC4.1 builds R10's to R03's only from the
                // one below: from this one, each has 4 to 7 bytes too few or
                // too many.
                target_id = (*parent_link)->refchn;
                next_ref = target_id && target_id->refchn ? target_id->refchn
                                                          : *parent_link;
                if (target_id == 0 ||
                    expression_root(target_id) == expression_root(next_ref)) {
                    explicit_step = 1;
                    target_id = 0;
                }
                break;
#endif
            case -1:
                target_id = (*parent_link)->child;
#if SHC_RELEASE >= 5031
                next_ref = (*parent_link)->refchn;
                while (next_ref != 0 && next_ref->refchn != 0) {
                    next_ref = next_ref->refchn;
                }
                if (next_ref != 0) {
#if SHC_VC4 && SHC_RELEASE == 5103
                    root = expression_root(next_ref);
                    next_ref = expression_root(target_id);
#else
                    root = expression_root(target_id);
                    next_ref = expression_root(next_ref);
#endif
                    if (root != next_ref) {
                        break;
                    }
                }
                explicit_step = 1;
                target_id = 0;
#endif
                break;
#if !SHC_VC6
            case 1:
                // VC4.1 builds R26's and R28's originals only from the one
                // test: from the if below, each has 1169 bytes, not 1156.
                // R28's needs the assignment held in root too: without it, 6
                // of its bytes differ. VC4.1 builds R10's only from the
                // conditional: from the if, it has 1169 bytes, not 1176. It
                // builds R32's, R01's and R03's only from the if: from the
                // conditional, 4 to 15 of their bytes differ. R03's needs root
                // and next_ref set in the other order too, here and in case
                // -1: otherwise it has 1299 bytes, not 1294.
#if SHC_VC4 && (SHC_RELEASE == 5026 || SHC_RELEASE == 5028)
                root = *parent_link;
                target_id = root->refchn;
                if (root->refchn == 0 ||
                    (next_ref = root->refchn->refchn) == 0) {
                    next_ref = root;
                }
                if (target_id == 0 ||
                    expression_root(next_ref) == expression_root(target_id)) {
                    explicit_step = 1;
                    target_id = 0;
                }
#else
                target_id = (*parent_link)->refchn;
#if SHC_VC4 && SHC_RELEASE == 5010
                next_ref = target_id && (*parent_link)->refchn->refchn
                               ? target_id->refchn
                               : *parent_link;
#else
                if (target_id == 0 || (next_ref = target_id->refchn) == 0) {
                    next_ref = *parent_link;
                }
#endif
                if (target_id != 0) {
#if SHC_VC4 && SHC_RELEASE == 5103
                    root = expression_root(next_ref);
                    next_ref = expression_root(target_id);
#else
                    root = expression_root(target_id);
                    next_ref = expression_root(next_ref);
#endif
                    if (root != next_ref) {
                        break;
                    }
                }
                explicit_step = 1;
                target_id = 0;
#endif
                break;
#endif
            default:
                explicit_step = 1;
                target_id = 0;
            }
        } else {
            // VC6 builds R04's to R13's originals only with type reloaded
            // through a volatile pointer here: without it, the function has
            // 1338 bytes, not 1327.
#if SHC_VC6
            tmp_id = new_temp_id(*(const volatile int *)&type);
#else
            tmp_id = new_temp_id(type);
#endif
#if defined(SHC_SF3)
            shcmdl_iv_web_note(entry, tmp_id->symx,
                               (*parent_link)->op == IL_ASSIGN &&
                                   (*parent_link)->child->op == IL_ID &&
                                   (*parent_link)->child->symx < 0);
#endif
            target_id = 0;
        }

        if ((*parent_link)->op < IL_CAST) {
            for (stmt = use->block->ilnode; stmt != 0; stmt = stmt->next) {
                if (stmt->node == expr) {
                    tmp_id->filn = stmt->node->filn;
                    tmp_id->line = stmt->node->line;
                    tmp_id->listno = stmt->node->listno;
                    stmt->node = tmp_id;
                    break;
                }
            }
        }

        for (stmt = g_cur_loop->exit->ilnode; stmt != 0 && stmt->next != 0;
             stmt = stmt->next) {
        }
        // VC6 builds R04's to R13's originals only with explicit_step summed
        // in one statement: from the if and else, 1067 or 1068 of 1327 bytes
        // differ.
        // VC4.1 builds R10's to R03's only from the if and else: from the sum,
        // each has 1 to 12 bytes too few or too many.
#if SHC_VC6
        explicit_step +=
            (char)((stmt != 0 ? g_iv_update_stmt != stmt->node : 1) +
                   is_conditionally_evaluated(expr));
#else
        if (stmt != 0) {
            explicit_step += (char)(stmt->node != g_iv_update_stmt);
        } else {
            explicit_step++;
        }
        explicit_step += is_conditionally_evaluated(expr);
#endif
        explicit_step += (char)(use->sign_adj != 0);

        // The step stays explicit where the loop may run the use's block
        // without the update's. From R03 on, path_avoids_block looks for a
        // cycle in the loop through the use's block that passes the update's
        // by. Through R01, the test is only whether the loop's test block has
        // three or more predecessors.
#if SHC_RELEASE >= 5103
        if (path_avoids_block(use->block, entry->block->number,
                              use->block->number)) {
            explicit_step++;
        }
        for (header = g_cur_loop->start; header != 0; header = header->f_next) {
            header->flag &= ~BB_BYPASS_VISITED;
        }
#else
        if ((g_cur_loop->flag & LOOP_TEST_AT_ENTRY) != 0) {
            header = g_cur_loop->start;
        } else {
            header = g_cur_loop->exit;
        }
        pre = header->prelst;
        if (pre != 0 && pre->next != 0 && pre->next->next != 0) {
            explicit_step++;
        }
#endif

        replace_node(expr, tmp_id);
#if defined(SHC_SF3)
        shcmdl_iv_addr_order(tmp_id);
#endif
        init = new_node(IL_ASSIGN, type);
        init->filn = expr->filn;
        init->line = expr->line;
        init->listno = expr->listno;
#if SHC_VC6
        increment_id = target_id ? target_id : tmp_id;
#else
        target_id = target_id ? target_id : tmp_id;
#endif
        lhs = copy_tree(COPY_NODE, tmp_id);
#if SHC_VC6
        // VC6 builds R04's to R13's originals only with expr reloaded from
        // original_expr through a volatile pointer: without it, the function
        // has 1296 bytes, not 1327.
        expr = *(il_node *const volatile *)&original_expr;
#endif
        init->child = lhs;
        lhs->parent = init;
        // Both stores to lhs->next stand, the first through init->child.
        // Without it, every compiler builds another function: VC4.1's is 5
        // bytes short, and 582 of VC6's 1327 bytes differ.
        init->child->next = expr;
        // replace_node left expr->parent 0. This sets it to init.
        *parent_link = init;
        lhs->next = expr;

        insert_before(g_cur_loop->node, init);
        init->flag |= IL_IV_MARKED;
        clear_induction_numbers(init);
        append_list_item(&g_cur_loop->pre->ilnode, init);
        if ((g_debug_flags & SHCMDL_DEBUG_DUMP_INDUCTION) != 0) {
            dump_tree(init, 0, TRACE_LOOP_IND_1_ASNDP);
        }
        build_induction_increment(use, entry->step_node);
        if ((g_debug_flags & SHCMDL_DEBUG_DUMP_INDUCTION) != 0) {
            dump_tree(init, 0, TRACE_LOOP_IND_2_ASNDP);
        }

        use_block = use->block->number;
        // VC6 builds R04's to R13's originals only from the nested if: from
        // the one if, the function has 1312 bytes, not 1327. VC4.1 builds
        // R26's only from the one if: from the nested one, 37 of its 1156
        // bytes differ. It builds the others from either.
        if (use_class == IV_POINTER_CLASS && explicit_step == 0 &&
            (entry->block->number == use_block ||
             (entry->block->domlst[(use_block - 1) / 32] &
#if SHC_VC6
              (1U << ((use_block - 1) % 32))) != 0)) {
            if (try_auto_increment_access(original_expr, increment_id, use) !=
                0) {
                insert_induction_increment(init, use->incr_expr, entry);
            } else {
                free_tree(use->incr_expr);
                use->incr_expr = 0;
            }
#else
              (1U << ((use_block - 1) % 32))) != 0) &&
            try_auto_increment_access(expr, target_id, use) == 0) {
            free_tree(use->incr_expr);
            use->incr_expr = 0;
#endif
        } else {
            insert_induction_increment(init, use->incr_expr, entry);
        }

        init->filn = 0;
        init->line = 0;
        init->listno = 0;
        clear_induction_numbers(init);
        if ((g_debug_flags & SHCMDL_DEBUG_DUMP_INDUCTION) != 0) {
            dump_tree(init, 0, TRACE_LOOP_IND_3_ASNDP);
        }
        if (g_iv_test_type_table[use_class][counter_class] != 0 &&
            (use->expr->flag2 & IL_IV_ZERO_FACTOR) == 0
#if defined(SHC_SATURN) || defined(SHC_SF3)
            && shcmdl_iv_test_use(use_class, counter_class)
#endif
        ) {
            test_use = use;
            test_init = init;
#if SHC_RELEASE >= 5103
            test_class = use_class;
#endif
        }
        g_iv_reduced_count++;
    }

    // g_loop_test is never null here, and the originals test it anyway.
    // Without the test, VC4.1 has 9 or 13 bytes fewer, and VC6 has 1329,
    // not 1327.
    if (test_use != 0 && g_loop_test != 0 && use == 0 &&
        g_loop_test->child->nleaf == base_leaf &&
        g_iv_reduced_count < IV_USE_LIMIT + 1 && g_test_replace_ok != 0) {
#if SHC_RELEASE >= 5103
        step = fold_induction_increment(test_use->incr_expr);
        if (step != 0) {
            status = check_induction_limit(step);
            if (status == FOLD_OVERFLOW || status == FOLD_UNDERFLOW) {
                return;
            }
        }
#endif
        g_loop_test->op = (char)(g_loop_test->op + test_use->sign_adj);
#if SHC_RELEASE >= 5103
        if (test_class != IV_POINTER_CLASS) {
#else
        // Through R01, use_class holds the last reduced use's class rather than
        // test_use's class.
        if (use_class != IV_POINTER_CLASS) {
#endif
            set_loop_step(test_use->incr_expr);
        }
        replace_loop_test(test_init, test_use);
        clear_induction_numbers(init);
    }
}

#if SHC_RELEASE >= 5103
il_node *SHC_CDECL fold_induction_increment(il_node *increment)
{
    il_node *step;
    il_node *wrapper;

    step = 0;
    if (increment != 0) {
        wrapper = new_node(IL_CONST, TY_INT);
        wrapper->child = copy_tree(COPY_SUBTREE, increment);
        wrapper->child->parent = wrapper;
        if (fold_and_check_overflow(wrapper->child) == FOLD_OK) {
            step = wrapper->child;
            step->parent = 0;
            wrapper->child = 0;
            free_node(wrapper);
        } else {
            free_tree(wrapper);
        }
    }
    return step;
}

int SHC_CDECL check_induction_limit(il_node *step)
{
    int status;
    il_node *wrapper;
    il_node *sum;

    status = FOLD_OVERFLOW;
    if (step != 0) {
        wrapper = new_node(IL_CONST, TY_INT);
        sum = new_node(IL_ADD, (char)step->type);
        wrapper->child = sum;
        sum->child = copy_tree(COPY_SUBTREE, g_loop_test_copy->child->next);
        sum->child->next = step;
        sum->parent = wrapper;
        sum->child->parent = sum;
        sum->child->next->parent = sum;
        if (g_cur_loop->lstep < 0) {
            sum->op = IL_SUB;
        }
        status = fold_and_check_overflow(wrapper->child);
        free_tree(wrapper);
    }
    return status;
}
#endif
