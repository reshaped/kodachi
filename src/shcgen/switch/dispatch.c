// The switch statement, from its selector to its break label.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_crt.h"
#include "shcgen_frame.h"
#include "shcgen_ilb.h"
#include "shcgen_io.h"
#include "shcgen_psd.h"
#include "shcgen_reg_file.h"
#include "shcgen_request.h"
#include "shcgen_statement.h"
#include "shcgen_switch.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// g_request->case_mode: no -case option, or -case=table. The third value, 1, is
// -case=ifthen, which always gives the chain of compares.
#define CASE_AUTO 0
#define CASE_TABLE 2

// The widest span that gets a table, from R03 on. A table has an entry for
// every value of the span, holes included. The limit keeps a table's four-byte
// entries, before SHCASM narrows them, below 32768 bytes, which 8192 entries
// would take.
#define SWITCH_MAX_ENTRIES 0x1fff

// Where no -case option decides, a table wins for size from
// SIZE_TABLE_MIN_CASES cases where 4 * span + 81 <= 11 * cases. For speed, it
// wins from SPEED_TABLE_MIN_CASES cases with under SPAN_PER_CASE values of span
// a case.
#define SIZE_TABLE_MIN_CASES 8
#define SPEED_TABLE_MIN_CASES 10
#define SPAN_PER_CASE 3
#define TABLE_SAVES_SIZE(cases, span)                                          \
    ((cases) >= SIZE_TABLE_MIN_CASES &&                                        \
     (span) <= (unsigned int)(((cases) * 11 - 81) / 4))
#define TABLE_SAVES_TIME(cases, span)                                          \
    ((cases) >= SPEED_TABLE_MIN_CASES &&                                       \
     (span) < (unsigned int)((cases) * SPAN_PER_CASE))

void SHC_CDECL generate_switch_statement(shcgen_node *sw)
{
    // VC4.1 builds R03 only with the locals in the first order, and R26 and R32
    // only in the second. From the other, 44 of R03's 1132 bytes differ, and 6
    // of R26's 978.
#if SHC_VC4 && SHC_RELEASE == 5103
    short saved_break_label;
    short saved_case_label;
    short explicit_default;
    short dispatch_regs;
    shcgen_node *selector;
    shcgen_node *body;
    unsigned int serial;
    short filno;
    unsigned short linno;
    unsigned int span;
    short use_compare_chain;
    shc_cmn_switch *position;
#else
    short saved_break_label;
    short use_compare_chain;
    short saved_case_label;
    short explicit_default;
    shcgen_node *selector;
    shcgen_node *body;
    unsigned int serial;
    short filno;
    unsigned short linno;
    unsigned int span;
    short dispatch_regs;
    shc_cmn_switch *position;
#endif

    use_compare_chain = 1;
    saved_break_label = g_break_label;
    g_break_label = 0;
    saved_case_label = g_last_case_label;
    g_last_case_label = 0;
    // VC4.1 builds the originals only with the read in the test. With the
    // read in a statement of its own, 2 of R26's 978 bytes differ.
    if ((selector = read_ilb_tree(0, g_ilb_file)) == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, sw->filn,
                             (unsigned int)sw->line, sw->listno, 0);
    }
    generate_statement_expression(selector, 0, 0);
    serial = g_stmt_serial;
    filno = selector->filn;
    linno = selector->line;
    // The selector stays sw's first operand as a leaf, and the body attaches
    // after it.
    selector = sw->child;
    for (body = selector->child; body != 0; body = selector->child) {
        unlink_and_free_subtree(body);
    }
    selector->child = 0;
    selector->op = SHCGEN_IL_CONST;
    read_switch_case_table(sw);
    explicit_default = g_switch_default_label;
    // span counts the values from g_switch_min_case to g_switch_max_case.
    // INT_MIN to INT_MAX would wrap to 0, so it stays at UINT_MAX.
    span = (unsigned int)g_switch_max_case - (unsigned int)g_switch_min_case;
    if (span == 0 || span + 1U != 0) {
        span++;
    }
#if SHC_RELEASE >= 5103
    // From R11 on, -case=table gives a table to any switch with a case and a
    // span within SWITCH_MAX_ENTRIES. In R03 to R08 a switch also needs two
    // cases or more, and SPAN_PER_CASE values of span a case or more. That is
    // the opposite of TABLE_SAVES_TIME's test.
    if (g_request->case_mode == CASE_TABLE) {
#if SHC_RELEASE >= 5111
        if (g_switch_case_count == 0) {
            report_stage_message(SHCGEN_MSG_NO_SWITCH_TABLE, g_msg_filn,
                                 (unsigned int)sw->line, g_msg_listno, 0);
        } else if (span <= SWITCH_MAX_ENTRIES) {
#else
        if (g_switch_case_count != 0 && g_switch_case_count != 1 &&
            span >= (unsigned int)(g_switch_case_count * SPAN_PER_CASE) &&
            span <= SWITCH_MAX_ENTRIES) {
#endif
            use_compare_chain = 0;
        } else {
            report_stage_message(SHCGEN_MSG_NO_SWITCH_TABLE, g_msg_filn,
                                 (unsigned int)sw->line, g_msg_listno, 0);
        }
    } else if (g_request->case_mode == CASE_AUTO) {
        // VC4.1 and VC6 build the originals only with SWITCH_MAX_ENTRIES tested
        // in each branch.
        if (g_request->speed == 0) {
            if (TABLE_SAVES_SIZE(g_switch_case_count, span)) {
                if (span <= SWITCH_MAX_ENTRIES) {
                    use_compare_chain = 0;
                } else {
                    report_stage_message(SHCGEN_MSG_NO_SWITCH_TABLE, g_msg_filn,
                                         (unsigned int)sw->line, g_msg_listno,
                                         0);
                }
            }
        } else if (TABLE_SAVES_TIME(g_switch_case_count, span)) {
            if (span <= SWITCH_MAX_ENTRIES) {
                use_compare_chain = 0;
            } else {
                report_stage_message(SHCGEN_MSG_NO_SWITCH_TABLE, g_msg_filn,
                                     (unsigned int)sw->line, g_msg_listno, 0);
            }
        }
    }
#else
    // Before R03 there is no -case option, and the span has no bound.
    if (g_request->speed == 0) {
        if (TABLE_SAVES_SIZE(g_switch_case_count, span)) {
            use_compare_chain = 0;
        }
    } else if (TABLE_SAVES_TIME(g_switch_case_count, span)) {
        use_compare_chain = 0;
    }
#endif
    if (g_break_label == 0) {
        g_break_label = make_new_label_number();
    }
    if (g_switch_default_label == 0) {
        g_switch_default_label = g_break_label;
    }
#if defined(SHC_SF3)
    shcgen_chain_switch(explicit_default != 0);
#endif
    if (use_compare_chain) {
        dispatch_regs = emit_switch_compare_chain(serial, filno, linno);
    } else {
        dispatch_regs = emit_switch_jump_table(serial, sw);
    }
    // The dispatch's registers are busy at the selector's serial. The cache
    // forgets them before the snapshot that the case labels restore.
    if (dispatch_regs != 0) {
        remove_serial_from_free_ranges((int)dispatch_regs, serial);
        g_used_gpr_mask |= (unsigned short)dispatch_regs;
        invalidate_register_contents((unsigned int)dispatch_regs);
    }
    save_register_contents();
    if (SHCGEN_TRACK_PR(g_request)) {
        push_fpscr_pr_state();
    }
    if (g_switch_cases != 0) {
        stock_free(g_switch_cases);
    }
#if SHC_RELEASE >= 5103
    if (g_switch_case_order != 0) {
        stock_free(g_switch_case_order);
    }
#endif
    fill_psd_record(&g_psd_scratch, SHC_OP_SWBGN, SHC_SIZE_LONG, 0,
                    g_stmt_serial, g_msg_filn, g_msg_line, 0, 0, 0, 0);
    emit_psd_record(&g_psd_scratch, 0);
    invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    if (SHCGEN_TRACK_PR(g_request)) {
        g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;
    }
    body = read_ilb_node(g_ilb_file);
    if (body == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, sw->filn,
                             (unsigned int)sw->line, sw->listno, 0);
    }
    g_case_restores_contents = 1;
    generate_statement(body);
    unlink_and_free_subtree(SHCGEN_SECOND_CHILD(sw));
    fill_psd_record(&g_psd_scratch, SHC_OP_SWEND, SHC_SIZE_LONG, 0,
                    g_stmt_serial, g_msg_filn, g_msg_line, 0, 0, 0, 0);
    emit_psd_record(&g_psd_scratch, 0);
    drop_saved_register_contents();
    if (SHCGEN_TRACK_PR(g_request)) {
        pop_fpscr_pr_state();
    }
    if (g_break_label != 0) {
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, g_break_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
    }
    position = find_switch_position(g_request, sw->symx);
    if (position == 0) {
        SHCGEN_REPORT_HERE(SHCGEN_MSG_MISSING_SWITCH);
    }
    // label_id names the farthest target, from which SHCASM sizes a table's
    // reach. With an explicit default, that is the body's last case or default
    // label. Without one, the holes go to the break label, past every case.
    if (explicit_default != 0) {
        position->label_id = (int)g_last_case_label;
    } else {
        position->label_id = (int)g_break_label;
    }
    g_break_label = saved_break_label;
    g_last_case_label = saved_case_label;
    unlink_and_free_subtree(selector);
    sw->child = 0;
}
