// Each ADD that survives a merge can absorb another adjustment.
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_flow.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_reorder.h"
#include "shcpep_state.h"
#include "shcpep_tail.h"

#define FITS_ADD(n)                                                            \
    ((n) >= -SHCPEP_ADD_IMMEDIATE_LIMIT &&                                     \
     (n) <= SHCPEP_ADD_IMMEDIATE_LIMIT - 1)

// VC4.1 and VC6 emit these calls in both paths. One test after
// the two paths shortens the scan by three calls in every release.
#define TOUCHES_REGISTER(rec, reg)                                             \
    (operand_uses_register(rec, reg, 1) ||                                     \
     operand_uses_register(rec, reg, 2) || record_changes_register(rec, reg))

void SHC_CDECL fold_add_immediates(shcpep_node *node)
{
    shcpep_psd *add;
    shcpep_psd *scan;
    shcpep_symbol *callee;
    signed char reg;
    int adjustment;
    int release;
    int sum;

    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        stock_printf(g_fmt_imadd_start_node, (unsigned long)node);
        dump_node_list_debug(node);
    }
    add = node->recs;
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_fmt_imadd_start_cp, (unsigned long)add);
    }
    while (add != 0) {
        if (add->op == SHC_OP_ADD &&
            SHC_EA_MODE(add->u1.ea1) == SHC_EA_IMMEDIATE &&
            add->u1.ea1->labels == 0 && !is_record_volatile(add) &&
            SHC_EA_MODE(add->u2.ea2) == SHC_EA_REG) {
            reg = add->u2.ea2->base;
            if (reg == SHC_REG_SP) {
                scan = find_next_stack_adjust(node, add);
            } else {
                scan = find_next_psd_record(node, add);
            }
            if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                // Every trace of scan prints add instead.
                stock_printf(g_fmt_ncp, (unsigned long)add);
            }
            while (scan != 0) {
                if (scan->op == SHC_OP_EXIT && reg == SHC_REG_SP) {
                    adjustment = add->u1.ea1->disp;
                    release = g_func_aux_table[g_cur_func_idx].exit_sp_adjust +
                              g_func_aux_table[g_cur_func_idx].frame_size;
                    if (!FITS_ADD(release) || FITS_ADD(adjustment + release)) {
                        g_func_aux_table[g_cur_func_idx].exit_sp_adjust +=
                            adjustment;
                        delete_psd_record(add);
                        break;
                    }
                }
                if (scan->op != SHC_OP_ADD) {
#if SHC_RELEASE == 5010
                    if (SHCPEP_R10_BARRIER(scan)) {
                        break;
                    }
#endif
                    if (scan->op == SHC_OP_CASEJMP) {
                        break;
                    }
                    if (IS_CALL_OP(scan->op)) {
#if SHC_RELEASE >= 5104
                        if (g_driver_info->iop_enabled != 0) {
                            break;
                        }
#endif
                        if (IS_CALL_TEMP_REG(reg) || IS_CALL_ARG_REG(reg)) {
                            break;
                        }
                        if (IS_CALLEE_SAVED_REG(reg)) {
                            // Label 0 finds no symbol either way. Without the
                            // originals' lab0 != 0 test, VC4.1's function is
                            // eight bytes shorter. VC6's is 16 bytes longer.
                            callee = find_label_symbol(
                                scan->u1.ea1 != 0 &&
                                        scan->u1.ea1->labels != 0 &&
                                        scan->u1.ea1->labels->lab0 != 0
                                    ? scan->u1.ea1->labels->lab0
                                    : 0);
                            if (callee != 0 && CALLEE_OMITS_SAVES(callee)) {
                                break;
                            }
                            if (IS_GLOBAL_REG(reg)) {
                                break;
                            }
                        }
                    }
                    if (TOUCHES_REGISTER(scan, reg)) {
                        break;
                    }
                } else {
                    // The second label check also tests add. A label
                    // on scan survives with the new displacement.
                    if (SHC_EA_MODE(scan->u1.ea1) == SHC_EA_IMMEDIATE &&
                        SHC_EA_MODE(scan->u2.ea2) == SHC_EA_REG &&
                        add->u1.ea1->labels == 0 && !is_record_volatile(scan) &&
                        operands_equal(add->u2.ea2, scan->u2.ea2) == 1) {
                        sum = scan->u1.ea1->disp + add->u1.ea1->disp;
                        if (FITS_ADD(sum)) {
                            if (reg == SHC_REG_SP) {
                                // Keep the signs of both adjustments.
                                merge_sp_add_flags(add, scan, sum);
                            }
                            scan->u1.ea1->disp = sum;
                            delete_psd_record(add);
                        }
                        break;
                    }
                    if (TOUCHES_REGISTER(scan, reg)) {
                        break;
                    }
                }
                scan = find_next_psd_record(node, scan);
                if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                    stock_printf(g_fmt_ncp, (unsigned long)add);
                }
            }
        }
        add = find_next_psd_record(node, add);
        if (g_stage_flags & SHCPEP_TRACE_SCAN) {
            stock_printf(g_fmt_cp, (unsigned long)add);
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        dump_node_list_debug(g_current_node_list);
        stock_printf(g_fmt_imadd_end);
    }
}

int SHC_CDECL count_tail_call_epilogue_nodes(void)
{
    int count;
    int adjustment;
    int i;
    int gprs;
    shcpep_func_aux *aux;

    // Even a leaf with no frame needs the final jump.
    count = 1;
    aux = &g_func_aux_table[g_cur_func_idx];
    adjustment = aux->exit_sp_adjust + aux->frame_size;
    if (adjustment != 0) {
#if SHC_VC6
        // VC6 in R04 to R13 uses SETGE and adds two. A separate assignment of
        // three leaves a branch where SETGE goes.
        count = adjustment >= SHCPEP_ADD_IMMEDIATE_LIMIT ? 3 : 2;
#else
        count = 2;
        if (adjustment >= SHCPEP_ADD_IMMEDIATE_LIMIT) {
            count = 3;
        }
#endif
    }
    if (aux->sys_mask & SHCPEP_SAVE_FPSCR) {
        count++;
    }
    if (aux->sys_mask & SHCPEP_SAVE_FPUL) {
        count++;
    }
    if (aux->mac_mask & SHCPEP_SAVE_MACL) {
        count++;
    }
    if (aux->mac_mask & SHCPEP_SAVE_MACH) {
        count++;
    }
    if (!(aux->flags & SHCPEP_OMIT_PR_SAVE)) {
        count++;
    }
    // The originals load both masks with MOVSX. Without the casts, each
    // load becomes an XOR and a 16-bit MOV, four bytes more in every
    // release. They keep the GPR mask in a local but read the FPR mask in
    // each pass. Without the local, VC6 swaps one TEST's operands in R04 to
    // R13. Two of VC4.1's bytes differ in R26 to R01.
    gprs = (short)aux->gpr_mask;
    for (i = 0; i < 16; i++) {
        int bit = 1 << i;
        if (bit & gprs) {
            count++;
        }
        if (bit & (short)aux->fpr_mask) {
            count++;
        }
    }
    return count / SHCPEP_NODE_CAPACITY + (count % SHCPEP_NODE_CAPACITY != 0);
}
