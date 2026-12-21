// Write each switch statement's table of cases to the .swi file, or to stdout
// under SHCFRT_DBG_SWITCH, and free it.

#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"

void SHC_CDECL emit_switch_table(void)
{
    shcfrt_switch_table *sw;
    signed char has_default;

    sw = pop_switch_stack();
    if (sw != 0) {
        if ((g_debug_flags & SHCFRT_DBG_SWITCH) != 0) {
            SHCFRT_PUTCHAR('\n');
            stock_printf(TRACE_SWITCH_RULE);
            stock_printf(TRACE_SWITCH_TABLE_NUMBER, sw->table_no);
            has_default = (signed char)sw->has_default;
            stock_printf(TRACE_SWITCH_TABLE_DEFAULT_FLAG, has_default);
            if (sw->has_default != 0) {
                stock_printf(TRACE_SWITCH_TABLE_INTERNAL_LABEL_NO,
                             sw->default_label);
            }
            stock_printf(TRACE_SWITCH_TABLE_TOTAL_CASE_LABEL, sw->case_count);
            emit_switch_cases(sw->root);
            if (sw->root != 0) {
                stock_free(sw->root);
            }
            stock_free(sw);
            stock_printf(TRACE_SWITCH_RULE);
            SHCFRT_PUTCHAR('\n');
        } else {
            buf_write(g_buf_swi, &sw->table_no, 2);
            has_default = (signed char)sw->has_default;
            buf_write(g_buf_swi, &has_default, 1);
            if (sw->has_default != 0) {
                buf_write(g_buf_swi, &sw->default_label, 2);
            }
            buf_write(g_buf_swi, &sw->case_count, 2);
            emit_switch_cases(sw->root);
            if (sw->root != 0) {
                stock_free(sw->root);
            }
            stock_free(sw);
        }
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_NO_SWITCH_TABLE, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
}

void SHC_CDECL emit_switch_cases(shcfrt_switch_case *node)
{
    if (node != 0) {
        emit_switch_cases(node->left);
        if (node->left != 0) {
            stock_free(node->left);
        }
        if ((g_debug_flags & SHCFRT_DBG_SWITCH) != 0) {
            stock_printf(TRACE_SWITCH_TABLE_CASE_VALUE, node->value);
            stock_printf(TRACE_SWITCH_TABLE_INTERNAL_LABEL_NO, node->label_no);
        } else {
            buf_write(g_buf_swi, &node->value, 4);
            buf_write(g_buf_swi, &node->label_no, 2);
        }
        emit_switch_cases(node->right);
        if (node->right != 0) {
            stock_free(node->right);
        }
    }
}
