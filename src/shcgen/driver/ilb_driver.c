// generate_ilb_stream, which reads ILB a function at a time and generates
// each.
#include "shcgen_asa_writer.h"
#include "shcgen_crt.h"
#include "shcgen_driver.h"
#include "shcgen_frame.h"
#include "shcgen_ilb.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_psd.h"
#include "shcgen_reg_file.h"
#include "shcgen_sym_io.h"

// The nodes a function's tree can take at once.
#define NODE_POOL_COUNT 2048

void SHC_CDECL generate_ilb_stream(void)
{
    short status;
    shcgen_node *node;

    if (g_function_count != 0) {
        g_current_aux_record = g_aux_records = (shcgen_func_aux *)stock_malloc(
            (unsigned int)(g_function_count * (int)sizeof(shcgen_func_aux)));
        if (g_current_aux_record == 0) {
            report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
        }
        zero_words(g_current_aux_record,
                   g_function_count * (int)(sizeof(shcgen_func_aux) / 4));
    }
    status = init_node_pool((int)sizeof(shcgen_node), NODE_POOL_COUNT);
    if (status == -1) {
        report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
    }
    g_current_section = find_section_record(g_request, 1);
    fill_section_record(&g_psd_scratch, SHC_OP_PROGRAM, 1);
    emit_psd_record(&g_psd_scratch, 0);
    node = read_ilb_node(g_ilb_file);
    if (node == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, 1, 0, 0, 0);
    }
    while (node->op != SHCGEN_IL_E_FILE) {
        node = read_ilb_node(g_ilb_file);
        if (node == 0) {
            report_stage_message(SHCGEN_MSG_READ_FAILED, 1, 0, 0, 0);
        }
        // The originals test for a FUNC in each arm. With one test around
        // both, VC4.1's function has 483 bytes, not 490. VC6's function has
        // 464, not 467.
        if (node->op == SHCGEN_IL_FUNC &&
            (SHCGEN_NODE_SYMBOL(node).attr & SHCGEN_ATTR_SKIP_BODY) != 0) {
            // REG has a table for the skipped function too. Reading it lets the
            // next function get its own table.
            skip_ilb_function(g_ilb_file);
            unlink_and_free_subtree(node);
            if (g_request->optimize != 0) {
                read_reg_file_lreg_table();
            }
        } else if (node->op == SHCGEN_IL_FUNC) {
            generate_function(node);
            unlink_and_free_subtree(node);
        } else if (node->op == SHCGEN_IL_ASM) {
            // An ASM's val and val2 are its body's offset in .asl and its size
            // in bytes.
            fill_asm_record(&g_psd_scratch, SHC_OP_ASM, node->filn,
                            (unsigned int)node->line, node->val, node->val2);
            emit_psd_record(&g_psd_scratch, 0);
            unlink_and_free_subtree(node);
        }
    }
    write_asa_record(SHC_AS_END_CODE, 0);
    write_asa_record(SHCGEN_ASA_FINISH_GLOBALS, 0);
}
