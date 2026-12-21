#include "shcgen_crt.h"
#include "shcgen_frame.h"
#include "shcgen_io.h"
#include "shcgen_psd.h"
#include "shcgen_sym_io.h"

// node's function symbol, by its number cut to a short.
#define FUNCTION_SYMBOL                                                        \
    g_symbol_table[SHCGEN_ABS_INDEX((short)(node->symx + SHCGEN_SYMBOL_BIAS))]

void SHC_CDECL begin_function_code(shcgen_node *node)
{
    // A function starts with no break, continue or return label, and with
    // its EXIT record not dropped.
    g_continue_label = 0;
    g_break_label = 0;
    g_return_label = 0;
    g_exit_record_dropped = 0;
    if (is_unreserved_symbol_name((short)(node->symx + SHCGEN_SYMBOL_BIAS)) !=
        0) {
        fill_label_record(&g_psd_scratch, SHC_OP_FLABEL,
                          (short)(node->symx + SHCGEN_SYMBOL_BIAS),
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
        if ((SHCGEN_NODE_SYMBOL(node).sym_flags & SHCGEN_SYMFLAG_INLINE_ASM) ==
            0) {
            fill_psd_record(&g_psd_scratch, SHC_OP_ENTER, SHC_SIZE_LONG, 0,
                            g_stmt_serial, g_msg_filn, g_msg_line, 0, 0, 0, 0);
            emit_psd_record(&g_psd_scratch, 0);
        }
        move_parameters_to_storage(node);
    } else {
        report_stage_message(SHCGEN_MSG_RESERVED_NAME, node->filn, node->line,
                             node->listno, FUNCTION_SYMBOL.name);
    }
    if ((FUNCTION_SYMBOL.sym_flags & SHCGEN_SYMFLAG_NO_PR_SAVE) != 0) {
        // Through a short lvalue, VC4 and VC6 OR the whole word, as the
        // originals do. On the unsigned field they OR only its high byte.
        *(short *)&g_current_aux_record->flags |= (short)SHC_AUX_NO_PR_SAVE;
    }
    if ((FUNCTION_SYMBOL.sym_flags & SHCGEN_SYMFLAG_INTERRUPT) != 0) {
        g_current_aux_record->flags |= SHC_AUX_INTERRUPT;
    }
    g_current_function = (short)(node->symx + SHCGEN_SYMBOL_BIAS);
}
