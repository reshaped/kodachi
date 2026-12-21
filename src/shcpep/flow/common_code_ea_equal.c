// Operand equality for a tail or prefix that two paths share.
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_flow.h"
#include "shcpep_state.h"

short SHC_CDECL common_code_ea_equal(shcpep_ea *ea1, shcpep_ea *ea2)
{
    shcpep_label_ref *left;
    shcpep_label_ref *right;
    short equal;

    equal = 0;
    if ((g_stage_flags & SHCPEP_TRACE_REGISTERS) != 0) {
        stock_printf(g_fmt_cmea_start);
    }
    // The originals compare the mode bits before the whole mode byte.
    // Without the first test the function is 14 bytes shorter under VC4.1
    // and 8 under VC6.
    if (ea1 != 0 && ea2 != 0 &&
        ((ea1->mode ^ ea2->mode) & SHC_EA_MODE_MASK) == 0 &&
        ea1->mode == ea2->mode && ea1->base == ea2->base &&
        ea1->index == ea2->index && ea1->disp == ea2->disp) {
        if (ea1->labels != 0 && ea2->labels != 0) {
            left = ea1->labels;
            right = ea2->labels;
            if (ea1->labels->next != 0 && ea2->labels->next != 0) {
                while (left != 0 && right != 0 && left->lab0 == right->lab0 &&
                       left->lab1 == right->lab1) {
                    left = left->next;
                    right = right->next;
                }
                if (left == 0 && right == 0) {
                    equal = 1;
                }
            } else if (ea1->labels->next == ea2->labels->next &&
                       ea1->labels->lab0 == ea2->labels->lab0 &&
                       ea1->labels->lab1 == ea2->labels->lab1) {
                equal = 1;
            }
        } else if (ea1->labels == ea2->labels) {
            equal = 1;
        }
    } else if (ea1 == ea2 && ea1 == 0) {
        equal = 1;
    }
    if ((g_stage_flags & SHCPEP_TRACE_REGISTERS) != 0) {
        stock_printf(g_fmt_cmea_end, (int)equal);
    }
    if ((g_stage_flags & SHCPEP_TRACE_OPERANDS) != 0) {
        dump_memory_hex(ea1, g_fmt_cmea_ea1, SHCPEP_EA_TRACE_BYTES);
        dump_memory_hex(ea2, g_fmt_cmea_ea2, SHCPEP_EA_TRACE_BYTES);
    }
    return equal;
}
