// The for statement, whose parts are generated in the order ILB stores them.
#include "shcgen_cache.h"
#include "shcgen_ilb.h"
#include "shcgen_io.h"
#include "shcgen_statement.h"
#include "shcgen_tree.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

void SHC_CDECL generate_for_statement(shcgen_node *stmt)
{
    shcgen_node *init;
    shcgen_node *body;
    shcgen_node *step;
    shcgen_node *cond;
    shcgen_node *child;
    short cond_label;
    short body_label;
    short saved_break;
    short saved_continue;

    init = read_ilb_tree(0, g_ilb_file);
    if (init == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn,
                             (unsigned int)stmt->line, stmt->listno, 0);
    }
    if (init->op != SHCGEN_IL_NULL) {
        generate_statement_expression(init, 0, 0);
    }
    init = stmt->child;
    SHCGEN_CUT_TO_LEAF(init, SHCGEN_IL_CONST, child);
    cond_label = make_new_label_number();
#if defined(SHC_SF3)
    SHCGEN_EMIT_STATEMENT_JUMP_BIT(cond_label, 8);
#else
    SHCGEN_EMIT_STATEMENT_JUMP(cond_label);
#endif
    body_label = make_new_label_number();
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, body_label,
                      (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    // The body's label, the continue label and the test's label each join
    // paths that may leave the register cache and FPSCR.PR different, so each
    // forgets both. The break label doesn't: generate_statement forgets both
    // after the loop.
    if (SHCGEN_TRACK_PR(g_request)) {
        g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;
    }
    saved_break = g_break_label;
    saved_continue = g_continue_label;
    g_break_label = 0;
    g_continue_label = 0;
    if ((child = read_ilb_node(g_ilb_file)) == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn,
                             (unsigned int)stmt->line, stmt->listno, 0);
    }
#if defined(SHC_SF3)
    SHCGEN_LOOP_BODY_ENTER();
#endif
    generate_statement(child);
#if defined(SHC_SF3)
    SHCGEN_LOOP_BODY_LEAVE();
#endif
    body = SHCGEN_SECOND_CHILD(stmt);
    SHCGEN_CUT_TO_LEAF(body, SHCGEN_IL_NULL, child);
    if (g_continue_label != 0) {
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, g_continue_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
        invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
        if (SHCGEN_TRACK_PR(g_request)) {
            g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;
        }
    }
    child = read_ilb_tree(0, g_ilb_file);
    if (child == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn,
                             (unsigned int)stmt->line, stmt->listno, 0);
    }
    if (child->op != SHCGEN_IL_NULL) {
        generate_statement_expression(child, 0, 0);
    }
    step = nth_operand(stmt, 3);
    SHCGEN_CUT_TO_LEAF(step, SHCGEN_IL_CONST, child);
    cond = read_ilb_tree(0, g_ilb_file);
    if (cond == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn,
                             (unsigned int)stmt->line, stmt->listno, 0);
    }
    invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    if (SHCGEN_TRACK_PR(g_request)) {
        g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;
    }
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, cond_label,
                      (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    if (cond->op != SHCGEN_IL_NULL) {
        generate_statement_expression(cond, body_label, 0);
    } else {
#if defined(SHC_SF3)
        SHCGEN_EMIT_STATEMENT_JUMP_BIT(body_label, 16);
#else
        SHCGEN_EMIT_STATEMENT_JUMP(body_label);
#endif
    }
    if (g_break_label != 0) {
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, g_break_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
    }
    g_break_label = saved_break;
    g_continue_label = saved_continue;
    unlink_and_free_subtree(cond);
    unlink_and_free_subtree(step);
    unlink_and_free_subtree(body);
    unlink_and_free_subtree(init);
    stmt->child = 0;
}
