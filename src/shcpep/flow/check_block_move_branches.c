// The branches that must agree before move_target_block_after_jump moves a
// block.
#include "shcpep_branches.h"
#include "shcpep_crt.h"
#include "shcpep_state.h"

short SHC_CDECL check_block_move_branches(shcpep_node *target_block,
                                          shcpep_node *last_block,
                                          shcpep_node *jump_block)
{
    shcpep_psd *first;
    shcpep_psd *target_jump;
    shcpep_psd *last_jump;
    shcpep_psd *jump;
    short second_label;
    short first_label;
    short dest;
    shcpep_ea *first_ea;
    shcpep_ea *second_ea;

    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_fmt_chkmove_start);
    }
    first = target_block->recs;
    if (target_block->labno == jump_block->target_labno &&
        target_block->target_labno != 0 && last_block->target_labno != 0) {
        target_jump = find_block_label_jump(target_block);
        if (target_jump != 0) {
            last_jump = find_block_label_jump(last_block);
            if (last_jump != 0) {
                jump = find_block_label_jump(jump_block);
                if (jump != 0) {
                    // VC4.1 in the R10 recipe loads target_jump first.
                    // VC6 in R04 to R13 loads last_jump first but tests the
                    // second label on the left. Reordering those comparisons
                    // changes the register pairs.
#if SHC_VC4 && SHC_RELEASE == 5010
                    first_ea = target_jump->u1.ea1;
                    second_ea = last_jump->u1.ea1;
#else
                    first_ea = last_jump->u1.ea1;
                    second_ea = target_jump->u1.ea1;
#endif
#if SHC_VC6
                    second_label = second_ea->labels->lab0;
                    first_label = first_ea->labels->lab0;
                    if (second_label != first_label) {
#else
                    first_label = first_ea->labels->lab0;
                    second_label = second_ea->labels->lab0;
                    if (first_label != second_label) {
#endif
                        dest = jump->u1.ea1->labels->lab0;
#if SHC_VC6
                        if (first_label != dest && second_label != dest &&
#elif SHC_VC4 && SHC_RELEASE == 5010
                        if (dest != second_label && dest != first_label &&
#else
                    if (dest != first_label && dest != second_label &&
#endif
                            dest == first->u1.labno &&
                            first->op == SHC_OP_LABEL &&
                            check_label_movable(first->u1.labno)) {
                            if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
                                stock_printf(g_fmt_chkmove_end, 1);
                            }
                            return 1;
                        }
                    }
                }
            }
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_fmt_chkmove_end, 0);
    }
    return 0;
}
