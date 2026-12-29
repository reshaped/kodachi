// Loop-invariant motion and the trip counts of counted loops, with the moved
// bound and the gotos that unrolling builds from them.
#include <limits.h>

#include "shcmdl_loop.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

// The step's magnitude in make_unrolled_limit and trip_span_covers_step.
// VC4.1 builds its originals only from the signed conditional: from the
// unsigned one, make_unrolled_limit has 196 bytes for 198, and 108 of
// trip_span_covers_step's 164 bytes differ. VC6 builds its originals from
// either, and the unsigned one negates INT_MIN without overflow.
#if SHC_VC4
#define UNROLL_STEP_MAGNITUDE(x) ((x) < 0 ? -(x) : (x))
#else
#define UNROLL_STEP_MAGNITUDE(x)                                               \
    ((x) < 0 ? 0U - (unsigned int)(x) : (unsigned int)(x))
#endif

// The step's magnitude in compute_loop_trip_count. VC4.1 builds its originals
// only from abs(): from the unsigned conditional, which VC6's take, the
// function has 812 bytes for 840. abs() leaves INT_MIN as it is, which the
// cast makes 0x80000000. The unsigned conditional gives the same without
// negating INT_MIN, which C leaves undefined.
#if SHC_VC4
#define TRIP_STEP_MAGNITUDE(step) ((unsigned int)abs(step))
#else
#define TRIP_STEP_MAGNITUDE(step)                                              \
    ((step) < 0 ? 0U - (unsigned int)(step) : (unsigned int)(step))
#endif

void SHC_CDECL hoist_loop_invariants(loop_rec *loop)
{
    bblock *block;

    if (loop->child != 0) {
        hoist_loop_invariants(loop->child);
    }
    if (loop->next != 0) {
        hoist_loop_invariants(loop->next);
    }
    g_cur_loop = loop;
    for (block = loop->start; block != g_cur_loop->exit->bn_next;
         block = block->bn_next) {
        if (block->f_next != 0) {
            hoist_invariants_in_block(block);
        }
    }
}

void SHC_CDECL hoist_invariants_in_tree(il_node *node)
{
    il_node *ch;
    node_list *du_link;
    loop_rec *lp;
    il_node *ref;
    // VC4.1 builds R10's original only with ty declared first: in the other
    // order, 16 of 1018 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5010
    int ty;
    il_node *tmp;
#else
    il_node *tmp;
    int ty;
#endif
    il_node *asgn;
    il_node *tmp_copy;
    short def_blk;

    for (ch = node->child; ch != 0; ch = ch->next) {
        hoist_invariants_in_tree(ch);
    }

    switch (node->op) {
    case IL_ID:
        if (node->duptr != 0 && node->invno == 0) {
            for (du_link = node->duptr->links; du_link != 0;
                 du_link = du_link->next) {
                def_blk = du_link->node->duptr->block->number;
                if (g_cur_loop->start->number > def_blk ||
                    g_cur_loop->exit->number <
                        du_link->node->cmnexp->duptr->block->number) {
                    lp = g_cur_loop;
                    while (lp != 0 && lp->fath != 0) {
                        if (lp->fath->start->number <= def_blk &&
                            lp->fath->exit->number >= def_blk) {
                            break;
                        }
                        lp = lp->fath;
                    }
                    if (node->invno != 0) {
                        if (node->invno > lp->lpnumber) {
                            node->invno = (char)lp->lpnumber;
                        }
                    } else {
                        node->invno = (char)lp->lpnumber;
                    }
                } else {
                    node->invno = 0;
                    break;
                }
            }
            for (ref = node->refchn; ref != 0; ref = ref->refchn) {
                ref->invno = node->invno;
            }
        } else {
            if (TY_IS_ARRAY(node->type)) {
                lp = g_cur_loop;
                while (lp != 0 && lp->fath != 0) {
                    lp = lp->fath;
                }
                node->invno = (char)lp->brc;
            } else if (node->symx > 0 &&
                       g_symtab[node->symx].sclass <= SYM_BLOCK_STATIC) {
                if ((node->parent->op >= IL_CALL &&
                     node->parent->op <= IL_POD) ||
                    (node->parent->op >= IL_A_ADD &&
                     node->parent->op <= IL_ASSIGN)) {
                    g_cur_loop->flag |= LOOP_LICM_MEMORY_EFFECT;
                }
            }
        }
        break;

    case IL_CONST:
#if SHC_VC4 && SHC_RELEASE == 5101
    {
        // VC4.1 builds R01's original only with a lp of the case's own: with
        // the function's, 36 of 1010 bytes differ.
        loop_rec *lp;
#endif
        lp = g_cur_loop;
        while (lp != 0 && lp->fath != 0) {
            lp = lp->fath;
        }
        node->invno = (char)lp->brc;
        break;
#if SHC_VC4 && SHC_RELEASE == 5101
    }
#endif

    case IL_QUALIFY:
    case IL_B_QUALIFY:
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (shcmdl_iv_licm_pass(g_licm_pass, 1) == 0 &&
            ((node->type & TY_BASE_MASK) == TY_POINTER ||
             TY_IS_ARRAY(node->type))) {
#else
        if (g_licm_pass == 0 && ((node->type & TY_BASE_MASK) == TY_POINTER ||
                                 TY_IS_ARRAY(node->type))) {
#endif
            node->invno = node->child->invno;
        } else {
            node->invno = 0;
        }
        break;

    // The originals jump to copy_child for arrays and, in pass 0, for
    // structures. Writing the assignment here adds 36 bytes with VC4.1.
    // With VC6, 447 of 958 bytes differ.
    case IL_ASTER:
        if (TY_IS_ARRAY(node->type)) {
            goto copy_child;
        } else if (g_licm_pass == 0 && TY_IS_STRUCT(node->type)) {
            goto copy_child;
        } else {
            if (((node->parent->op >= IL_CALL && node->parent->op <= IL_POD) ||
                 (node->parent->op >= IL_A_ADD &&
                  node->parent->op <= IL_ASSIGN)) &&
                (node->type & TY_BASE_MASK) == TY_POINTER) {
                g_cur_loop->flag |= LOOP_LICM_MEMORY_EFFECT;
            }
            node->invno = 0;
        }
        break;

    case IL_CALL:
        g_cur_loop->flag |= LOOP_LICM_MEMORY_EFFECT;
        // fall through
    default:
        node->invno = 0;
        break;

    case IL_CAST:
    case IL_PLUS:
    case IL_MINUS:
    case IL_AMPER:
    case IL_NOT:
    case IL_CMPL:
    copy_child:
        node->invno = node->child->invno;
        break;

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
        if (node->child->invno > node->child->next->invno) {
            node->invno = node->child->next->invno;
        } else {
            node->invno = node->child->invno;
        }
        break;
    }

    // An odd g_licm_pass moves each invariant operand of a varying node to a
    // new temporary. The temporary is assigned in the preheader of the loop its
    // invno names. A leaf, a cast of a leaf and a double stay, as does every
    // operand in a loop of one trip.
    if ((g_licm_pass & 1) != 0 && node->invno == 0 && g_cur_loop->repet != 1) {
        for (ch = node->child; ch != 0; ch = ch->next) {
            if (ch->invno != 0 && ch->op != IL_ID && ch->op != IL_CONST &&
                !(ch->op == IL_CAST &&
                  (ch->child->op == IL_ID || ch->child->op == IL_CONST)) &&
                (ch->type & TY_BASE_MASK) != TY_DOUBLE &&
                g_cur_loop->lpnumber <= ch->invno) {
                if (TY_IS_ARRAY(ch->type)) {
                    ty = TY_POINTER;
                } else {
                    ty = (signed char)ch->type;
                }
                tmp = new_temp_id(ty);
                tmp->filn = ch->filn;
                tmp->line = ch->line;
                tmp->listno = ch->listno;
                replace_node(ch, tmp);
                asgn = new_node(IL_ASSIGN, ty);
                tmp_copy = copy_tree(COPY_NODE, tmp);
                asgn->child = tmp_copy;
                tmp_copy->parent = asgn;
                asgn->child->next = ch;
                ch->parent = asgn;
                // The originals store ch to tmp_copy->next twice. Without
                // the second store, VC4.1 has 4 bytes fewer in R10, R01 and
                // R03. In R26, R28 and R32, 50 bytes differ. With VC6, 127
                // of 958 bytes differ.
                tmp_copy->next = ch;
                insert_in_loop_preheader(g_loop_tree, ch, asgn);
            }
        }
    }
}

void SHC_CDECL hoist_invariants_in_block(bblock *block)
{
    node_list *stmt;

    for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
        hoist_invariants_in_tree(stmt->node);
    }
}

void SHC_CDECL insert_in_loop_preheader(loop_rec *loop, il_node *inv_node,
                                        il_node *assign_node)
{
    if (loop->child != 0) {
        insert_in_loop_preheader(loop->child, inv_node, assign_node);
    }
    if (loop->next != 0) {
        insert_in_loop_preheader(loop->next, inv_node, assign_node);
    }
    if (loop->lpnumber == inv_node->invno) {
        insert_before(loop->node, assign_node);
        append_list_item(&loop->pre->ilnode, assign_node);
        g_tree_changed = 1;
        clear_induction_marks(assign_node);
    }
}

void SHC_CDECL compute_loop_trip_counts(loop_rec *loop)
{
    bblock *test_block;
    il_node *test;

    if (loop->child != 0) {
        compute_loop_trip_counts(loop->child);
    }
    if (loop->next != 0) {
        compute_loop_trip_counts(loop->next);
    }
    g_cur_loop = loop;
    if ((loop->flag & LOOP_TRIP_BARRIERS) != 0) {
        return;
    }
    g_loop_init = 0;
    g_loop_limit = 0;
    test_block =
        (loop->flag & LOOP_TEST_AT_ENTRY) != 0 ? loop->start : loop->exit;
    test = test_block->ilnode->node;
    g_loop_test = test;
    if ((test->op == IL_LT || test->op == IL_GT || test->op == IL_LE ||
         test->op == IL_GE || test->op == IL_NE) &&
        (test->child->op == IL_ID ||
         (test->child->op == IL_CAST && test->child->child->op == IL_ID))) {
        find_loop_induction_in_block(test_block);
        read_loop_limit(test);
        compute_loop_trip_count(test);
    } else if ((loop->flag & LOOP_HAS_BREAK) == 0 && test->op == IL_CONST &&
               is_const_value(test, 0, (char)test->type) != 0 &&
               g_cur_loop->node->op == IL_DO) {
        g_cur_loop->repet = 1;
    }
}

il_node *SHC_CDECL make_unrolled_limit(il_node *limit_node, int type)
{
    il_node *factor;
    il_node *step_node;
    il_node *distance;
    il_node *expr;
    il_node *limit_copy;
    int step;

    factor = new_node(IL_CONST, TY_INT);
    factor->val = LOOP_UNROLL_FACTOR;
    if ((char)factor->type != (char)type) {
        factor = make_node(IL_CAST, (char)type, factor, 0, 0);
    }
    step_node = new_node(IL_CONST, TY_INT);
    step = g_cur_loop->lstep;
    step_node->val = (int)UNROLL_STEP_MAGNITUDE(step);
    if ((char)step_node->type != (char)type) {
        step_node = make_node(IL_CAST, (char)type, step_node, 0, 0);
    }
    distance = make_node(IL_MUL, (char)type, step_node, factor, 0);
    if (g_cur_loop->lstep > 0) {
        expr = new_node(IL_SUB, (char)type);
    } else {
        expr = new_node(IL_ADD, (char)type);
    }
    limit_copy = copy_tree(COPY_SUBTREE, limit_node);
    insert_parent(limit_copy, expr);
    distance->parent = expr;
    expr->child->next = distance;
    return expr;
}

char SHC_CDECL trip_span_covers_step(il_node *node)
{
    unsigned int span;
    char covers_step;
    int step;

    span = 0;
    covers_step = 0;
    switch (node->op) {
    case IL_LE:
        span = (unsigned int)g_loop_limit - (unsigned int)g_loop_init + 1U;
        break;
    case IL_NE:
    case IL_LT:
        span = (unsigned int)g_loop_limit - (unsigned int)g_loop_init;
        if (node->op == IL_NE && g_cur_loop->lstep < 0) {
            span = (unsigned int)g_loop_init - (unsigned int)g_loop_limit;
        }
        break;
    case IL_GT:
        span = (unsigned int)g_loop_init - (unsigned int)g_loop_limit;
        break;
    case IL_GE:
        span = (unsigned int)g_loop_init - (unsigned int)g_loop_limit + 1U;
        break;
    }
    step = g_cur_loop->lstep;
    if (span >= (unsigned int)UNROLL_STEP_MAGNITUDE(step)) {
        covers_step = 1;
    }
    return covers_step;
}

void SHC_CDECL find_loop_induction_in_block(bblock *block)
{
    node_list *stmt;

    for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
        find_loop_induction(stmt->node);
    }
}

void SHC_CDECL read_loop_limit(il_node *test_node)
{
    il_node *rhs;
    int comparison_type;
    unsigned int umin;
    unsigned int umax;

    rhs = test_node->child->next;
    if (rhs->op == IL_CONST && (rhs->type & TY_KIND_MASK) == TY_INTEGER) {
        g_loop_limit = rhs->val;
        comparison_type =
            (char)g_loop_test->child->type & (TY_SIZE_MASK | TY_UNSIGNED);
        switch (comparison_type) {
        case TY_CHAR:
            if (g_loop_limit < SCHAR_MIN || g_loop_limit > SCHAR_MAX) {
                g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                g_cur_loop->lstep = 0;
            } else {
                g_loop_limit = (signed char)g_loop_limit;
            }
            break;
        case TY_CHAR | TY_UNSIGNED:
            if (g_loop_limit < 0 || g_loop_limit > UCHAR_MAX) {
                g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                g_cur_loop->lstep = 0;
            } else {
                g_loop_limit = (unsigned char)g_loop_limit;
            }
            break;
        case TY_SHORT:
            if (g_loop_limit < SHRT_MIN || g_loop_limit > SHRT_MAX) {
                g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                g_cur_loop->lstep = 0;
            } else {
                g_loop_limit = (short)g_loop_limit;
            }
            break;
        case TY_SHORT | TY_UNSIGNED:
            if (g_loop_limit < 0 || g_loop_limit > USHRT_MAX) {
                g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                g_cur_loop->lstep = 0;
            } else {
                g_loop_limit = (unsigned short)g_loop_limit;
            }
            break;
        // An int or unsigned int bound is always in range. The original
        // tests it anyway, and these cases keep its jump table and
        // comparisons.
        case TY_INT:
        case TY_LONG:
            if (g_loop_limit < INT_MIN || g_loop_limit > INT_MAX) {
                g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                g_cur_loop->lstep = 0;
            }
            break;
        case TY_INT | TY_UNSIGNED:
        case TY_ULONG:
            umin = 0U;
            umax = UINT_MAX;
            if ((unsigned int)g_loop_limit < umin ||
                (unsigned int)g_loop_limit > umax) {
                g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                g_cur_loop->lstep = 0;
            }
            break;
        }
    } else {
        g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
        g_cur_loop->lstep = 0;
    }
}

void SHC_CDECL compute_loop_trip_count(il_node *test_node)
{
    int approaches_limit;
    unsigned int span;
    int step;

    if ((g_cur_loop->flag & LOOP_COUNT_BARRIERS) != 0) {
        return;
    }

    if (test_node->op == IL_LE || test_node->op == IL_GE) {
        if ((test_node->child->type & TY_UNSIGNED) != 0) {
            approaches_limit =
                ((g_cur_loop->lstep > 0 && test_node->op == IL_LE &&
                  (unsigned int)g_loop_init <= (unsigned int)g_loop_limit) ||
                 (g_cur_loop->lstep < 0 && test_node->op == IL_GE &&
                  (unsigned int)g_loop_init >= (unsigned int)g_loop_limit))
                    ? 1
                    : 0;
        } else {
            approaches_limit =
                ((g_cur_loop->lstep > 0 && test_node->op == IL_LE &&
                  g_loop_init <= g_loop_limit) ||
                 (g_cur_loop->lstep < 0 && test_node->op == IL_GE &&
                  g_loop_init >= g_loop_limit))
                    ? 1
                    : 0;
        }
    } else {
        if ((test_node->child->type & TY_UNSIGNED) != 0) {
            approaches_limit =
                ((g_cur_loop->lstep > 0 &&
                  (test_node->op == IL_LT || test_node->op == IL_NE) &&
                  (unsigned int)g_loop_init < (unsigned int)g_loop_limit) ||
                 (g_cur_loop->lstep < 0 &&
                  (test_node->op == IL_GT || test_node->op == IL_NE) &&
                  (unsigned int)g_loop_init > (unsigned int)g_loop_limit))
                    ? 1
                    : 0;
        } else {
            approaches_limit =
                ((g_cur_loop->lstep > 0 &&
                  (test_node->op == IL_LT || test_node->op == IL_NE) &&
                  g_loop_init < g_loop_limit) ||
                 (g_cur_loop->lstep < 0 &&
                  (test_node->op == IL_GT || test_node->op == IL_NE) &&
                  g_loop_init > g_loop_limit))
                    ? 1
                    : 0;
        }
    }

    if (approaches_limit != 0) {
        if (trip_span_covers_step(test_node) != 0) {
            // The count is span / |step| + 1, where a strict test's span is
            // one less. An != test reaches its bound only when |step| divides
            // the span. Otherwise the loop gets no count, and
            // LOOP_NE_STEP_REMAINDER tells convert_for_loops_to_do that its
            // first test passes.
            switch (test_node->op) {
            case IL_LT:
                span = (unsigned int)g_loop_limit - (unsigned int)g_loop_init;
                span--;
                g_cur_loop->repet =
                    (int)(span / TRIP_STEP_MAGNITUDE(g_cur_loop->lstep) + 1U);
                break;

            case IL_LE:
                span = (unsigned int)g_loop_limit - (unsigned int)g_loop_init;
                g_cur_loop->repet =
                    (int)(span / TRIP_STEP_MAGNITUDE(g_cur_loop->lstep) + 1U);
                break;

            case IL_GT:
                span = (unsigned int)g_loop_init - (unsigned int)g_loop_limit;
                span--;
                g_cur_loop->repet =
                    (int)(span / TRIP_STEP_MAGNITUDE(g_cur_loop->lstep) + 1U);
                break;

            case IL_GE:
                span = (unsigned int)g_loop_init - (unsigned int)g_loop_limit;
                g_cur_loop->repet =
                    (int)(span / TRIP_STEP_MAGNITUDE(g_cur_loop->lstep) + 1U);
                break;

            // VC6 builds the originals of R04 and later only with this case
            // last: first, 368 of 736 bytes differ. VC4.1 builds its
            // originals with it in either place.
            case IL_NE:
                step = g_cur_loop->lstep;
                if (step > 0) {
                    span =
                        (unsigned int)g_loop_limit - (unsigned int)g_loop_init;
                } else {
                    span =
                        (unsigned int)g_loop_init - (unsigned int)g_loop_limit;
                }
                g_cur_loop->repet =
                    (int)(span % (step > 0 ? (unsigned int)step
                                           : TRIP_STEP_MAGNITUDE(step)));
                if (g_cur_loop->repet == 0) {
                    step = g_cur_loop->lstep;
                    // VC6 builds the originals of R04 and later only with 1
                    // taken in each branch and one division: from span-- and
                    // a division in each branch, it has 704 bytes for 736.
                    // VC4.1 builds its originals only from the second: from
                    // the first, it has 824 bytes for 840.
#if SHC_VC6
                    if (step > 0) {
                        span = (unsigned int)g_loop_limit -
                               (unsigned int)g_loop_init - 1U;
                    } else {
                        span = (unsigned int)g_loop_init -
                               (unsigned int)g_loop_limit - 1U;
                    }
                    g_cur_loop->repet =
                        (int)(span / (step > 0 ? (unsigned int)step
                                               : TRIP_STEP_MAGNITUDE(step)) +
                              1U);
#else
                    if (step > 0) {
                        span = (unsigned int)g_loop_limit -
                               (unsigned int)g_loop_init;
                    } else {
                        span = (unsigned int)g_loop_init -
                               (unsigned int)g_loop_limit;
                    }
                    span--;
                    if (step > 0) {
                        g_cur_loop->repet =
                            (int)(span / (unsigned int)step + 1U);
                    } else {
                        g_cur_loop->repet =
                            (int)(span / TRIP_STEP_MAGNITUDE(step) + 1U);
                    }
#endif
                } else {
                    g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                    g_cur_loop->flag |= LOOP_NE_STEP_REMAINDER;
                    g_cur_loop->repet = 0;
                }
                break;

            default:
                g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                break;
            }
        } else {
            g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
            g_cur_loop->repet = 0;
        }
    } else {
        g_cur_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
        g_cur_loop->repet = 0;
    }
}

void SHC_CDECL replace_breaks_with_goto(il_node *node, short label_sym)
{
    il_node *ch;

    for (ch = node->child; ch != 0; ch = ch->next) {
        replace_breaks_with_goto(ch, label_sym);
    }
    if (node->op == IL_BREAK) {
        node->op = IL_GOTO;
        node->symx = label_sym;
    }
}
