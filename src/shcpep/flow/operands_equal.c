// Operand equality for the peephole passes.
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_flow.h"
#include "shcpep_state.h"

#define EA_HIGH_BITS 0xc0

char SHC_CDECL operands_equal(shcpep_ea *ea1, shcpep_ea *ea2)
{
    signed char equal;
    shcpep_label_ref *left;
    shcpep_label_ref *right;

    equal = 0;
    if ((g_stage_flags & SHCPEP_TRACE_REGISTERS) != 0) {
        stock_printf(g_fmt_opeq_start);
    }
    if (ea1 != 0 && ea2 != 0 &&
        ((ea1->mode ^ ea2->mode) & SHC_EA_MODE_MASK) == 0 &&
        ((ea1->mode ^ ea2->mode) & EA_HIGH_BITS) == 0 &&
        SHC_EA_MODE(ea1) != SHC_EA_PREDEC &&
        SHC_EA_MODE(ea1) != SHC_EA_POSTINC && ea1->base == ea2->base &&
        ea1->index == ea2->index && ea1->disp == ea2->disp) {
        if (ea1->labels != 0 && ea2->labels != 0) {
            if (ea1->labels->next != 0 && ea2->labels->next != 0) {
                left = ea1->labels;
                right = ea2->labels;
                while (left != 0 && right != 0 && left->lab0 == right->lab0 &&
                       left->lab1 == right->lab1) {
                    left = left->next;
                    right = right->next;
                }
                if (left == 0 && right == 0) {
                    equal = 1;
                }
            } else if (ea1->labels->next == ea2->labels->next &&
                       ea1->labels->next == 0 &&
                       ea1->labels->lab0 == ea2->labels->lab0 &&
                       ea1->labels->lab1 == ea2->labels->lab1) {
                equal = 1;
            }
        } else if (ea1->labels == ea2->labels && ea1->labels == 0) {
            equal = 1;
        }
    } else if (ea1 == ea2 && ea1 == 0) {
        equal = 1;
    }
    if ((g_stage_flags & SHCPEP_TRACE_OPERANDS) != 0) {
        // The second dump prints ea1 under ea2's title, as the originals
        // do.
        dump_memory_hex(ea1, g_fmt_opeq_ea1, SHCPEP_EA_TRACE_BYTES);
        dump_memory_hex(ea1, g_fmt_opeq_ea2, SHCPEP_EA_TRACE_BYTES);
    }
    if ((g_stage_flags & SHCPEP_TRACE_REGISTERS) != 0) {
        stock_printf(g_fmt_opeq_end, (int)equal);
    }
    return equal;
}
