// Register overwrites, repeated loads and reloads of stored values.
#include "shc_release.h"

#if SHC_VC6
// VC6 in R04 to R13 reloads node into EBP before it loads move into EBX at both
// loop tails of delete_redundant_loads. With 0 through 39 names before the
// headers, VC6 reverses the two loads at every count except seven. Declarations
// after the headers do not settle it.
typedef int shcpep_vc6_name_1, shcpep_vc6_name_2, shcpep_vc6_name_3,
    shcpep_vc6_name_4, shcpep_vc6_name_5, shcpep_vc6_name_6, shcpep_vc6_name_7;
#endif

#include "shcpep_branches.h"
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_flow.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

#define IS_LOAD(opcode, rec)                                                   \
    ((opcode) == SHC_OP_MOV || (opcode) == SHC_OP_FMOV ||                      \
     ((opcode) == SHC_OP_MOV_LOC &&                                            \
      ((rec)->misc & SHCPEP_MOV_LOC_STORE) == 0))
#define IS_FPU_REG(reg)                                                        \
    (((reg) >= SHC_REG_FR0 && (reg) <= SHC_REG_FR15) ||                        \
     (reg) == SHC_REG_FPUL || (reg) == SHC_REG_FPSCR)
// With a direct assignment to the byte, VC6 in R04 to R13 clears AL or BL in
// place of EAX or EBX. VC4.1 in R10 to R03 writes the byte directly.
#if SHC_VC6
#define SOURCE_CLASS(reg, scratch) ((signed char)((scratch) = IS_FPU_REG(reg)))
#else
#define SOURCE_CLASS(reg, scratch) (IS_FPU_REG(reg) ? 1 : 0)
#endif
#define ENDS_SEARCH(op)                                                        \
    ((op) == SHC_OP_CASEJMP || (op) == SHC_OP_SLEEP || (op) == SHC_OP_ASM)
#define TRACE_RECORD(fmt, rec)                                                 \
    {                                                                          \
        if (g_stage_flags & SHCPEP_TRACE_SCAN) {                               \
            stock_printf(fmt, rec);                                            \
        }                                                                      \
    }

void SHC_CDECL delete_redundant_loads(shcpep_node *node)
{
    unsigned short op;
    shcpep_psd *scan;
    unsigned short first_op;
    shcpep_psd *move;
    unsigned short width;
    unsigned short next_width;
    signed char reg;
    signed char mode;

    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        stock_printf(g_str_delload_start, node);
        dump_node_list_debug(node);
    }
    move = node->recs;
    while (move != 0) {
        first_op = move->op;
        TRACE_RECORD(g_str_code_ptr, move);
        if (IS_LOAD(first_op, move) &&
            (move->u1.ea1->mode & SHC_EA_VOLATILE) == 0 &&
            !is_record_volatile(move)) {
            mode = SHC_EA_MODE(move->u1.ea1);
            if (mode != SHC_EA_PREDEC && mode != SHC_EA_POSTINC &&
                SHC_EA_MODE(move->u2.ea2) == SHC_EA_REG) {
                reg = move->u2.ea2->base;
                scan = find_next_psd_record(node, move);
                TRACE_RECORD(g_str_compare_cp, scan);
                while (scan != 0) {
#if SHC_RELEASE == 5010
                    if (SHCPEP_R10_BARRIER(scan)) {
                        break;
                    }
#endif
                    op = scan->op;
                    if (ENDS_SEARCH(op) || IS_CALL_OP(op)) {
                        break;
                    }
                    if (IS_LOAD(op, scan)) {
                        // VC6 in R04 to R13 sign-extends both sizes into BP and
                        // BX. VC4.1 in R10 does so only for the second size.
                        width = (signed char)(move->flg & SHC_SIZE_MASK);
                        next_width = (signed char)(scan->flg & SHC_SIZE_MASK);
                        if (operands_equal(move->u2.ea2, scan->u2.ea2) == 1 &&
                            width == next_width &&
                            (op == SHC_OP_MOV_LOC ||
                             !operand_uses_register(scan, reg, 1))) {
                            delete_psd_record(move);
                            break;
                        }
                        if (record_changes_register(scan, reg) ||
                            operand_uses_register(scan, reg, 1) ||
                            operand_uses_register(scan, reg, 2)) {
                            break;
                        }
                    } else {
                        if (record_changes_register(scan, reg)) {
                            break;
                        }
                        if (scan->u2.ea2 != 0 &&
                            operand_uses_register(scan, reg, 2)) {
                            break;
                        }
                        if (scan->u1.ea1 != 0 &&
                            operand_uses_register(scan, reg, 1)) {
                            break;
                        }
                    }
                    scan = find_next_psd_record(node, scan);
                    TRACE_RECORD(g_str_compare_cp, scan);
                }
            }
        }
        move = find_next_psd_record(node, move);
        // The first pass traces these moves twice, here and at
        // the head of the loop. The final null is traced once.
        TRACE_RECORD(g_str_code_ptr, move);
    }
    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        dump_node_list_debug(g_current_node_list);
        stock_printf(g_str_delload_end);
    }
}

// A store through another address might alias the first operand.
// Postincrement is excluded from this test even on operand two.
#define MAY_STORE(mode)                                                        \
    ((((mode) >= SHC_EA_INDIRECT && (mode) <= SHC_EA_POSTINC) ||               \
      ((mode) >= SHC_EA_DISP && (mode) <= SHC_EA_GBR_INDEXED)) &&              \
     (mode) != SHC_EA_POSTINC)

// A register copy needs neither the local's address nor the scratch
// register used to form it.
#define USE_REGISTER(rec, opcode, is_float)                                    \
    {                                                                          \
        if ((opcode) == SHC_OP_MOV_LOC) {                                      \
            if (is_float) {                                                    \
                (rec)->op = SHC_OP_FMOV;                                       \
            } else {                                                           \
                (rec)->op = SHC_OP_MOV;                                        \
            }                                                                  \
            (rec)->misc = 0;                                                   \
            (rec)->tmp = SHCPEP_NO_TMP;                                        \
            (rec)->sp_travel = 0;                                              \
        }                                                                      \
    }

void SHC_CDECL delete_redundant_memory_loads(shcpep_node *node)
{
    unsigned short op;
    unsigned short first_op;
    shcpep_psd *load;
    shcpep_psd *scan;
    unsigned short width;
    unsigned short next_width;
#if SHC_VC4 && SHC_RELEASE != 5026
    // In R10, R32 and R03 VC4.1 compares the saved byte with AL.
    // Declaring reg first puts AL on the left.
    signed char dst;
    signed char reg;
#else
    signed char reg;
    signed char dst;
#endif
    signed char mode;
    signed char from_fpu;
    int to_fpu;

    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        stock_printf(g_str_delmemld_start, node);
        dump_node_list_debug(node);
    }
    load = node->recs;
    TRACE_RECORD(g_str_code_ptr, load);
    while (load != 0) {
        first_op = load->op;
        if (IS_LOAD(first_op, load) &&
            (load->u1.ea1->mode & SHC_EA_VOLATILE) == 0 &&
            !is_record_volatile(load)) {
            mode = SHC_EA_MODE(load->u1.ea1);
            if (mode != SHC_EA_PREDEC && mode != SHC_EA_POSTINC &&
                (mode == SHC_EA_INDIRECT ||
                 (mode >= SHC_EA_DISP && mode <= SHC_EA_GBR_INDEXED)) &&
                SHC_EA_MODE(load->u2.ea2) == SHC_EA_REG) {
                reg = load->u2.ea2->base;
                // MOV @R1,R1 destroys the base and MOV_LOC may
                // overwrite its own scratch register.
                if ((load->op == SHC_OP_MOV &&
                     !record_changes_operand(load->u1.ea1, load)) ||
                    load->op == SHC_OP_FMOV ||
                    (load->op == SHC_OP_MOV_LOC &&
                     reg != (signed char)load->tmp)) {
                    scan = find_next_psd_record(node, load);
                } else {
                    scan = 0;
                }
                TRACE_RECORD(g_str_compare_cp, scan);
                while (scan != 0) {
#if SHC_RELEASE == 5010
                    if (SHCPEP_R10_BARRIER(scan)) {
                        break;
                    }
#endif
                    op = scan->op;
                    if (ENDS_SEARCH(op) || op == SHC_OP_TAS || IS_CALL_OP(op)) {
                        break;
                    }
                    if (IS_LOAD(op, scan)) {
                        // VC6 in R04 to R13 sign-extends both sizes into BP and
                        // CX. VC4.1 in R10 sign-extends one of them into BP.
                        width = (signed char)(load->flg & SHC_SIZE_MASK);
                        next_width = (signed char)(scan->flg & SHC_SIZE_MASK);
                        if (operands_equal(load->u1.ea1, scan->u1.ea1) == 1) {
                            from_fpu = SOURCE_CLASS(reg, to_fpu);
                            dst = scan->u2.ea2->base;
                            to_fpu = IS_FPU_REG(dst);
                            if (from_fpu == to_fpu && width == next_width) {
                                if (reg != dst) {
                                    if (width == SHC_SIZE_LONG) {
                                        USE_REGISTER(scan, op, from_fpu);
                                        // Each record frees its own operand.
                                        // Recheck the copy in case it writes
                                        // the base or index of the load.
                                        scan->u1.ea1 = copy_ea(load->u2.ea2);
                                        continue;
                                    }
                                    if (record_changes_operand(load->u1.ea1,
                                                               scan)) {
                                        break;
                                    }
                                } else {
                                    delete_psd_record(scan);
                                }
                                goto advance;
                            }
                        }
                        if (record_changes_operand(load->u1.ea1, scan) == 1 ||
                            record_changes_register(scan, reg) == 1) {
                            break;
                        }
                        mode = SHC_EA_MODE(scan->u2.ea2);
                        if (MAY_STORE(mode)) {
                            break;
                        }
                    } else {
                        if (record_changes_register(scan, reg) == 1 ||
                            record_changes_operand(load->u1.ea1, scan) == 1) {
                            break;
                        }
                        if (scan->u2.ea2 != 0) {
                            mode = SHC_EA_MODE(scan->u2.ea2);
                            if (MAY_STORE(mode)) {
                                break;
                            }
                        }
                    }
                advance:
                    scan = find_next_psd_record(node, scan);
                    TRACE_RECORD(g_str_compare_cp, scan);
                }
            }
        }
        load = find_next_psd_record(node, load);
        TRACE_RECORD(g_str_code_ptr, load);
    }
    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        dump_node_list_debug(g_current_node_list);
        stock_printf(g_str_delmemld_end);
    }
}

void SHC_CDECL delete_store_load_pairs(shcpep_node *node)
{
    unsigned short op;
    unsigned short first_op;
    shcpep_psd *store;
    shcpep_psd *scan;
    unsigned short width;
    unsigned short next_width;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    // For R32 and R01 VC4.1 compares AL with BL. Declaring
    // dst first reverses the comparison.
    signed char reg;
    signed char dst;
#else
    signed char dst;
    signed char reg;
#endif
    signed char mode;
    signed char from_fpu;
    int to_fpu;

    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        stock_printf(g_str_delstld_start, node);
        dump_node_list_debug(node);
    }
    store = node->recs;
    TRACE_RECORD(g_str_code_ptr, store);
    while (store != 0) {
        first_op = store->op;
        if ((first_op == SHC_OP_MOV || first_op == SHC_OP_FMOV ||
             (first_op == SHC_OP_MOV_LOC &&
              (store->misc & SHCPEP_MOV_LOC_STORE) == SHCPEP_MOV_LOC_STORE)) &&
            (width = (signed char)(store->flg & SHC_SIZE_MASK)) ==
                SHC_SIZE_LONG &&
            (store->u2.ea2->mode & SHC_EA_VOLATILE) == 0 &&
            !is_record_volatile(store)) {
            if (SHC_EA_MODE(store->u2.ea2) != SHC_EA_PREDEC &&
                SHC_EA_MODE(store->u2.ea2) != SHC_EA_POSTINC &&
                SHC_EA_MODE(store->u1.ea1) == SHC_EA_REG) {
                reg = store->u1.ea1->base;
                if (store->op == SHC_OP_MOV || store->op == SHC_OP_FMOV ||
                    (store->op == SHC_OP_MOV_LOC &&
                     reg != (signed char)store->tmp)) {
                    if (SHC_EA_MODE(store->u2.ea2) == SHC_EA_REG &&
                        store->u2.ea2->base == reg) {
                        delete_psd_record(store);
                        scan = 0;
                    } else {
                        scan = find_next_psd_record(node, store);
                    }
                } else {
                    scan = 0;
                }
                TRACE_RECORD(g_str_compare_cp, scan);
                while (scan != 0) {
#if SHC_RELEASE == 5010
                    if (SHCPEP_R10_BARRIER(scan)) {
                        break;
                    }
#endif
                    op = scan->op;
                    if (ENDS_SEARCH(op) || op == SHC_OP_TAS || IS_CALL_OP(op)) {
                        break;
                    }
                    if (IS_LOAD(op, scan)) {
                        // VC6 in R04 to R13 sign-extends this size and the
                        // store's above into AX. VC4.1 in R10 sign-extends one
                        // of them into CX.
                        next_width = (signed char)(scan->flg & SHC_SIZE_MASK);
                        if (operands_equal(store->u2.ea2, scan->u1.ea1) == 1) {
                            from_fpu = SOURCE_CLASS(reg, to_fpu);
                            dst = scan->u2.ea2->base;
                            to_fpu = IS_FPU_REG(dst);
                            if (from_fpu == to_fpu && width == next_width) {
                                if (reg == dst &&
                                    operands_equal(store->u1.ea1,
                                                   scan->u2.ea2)) {
                                    delete_psd_record(scan);
                                    goto advance;
                                }
                                USE_REGISTER(scan, op, from_fpu);
                                // GBR-relative stores require R0. The
                                // byte and word forms tested here can
                                // never pass the long-width test above.
                                // VC4.1 in R10 to R03 builds the 1 or 0 of the
                                // nested conditional and tests it. With || it
                                // branches directly, twelve bytes shorter.
                                if (op == SHC_OP_MOV &&
                                    (SHC_EA_MODE(scan->u2.ea2) == SHC_EA_GBR_REL
                                         ? 1
                                     : (SHC_EA_MODE(scan->u2.ea2) ==
                                            SHC_EA_DISP &&
                                        ((scan->flg & SHC_SIZE_MASK) ==
                                             SHC_SIZE_BYTE ||
                                         (scan->flg & SHC_SIZE_MASK) ==
                                             SHC_SIZE_WORD))
                                         ? 1
                                         : 0)) {
                                    break;
                                }
                                // The store keeps its source. Check the new
                                // move before looking beyond it.
                                scan->u1.ea1 = copy_ea(store->u1.ea1);
                                continue;
                            }
                        }
                        if (record_changes_operand(store->u2.ea2, scan) == 1 ||
                            record_changes_register(scan, reg) == 1) {
                            break;
                        }
                        mode = SHC_EA_MODE(scan->u2.ea2);
                        if (MAY_STORE(mode)) {
                            break;
                        }
                    } else {
                        if (record_changes_register(scan, reg) == 1 ||
                            record_changes_operand(store->u2.ea2, scan) == 1) {
                            break;
                        }
                        if (scan->u2.ea2 != 0) {
                            mode = SHC_EA_MODE(scan->u2.ea2);
                            if (MAY_STORE(mode)) {
                                break;
                            }
                        }
                    }
                advance:
                    scan = find_next_psd_record(node, scan);
                    TRACE_RECORD(g_str_compare_cp, scan);
                }
            }
        }
        store = find_next_psd_record(node, store);
        TRACE_RECORD(g_str_code_ptr, store);
    }
    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        dump_node_list_debug(g_current_node_list);
        stock_printf(g_str_delstld_end);
    }
}
