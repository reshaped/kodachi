// Count the matching records at the ends of two paths.
#include "shcpep_branches.h"
#include "shcpep_crt.h"
#include "shcpep_flow.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

int SHC_CDECL count_common_tail_records(shcpep_node *block_a,
                                        shcpep_node *block_b,
                                        shcpep_psd **tail_a,
                                        shcpep_psd **tail_b, short mode)
{
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    // In R32, whose build R01 links, declaring count first makes VC4.1
    // reverse the operands of the comparison that ends the scan.
    int previous;
    int count;
#else
    int count;
    int previous;
#endif
    shcpep_psd *a;
    shcpep_psd *b;
    shcpep_psd *first_b;
    shcpep_psd *first_a;
    shcpep_psd *branch;
    signed char scratch;

    count = 0;
#if defined(SHC_SATURN) || defined(SHC_SF3)
    shcpep_xjump_reset();
#endif
    first_b = 0;
    first_a = 0;
    previous = 0;
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_str_dc_cmp_start);
    }
    a = find_block_final_record(block_a);
    branch = a;
    b = find_block_final_record(block_b);
    if (a == 0 || (a->op != SHC_OP_JUMP && a->op != SHC_OP_RETURN) ||
        a->u1.ea1->labels == 0) {
        return 0;
    }
    a = find_previous_psd_record(block_a, a);
    switch (mode) {
    case SHCPEP_TAIL_FALLS_IN:
        if (b == 0 || b->op == SHC_OP_JUMP || b->op == SHC_OP_RETURN) {
            return 0;
        }
        scratch = (signed char)branch->tmp;
#if defined(SHC_SATURN) || defined(SHC_SF3)
        shcpep_xjump_jt(branch->tmp, -1);
#endif
        break;
    case SHCPEP_TAIL_JUMPS_IN:
        if (b == 0 || (b->op != SHC_OP_JUMP && b->op != SHC_OP_RETURN) ||
            b->u1.ea1->labels == 0) {
            return 0;
        }
        scratch = (signed char)b->tmp;
#if defined(SHC_SATURN) || defined(SHC_SF3)
        shcpep_xjump_jt(branch->tmp, b->tmp);
        shcpep_ret_pair(branch, b, &scratch);
#endif
        b = find_previous_psd_record(block_b, b);
        break;
    default:
        return 0;
    }

    while (b != 0 && a != 0) {
        if (b->op != a->op || b->flg != a->flg || b->misc != a->misc ||
            b->tmp != a->tmp || b->sp_travel != a->sp_travel) {
            break;
        }
        switch (b->op) {
#if SHC_VC6
        // VC6 in R04 to R13 shares ASM with CASEJMP and compares CTBL and CENT
        // data with the label cases.
        case SHC_OP_LINE:
            if (b->u1.lin.state == a->u1.lin.state &&
                b->u1.lin.pad_01 == a->u1.lin.pad_01 &&
                b->u1.lin.pad_02 == a->u1.lin.pad_02 &&
                b->u2.val == a->u2.val) {
                first_b = b;
                first_a = a;
                count++;
            } else if (b->u2.val != a->u2.val) {
                // VC6 folds this exit into the next one. Its position
                // sets the registers for the following cases.
                break;
            }
            // Fall through.
        case SHC_OP_SWBGN:
        case SHC_OP_SWEND:
            break;
        case SHC_OP_CTBL:
        case SHC_OP_CENT:
            if (b->filno != a->filno || b->linno != a->linno) {
                break;
            }
            // Fall through.
        case SHC_OP_LABEL:
        case SHC_OP_CLABEL:
        case SHC_OP_DLABEL:
        case SHC_OP_FLABEL:
            if (b->u1.lbl.labno == a->u1.lbl.labno &&
                b->u1.lbl.pad_02 == a->u1.lbl.pad_02 &&
                b->u2.val == a->u2.val) {
                first_b = b;
                first_a = a;
                count++;
            }
            break;
        case SHC_OP_ASM:
        case SHC_OP_CASEJMP:
            if (b->filno == a->filno && b->linno == a->linno &&
                b->u1.casmin == a->u1.casmin && b->u2.val == a->u2.val) {
                first_b = b;
                first_a = a;
                count++;
            }
            break;
#else
        case SHC_OP_ASM:
            if (b->filno == a->filno && b->linno == a->linno &&
                b->u1.body_offset == a->u1.body_offset &&
                b->u2.asm_size == a->u2.asm_size) {
                count++;
                first_b = b;
                first_a = a;
            }
            break;
        case SHC_OP_CASEJMP:
            if (b->filno == a->filno && b->linno == a->linno &&
                b->u1.casmin == a->u1.casmin && b->u2.val == a->u2.val) {
                count++;
                first_b = b;
                first_a = a;
            }
            break;
        case SHC_OP_CTBL:
        case SHC_OP_CENT:
            if (b->filno == a->filno && b->linno == a->linno &&
                b->u1.lbl.labno == a->u1.lbl.labno &&
                b->u1.lbl.pad_02 == a->u1.lbl.pad_02 &&
                b->u2.val == a->u2.val) {
                count++;
                first_b = b;
                first_a = a;
            }
            break;
        case SHC_OP_LABEL:
        case SHC_OP_CLABEL:
        case SHC_OP_DLABEL:
        case SHC_OP_FLABEL:
            if (b->u1.lbl.labno == a->u1.lbl.labno &&
                b->u1.lbl.pad_02 == a->u1.lbl.pad_02 &&
                b->u2.val == a->u2.val) {
                count++;
                first_b = b;
                first_a = a;
            }
            break;
        case SHC_OP_LINE:
            if (b->u1.lin.state == a->u1.lin.state &&
                b->u1.lin.pad_01 == a->u1.lin.pad_01 &&
                b->u1.lin.pad_02 == a->u1.lin.pad_02 &&
                b->u2.val == a->u2.val) {
                count++;
                first_b = b;
                first_a = a;
            }
            break;
        case SHC_OP_SWBGN:
        case SHC_OP_SWEND:
            break;
#endif
        default:
            if (common_code_ea_equal(b->u1.ea1, a->u1.ea1) == 1 &&
                common_code_ea_equal(b->u2.ea2, a->u2.ea2) == 1 &&
                !operand_uses_register(a, scratch, 1) &&
                !operand_uses_register(a, scratch, 2)) {
#if SHC_VC6
                // VC6 in R04 to R13 shares these three updates with the other
                // cases only with count last.
                first_b = b;
                first_a = a;
                count++;
#else
                count++;
                first_b = b;
                first_a = a;
#endif
            }
            break;
        }
        if (count == previous) {
            break;
        }
#if defined(SHC_SATURN) || defined(SHC_SF3)
        shcpep_xjump_tail_add(b);
#endif
        a = find_previous_psd_record(block_a, a);
        b = find_previous_psd_record(block_b, b);
        previous = count;
    }
#if defined(SHC_SATURN) || defined(SHC_SF3)
    shcpep_xjump_prev(block_a, first_a, block_b, first_b);
#endif
    *tail_a = first_a;
    *tail_b = first_b;
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_str_dc_cmp_rp_r1, tail_a, tail_b);
        stock_printf(g_str_dc_cmp_end, count);
    }
    return count;
}
