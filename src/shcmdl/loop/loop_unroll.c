// The unrolling of counted loops and the flattening of single-trip ones. The
// search for a loop's counter and the scan for derived induction uses live here
// too.
#include "shcmdl_driver.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

// A body that repeats in place holds fewer statements than this.
#define SMALL_LOOP_STATEMENT_LIMIT 10

// The operand of the loop test that holds the counter, as R04's
// unroll_loop_by_four decides it.
#define INDUCTION_ON_LEFT 1
#define INDUCTION_ON_RIGHT 2

// What sign_adj adds to an IL_LT or IL_LE test's operator to make it IL_GT
// or IL_GE. sign_adj takes it away for the reverse.
#define REVERSED_COMPARISON 2

// Whether use, an operand of a step's sum or difference, is target, the
// variable the step assigns. VC6 builds the originals of R04 and later only
// with use's leaf first: with target's, 4 of read_loop_step's 290 bytes
// differ. VC4.1 builds its originals from either order.
#define STEP_USES_TARGET(target, use) ((use)->nleaf == (target)->nleaf)

void SHC_CDECL unroll_counted_loops(loop_rec *loop)
{
    const bblock *body_block;
    const node_list *stmt;
    short statements;

    if (loop->child != 0) {
        unroll_counted_loops(loop->child);
    }
    if (loop->next != 0) {
        unroll_counted_loops(loop->next);
    }
    if ((loop->flag & LOOP_SKIP_COUNTED_UNROLL) == 0 &&
        loop->start->bn_next == loop->exit) {
        if ((loop->flag & LOOP_TEST_AT_ENTRY) != 0) {
            body_block = loop->exit;
        } else {
            body_block = loop->start;
        }
        if (loop->lstep != 0 && loop->repet != 0) {
            // VC4.1 builds the originals of R10 to R03 only with stmt set
            // ahead of the count. Setting stmt in the for initializer gives
            // 248 bytes in each release, not 243.
            stmt = body_block->ilnode;
            statements = 0;
            for (; stmt != 0; stmt = stmt->next) {
                statements++;
            }
            // A body of fewer than SMALL_LOOP_STATEMENT_LIMIT statements
            // repeats in place: three times if 3 divides the trip count, else
            // twice if 2 does. A count of 2 or 3 becomes 1. Any other count
            // stays as it was.
            if (statements < SMALL_LOOP_STATEMENT_LIMIT) {
                if ((unsigned int)loop->repet % 3U == 0) {
                    copy_loop_body_blocks(loop, 2);
                    g_tree_changed = 1;
                } else if (((unsigned int)loop->repet & 1U) == 0) {
                    copy_loop_body_blocks(loop, 1);
                    g_tree_changed = 1;
                }
                if (loop->repet == 2 || loop->repet == 3) {
                    loop->repet = 1;
                }
            } else {
                loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                unroll_loop_by_four(loop);
            }
        } else {
            loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
            unroll_loop_by_four(loop);
        }
    } else if ((loop->flag & LOOP_TRIP_BARRIERS) == 0) {
        unroll_loop_by_four(loop);
    }
}

void SHC_CDECL unroll_loop_by_four(loop_rec *loop)
{
    // VC4.1 builds R32's original only with loop->node read where it is
    // used: from a local, 12 of 498 bytes differ.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
#define LOOP_NODE (loop->node)
#else
    il_node *loop_node;
#define LOOP_NODE loop_node
#endif
    il_node *test;
    il_node *lhs;
    il_node *rhs;
    unsigned int trip_count;
    // VC4.1 builds R01's original only with trial_parent declared first: in
    // the other order, 6 of 495 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5101
    il_node *trial_parent;
    il_node *adjusted_limit;
#else
    il_node *adjusted_limit;
    il_node *trial_parent;
#endif
    il_node *unrolled;
    short exit_label;
    il_node *exit_stmt;
    il_node *copy_test;
    // From R04 on, the original decides which operand of the test holds the
    // counter, by a test that always says the left: induction is left_value
    // itself. VC6 builds the originals of R04 and later only from the arms
    // that spell this: from R03's, the function has 480 bytes for 593. VC4.1
    // builds its originals only from R03's: from VC6's, R32's has 495 bytes
    // for 498, and the new locals move the ties of two functions below.
#if SHC_VC6
    il_node *left_value;
    il_node *right_value;
    il_node *induction;
    char induction_side;
#endif

    if (loop->repet == 0 || loop->child != 0) {
        return;
    }
    g_cur_loop = loop;
    trip_count = (unsigned int)loop->repet;
    if (trip_count != 0 && trip_count < LOOP_UNROLL_FACTOR) {
        return;
    }
#if !SHC_VC4 || (SHC_RELEASE != 5031 && SHC_RELEASE != 5032)
    loop_node = loop->node;
#endif
    if (LOOP_NODE->op == IL_FOR) {
        test = LOOP_NODE->child->next->next->next;
    } else if (LOOP_NODE->op == IL_WHILE ||
               (LOOP_NODE->op == IL_DO && loop->lstep != 0)) {
        test = LOOP_NODE->child->next;
    } else {
        return;
    }
    if (test->op != IL_LT && test->op != IL_GT && test->op != IL_LE &&
        test->op != IL_GE && test->op != IL_NE) {
        return;
    }
    lhs = test->child;
#if SHC_VC6
    left_value = lhs->op == IL_CAST ? lhs->child : lhs;
    rhs = lhs->next;
    right_value = rhs->op == IL_CAST ? rhs->child : rhs;
    induction = left_value;
    if (left_value->nleaf != induction->nleaf) {
        if (induction->nleaf != right_value->nleaf) {
            return;
        }
        induction_side = INDUCTION_ON_RIGHT;
    } else {
        induction_side = INDUCTION_ON_LEFT;
    }
    if (induction_side == INDUCTION_ON_LEFT) {
        if ((rhs->type & TY_KIND_MASK) == TY_FLOATING) {
            return;
        }
    } else if (induction_side == INDUCTION_ON_RIGHT) {
        if ((lhs->type & TY_KIND_MASK) == TY_FLOATING) {
            return;
        }
    }
#else
    rhs = lhs->next;
    if ((rhs->type & TY_KIND_MASK) == TY_FLOATING) {
        return;
    }
#endif
    if (loop->lstep == 0) {
        return;
    }
    if (trip_count != 0 && (trip_count & (LOOP_UNROLL_FACTOR - 1U)) == 0) {
        replicate_loop_body(LOOP_NODE);
        if (g_cur_loop->repet == LOOP_UNROLL_FACTOR) {
            g_cur_loop->repet = 1;
        }
        return;
    }
#undef LOOP_NODE
    // An != test could step past a bound moved back four steps, so such a
    // loop stays as it is.
    if (test->op == IL_NE) {
        return;
    }
#if SHC_VC6
    adjusted_limit =
        make_unrolled_limit(induction_side == INDUCTION_ON_LEFT ? rhs : lhs,
                            (signed char)lhs->type);
#else
    adjusted_limit = make_unrolled_limit(rhs, (signed char)lhs->type);
#endif
    // adjusted_limit hangs under trial_parent, since fold_and_check_overflow
    // can replace its root.
    trial_parent = new_node(IL_CONST, TY_INT);
    insert_parent(adjusted_limit, trial_parent);
    if (fold_and_check_overflow(adjusted_limit) != 0) {
        free_tree(trial_parent);
        return;
    }
    free_tree(trial_parent);
    unrolled = replicate_loop_body(copy_tree(COPY_SUBTREE, g_cur_loop->node));
#if defined(SHC_SF3)
    g_shcmdl_gcse_unrolled = 1;
#endif
    insert_before(g_cur_loop->node, unrolled);
    // A break in the copy must also skip the loop, which runs the trips the
    // copy leaves.
    if ((g_cur_loop->flag & LOOP_HAS_BREAK) != 0) {
        g_unroll_label_added = 1;
        exit_label = new_symbol(0, SYM_LABEL);
        exit_stmt = new_glabel_stmt(exit_label);
        insert_after(g_cur_loop->node, exit_stmt);
        replace_breaks_with_goto(unrolled, exit_label);
    }
    {
        signed char test_type;
        if (g_cur_loop->node->op == IL_FOR) {
            copy_test = unrolled->child->next->next->next;
            test_type = (signed char)copy_test->child->type;
        } else {
            copy_test = unrolled->child->next;
            test_type = (signed char)copy_test->child->type;
        }
#if SHC_VC6
        if (induction_side == INDUCTION_ON_LEFT) {
            rhs = copy_test->child->next;
        } else if (induction_side == INDUCTION_ON_RIGHT) {
            rhs = copy_test->child;
        } else {
            return;
        }
        adjusted_limit = make_unrolled_limit(rhs, test_type);
#else
        rhs = copy_test->child->next;
        adjusted_limit = make_unrolled_limit(copy_test->child->next, test_type);
#endif
    }
    replace_node(rhs, adjusted_limit);
    replace_and_free_node(adjusted_limit->child, rhs);
}

int SHC_CDECL step_can_be_bypassed(node_list *step_cell)
{
    int bypass;
    bblock *block;
    const dutbl *du;

    bypass = 1;
    du = step_cell->node->duptr;
    if (du != 0) {
        short step_block = du->block->number;
        bypass = path_avoids_block(g_cur_loop->start, step_block,
                                   g_cur_loop->start->number);
        for (block = g_f_chain; block != 0; block = block->f_next) {
            block->flag &= ~BB_BYPASS_VISITED;
        }
    }
    return bypass;
}

il_node *SHC_CDECL replicate_loop_body(il_node *loop_node)
{
    il_node *body;
    il_node *block_end;
    int i;
    il_node *copy;

    if (loop_node->op == IL_FOR) {
        body = loop_node->child->next;
    } else {
        body = loop_node->child;
    }
    if (body->op != IL_BLOCK) {
        wrap_in_block_pair(body);
        body = body->parent;
    }
    block_end = last_operand(body);
    copy = copy_tree(COPY_SUBTREE, body);
    for (i = 0; i < LOOP_UNROLL_FACTOR - 2; i++) {
        insert_before(block_end, copy);
        copy = copy_tree(COPY_SUBTREE, copy);
    }
    insert_before(block_end, copy);
    return loop_node;
}

void SHC_CDECL read_loop_initial_value(il_node *def)
{
    il_node *rhs;

    if (def->op == IL_ASSIGN) {
        rhs = def->child->next;
        if (rhs->op == IL_CONST && (rhs->type & TY_KIND_MASK) == TY_INTEGER) {
            g_loop_init = rhs->val;
            return;
        }
    }
    g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
}

void SHC_CDECL read_loop_step(il_node *def)
{
    il_node *rhs;
    il_node *lhs;

    if ((def->op == IL_PRI && (def->type & TY_KIND_MASK) == TY_INTEGER) ||
        (def->op == IL_POI && (def->type & TY_KIND_MASK) == TY_INTEGER)) {
        g_cur_loop->lstep = 1;
        return;
    }
    if ((def->op == IL_PRD && (def->type & TY_KIND_MASK) == TY_INTEGER) ||
        (def->op == IL_POD && (def->type & TY_KIND_MASK) == TY_INTEGER)) {
        g_cur_loop->lstep = -1;
        return;
    }
    if (def->op == IL_A_ADD && (def->type & TY_KIND_MASK) == TY_INTEGER &&
        def->child->next->op == IL_CONST) {
        g_cur_loop->lstep = def->child->next->val;
        return;
    }
    if (def->op == IL_A_SUB && (def->type & TY_KIND_MASK) == TY_INTEGER &&
        def->child->next->op == IL_CONST) {
        g_cur_loop->lstep = (int)(0U - (unsigned int)def->child->next->val);
        return;
    }
    if (def->op == IL_ASSIGN && (def->type & TY_KIND_MASK) == TY_INTEGER) {
        lhs = def->child;
        rhs = lhs->next;
        if (rhs->op == IL_ADD) {
            if (STEP_USES_TARGET(lhs, rhs->child) &&
                rhs->child->next->op == IL_CONST) {
                g_cur_loop->lstep = rhs->child->next->val;
                return;
            }
            if (STEP_USES_TARGET(lhs, rhs->child->next) &&
                rhs->child->op == IL_CONST) {
                g_cur_loop->lstep = rhs->child->val;
                return;
            }
            g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
            return;
        }
        // VC6 builds the originals of R04 to R13 only with the right operand
        // read through lhs here. Through rhs, each has 292 bytes, not 290.
        if (lhs->next->op == IL_SUB) {
            if (STEP_USES_TARGET(lhs, rhs->child) &&
                rhs->child->next->op == IL_CONST) {
                g_cur_loop->lstep =
                    (int)(0U - (unsigned int)rhs->child->next->val);
                return;
            }
            g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
            return;
        }
        g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
        return;
    }
    g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
}

void SHC_CDECL special_change(void)
{
    const func_info *function;
    short i;

    function = &g_symtab[g_func_node->symx].info->function;
    if (function->nparams == 2) {
        for (i = 0; i < 2; i++) {
            if ((g_symtab[function->params[i]].type & TY_BASE_MASK) !=
                TY_POINTER) {
                return;
            }
        }
        special_change_body(g_func_node->child);
    }
}

void SHC_CDECL flatten_single_trip_loops(loop_rec *loop)
{
    il_node *body;

    if (loop->child != 0) {
        flatten_single_trip_loops(loop->child);
    }
    if (loop->next != 0) {
        flatten_single_trip_loops(loop->next);
    }
    if (loop->repet == 1) {
        if (loop->node->op == IL_DO ||
            (g_has_goto == 0 && (loop->flag & LOOP_INIT_BEFORE_PARENT) == 0)) {
            // The originals test IL_DO and IL_WHILE separately, with one
            // body. With one test, 13 of VC4.1's 122 bytes differ, and 76 of
            // VC6's.
            if (loop->node->op == IL_DO) {
                body = loop->node->child;
            } else if (loop->node->op == IL_WHILE) {
                body = loop->node->child;
            } else {
                body = loop->node->child->next;
            }
            body = copy_tree(COPY_SUBTREE, body);
            replace_and_free_node(loop->node, body);
            g_loops_flattened = 1;
        }
    }
}

void SHC_CDECL scan_derived_induction_expr(il_node *node, il_node *copy)
{
    // VC4.1 builds its originals only with the locals in these orders: R32's
    // with no factor, whose part rhs takes. In one order for all, 699 of R10's
    // and R01's 949 bytes differ. R03's has 993 bytes for 989, and 14 of R32's
    // differ. VC6 has no rhs.
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5101)
    il_node *child;
    unsigned char cast_type;
    il_node *copy_child;
#elif SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    il_node *child;
    il_node *copy_child;
#else
    il_node *copy_child;
    il_node *child;
#endif
#if SHC_VC4 && SHC_RELEASE == 5103
    il_node *rhs;
#endif
    char dst_rank;
    char src_rank;
    il_node *lhs;
#if !SHC_VC6 && !(SHC_VC4 && SHC_RELEASE == 5103)
    il_node *rhs;
#endif
    il_node *iv_operand;
    il_node *copy_operand;
    il_node *multiplier;
#if !(SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032))
    il_node *factor;
#endif

    copy_child = copy->child;
    for (child = node->child; child != 0;
         child = child->next, copy_child = copy_child->next) {
        scan_derived_induction_expr(child, copy_child);
    }

    switch (node->op) {
    case IL_ID:
        record_induction_use(node, copy);
        break;
    // IL_CAST, the last case, jumps back here, as in the originals. With
    // case IL_CAST in this place, VC6's builds are 1 to 5 bytes shorter.
    // VC4.1 builds either.
    check_cast:
        // A cast between integer or pointer types, ranked above NO_RANK and up
        // to WORD_RANK, keeps its operand's ivno when it widens or gives a
        // word. It keeps it too when it keeps the width, unless it turns
        // unsigned into signed.
        dst_rank = node_type_rank(node);
        src_rank = node_type_rank(node->child);
        if (dst_rank > NO_RANK && dst_rank <= WORD_RANK && src_rank > NO_RANK &&
            src_rank <= WORD_RANK) {
            if (dst_rank == WORD_RANK || dst_rank > src_rank) {
                node->ivno = node->child->ivno;
                break;
            }
#if defined(SHC_SATURN) || defined(SHC_SF3)
            if (src_rank > dst_rank && (shcmdl_iv_rules() & 1) != 0) {
                node->ivno = node->child->ivno;
                break;
            }
#endif
            if (dst_rank == src_rank) {
#if !(SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5101))
                unsigned char cast_type;
#endif
                cast_type = node->type;
                if (((cast_type & TY_KIND_MASK) == TY_INTEGER &&
                     (cast_type & TY_UNSIGNED) != 0) ||
                    IS_UNSIGNED_INTEGER(cast_type) ==
                        IS_UNSIGNED_INTEGER(node->child->type)) {
                    node->ivno = node->child->ivno;
                    break;
                }
            }
            node->ivno = 0;
        } else {
            node->ivno = 0;
        }
        break;

    case IL_MUL:
        if (node->child->next->op == IL_CONST &&
            is_const_value(node->child->next, 0,
                           (signed char)node->child->next->type) != 0) {
            node->flag2 |= IL_IV_ZERO_FACTOR;
            copy->flag2 |= IL_IV_ZERO_FACTOR;
        }
        // fall through
    case IL_ADD:
    case IL_SUB:
        if ((node->type & TY_BASE_MASK) == TY_FLOAT ||
            (node->type & TY_BASE_MASK) == TY_DOUBLE) {
            break;
        }
        lhs = node->child;
        if (lhs->ivno != 0 && lhs->next->ivno != 0) {
            break;
        }
        if ((lhs->ivno != 0 && g_cur_loop->lpnumber <= lhs->next->invno) ||
            (lhs->next->ivno != 0 && g_cur_loop->lpnumber <= lhs->invno)) {
#if defined(SHC_SF3)
            if (shcmdl_iv_addr_stop(node, lhs->ivno == 0 ? lhs : lhs->next)) {
                return;
            }
#endif
            iv_operand = (lhs->ivno != 0) ? lhs : lhs->next;
            // copy_tree clears ivno in the copy below its root, so
            // copy_operand falls back to copy->child->next when neither copy
            // operand has one. link_derived_induction indexes g_iv_table by
            // node's ivno either way.
            copy_operand =
                (copy->child->ivno != 0) ? copy->child : copy->child->next;
            link_derived_induction(node, iv_operand, copy, copy_operand);
            if (node->op == IL_SUB && node->child->next->ivno != 0) {
                if (g_iv_table[node->ivno].uses->incr_expr != 0) {
                    free_node(g_iv_table[node->ivno].uses->incr_expr);
                    g_iv_table[node->ivno].uses->incr_expr = 0;
                } else {
                    g_iv_table[node->ivno].uses->incr_expr =
                        make_node(IL_MINUS, (signed char)node->type, 0, 0, 0);
                }
                // An invariant minus the use, as in k - i, reverses the loop
                // test, and sign_adj takes REVERSED_COMPARISON for it. Through
                // R04, a second reversal, as in k - (j - i), adds it again. An
                // IL_LT or IL_LE test then becomes IL_AND or IL_OR, and an
                // IL_GT or IL_GE test 0x62 or 0x63, which no operator has.
                // From R08 on, a second reversal takes it back to 0.
#if SHC_RELEASE >= 5108
                if (g_loop_test->op == IL_LT || g_loop_test->op == IL_LE) {
                    if (g_iv_table[node->ivno].uses->sign_adj != 0) {
                        g_iv_table[node->ivno].uses->sign_adj -=
                            REVERSED_COMPARISON;
                    } else {
                        g_iv_table[node->ivno].uses->sign_adj =
                            REVERSED_COMPARISON;
                    }
                } else if (g_loop_test->op == IL_GT ||
                           g_loop_test->op == IL_GE) {
                    if (g_iv_table[node->ivno].uses->sign_adj != 0) {
                        g_iv_table[node->ivno].uses->sign_adj +=
                            REVERSED_COMPARISON;
                    } else {
                        g_iv_table[node->ivno].uses->sign_adj =
                            -REVERSED_COMPARISON;
                    }
                }
#else
                if (g_loop_test->op == IL_LT || g_loop_test->op == IL_LE) {
                    g_iv_table[node->ivno].uses->sign_adj +=
                        REVERSED_COMPARISON;
                } else if (g_loop_test->op == IL_GT ||
                           g_loop_test->op == IL_GE) {
                    g_iv_table[node->ivno].uses->sign_adj -=
                        REVERSED_COMPARISON;
                }
#endif
                g_iv_negated_count++;
            }
            if (node->op == IL_MUL) {
                lhs = node->child;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
                rhs = (lhs->ivno != 0) ? lhs->next : lhs;
                iv_operand = (lhs->ivno != 0) ? lhs : lhs->next;
                add_induction_factor(iv_operand, rhs);
#else
                factor = (lhs->ivno != 0) ? lhs->next : lhs;
                iv_operand = (lhs->ivno != 0) ? lhs : lhs->next;
                add_induction_factor(iv_operand, factor);
#endif
            }
#if SHC_RELEASE >= 5103
            // From R03 on, an unsigned sum or difference can wrap, and while
            // special_change is off it can't replace the loop test.
            if ((node->op == IL_ADD || node->op == IL_SUB) &&
                (node->type & TY_UNSIGNED) != 0 &&
                (g_cmn_info->aggressive & SHCMDL_AGGRESSIVE_SPECIAL_CHANGE) ==
                    0) {
                g_iv_table[node->ivno].uses->reject_test = 1;
            }
#endif
            g_iv_table[node->ivno].uses->block = g_iv_cur_block;
            return;
        }
        break;

    case IL_SL:
        if ((node->type & TY_BASE_MASK) == TY_FLOAT ||
            (node->type & TY_BASE_MASK) == TY_DOUBLE) {
            break;
        }
        lhs = node->child;
        if (lhs->ivno != 0 && lhs->next->op == IL_CONST) {
            link_derived_induction(node, lhs, copy, copy->child);
            // VC6 builds the originals of R04 and later only with the
            // constant tested through node: through rhs, 2 bytes differ.
            // VC4.1 builds its originals only through rhs: through node,
            // R10's to R03's differ in 9 to 284 bytes.
#if SHC_VC6
            multiplier = copy_tree(
                COPY_SUBTREE,
                (node->child->next->op == IL_CONST) ? node->child->next : 0);
#else
            rhs = node->child->next;
            multiplier =
                copy_tree(COPY_SUBTREE, (rhs->op == IL_CONST) ? rhs : 0);
#endif
            multiplier->val = shift_to_power_of_two(multiplier->val);
            iv_operand = (node->child->ivno != 0) ? node->child : 0;
            if (multiplier != 0 && iv_operand != 0) {
                add_induction_factor(iv_operand, multiplier);
            }
            g_iv_table[node->ivno].uses->block = g_iv_cur_block;
        }
        break;

    case IL_CAST:
        goto check_cast;
    }
}

void SHC_CDECL find_loop_induction(il_node *node)
{
    il_node *init_def;
    il_node *step_def;
    node_list *step_cell;
    il_node *child;
    int found;
    dutbl *use;
    node_list *link;
    il_node *def;
    short def_block;
    bblock *header;
    int bit;
    unsigned int dominators;

    for (child = node->child; child != 0; child = child->next) {
        find_loop_induction(child);
    }

    found = 0;
    // The native build starts the pair and step_cell at null, for the test
    // after the scan.
#if !defined(_MSC_VER)
    init_def = 0;
    step_def = 0;
    step_cell = 0;
#endif
    if (node->cmnexp == 0 || node->cmnexp->duptr == 0) {
        return;
    }
    use = node->cmnexp->duptr;
    if (!LOOP_HAS_DEF_PAIR(use)) {
        return;
    }
    for (link = use->links; link != 0; link = link->next) {
        def = link->node;
        def_block = def->duptr->block->number;
        header = g_cur_loop->start;
        // VC6 builds the originals of R04 to R13 only with the loop's start
        // read again here. Through header, 9 of 506 bytes differ.
        if (def_block < g_cur_loop->start->number) {
            if ((found & LOOP_FOUND_INIT) != 0) {
                g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                break;
            }
            bit = def_block - 1;
            dominators = header->domlst[bit / 32];
            if ((dominators & (1U << (bit % 32))) != 0) {
                found |= LOOP_FOUND_INIT;
                init_def = def;
            } else {
                g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                found &= ~LOOP_FOUND_INIT;
                break;
            }
        } else if (def_block >= header->number &&
                   def_block <= g_cur_loop->exit->number &&
                   (def->flag & IL_REDEFINITION) == 0) {
            if ((found & LOOP_FOUND_STEP) == 0) {
                found |= LOOP_FOUND_STEP;
                step_def = link->node;
                if (step_def_unusable(step_def) != 0) {
                    g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                    break;
                }
                if (step_can_be_bypassed(link) != 0) {
                    g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                    break;
                }
                step_cell = link;
            } else {
                g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                break;
            }
        }
    }
#if !defined(_MSC_VER)
    // LOOP_FOUND_STEP is set before step_def_unusable and
    // step_can_be_bypassed judge the step, so a refused step leaves
    // step_cell unset. The native build returns here. With an initializer
    // found, the original goes on, reads step_cell unset, and passes the
    // refused pair to read_loop_initial_value and read_loop_step.
    if (step_cell == 0) {
        return;
    }
#endif
    if ((found & LOOP_FOUND_INIT) != 0 && (found & LOOP_FOUND_STEP) != 0) {
        if (g_cur_loop->fath != 0 &&
            g_cur_loop->fath->start->number >
                init_def->cmnexp->duptr->block->number) {
            g_cur_loop->flag |= LOOP_INIT_BEFORE_PARENT;
        }
        if (((g_cur_loop->flag & LOOP_TEST_AT_ENTRY) != 0 &&
             step_cell->node->duptr->block->number !=
                 g_cur_loop->start->number) ||
            ((g_cur_loop->flag & LOOP_TEST_AT_EXIT) != 0 &&
             step_cell->node->duptr->block->number !=
                 g_cur_loop->exit->number)) {
            g_cur_loop->init_def = init_def;
            g_cur_loop->step_def = step_def;
        }
        read_loop_initial_value(init_def);
        read_loop_step(step_def);
    }
}

int SHC_CDECL path_avoids_block(bblock *block, short avoid_num,
                                short target_num)
{
    block_list *edge;
    int found;

    found = 0;
    for (edge = block->suclst; edge != 0; edge = edge->next) {
        if (edge->block->number >= g_cur_loop->start->number &&
            edge->block->number <= g_cur_loop->exit->number &&
            avoid_num != edge->block->number &&
            (edge->block->flag & BB_BYPASS_VISITED) == 0) {
            if (target_num == edge->block->number) {
                return 1;
            }
            if (target_num != block->number) {
                block->flag |= BB_BYPASS_VISITED;
            }
            found = path_avoids_block(edge->block, avoid_num, target_num);
            if (found != 0) {
                break;
            }
        }
    }
    return found;
}

int SHC_CDECL step_def_unusable(il_node *step)
{
    // VC4.1 builds its originals only with counter->cmnexp->duptr read
    // twice, the first time through a volatile pointer: from R04's spelling,
    // the function has 243 bytes for 245. VC6 builds the originals of R04
    // and later only from that spelling: from VC4.1's, it has 213 bytes for
    // 201.
#if !SHC_VC4
    dutbl *use;
#endif
    il_node *target;
    il_node *counter;
    node_list *link;
    short def_block;
    il_node *other;

    target = get_increment_target(step);
    if (target != 0) {
        if (step->op == IL_ASSIGN) {
            counter = step->child->next;
            if (counter->op == IL_ADD) {
                if (target->nleaf == counter->child->nleaf) {
                    counter = counter->child;
                } else {
                    counter = counter->child->next;
                }
            } else if (counter->op == IL_SUB) {
                counter = counter->child;
            } else {
                return 1;
            }
        } else {
            counter = step->child;
        }

#if !SHC_VC4
        use = counter->cmnexp ? counter->cmnexp->duptr : 0;
        if (use != 0 &&
            !(counter->cmnexp && counter->cmnexp->duptr && !use->links)) {
            for (link = use->links; link != 0; link = link->next) {
#else
        if (counter->cmnexp &&
            ((const volatile il_node *)counter->cmnexp)->duptr &&
            !(counter->cmnexp && counter->cmnexp->duptr &&
              !counter->cmnexp->duptr->links)) {
            for (link = counter->cmnexp->duptr->links; link != 0;
                 link = link->next) {
#endif
                other = link->node;
                def_block = other->duptr->block->number;
                if (def_block >= g_cur_loop->start->number &&
                    def_block <= g_cur_loop->exit->number &&
                    (other->flag & IL_REDEFINITION) == 0 &&
                    (IS_INC_DEC(other->op) || IS_ASSIGNMENT(other->op)) &&
                    other != step) {
                    return 1;
                }
            }
            return 0;
        }
        return 1;
    }
    return 1;
}
