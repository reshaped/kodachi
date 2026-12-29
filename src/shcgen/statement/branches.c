// The if, do and while statements.
#include "shcgen_cache.h"
#include "shcgen_frame.h"
#include "shcgen_ilb.h"
#include "shcgen_io.h"
#include "shcgen_statement.h"
#include "shcgen_tree.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

void SHC_CDECL generate_if_statement(shcgen_node *stmt)
{
    short false_label;
    short end_label;
    shcgen_node *cond;
    shcgen_node *then_node;
    shcgen_node *else_node;
    shcgen_node *child;

    cond = read_ilb_tree(0, g_ilb_file);
    if (cond == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn, stmt->line,
                             stmt->listno, 0);
    }
    false_label = make_new_label_number();
    generate_statement_expression(cond, 0, false_label);
    // The else statement starts from what the condition leaves. The join at
    // the end needs no reset here: generate_statement makes one after every
    // control statement.
    save_register_contents();
    if (SHCGEN_TRACK_PR(g_request)) {
        push_fpscr_pr_state();
    }

    cond = stmt->child;
    SHCGEN_CUT_TO_LEAF(cond, SHCGEN_IL_CONST, child);

    then_node = read_ilb_node(g_ilb_file);
    if (then_node == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn, stmt->line,
                             stmt->listno, 0);
    }
    generate_statement(then_node);

    then_node = SHCGEN_SECOND_CHILD(stmt);
    SHCGEN_CUT_TO_LEAF(then_node, SHCGEN_IL_CONST, child);

    else_node = read_ilb_node(g_ilb_file);
    if (else_node == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn, stmt->line,
                             stmt->listno, 0);
    }
    if (else_node->op == SHCGEN_IL_EMPTY) {
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, false_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
    } else {
        end_label = make_new_label_number();
#if defined(SHC_SF3)
        SHCGEN_EMIT_STATEMENT_JUMP_BIT(end_label, 32);
#else
        SHCGEN_EMIT_STATEMENT_JUMP(end_label);
#endif
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, false_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
        invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
        restore_register_contents();
        if (SHCGEN_TRACK_PR(g_request)) {
            restore_fpscr_pr_state();
        }
        generate_statement(else_node);
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, end_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
        else_node = nth_operand(stmt, 3);
    }
    drop_saved_register_contents();
    if (SHCGEN_TRACK_PR(g_request)) {
        pop_fpscr_pr_state();
    }
    unlink_and_free_subtree(else_node);
    unlink_and_free_subtree(then_node);
    unlink_and_free_subtree(cond);
    stmt->child = 0;
}

void SHC_CDECL generate_do_statement(shcgen_node *stmt)
{
    short top_label;
    short saved_break_label;
    short saved_continue_label;
    shcgen_node *body;
    shcgen_node *cond;
    shcgen_node *condition_root;

    top_label = make_new_label_number();
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, top_label,
                      (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    saved_break_label = g_break_label;
    saved_continue_label = g_continue_label;
    g_break_label = 0;
    g_continue_label = 0;
    invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    if (SHCGEN_TRACK_PR(g_request)) {
        g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;
    }

    if ((body = read_ilb_node(g_ilb_file)) == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn, stmt->line,
                             stmt->listno, 0);
    }
#if defined(SHC_SF3)
    SHCGEN_LOOP_BODY_ENTER();
#endif
    generate_statement(body);
#if defined(SHC_SF3)
    SHCGEN_LOOP_BODY_LEAVE();
#endif

    body = stmt->child;
    SHCGEN_CUT_TO_LEAF(body, SHCGEN_IL_CONST, cond);

    cond = read_ilb_tree(0, g_ilb_file);
    if (cond == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn, stmt->line,
                             stmt->listno, 0);
    }
    // A continue in the body made this label, so control can reach the
    // condition from there too.
    if (g_continue_label != 0) {
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, g_continue_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
        if (SHCGEN_TRACK_PR(g_request)) {
            g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;
        }
        invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    }
    generate_statement_expression(cond, top_label, 0);
    condition_root = SHCGEN_SECOND_CHILD(stmt);
    if (g_break_label != 0) {
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, g_break_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
    }
    g_break_label = saved_break_label;
    g_continue_label = saved_continue_label;
    unlink_and_free_subtree(condition_root);
    unlink_and_free_subtree(body);
    stmt->child = 0;
}

void SHC_CDECL generate_while_statement(shcgen_node *stmt)
{
    short cond_label;
    short top_label;
    short saved_break_label;
    short saved_continue_label;
    shcgen_node *body;
    shcgen_node *cond;

    body = read_ilb_node(g_ilb_file);
    if (body == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn, stmt->line,
                             stmt->listno, 0);
    }
    cond_label = make_new_label_number();
#if defined(SHC_SF3)
    SHCGEN_EMIT_STATEMENT_JUMP_BIT(cond_label, 64);
#else
    SHCGEN_EMIT_STATEMENT_JUMP(cond_label);
#endif

    saved_break_label = g_break_label;
    saved_continue_label = g_continue_label;
    g_break_label = 0;
    g_continue_label = cond_label;
    top_label = make_new_label_number();
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, top_label,
                      (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    if (SHCGEN_TRACK_PR(g_request)) {
        g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;
    }
#if defined(SHC_SF3)
    SHCGEN_LOOP_BODY_ENTER();
#endif
    generate_statement(body);
#if defined(SHC_SF3)
    SHCGEN_LOOP_BODY_LEAVE();
#endif

    body = stmt->child;
    SHCGEN_CUT_TO_LEAF(body, SHCGEN_IL_NULL, cond);

    cond = read_ilb_tree(0, g_ilb_file);
    if (cond == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn, stmt->line,
                             stmt->listno, 0);
    }
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, cond_label,
                      (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    if (SHCGEN_TRACK_PR(g_request)) {
        g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;
    }
    generate_statement_expression(cond, top_label, 0);
    if (g_break_label != 0) {
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, g_break_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
    }
    g_break_label = saved_break_label;
    g_continue_label = saved_continue_label;
    unlink_and_free_subtree(cond);
    unlink_and_free_subtree(body);
    stmt->child = 0;
}
