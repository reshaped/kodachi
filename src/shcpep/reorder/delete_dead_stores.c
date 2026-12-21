// Remove an earlier write only while the address and memory are intact.
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_flow.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

#define STORE_OP(opcode, rec)                                                  \
    ((opcode) == SHC_OP_MOV || (opcode) == SHC_OP_FMOV ||                      \
     ((opcode) == SHC_OP_MOV_LOC &&                                            \
      ((rec)->misc & SHCPEP_MOV_LOC_STORE) == SHCPEP_MOV_LOC_STORE))
#define MEMORY_MODE(mode)                                                      \
    (((mode) >= SHC_EA_INDIRECT && (mode) <= SHC_EA_POSTINC) ||                \
     ((mode) >= SHC_EA_DISP && (mode) <= SHC_EA_GBR_INDEXED))

void SHC_CDECL delete_dead_stores(shcpep_node *node)
{
    unsigned short op;
    unsigned short first_op;
    shcpep_psd *store;
    shcpep_psd *scan;
    unsigned short width;
    unsigned short next_width;
    signed char mode;
    char target;

    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        stock_printf(g_str_delstore_start, node);
        dump_node_list_debug(node);
    }
    store = node->recs;
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_str_code_ptr, store);
    }
    while (store != 0) {
        first_op = store->op;
        if (STORE_OP(first_op, store)) {
            mode = SHC_EA_MODE(store->u1.ea1);
            if (mode != SHC_EA_POSTINC && mode != SHC_EA_PREDEC) {
                target = store->u2.ea2->mode;
                mode = target & SHC_EA_MODE_MASK;
                if ((mode == SHC_EA_INDIRECT ||
                     (mode >= SHC_EA_DISP && mode <= SHC_EA_GBR_INDEXED)) &&
                    (target & SHC_EA_VOLATILE) == 0 &&
                    !is_record_volatile(store)) {
                    scan = find_next_psd_record(node, store);
                    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                        stock_printf(g_str_compare_cp, scan);
                    }
                    while (scan != 0) {
#if SHC_RELEASE == 5010
                        if (SHCPEP_R10_BARRIER(scan)) {
                            break;
                        }
#endif
                        op = scan->op;
                        if (STORE_OP(op, scan)) {
                            // VC6 in R04 to R13 sign-extends both sizes into DI
                            // and BP. VC4.1 in R10 sign-extends one of them
                            // into BP.
                            width = (signed char)(store->flg & SHC_SIZE_MASK);
                            next_width =
                                (signed char)(scan->flg & SHC_SIZE_MASK);
                            if (operands_equal(store->u2.ea2, scan->u2.ea2) ==
                                    1 &&
                                width == next_width) {
                                delete_psd_record(store);
                                break;
                            }
                            if (operands_equal(store->u2.ea2, scan->u1.ea1) ||
                                operands_equal(store->u2.ea2, scan->u2.ea2) ||
                                record_changes_operand(store->u2.ea2, scan)) {
                                break;
                            }
                            mode = SHC_EA_MODE(scan->u2.ea2);
                            if (MEMORY_MODE(mode) ||
                                record_has_memory_source(scan)) {
                                break;
                            }
                        } else {
                            if (IS_CALL_OP(op) || op == SHC_OP_ASM ||
                                op == SHC_OP_SLEEP || op == SHC_OP_CASEJMP) {
                                break;
                            }
                            if (scan->u2.ea2 != 0) {
                                if (operands_equal(store->u2.ea2,
                                                   scan->u2.ea2) == 1) {
                                    break;
                                }
                                mode = SHC_EA_MODE(scan->u2.ea2);
                                if (MEMORY_MODE(mode)) {
                                    break;
                                }
                            }
                            if (scan->u1.ea1 != 0 &&
                                (operands_equal(store->u2.ea2, scan->u1.ea1) ==
                                     1 ||
                                 record_has_memory_source(scan) == 1)) {
                                break;
                            }
                            if (record_changes_operand(store->u2.ea2, scan)) {
                                break;
                            }
                        }
                        scan = find_next_psd_record(node, scan);
                        if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                            stock_printf(g_str_compare_cp, scan);
                        }
                    }
                }
            }
        }
        store = find_next_psd_record(node, store);
        if (g_stage_flags & SHCPEP_TRACE_SCAN) {
            stock_printf(g_str_code_ptr, store);
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        dump_node_list_debug(g_current_node_list);
        stock_printf(g_str_delstore_end);
    }
}
