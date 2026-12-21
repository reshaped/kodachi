// The countdown's check of g_dt_loop, which hands a loop that passes to
// rewrite_loop_count_down.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"

void SHC_CDECL convert_loop_to_decrement_test(il_node *test)
{
    il_node *init_def;
    il_node *test_var;
    il_node *step_def;
    il_node *expr;
    node_list *link;
    bblock *block;
    short block_number;
    int found;
    char mode;

#if !defined(_MSC_VER)
    // Two definitions can reach test_var without being an initializer and a
    // step. init_def or step_def is then unset when the walk below reads it.
    // The native build starts both at null, and returns before the walk.
    init_def = 0;
    step_def = 0;
    mode = COUNTDOWN_REJECT;
#endif

    if ((g_debug_flags & SHCMDL_DEBUG_LOOP_TRANSFORMS) != 0) {
        printf(TRACE_DT_OPT_START_LINE);
        dump_loop_table(g_loop_tree);
        dump_loop_tree_titled(g_dt_loop, TRACE_DT_OPT_START);
        dump_block_table(g_f_chain, TRACE_DT_OPT_START);
    }
    test_var = test->child;
    found = 0;
    if (test_var != 0 && test_var->cmnexp != 0 &&
        test_var->cmnexp->duptr != 0 &&
        LOOP_HAS_DEF_PAIR(test_var->cmnexp->duptr)) {
        // The walk for other references starts at the preheader, so an
        // initializer above it rules the countdown out.
        for (link = test_var->cmnexp->duptr->links; link != 0;
             link = link->next) {
            block_number = link->node->duptr->block->number;
            if (block_number < g_dt_loop->start->number) {
                if (block_number < g_dt_loop->pre->number) {
                    return;
                }
                if ((found & LOOP_FOUND_INIT) != 0) {
                    g_dt_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                    break;
                }
                found |= LOOP_FOUND_INIT;
                init_def = link->node;
            } else if (block_number >= g_dt_loop->start->number &&
                       block_number <= g_dt_loop->exit->number &&
                       (link->node->flag & IL_REDEFINITION) == 0) {
                if ((found & LOOP_FOUND_STEP) != 0) {
                    g_dt_loop->flag |= LOOP_SKIP_COUNTED_UNROLL;
                    break;
                }
                found |= LOOP_FOUND_STEP;
                step_def = link->node;
                // A comma gives its right operand's value, so climb the commas
                // the step ends to see whether its value is thrown away.
                expr = step_def;
                while (expr->parent->op == IL_COMMA &&
                       operand_index(expr) == 2) {
                    expr = expr->parent;
                }
                if (expr->parent->op == IL_BLOCK) {
                    step_def->flag2 |= IL_UNUSED_STEP_RESULT;
                }
            }
        }
#if !defined(_MSC_VER)
        if (init_def == 0 || step_def == 0) {
            return;
        }
#endif
        for (block = g_dt_loop->pre; block->number <= g_dt_loop->exit->number;
             block = block->f_next) {
            mode =
                block_has_no_other_var_ref(block, step_def, init_def, test_var);
            if (mode == COUNTDOWN_REJECT) {
                return;
            }
        }
        if ((step_def->flag2 & IL_UNUSED_STEP_RESULT) == 0) {
            return;
        }
        // A break can leave on any trip. Only an exit through the test leaves
        // the counter at the bound, for the restore to give it.
        for (link = step_def->cmnexp->duptr->links; link != 0;
             link = link->next) {
            block_number = link->node->duptr->block->number;
            if (block_number > g_dt_loop->exit->number ||
                block_number < g_dt_loop->start->number) {
                if ((g_dt_loop->flag & LOOP_HAS_BREAK) != 0) {
                    mode = COUNTDOWN_REJECT;
                    break;
                }
                mode = COUNTDOWN_RESTORE;
            }
        }
        // negate_step_operator flips an increment's or a compound
        // assignment's operator, and has nothing to flip in a plain
        // assignment.
        if (step_def->op == IL_ASSIGN) {
            mode = COUNTDOWN_REJECT;
        }
        if (mode != COUNTDOWN_REJECT) {
            rewrite_loop_count_down(test, step_def, init_def, mode);
        }
    }
    if ((g_debug_flags & SHCMDL_DEBUG_LOOP_TRANSFORMS) != 0) {
        printf(TRACE_DT_OPT_END_LINE);
        dump_loop_table(g_loop_tree);
        dump_loop_tree_titled(g_dt_loop, TRACE_DT_OPT_END);
        dump_block_table(g_f_chain, TRACE_DT_OPT_END);
    }
}
