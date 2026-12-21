// The return statement.
#include "shcgen_addr.h"
#include "shcgen_ilb.h"
#include "shcgen_io.h"
#include "shcgen_psd.h"
#include "shcgen_statement.h"

void SHC_CDECL generate_return_statement(shcgen_node *stmt)
{
    shcgen_node *value;
    unsigned char result_type;
    shcgen_ea *ea_r0;
    int op;

    g_return_record_dropped = 0;
    value = read_ilb_tree(0, g_ilb_file);
    if (value == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn,
                             (unsigned int)stmt->line, stmt->listno, 0);
    }
    if (value->op != SHCGEN_IL_NULL) {
        // init_node_descriptors sends a RETURN's value to R0, FR0 or DR0, or
        // stores it through the frame's result pointer.
        generate_statement_expression(value, 0, 0);
        value = stmt->child;
    }
    if (g_return_label == 0) {
        g_return_label = make_new_label_number();
        g_return_label_used = 0;
    }
    if (g_request->rtnext != 0) {
        result_type =
            g_symbol_table[SHCGEN_ABS_INDEX((int)g_current_function)].ret_type;
        if ((result_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR ||
            (result_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT) {
            ea_r0 = new_ea_operand(SHC_EA_REG, SHC_REG_R0, -1, 0, 0, 0);
            if (SHCGEN_UNSIGNED_OPERAND(result_type)) {
                op = SHC_OP_EXTU;
            } else {
                op = SHC_OP_EXTS;
            }
            fill_psd_record(&g_psd_scratch, op,
                            (result_type & SHCGEN_TY_BASE_MASK) ==
                                    SHCGEN_TY_CHAR
                                ? SHC_SIZE_BYTE
                                : SHC_SIZE_WORD,
                            0, g_stmt_serial, g_msg_filn, g_msg_line,
                            copy_ea(ea_r0), copy_ea(ea_r0), 0, -1);
            emit_psd_record(&g_psd_scratch, 0);
            free_ea(ea_r0);
        }
    }
    fill_psd_record(&g_psd_scratch, SHC_OP_RETURN, SHC_SIZE_LONG, 0,
                    g_stmt_serial, g_msg_filn, g_msg_line,
                    make_label_operand(g_return_label), 0, 0, 0);
    emit_psd_record(&g_psd_scratch, 0);
    // SHCPEP gives RETURN R1 as its work register. A RETURN record that
    // emit_psd_record dropped as unreachable needs neither R1 nor the label.
    if (g_return_record_dropped == 0) {
        g_return_label_used = 1;
        g_used_gpr_mask |= SHCGEN_R1_MASK;
    }
    unlink_and_free_subtree(value);
    stmt->child = 0;
}
