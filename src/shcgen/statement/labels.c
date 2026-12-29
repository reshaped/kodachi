// Labels, and the gotos to them.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_frame.h"
#include "shcgen_ilb.h"
#include "shcgen_io.h"
#include "shcgen_psd.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_file.h"
#include "shcgen_statement.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

void SHC_CDECL generate_label_statement(shcgen_node *stmt)
{
    shcgen_node *labelled;
    unsigned char op;
    short labno;

    SHCGEN_HOST_INIT(op, 0);
    SHCGEN_HOST_INIT(labno, 0);
    // As in generate_statement, the originals switch on the op as a signed
    // char. On the unsigned byte, VC4.1's function has 414 bytes, not 413, in
    // R26. VC6's function has 382, not 381.
    switch ((signed char)stmt->op) {
    case SHCGEN_IL_GLABEL:
        op = SHC_OP_LABEL;
        if (stmt->symx < 0) {
            labno = make_new_label_number();
            g_last_goto_label = labno;
        } else {
            labno = (short)(stmt->symx + SHCGEN_SYMBOL_BIAS);
        }
        break;
    case SHCGEN_IL_CLABEL:
        op = SHC_OP_CLABEL;
        labno =
            (short)(stmt->symx + g_request->symbol_count + SHCGEN_SYMBOL_BIAS);
        g_last_case_label = labno;
        break;
    case SHCGEN_IL_DLABEL:
        op = SHC_OP_DLABEL;
        labno =
            (short)(stmt->symx + g_request->symbol_count + SHCGEN_SYMBOL_BIAS);
        g_last_case_label = labno;
        break;
    }
    fill_label_record(&g_psd_scratch, op, labno, (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    labelled = read_ilb_node(g_ilb_file);
    if (labelled == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn,
                             (unsigned int)stmt->line, stmt->listno, 0);
    }
    // Control can reach a label from elsewhere. The second of two adjacent
    // case labels keeps the first's state, since no code lies between them.
    if (stmt->op != SHCGEN_IL_CLABEL || stmt->parent->op != SHCGEN_IL_CLABEL) {
        invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
        if (SHCGEN_TRACK_PR(g_request)) {
            g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;
        }
    }
    if (stmt->op == SHCGEN_IL_CLABEL || stmt->op == SHCGEN_IL_DLABEL) {
        if ((stmt->parent->op == SHCGEN_IL_SWITCH ||
             (stmt->parent->op == SHCGEN_IL_BLOCK &&
              stmt->parent->parent->op == SHCGEN_IL_SWITCH)) &&
            g_case_restores_contents != 0) {
            restore_register_contents();
            if (SHCGEN_TRACK_PR(g_request)) {
                restore_fpscr_pr_state();
            }
        }
    }
    g_case_restores_contents = 0;
    generate_statement(labelled);
    unlink_and_free_subtree(stmt->child);
}

void SHC_CDECL generate_goto_statement(shcgen_node *stmt)
{
    shcgen_ea *label_ea;
    short reg;

    SHCGEN_HOST_INIT(label_ea, 0);
    if (stmt->symx < 0) {
        if (g_last_goto_label != 0) {
            label_ea = make_label_operand(g_last_goto_label);
        } else {
            report_stage_message(SHCGEN_MSG_MISSING_GOTO_LABEL, stmt->filn,
                                 (unsigned int)stmt->line, stmt->listno, 0);
        }
    } else {
        label_ea = make_label_operand((short)(stmt->symx + SHCGEN_SYMBOL_BIAS));
    }
    reg = choose_general_register(0, 0, 0);
#if defined(SHC_SF3)
    remove_serial_from_free_ranges(
        shcgen_jump_temp_regs(4, (short)SHCGEN_REG_BIT(reg)), g_stmt_serial);
#else
    remove_serial_from_free_ranges((short)SHCGEN_REG_BIT(reg), g_stmt_serial);
#endif
    fill_psd_record(&g_psd_scratch, SHC_OP_JUMP, SHC_SIZE_LONG, 0,
                    g_stmt_serial, g_msg_filn, g_msg_line, label_ea, 0, 0, reg);
    emit_psd_record(&g_psd_scratch, 0);
}
