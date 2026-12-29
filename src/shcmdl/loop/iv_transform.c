// Strength reduction's edits of the trees, and the overflow checks that fold a
// moved bound.
#include <limits.h>

#include "shcmdl_driver.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

// The step's magnitude in try_auto_increment_access. VC4.1 builds its
// originals only from abs(): from the unsigned conditional, the function has
// 445 bytes where R10's to R03's have 440 or 446. abs() leaves INT_MIN as it
// is, which the cast makes 0x80000000. The unsigned conditional gives the same
// without negating INT_MIN, which C leaves undefined.
#if SHC_VC4
#define STEP_MAGNITUDE(step) ((unsigned int)abs(step))
#else
#define STEP_MAGNITUDE(step)                                                   \
    ((step) < 0 ? 0U - (unsigned int)(step) : (unsigned int)(step))
#endif

// The signs of a signed operation's operands, in check_arith_overflow.
// ONLY_LEFT_POSITIVE is s1 above 0 and s2 at or below it. LEFT_NONPOSITIVE
// is every other pair whose signs differ or hold a 0: s1 is 0, or s1 is
// negative and s2 isn't.
#define BOTH_POSITIVE 1
#define BOTH_NEGATIVE 2
#define ONLY_LEFT_POSITIVE 3
#define LEFT_NONPOSITIVE 4

int SHC_CDECL try_auto_increment_access(il_node *init_expr, il_node *tmp_id,
                                        iv_use *use)
{
    int failed;
    il_node *access;
    il_node *wrapper;
    il_node *step_copy;
    il_node *parent;
    int counter_step;
    il_node *update;
    unsigned int byte_delta;
    il_node *biased_init;
    il_node *bias;

    failed = 1;
    access = 0;
    // step_copy hangs under wrapper, since strip_negations and
    // fold_and_check_overflow can replace its root.
    wrapper = new_node(IL_CONST, TY_INT);
    step_copy = copy_tree(COPY_SUBTREE, use->incr_expr);
    wrapper->child = step_copy;
    step_copy->parent = wrapper;
    strip_negations(wrapper->child);
    if (fold_and_check_overflow(wrapper->child) == 0) {
        parent = tmp_id->parent;
        if (parent->op == IL_ASTER || parent->op == IL_ASSIGN) {
            if (parent->op == IL_ASSIGN) {
                access = parent->parent;
                if (access->op != IL_ASTER) {
                    free_tree(wrapper);
                    return 1;
                }
            } else {
                access = parent;
            }
            if (access->parent->op == IL_CAST) {
                access = access->parent;
            }
        }
    }
#if defined(SHC_SF3)
    if (access != 0 && access->op == IL_CAST &&
        (shcmdl_iv_autoinc_rules() & 1) != 0) {
        free_tree(wrapper);
        return 1;
    }
#endif
#if defined(SHC_SATURN) || defined(SHC_SF3)
    if (access != 0 && (shcmdl_iv_rules() & 8) != 0 &&
        (access->type & TY_KIND_MASK) == TY_STRUCT) {
        free_tree(wrapper);
        return 1;
    }
#endif
    if (access != 0 && induction_step(g_iv_update_stmt) == 1) {
        if (IS_ASSIGNMENT(access->parent->op)) {
            // VC6 builds the originals of R04 and later only from a switch
            // of one case: from an if, 1 byte differs.
            switch (operand_index(access)) {
            case 2:
                update = new_node(IL_POI, (signed char)tmp_id->type);
                update->val = (int)STEP_MAGNITUDE(wrapper->child->val);
                insert_parent(tmp_id, update);
                failed = 0;
                break;
            }
        }
    } else if (access != 0 &&
               (counter_step = induction_step(g_iv_update_stmt)) == -1) {
        if (IS_ASSIGNMENT(access->parent->op) && operand_index(access) == 1) {
            update = new_node(IL_PRD, (signed char)tmp_id->type);
            update->val = (int)STEP_MAGNITUDE(wrapper->child->val);
            // *--tmp steps before its first store, so init_expr gains one
            // step. new_const_node keeps only the sign-extended low byte of a
            // pointer's constant. A step of 128 bytes or more then starts tmp
            // at the wrong address. update->val keeps the whole step.
            byte_delta = (unsigned int)update->val;
            byte_delta *= (unsigned int)counter_step;
            insert_parent(tmp_id, update);
            biased_init =
                new_node(IL_ADD, (signed char)init_expr->parent->type);
            insert_parent(init_expr, biased_init);
            bias = new_const_node((signed char)init_expr->parent->type,
                                  (int)(0U - byte_delta));
            insert_after(init_expr, bias);
            failed = 0;
        }
    }
    free_tree(wrapper);
    return failed;
}

il_node *SHC_CDECL copy_tree_unlinked(int mode, il_node *node)
{
    il_node *copy;
    il_node *next_copy;
    il_node *child_copy;
    il_node *child;

    // VC6 builds the originals of R04 and later only from the chained
    // assignment: from three, the function has 144 bytes for 146. VC4.1
    // builds its originals from either.
    copy = child_copy = next_copy = 0;
    if (node != 0) {
        if ((copy = alloc_node_or_null()) == 0) {
            abort_function_optimization();
        }
        switch (mode) {
        case COPY_SIBLING_LIST:
            next_copy = copy_tree(COPY_SIBLING_LIST, node->next);
            // fall through
        case COPY_SUBTREE:
            child_copy = copy_tree(COPY_SIBLING_LIST, node->child);
            for (child = child_copy; child != 0; child = child->next) {
                child->parent = copy;
            }
            // fall through
        case COPY_NODE:
            *copy = *node;
            copy->next = next_copy;
            copy->child = child_copy;
            copy->refchn = 0;
            copy->duptr = 0;
            break;
        }
    }
    return copy;
}

void SHC_CDECL move_def_use_links(il_node *base, il_node *copy)
{
    il_node *child;
    node_list *definition;
    node_list *use;

    for (child = copy->child; child != 0; child = child->next) {
        move_def_use_links(base, child);
    }
    if (base->symx == copy->symx) {
        copy->duptr = base->duptr;
        for (definition = base->cmnexp->duptr->links; definition != 0;
             definition = definition->next) {
            for (use = definition->node->duptr->links; use != 0;
                 use = use->next) {
                if (use->node == base) {
                    use->node = copy;
                    break;
                }
            }
        }
        base->duptr = 0;
    }
}

void SHC_CDECL unlink_def_use_links(il_node *operand)
{
    node_list *definition;
    node_list *next_definition;
    node_list *use;
    node_list **slot;

    for (definition = operand->duptr->links; definition != 0;
         definition = next_definition) {
        slot = &definition->node->duptr->links;
        next_definition = definition->next;
        for (use = definition->node->duptr->links; use != 0; use = *slot) {
            if (use->node == operand) {
                *slot = use->next;
                pool_free(use, sizeof(*use));
                break;
            }
            slot = &use->next;
        }
        pool_free(definition, sizeof(*definition));
    }
    operand->duptr->links = 0;
}

int SHC_CDECL induction_step(il_node *stmt)
{
    int step;

    if (stmt->op == IL_COMMA) {
        step = induction_step(stmt->child);
        return step;
    } else if ((stmt->op == IL_PRI &&
                (stmt->type & TY_KIND_MASK) == TY_INTEGER) ||
               (stmt->op == IL_POI &&
                (stmt->type & TY_KIND_MASK) == TY_INTEGER)) {
        step = 1;
    } else if ((stmt->op == IL_PRD &&
                (stmt->type & TY_KIND_MASK) == TY_INTEGER) ||
               (stmt->op == IL_POD &&
                (stmt->type & TY_KIND_MASK) == TY_INTEGER)) {
        step = -1;
    } else if (stmt->op == IL_A_ADD &&
               (stmt->type & TY_KIND_MASK) == TY_INTEGER &&
               stmt->child->next->op == IL_CONST) {
        step = stmt->child->next->val;
    } else if (stmt->op == IL_A_SUB &&
               (stmt->type & TY_KIND_MASK) == TY_INTEGER &&
               stmt->child->next->op == IL_CONST) {
        step = (int)(0U - (unsigned int)stmt->child->next->val);
    } else if (stmt->op == IL_ASSIGN &&
               (stmt->type & TY_KIND_MASK) == TY_INTEGER) {
        // VC4.1 builds R10's original only with the counter in a local:
        // through stmt->child, 17 of 245 bytes differ. VC6 builds the
        // originals of R04 and later only with the right side in a local:
        // through the counter's next, the function has 238 bytes for 236.
        // VC4.1 builds its originals only through the counter's next: from
        // the local, 17 or 24 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5010
        il_node *counter;
        counter = stmt->child;
#define STEP_COUNTER counter
#else
#define STEP_COUNTER (stmt->child)
#endif
#if SHC_VC6
        il_node *rhs = STEP_COUNTER->next;
#define STEP_RHS rhs
#define IS_COUNTER(operand) ((operand)->nleaf == STEP_COUNTER->nleaf)
#else
#define STEP_RHS STEP_COUNTER->next
#define IS_COUNTER(operand) (STEP_COUNTER->nleaf == (operand)->nleaf)
#endif
        if (STEP_RHS->op == IL_ADD) {
            if (IS_COUNTER(STEP_RHS->child) &&
                STEP_RHS->child->next->op == IL_CONST) {
                step = STEP_RHS->child->next->val;
            } else if (IS_COUNTER(STEP_RHS->child->next) &&
                       STEP_RHS->child->op == IL_CONST) {
                step = STEP_RHS->child->val;
            } else {
                step = 0;
            }
        } else if (STEP_COUNTER->next->op == IL_SUB) {
            if (IS_COUNTER(STEP_RHS->child) &&
                STEP_RHS->child->next->op == IL_CONST) {
                step = (int)(0U - (unsigned int)STEP_RHS->child->next->val);
            } else {
                step = 0;
            }
        } else {
            step = 0;
        }
#undef IS_COUNTER
#undef STEP_RHS
#undef STEP_COUNTER
    } else {
        step = 0;
    }
    return step;
}

void SHC_CDECL build_induction_increment(iv_use *use, il_node *step_node)
{
    il_node *expr;
    node_list *factor;
    il_node *negation;
    il_node *operand;

    operand = copy_tree(COPY_SUBTREE, step_node);
    expr = make_node(IL_CAST, (signed char)operand->type, operand, 0, 0);
    for (factor = use->factors; factor != 0; factor = factor->next) {
        if (expr->type != factor->node->type) {
            factor->node =
                make_node(IL_CAST, (signed char)expr->type, factor->node, 0, 0);
        }
        expr =
            make_node(IL_MUL, (signed char)expr->type, expr, factor->node, 0);
    }
    // Each subtraction from an invariant toggled incr_expr between null and an
    // IL_MINUS with no operand. The product goes under it.
    if (use->incr_expr != 0) {
        for (negation = use->incr_expr; negation != 0;
             negation = negation->child) {
            operand = negation;
        }
        operand->child = expr;
        expr->parent = operand;
    } else {
        use->incr_expr = expr;
    }
}

int SHC_CDECL check_loop_test_replacement(iv_entry *entry)
{
    int base_leaf;
    int counter_class;
    iv_use *use;
    iv_use *test_use;
    il_node *test_init SHCMDL_NATIVE_INIT(0);
    // VC4.1 builds R32's original, which R28 links, only with use_class
    // declared first: in the other order, 22 of 631 bytes differ.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    int use_class;
    int type;
    il_node *expr;
#else
    il_node *expr;
    int type;
    int use_class;
#endif
    il_node *tmp_id;
    node_list *stmt;
    il_node *init;
    il_node *lhs;
    int status;

    g_loop_test_copy = copy_tree(COPY_SUBTREE, g_loop_test);
    test_use = 0;
    g_iv_update_stmt = entry->update_stmt;
    base_leaf = g_iv_update_stmt->nleaf;
    if ((g_loop_test_copy->child->type & TY_POINTER) != 0) {
        counter_class = IV_POINTER_CLASS;
    } else {
        counter_class = ((signed char)g_loop_test_copy->child->type &
                         IV_INTEGER_CLASS_MASK) >>
                        IV_INTEGER_CLASS_SHIFT;
    }
    for (use = entry->uses; use != 0 && g_iv_tested_count < IV_USE_LIMIT;
         use = use->next) {
        expr = use->copy_expr;
        type = (signed char)expr->type;
        if ((type & TY_KIND_MASK) == TY_ARRAY ||
            (type & TY_BASE_MASK) == TY_POINTER) {
#if SHC_RELEASE < 5103
            // Through R01, with special_change on, a pointer or array use
            // ends the trial.
            if (SHCMDL_SPECIAL_CHANGE_ENABLED(g_cmn_info)) {
                return 1;
            }
#endif
            type = TY_POINTER;
            use_class = IV_POINTER_CLASS;
        } else {
            use_class =
                (type & IV_INTEGER_CLASS_MASK) >> IV_INTEGER_CLASS_SHIFT;
        }
        tmp_id = new_node(IL_ID, type);
        // A trial copy's root keeps the live statement's parent, so a use at
        // the root is swapped in its g_iv_copy_list cell.
        for (stmt = g_iv_copy_list; stmt != 0; stmt = stmt->next) {
            if (stmt->node == expr) {
                tmp_id->parent = 0;
                tmp_id->next = expr->next;
                expr->parent = 0;
                expr->next = 0;
                stmt->node = tmp_id;
                break;
            }
        }
        if (stmt == 0) {
            replace_node(expr, tmp_id);
        }
        init = new_node(IL_ASSIGN, type);
        lhs = copy_tree(COPY_NODE, tmp_id);
        init->child = lhs;
        lhs->parent = init;
        init->child->next = expr;
        expr->parent = init;
        // The originals store expr to lhs->next twice. Without the second
        // store VC4.1 has 3 bytes fewer, and 324 of VC6's 582 differ.
        lhs->next = expr;
        if (g_iv_test_type_table[use_class][counter_class] != 0 &&
            (use->copy_expr->flag2 & IL_IV_ZERO_FACTOR) == 0) {
            test_use = use;
            test_init = init;
        }
        g_iv_tested_count++;
    }
    // The test copy changes only once every use of entry is replaced
    // within IV_USE_LIMIT.
    if (test_use != 0 && g_loop_test_copy != 0 && use == 0 &&
        g_loop_test_copy->child->nleaf == base_leaf &&
        g_iv_tested_count < IV_USE_LIMIT + 1) {
        g_loop_test_copy->op =
            (char)(g_loop_test_copy->op + test_use->sign_adj);
        replace_loop_test_copy(test_init, test_use);
#if SHC_RELEASE >= 5103
        if (test_use->reject_test == 1) {
            g_test_replace_ok = 0;
            return 1;
        }
#endif
        status = fold_and_check_overflow(g_loop_test_copy->child->next);
        if (status == FOLD_NONCONSTANT) {
            status =
                check_test_variables(g_loop_test_copy->child->next, base_leaf);
        } else {
            if (status == FOLD_OK) {
                if (g_loop_test_copy->op != IL_NE) {
                    if (simplify_relational(g_loop_test_copy)->op == IL_COMMA) {
                        status = FOLD_OVERFLOW;
                    }
                }
                if (status == FOLD_OK) {
                    // check_induction_entry reduces the live uses only on a
                    // nonzero return, and tests for nothing else, so any
                    // nonzero value would do.
                    status = 3;
                }
            }
            if (status == FOLD_OVERFLOW || status == FOLD_UNDERFLOW) {
                g_test_replace_ok = 0;
            }
        }
        return status;
    }
    return 1;
}

void SHC_CDECL replace_loop_test_copy(il_node *init_assign, iv_use *use)
{
    il_node *new_bound;

    replace_and_free_node(g_loop_test_copy->child,
                          copy_tree(COPY_SUBTREE, init_assign->child));
    new_bound = init_assign->child->next;
    replace_node(new_bound, copy_tree_unlinked(COPY_SUBTREE, new_bound));
    replace_and_free_node(use->copy_base, g_loop_test_copy->child->next);
    g_loop_test_copy->child->next = new_bound;
    new_bound->parent = g_loop_test_copy;
    // The original stores new_bound twice, as replace_loop_test does.
    // Without the second store, VC4.1 has 116 bytes, not 128. VC6 has 112,
    // not 115.
    g_loop_test_copy->child->next = new_bound;
}

int SHC_CDECL check_test_variables(il_node *node, int iv_leaf)
{
    int reduce_body;

    reduce_body = 1;
    if (node->child != 0) {
        reduce_body = check_test_variables(node->child, iv_leaf);
        if (reduce_body == 0) {
            return reduce_body;
        }
    }
    if (node->next != 0) {
        reduce_body = check_test_variables(node->next, iv_leaf);
        if (reduce_body == 0) {
            return reduce_body;
        }
    }
    if (node->op == IL_ID && (node->type & TY_KIND_MASK) != TY_ARRAY &&
        (node->type & TY_BASE_MASK) != TY_POINTER && iv_leaf != node->nleaf) {
        g_test_replace_ok = 0;
    }
    return reduce_body;
}

int SHC_CDECL fold_and_check_overflow(il_node *node)
{
    int status;
    int value;
    il_node *operand;
    il_node *folded;

    if (node->child == 0) {
        return FOLD_OK;
    }
    status = fold_and_check_overflow(node->child);
    if (status == FOLD_OVERFLOW || status == FOLD_UNDERFLOW) {
        return status;
    }
    if (node->child->next != 0) {
        status = fold_and_check_overflow(node->child->next);
        if (status == FOLD_OVERFLOW || status == FOLD_UNDERFLOW) {
            return status;
        }
    }
    if (((node->op & IL_GROUP_MASK) == IL_CAST ||
         (node->op & IL_GROUP_MASK) == IL_CALL) &&
        node->op != IL_CALL) {
        operand = node->child;
        value = operand->val;
        if (node->op == IL_CAST && operand->op == IL_CONST) {
            if ((IS_UNSIGNED_INTEGER(operand->type) &&
                 !IS_UNSIGNED_INTEGER(node->type)) ||
                (!IS_UNSIGNED_INTEGER(operand->type) &&
                 IS_UNSIGNED_INTEGER(node->type))) {
                if ((value & 0x80000000U) != 0) {
                    status = FOLD_OVERFLOW;
                }
            }
        }
        fold_constants(node);
        return status;
    }
    if (g_fold_op_table[(signed char)node->op] != 0 &&
        node->child->op == IL_CONST && node->child->next->op == IL_CONST) {
        folded = fold_constants(copy_tree(COPY_SUBTREE, node));
        // fold_constants narrows a char or short result to its type.
        // check_value_range therefore always sees a value in range, and returns
        // FOLD_OK even after a wrap.
        if ((node->type & TY_BASE_MASK) == TY_CHAR ||
            (node->type & TY_BASE_MASK) == TY_SHORT) {
            status = check_value_range((char)node->type, folded->val);
        } else if ((node->type & TY_BASE_MASK) == TY_INT ||
                   (node->type & TY_BASE_MASK) == TY_LONG) {
            status = check_arith_overflow(node, folded->val);
        }
        if (status == FOLD_OK) {
            replace_and_free_node(node, folded);
        } else {
            free_tree(folded);
        }
    } else {
        status = FOLD_NONCONSTANT;
    }
    return status;
}

void SHC_CDECL move_increment_out_of_do_test(loop_rec *loop)
{
    bblock *test_block;
    il_node *test;
    il_node *update;
    il_node *replacement;

    if (loop->child != 0) {
        move_increment_out_of_do_test(loop->child);
    }
    if (loop->next != 0) {
        move_increment_out_of_do_test(loop->next);
    }
    g_cur_loop = loop;
    if ((loop->flag & LOOP_TEST_AT_ENTRY) != 0) {
        test_block = loop->start;
    } else {
        test_block = loop->exit;
    }
    test = test_block->ilnode->node;
    if ((test->op == IL_LT || test->op == IL_GT || test->op == IL_LE ||
         test->op == IL_GE || test->op == IL_NE) &&
        (loop->flag & LOOP_HAS_CONTINUE) == 0) {
        switch (loop->node->op) {
        case IL_DO:
            if (test->child->op == IL_PRI || test->child->op == IL_PRD ||
                test->child->next->op == IL_PRI ||
                test->child->next->op == IL_PRD) {
                // When both comparison operands are prefix ++/--, only the
                // left update moves to the end of the do body.
                if (test->child->op == IL_PRI || test->child->op == IL_PRD) {
                    replacement = copy_tree(COPY_SUBTREE, test->child->child);
                    update = test->child;
                } else {
                    replacement =
                        copy_tree(COPY_SUBTREE, test->child->next->child);
                    update = test->child->next;
                }
                replace_node(update, replacement);
                if (g_cur_loop->node->child->op != IL_BLOCK) {
                    wrap_in_block_pair(g_cur_loop->node->child);
                }
                replacement = last_operand(g_cur_loop->node->child);
                insert_before(replacement, update);
                g_do_test_changed = 1;
            }
            break;
        }
    }
}

int SHC_CDECL check_value_range(char type, int val)
{
    unsigned int discarded_bits;
    int status;
    char signed_type SHCMDL_NATIVE_INIT(0);

    discarded_bits = 0;
    status = FOLD_OK;
    if ((type & TY_BASE_MASK) == TY_CHAR) {
        signed_type = TY_CHAR;
        discarded_bits = 0xffffff00U;
    } else if ((type & TY_BASE_MASK) == TY_SHORT) {
        signed_type = TY_SHORT;
        discarded_bits = 0xffff0000U;
    }
    if ((type & TY_KIND_MASK) == TY_INTEGER && (type & TY_UNSIGNED) != 0) {
        if (((unsigned int)val & discarded_bits) != 0) {
            status = FOLD_OVERFLOW;
        }
    } else {
        if (type_limit(0, signed_type) < val) {
            status = FOLD_OVERFLOW;
        } else if (type_limit(1, signed_type) > val) {
            status = FOLD_UNDERFLOW;
        }
    }
    return status;
}

int SHC_CDECL check_arith_overflow(il_node *node, int result)
{
    unsigned int ures;
    // VC4.1 builds R32's original only with u2 declared first: in the other
    // order, 2 bytes differ. VC6 builds the originals of R04 and later only
    // with the cases in the orders below: in R03's orders, the function has
    // 500 bytes for 492. VC4.1 builds its originals from either.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    unsigned int u2;
    unsigned int u1;
#else
    unsigned int u1;
    unsigned int u2;
#endif
    int s1;
    int s2;
    char sign_case;
    int status;
    il_node *left;

    // The original tests a product by dividing result by its right operand,
    // with no guard: x * 0 and a signed INT_MIN * -1 raise a divide error.
    // The native build returns a status for both instead.
#if !defined(_MSC_VER)
    status = FOLD_OK;
    if (node->op == IL_MUL && node->child->next->val == 0) {
        return result != 0;
    }
#endif

    if ((node->type & TY_KIND_MASK) == TY_INTEGER &&
        (node->type & TY_UNSIGNED) != 0) {
        // The original copies result a byte at a time. From a plain
        // assignment VC4.1 builds 592 bytes for 628 and VC6 464 for 492, in
        // every release.
        ((unsigned char *)&ures)[0] = ((unsigned char *)&result)[0];
        ((unsigned char *)&ures)[1] = ((unsigned char *)&result)[1];
        ((unsigned char *)&ures)[2] = ((unsigned char *)&result)[2];
        ((unsigned char *)&ures)[3] = ((unsigned char *)&result)[3];
        u1 = (unsigned int)node->child->val;
        u2 = (unsigned int)node->child->next->val;
        switch (node->op) {
        case IL_ADD:
            // VC6 builds the originals of R04 and later only with the larger
            // operand gathered in u2: in u1, 16 of 492 bytes differ. VC4.1
            // builds its originals only with it in u1: in u2, 3 or 4 bytes
            // differ.
#if SHC_VC6
            if (u1 >= u2) {
                u2 = u1;
            }
            status = u2 >= ures;
#else
            if (u2 > u1) {
                u1 = u2;
            }
            status = u1 >= ures;
#endif
            break;
        case IL_MUL:
            status = (u1 != ures / u2) ? FOLD_OVERFLOW : FOLD_OK;
            break;
        case IL_SL:
            if (u2 < 32U) {
                status =
                    (u1 != ures / g_pow2_table[u2]) ? FOLD_OVERFLOW : FOLD_OK;
            } else {
                status = FOLD_OVERFLOW;
            }
            break;
        case IL_SUB:
            status = (u1 < u2) ? FOLD_UNDERFLOW : FOLD_OK;
            break;
        }
    } else {
        left = node->child;
        s1 = left->val;
        s2 = left->next->val;
        if (s1 > 0 && s2 > 0) {
            sign_case = BOTH_POSITIVE;
        } else if (s1 < 0 && s2 < 0) {
            sign_case = BOTH_NEGATIVE;
        } else {
            sign_case = (char)(s1 > 0 ? ONLY_LEFT_POSITIVE : LEFT_NONPOSITIVE);
        }
        switch (node->op) {
        case IL_ADD:
            switch (sign_case) {
            case ONLY_LEFT_POSITIVE:
            case LEFT_NONPOSITIVE:
                status = FOLD_OK;
                break;
            case BOTH_POSITIVE:
                status = (result > s1 && result > s2) ? FOLD_OK : FOLD_OVERFLOW;
                break;
            case BOTH_NEGATIVE:
                if (result < s1 && result < s2) {
                    return FOLD_OK;
                }
                return FOLD_UNDERFLOW;
            }
            break;
        case IL_SL:
            if (s2 < 0 || s2 >= 31) {
                status = FOLD_OVERFLOW;
                break;
            }
            status = (s1 != result / (int)g_pow2_table[s2]) ? FOLD_OVERFLOW
                                                            : FOLD_OK;
            break;
        case IL_MUL:
#if !defined(_MSC_VER)
            if (result == INT_MIN && s2 == -1) {
                return FOLD_OVERFLOW;
            }
#endif
            status = (s1 != result / s2) ? FOLD_OVERFLOW : FOLD_OK;
            break;
        case IL_SUB:
            switch (sign_case) {
            case BOTH_POSITIVE:
            case BOTH_NEGATIVE:
                status = FOLD_OK;
                break;
            case ONLY_LEFT_POSITIVE:
                status = ((unsigned int)result & 0x80000000U) != 0;
                break;
            case LEFT_NONPOSITIVE:
                status = (((unsigned int)result & 0x80000000U) == 0)
                             ? FOLD_UNDERFLOW
                             : FOLD_OK;
                break;
            }
            break;
        }
    }
    return status;
}
