// Local folds share the register masks used by the flow passes.
#include "shcpep_alloc.h"
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_flow.h"
#include "shcpep_io.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_reorder.h"
#include "shcpep_state.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

#define HIGH_NIBBLE 0xf0
#define MSG_UNKNOWN_OPCODE 4844
// Most opcodes are class 4. They neither start nor end an unreachable
// run and are cleared inside one.
#define REACH_NONE 0
#define REACH_KEPT 1
#define REACH_LABEL 2
#define REACH_JUMP 3

#define IN_MASK(m, r, available)                                               \
    (((available) && (r) >= 0 && (r) < SHCPEP_HIGH_REG)                        \
         ? (((m)[0] & g_reg_mask_table[r]) != 0)                               \
         : (((available) && (r) >= SHCPEP_HIGH_REG && REG_MASK_IN_TABLE(r))    \
                ? (((m)[1] & g_reg_mask_table[r]) != 0)                        \
                : 0))
// VC4.1 in R10 to R03 tests the shared mask before each word. VC6 in R04 to R13
// retains the first test.
#define IN_SHARED_MASK(m, r) IN_MASK(m, r, REG_MASK_PTR(m) != 0)
#define AT_BASE(ea)                                                            \
    (SHC_EA_MODE(ea) == SHC_EA_INDIRECT ||                                     \
     (SHC_EA_MODE(ea) == SHC_EA_DISP && (ea)->disp == 0))

void SHC_CDECL rewrite_repeated_movi_per_register(shcpep_node *node)
{
    shcpep_node *part;
    shcpep_psd *rec;
    unsigned int seen[2];
    signed char reg;
    int i;

    seen[0] = g_reg_mask_table[SHC_REG_SP];
    seen[1] = 0xffffffffU;
    for (part = node; part != 0; part = part->next) {
        rec = part->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            if (rec->op == SHC_OP_MOVI) {
                reg = rec->u2.ea2->base;
#if SHC_VC6
                // VC6 in R04 to R13 tests the address of seen once before
                // reading or extending the mask.
                if (REG_MASK_PTR(seen) != 0) {
#endif
                    if (IN_MASK(seen, reg, 1)) {
                        break;
                    }
                    REG_MASK_ADD(seen, reg);
#if SHC_VC6
                }
#endif
                rewrite_next_movi_of_register(part, rec);
            }
        }
    }
}

void SHC_CDECL rewrite_movi_from_previous_value(shcpep_psd *prev,
                                                shcpep_psd *cur)
{
    shcpep_ea *before;
    shcpep_ea *after;
    shcpep_label_ref *ref;
    shcpep_label_ref *next;
    int old_value;
    int value;
    int delta;
    unsigned char op;

    if (prev->op != SHC_OP_MOVI || cur->op != SHC_OP_MOVI) {
        return;
    }
    before = prev->u1.ea1;
    after = cur->u1.ea1;
    if (!immediates_match_except_value(before, after)) {
        return;
    }
    old_value = before->disp;
    value = after->disp;
    if (after->labels == 0 && SHCPEP_FITS_SIGNED_BYTE(value)) {
        return;
    }
    delta = SHCPEP_MOVI_DELTA(value, old_value);
    if (SHCPEP_FITS_SIGNED_BYTE(delta)) {
        cur->op = SHC_OP_ADD;
        cur->flg = SHC_SIZE_LONG;
        cur->tmp = SHCPEP_NO_TMP;
        cur->u1.ea1->disp = delta;
        // Equal label terms cancel. This pass frees the list without
        // decrementing the symbols' reference counts.
        for (ref = after->labels; ref != 0; ref = next) {
            next = ref->next;
            pool_free(ref, sizeof(*ref));
        }
        after->labels = 0;
        return;
    }
    if (before->labels == 0) {
        op = find_shift_op_between_values((unsigned int)old_value,
                                          (unsigned int)value);
        switch (op) {
        case SHC_OP_SHLL2:
        case SHC_OP_SHLL8:
        case SHC_OP_SHLL16:
        case SHC_OP_SHLR2:
        case SHC_OP_SHLR8:
        case SHC_OP_SHLR16:
            cur->op = op;
            cur->flg = SHC_SIZE_LONG;
            cur->tmp = SHCPEP_NO_TMP;
            free_ea(after);
            cur->u1.ea1 = cur->u2.ea2;
            cur->u2.ea2 = 0;
            break;
        }
    }
}

void SHC_CDECL form_predecrement_postincrement_addressing(shcpep_node *node)
{
    shcpep_psd *rec;
    shcpep_psd *scan;
    shcpep_psd *add;
    shcpep_psd *load;
    signed char reg;

    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        stock_printf(g_str_prdecea_start_node, (unsigned long)node);
        dump_node_list_debug(node);
    }
    rec = node->recs;
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_str_prdecea_start_cp, (unsigned long)rec);
    }
    load = 0;
    add = 0;
    while (rec != 0) {
        if (rec->op == SHC_OP_ADD &&
            SHC_EA_MODE(rec->u1.ea1) == SHC_EA_IMMEDIATE &&
            (rec->u1.ea1->disp == -1 || rec->u1.ea1->disp == -2 ||
             rec->u1.ea1->disp == -4) &&
            rec->u1.ea1->labels == 0 && !is_record_volatile(rec)) {
            add = rec;
            reg = rec->u2.ea2->base;
        }
        // VC4.1 in R10 to R03 widens flg before masking the index into
        // g_access_size_bytes. Without the casts it masks the byte first,
        // two bytes longer. In R10 the casts also make the size tests
        // signed, with JG where unsigned gives JA.
        if (SHCPEP_IS_MOVE(rec->op) &&
#if SHC_RELEASE == 5010
            ((signed char)rec->flg & SHC_SIZE_MASK) <= SHC_SIZE_LONG &&
#endif
            AT_BASE(rec->u1.ea1) && SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG) {
            reg = rec->u1.ea1->base;
            if (reg != rec->u2.ea2->base && !is_record_volatile(rec)) {
                load = rec;
            }
        }
        if (add != 0 || load != 0) {
            scan = find_next_psd_record(node, rec);
            while (scan != 0) {
#if SHC_RELEASE == 5010
                if (SHCPEP_R10_BARRIER(scan)) {
                    break;
                }
#endif
                if (add != 0 && SHCPEP_IS_MOVE(scan->op) &&
#if defined(SHC_SATURN) || defined(SHC_SF3)
                    (shcpep_autoinc() & 2) == 0 &&
#endif
#if SHC_RELEASE == 5010
                    ((signed char)scan->flg & SHC_SIZE_MASK) <= SHC_SIZE_LONG &&
#endif
                    -g_access_size_bytes[(signed char)scan->flg &
                                         SHC_SIZE_MASK] == add->u1.ea1->disp &&
                    SHC_EA_MODE(scan->u1.ea1) == SHC_EA_REG &&
                    AT_BASE(scan->u2.ea2) && reg == scan->u2.ea2->base &&
                    scan->u1.ea1->base != scan->u2.ea2->base &&
                    !is_record_volatile(scan)) {
                    // INDIRECT and DISP both have bit 4 clear. Only
                    // the low nibble changes in either fold.
                    scan->u2.ea2->mode &= HIGH_NIBBLE;
                    scan->u2.ea2->mode |= SHC_EA_PREDEC;
                    delete_psd_record(add);
                    break;
                }
                if (load != 0 &&
#if defined(SHC_SATURN) || defined(SHC_SF3)
                    (shcpep_autoinc() & 1) == 0 &&
#endif
                    scan->op == SHC_OP_ADD &&
                    SHC_EA_MODE(scan->u1.ea1) == SHC_EA_IMMEDIATE &&
                    g_access_size_bytes[(signed char)load->flg &
                                        SHC_SIZE_MASK] == scan->u1.ea1->disp &&
                    reg == scan->u2.ea2->base && scan->u1.ea1->labels == 0 &&
                    !is_record_volatile(scan)) {
                    load->u1.ea1->mode &= HIGH_NIBBLE;
                    load->u1.ea1->mode |= SHC_EA_POSTINC;
                    delete_psd_record(scan);
                    break;
                }
                if (scan->op == SHC_OP_SLEEP || scan->op == SHC_OP_ASM ||
                    scan->op == SHC_OP_TRAPA || scan->op == SHC_OP_CASEJMP) {
                    break;
                }
                if (scan->op == SHC_OP_CALL || scan->op == SHC_OP_JSR ||
                    scan->op == SHC_OP_BSR || scan->op == SHC_OP_BSRF) {
                    if (call_register_effect(scan, reg, 0)) {
                        break;
                    }
#if SHC_RELEASE >= 5104
                    if (g_driver_info->iop_enabled) {
                        break;
                    }
#endif
                }
                if (compute_record_register_masks(scan)) {
                    break;
                }
                if (IN_SHARED_MASK(g_common_use_mask, reg) ||
                    IN_SHARED_MASK(g_common_def_mask, reg)) {
                    break;
                }
                scan = find_next_psd_record(node, scan);
                if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                    stock_printf(g_fmt_cp, (unsigned long)scan);
                }
            }
            load = 0;
            add = 0;
        }
        rec = find_next_psd_record(node, rec);
        if (g_stage_flags & SHCPEP_TRACE_SCAN) {
            stock_printf(g_fmt_cp, (unsigned long)rec);
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        dump_node_list_debug(g_current_node_list);
        stock_printf(g_str_prdecea_end);
    }
}

void SHC_CDECL delete_unreachable_record(shcpep_psd *rec)
{
    int kind;

    kind = g_op_reachability_class[rec->op];
    if (kind == REACH_NONE) {
        report_compiler_message(0, 0, MSG_UNKNOWN_OPCODE, 0, 0);
    }
    if (g_in_unreachable_code == 1) {
        if (kind == REACH_LABEL) {
            g_in_unreachable_code = 0;
        } else if (kind != REACH_KEPT) {
            if (rec->u1.ea1 != 0) {
                free_ea(rec->u1.ea1);
            }
            if (rec->u2.ea2 != 0) {
                free_ea(rec->u2.ea2);
            }
            // clear_psd_record would put SHCPEP_NO_TMP in tmp.
            rec->op = SHC_OP_DUMMY;
            rec->flg = 0;
            rec->misc = 0;
            rec->tmp = 0;
            rec->sp_travel = 0;
            rec->expno = 0;
            rec->filno = 0;
            rec->linno = 0;
            rec->u2.ea2 = 0;
            rec->u1.ea1 = 0;
        }
    } else if (kind == REACH_JUMP) {
        g_in_unreachable_code = 1;
    }
}

unsigned char SHC_CDECL find_shift_op_between_values(unsigned int v1,
                                                     unsigned int v2)
{
    unsigned int shifts[6];
    unsigned int i;
    unsigned int *p;

    shifts[0] = v1 << 2;
    shifts[1] = v1 << 8;
    shifts[2] = v1 << 16;
    shifts[3] = v1 >> 2;
    shifts[4] = v1 >> 8;
    shifts[5] = v1 >> 16;
    for (i = 0, p = shifts; i < 6; i++) {
        if (*p++ == v2) {
            return g_shift_op_for_value_ratio[i];
        }
    }
    return 0;
}

int SHC_CDECL immediates_match_except_value(shcpep_ea *a, shcpep_ea *b)
{
    int first;
    int second;
    int equal;

    equal = 0;
    if (SHC_EA_MODE(a) == SHC_EA_IMMEDIATE &&
        SHC_EA_MODE(b) == SHC_EA_IMMEDIATE) {
        first = a->disp;
        second = b->disp;
        a->disp = 0;
        b->disp = 0;
        equal = operands_equal(a, b);
        a->disp = first;
        b->disp = second;
    }
    return equal;
}

#if SHC_VC4
// VC4.1 keeps writes[0] in EBP from R10 to R03. Checking the local array too
// spills that word to the stack.
#define SAVE_MASK(local, shared)                                               \
    {                                                                          \
        if (REG_MASK_PTR(shared) != 0) {                                       \
            (local)[0] = (shared)[0];                                          \
            (local)[1] = (shared)[1];                                          \
        }                                                                      \
    }
#else
#define SAVE_MASK COPY_REGISTER_MASK
#endif

void SHC_CDECL merge_repeated_and_or_immediates(shcpep_node *node)
{
    shcpep_psd *first;
    shcpep_psd *scan;
    unsigned int writes[2];
    unsigned int reads[2];

    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        stock_printf(g_str_imandor_start_node, (unsigned long)node);
        dump_node_list_debug(node);
    }
    first = node->recs;
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_str_imandor_start_cp, (unsigned long)first);
    }
    while (first != 0) {
        if ((first->op == SHC_OP_AND || first->op == SHC_OP_OR) &&
            SHC_EA_MODE(first->u1.ea1) == SHC_EA_IMMEDIATE &&
            !is_record_volatile(first)) {
            compute_record_register_masks(first);
            SAVE_MASK(writes, g_common_def_mask);
            SAVE_MASK(reads, g_common_use_mask);
            scan = find_next_psd_record(node, first);
            while (scan != 0) {
#if SHC_RELEASE == 5010
                if (SHCPEP_R10_BARRIER(scan)) {
                    break;
                }
#endif
                // VC6 in R04 to R13 compares opcodes with XOR. Equality gives
                // CMP instead.
                if ((first->op ^ scan->op) == 0 &&
                    SHC_EA_MODE(scan->u1.ea1) == SHC_EA_IMMEDIATE &&
                    operands_equal(scan->u2.ea2, first->u2.ea2) == 1 &&
                    !is_record_volatile(scan)) {
                    int value = first->u1.ea1->disp;
                    if (first->op == SHC_OP_AND) {
                        value &= scan->u1.ea1->disp;
                    } else {
                        value |= scan->u1.ea1->disp;
                    }
                    first->u1.ea1->disp = value;
                    delete_psd_record(scan);
                } else {
                    if (scan->op == SHC_OP_CALL || scan->op == SHC_OP_JSR ||
                        scan->op == SHC_OP_BSR || scan->op == SHC_OP_BSRF ||
                        scan->op == SHC_OP_TRAPA || scan->op == SHC_OP_SLEEP ||
                        scan->op == SHC_OP_ASM) {
                        break;
                    }
                    compute_record_register_masks(scan);
                    if (REG_MASK_INTERSECT(g_common_def_mask, reads) ||
                        REG_MASK_INTERSECT(g_common_use_mask, writes)) {
                        break;
                    }
                }
                scan = find_next_psd_record(node, scan);
                if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                    stock_printf(g_fmt_cp, (unsigned long)scan);
                }
            }
        }
        first = find_next_psd_record(node, first);
        if (g_stage_flags & SHCPEP_TRACE_SCAN) {
            stock_printf(g_fmt_cp, (unsigned long)first);
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        dump_node_list_debug(g_current_node_list);
        stock_printf(g_str_imandor_end);
    }
}
