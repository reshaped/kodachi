// One statement of any kind.
#include "shcgen_cache.h"
#include "shcgen_ilb.h"
#include "shcgen_io.h"
#include "shcgen_psd.h"
#include "shcgen_statement.h"
#include "shcgen_switch.h"

void SHC_CDECL generate_statement(shcgen_node *stmt)
{
    int line_kind; // An SHCGEN_LINE_ kind, or -1 for no LINE record.

    g_msg_filn = stmt->filn;
    g_msg_line = stmt->line;
    // The originals switch on the op as a signed char, in both switches. On the
    // unsigned byte, 576 of VC4.1's 771 bytes differ in R26. In VC6's, 511 or
    // 512 of its 707 bytes differ.
    switch ((signed char)stmt->op) {
    case SHCGEN_IL_EMPTY:
        line_kind = -1;
        break;
    case SHCGEN_IL_IF:
        line_kind = SHCGEN_LINE_IF;
        break;
    case SHCGEN_IL_WHILE:
        line_kind = SHCGEN_LINE_WHILE;
        break;
    case SHCGEN_IL_DO:
        line_kind = SHCGEN_LINE_DO;
        break;
    case SHCGEN_IL_FOR:
        line_kind = SHCGEN_LINE_FOR;
        break;
    case SHCGEN_IL_SWITCH:
        line_kind = SHCGEN_LINE_SWITCH;
        break;
    case SHCGEN_IL_RETURN:
        line_kind = SHCGEN_LINE_RETURN;
        break;
    case SHCGEN_IL_BREAK:
        line_kind = SHCGEN_LINE_BREAK;
        break;
    case SHCGEN_IL_CONTINUE:
        line_kind = SHCGEN_LINE_CONTINUE;
        break;
    case SHCGEN_IL_GOTO:
        line_kind = SHCGEN_LINE_GOTO;
        break;
    case SHCGEN_IL_BLOCK:
        line_kind = SHCGEN_LINE_BLOCK;
        break;
    case SHCGEN_IL_GLABEL:
        line_kind = SHCGEN_LINE_GLABEL;
        break;
    case SHCGEN_IL_CLABEL:
        line_kind = SHCGEN_LINE_CLABEL;
        break;
    case SHCGEN_IL_DLABEL:
        line_kind = SHCGEN_LINE_DLABEL;
        break;
    default:
        line_kind = SHCGEN_LINE_EXPRESSION;
        break;
    }
    if (line_kind != -1) {
        fill_line_record(&g_psd_scratch, SHC_OP_LINE, stmt->filn, stmt->line,
                         (signed char)line_kind);
        emit_psd_record(&g_psd_scratch, 0);
    }
    switch ((signed char)stmt->op) {
    case SHCGEN_IL_EMPTY:
        g_last_stmt_jumps = 0;
        break;
    case SHCGEN_IL_IF:
        generate_if_statement(stmt);
        g_last_stmt_jumps = 0;
        break;
    case SHCGEN_IL_WHILE:
        generate_while_statement(stmt);
        g_last_stmt_jumps = 0;
        break;
    case SHCGEN_IL_DO:
        generate_do_statement(stmt);
        g_last_stmt_jumps = 0;
        break;
    case SHCGEN_IL_FOR:
        generate_for_statement(stmt);
        g_last_stmt_jumps = 0;
        break;
    case SHCGEN_IL_SWITCH:
        generate_switch_statement(stmt);
        g_last_stmt_jumps = 0;
        break;
    case SHCGEN_IL_RETURN:
        generate_return_statement(stmt);
        g_last_stmt_jumps = 1;
        break;
    case SHCGEN_IL_BREAK:
        generate_break_statement(stmt);
        g_last_stmt_jumps = 1;
        break;
    case SHCGEN_IL_CONTINUE:
        generate_continue_statement(stmt);
        g_last_stmt_jumps = 1;
        break;
    case SHCGEN_IL_GOTO:
        generate_goto_statement(stmt);
        g_last_stmt_jumps = 1;
        break;
    case SHCGEN_IL_BLOCK:
        generate_block_statement(stmt);
        break;
    case SHCGEN_IL_GLABEL:
    case SHCGEN_IL_CLABEL:
    case SHCGEN_IL_DLABEL:
        generate_label_statement(stmt);
        break;
    default:
        if (read_ilb_tree(stmt, g_ilb_file) == 0) {
            report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn, stmt->line,
                                 stmt->listno, 0);
        }
        generate_statement_expression(stmt, 0, 0);
        g_last_stmt_jumps = 0;
        break;
    }
    // SWITCH to GOTO are the statements that end in a join or a jump.
    if ((signed char)stmt->op >= SHCGEN_IL_SWITCH &&
        (signed char)stmt->op <= SHCGEN_IL_GOTO) {
        invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
        if (SHCGEN_TRACK_PR(g_request)) {
            g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;
        }
    }
    if (stmt->op == SHCGEN_IL_BREAK) {
        g_case_restores_contents = 1;
    } else if (stmt->op != SHCGEN_IL_BLOCK) {
        g_case_restores_contents = 0;
    }
}
