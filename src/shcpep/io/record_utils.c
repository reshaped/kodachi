// Record deletion, label accounting and searches through a block.
#include "shcpep_crt.h"
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_state.h"

#define RECORD_VOLATILE 0x80
#define ABS16_HELPERS 1
#define ABS16_ALL 3

void SHC_CDECL delete_psd_record(shcpep_psd *rec)
{
    unsigned char op;

    if ((g_stage_flags & SHCPEP_TRACE_SCAN) != 0) {
        stock_printf(g_fmt_delcode_start, rec);
    }
    op = rec->op;
    if (op == SHC_OP_LINE || op == SHC_OP_SWBGN || op == SHC_OP_SWEND ||
        op == SHC_OP_BBGN || op == SHC_OP_ASM || op == SHC_OP_BEND ||
        op == SHC_OP_CASEJMP) {
        return;
    }
    if ((op >= SHC_OP_LABEL && op <= SHC_OP_FLABEL) || op == SHC_OP_CTBL ||
        op == SHC_OP_CENT) {
        rec->filno = 0;
        rec->linno = 0;
        rec->u1.lbl.labno = 0;
        rec->u1.lbl.pad_02 = 0;
        rec->u2.val = 0;
    } else {
        rec->filno = 0;
        rec->linno = 0;
        if (rec->u1.ea1 != 0) {
            free_ea(rec->u1.ea1);
            rec->u1.ea1 = 0;
        }
        if (rec->u2.ea2 != 0) {
            free_ea(rec->u2.ea2);
            rec->u2.ea2 = 0;
        }
    }
    rec->op = SHC_OP_DUMMY;
    rec->flg = 0;
    rec->misc = 0;
    rec->tmp = SHCPEP_NO_TMP;
    rec->sp_travel = 0;
    rec->expno = 0;
    if ((g_stage_flags & SHCPEP_TRACE_SCAN) != 0) {
        stock_printf(g_fmt_delcode_end, rec);
    }
}

void SHC_CDECL decrement_label_ref_count(short labno)
{
    shcpep_symbol *sym;

    if (labno < 0) {
        labno = (short)-labno;
    }
    if (labno > SHCPEP_LAST_HELPER) {
        sym = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
        while (sym->labno != labno) {
            sym = sym->hash_next;
        }
    } else {
        sym = 0;
    }
    if ((g_stage_flags & SHCPEP_TRACE_LABELS) != 0) {
        stock_printf(g_fmt_labno, labno);
        stock_printf(g_fmt_labtype, g_current_symbol->kind);
        stock_printf(g_fmt_label_refcnt, g_current_symbol->ref_count);
    }
    if (sym != 0) {
        if ((sym->kind & SHC_AS_TAG_MASK) == SHC_AS_LABEL ||
            ((sym->kind & SHC_AS_TAG_MASK) == SHC_AS_CASE_LABEL &&
             (sym->flags & SHCPEP_SYM_REF_COUNTED) != 0) ||
            ((sym->kind & SHC_AS_TAG_MASK) == SHC_AS_DEFAULT_LABEL &&
             (sym->flags & SHCPEP_SYM_REF_COUNTED) != 0) ||
            (sym->kind & SHC_AS_TAG_MASK) == SHC_AS_NAMED_LABEL) {
            sym->ref_count--;
            if ((g_stage_flags & SHCPEP_TRACE_LABELS) != 0) {
                stock_printf(g_fmt_dec_labno, labno);
                stock_printf(g_fmt_refcnt, g_current_symbol->ref_count);
            }
        }
    }
}

void SHC_CDECL increment_label_ref_count(short labno)
{
    g_current_symbol = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
    while (g_current_symbol->labno != labno) {
        g_current_symbol = g_current_symbol->hash_next;
    }
    if ((g_stage_flags & SHCPEP_TRACE_LABELS) != 0) {
        stock_printf(g_fmt_inclad_start, labno);
        stock_printf(g_fmt_labtype, g_current_symbol->kind);
        stock_printf(g_fmt_refcnt, g_current_symbol->ref_count);
    }
    // The loop has already read through g_current_symbol, so it can't be
    // null. Without the originals' test, VC4.1's function is nine bytes
    // shorter. Under VC6, 92 to 94 of its 218 bytes differ.
    if (g_current_symbol != 0) {
        unsigned char kind = g_current_symbol->kind & SHC_AS_TAG_MASK;
        if (kind == SHC_AS_LABEL || kind == SHC_AS_CASE_LABEL ||
            kind == SHC_AS_DEFAULT_LABEL || kind == SHC_AS_NAMED_LABEL) {
            g_current_symbol->ref_count++;
            g_current_symbol->flags |= SHCPEP_SYM_REF_COUNTED;
            if ((g_stage_flags & SHCPEP_TRACE_LABELS) != 0) {
                stock_printf(g_fmt_inc_labno, labno);
                stock_printf(g_fmt_label_refcnt, g_current_symbol->ref_count);
            }
        }
    }
}

int SHC_CDECL is_record_volatile(shcpep_psd *rec)
{
    int result = 0;

    if ((g_stage_flags & SHCPEP_TRACE_REGISTERS) != 0) {
        stock_printf(g_fmt_opvolchk_start);
    }
    if ((rec->flg & RECORD_VOLATILE) == RECORD_VOLATILE) {
        result = 1;
    }
    if ((g_stage_flags & SHCPEP_TRACE_REGISTERS) != 0) {
        stock_printf(g_fmt_opvolchk_end, result);
    }
#if SHC_RELEASE == 5010
    if (SHCPEP_R10_BARRIER(rec)) {
        result = 1;
    }
#endif
    return result;
}

// Moving this search past is_record_volatile can reverse VC4.1's
// comparison of cur with target. The counts above let R10 and the
// later releases share this order.
shcpep_psd *SHC_CDECL find_previous_psd_record(shcpep_node *node,
                                               shcpep_psd *target)
{
    shcpep_psd *prev = 0;
    shcpep_psd *cur;
    short i;

    if ((g_stage_flags & SHCPEP_TRACE_SCAN) != 0) {
        stock_printf(g_fmt_prefind_start, node, target);
    }
    while (node != 0) {
        cur = node->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, cur++) {
            if (cur == target) {
                if ((g_stage_flags & SHCPEP_TRACE_SCAN) != 0) {
                    stock_printf(g_fmt_prefind_hit_psd, prev);
                    stock_printf(g_fmt_prefind_hit_node, node);
                }
                return prev;
            }
            if (!SHCPEP_FLOW_IGNORED(cur->op)) {
                prev = cur;
            }
        }
        node = node->next;
    }
    if ((g_stage_flags & SHCPEP_TRACE_SCAN) != 0) {
        stock_printf(g_fmt_prefind_end_node, node);
        stock_printf(g_fmt_prefind_end_psd, prev);
    }
    return prev;
}

char SHC_CDECL record_has_memory_source(shcpep_psd *rec)
{
    char result = 0;
    unsigned char op = rec->op;

    if (op == SHC_OP_CASEJMP || op == SHC_OP_CTBL || op == SHC_OP_CENT ||
        op == SHC_OP_LINE || op == SHC_OP_BBGN || op == SHC_OP_BEND ||
        op == SHC_OP_ASM || (op >= SHC_OP_LABEL && op <= SHC_OP_FLABEL)) {
        return 0;
    }
    if (op == SHC_OP_MOVA || op == SHC_OP_MOVA_LC) {
        return 0;
    }
    if (op == SHC_OP_FMOV_IMM) {
        result = 1;
    }
    if (rec->u1.ea1 != 0) {
        char mode = SHC_EA_MODE(rec->u1.ea1);
        if ((mode >= SHC_EA_INDIRECT && mode <= SHC_EA_POSTINC) ||
            (mode >= SHC_EA_DISP && mode <= SHC_EA_GBR_INDEXED)) {
            result = 1;
        }
    }
    return result;
}

int SHC_CDECL is_movi_feeding_stack_add(shcpep_node *node, shcpep_psd *rec)
{
    shcpep_psd *next;

    if (rec->op == SHC_OP_MOVI && rec->u1.ea1->labels == 0) {
        next = find_next_psd_record(node, rec);
        if (next != 0 && (next->op == SHC_OP_ADD || next->op == SHC_OP_SUB) &&
            next->u2.ea2->base == SHC_REG_SP &&
            SHC_EA_MODE(next->u1.ea1) == SHC_EA_REG &&
            next->u1.ea1->base == rec->u2.ea2->base) {
            return 1;
        }
    }
    return 0;
}

shcpep_symbol *SHC_CDECL find_label_symbol(short labno)
{
    shcpep_symbol *sym = 0;

    if (labno > SHCPEP_LAST_HELPER) {
        sym = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
        while (sym != 0 && sym->labno != labno) {
            sym = sym->hash_next;
        }
    }
    return sym;
}

int SHC_CDECL label_uses_abs16(short labno)
{
    int result = 0;
    unsigned char mode = g_driver_info->abs16;

    if (mode == ABS16_ALL ||
        ((mode & ABS16_HELPERS) != 0 && labno <= SHCPEP_LAST_HELPER)) {
        return 1;
    }
    g_current_symbol = find_label_symbol(labno);
    if (g_current_symbol != 0 &&
        (g_current_symbol->attributes & SHCPEP_ATTR_ABS16) != 0) {
        result = 1;
    }
    return result;
}

shcpep_node *SHC_CDECL find_next_nonempty_block(shcpep_node *block)
{
    shcpep_node *node;
    shcpep_psd *rec;
    int i;

    for (block = block->next_block; block != 0; block = block->next_block) {
        if (block->labno != 0 || block->target_labno != 0) {
            return block;
        }
        for (node = block; node != 0; node = node->next) {
            rec = node->recs;
            for (i = 0; i < SHCPEP_NODE_CAPACITY && rec != 0; i++, rec++) {
                if (!SHCPEP_FLOW_IGNORED(rec->op)) {
                    return block;
                }
            }
        }
    }
    return block;
}

shcpep_node *SHC_CDECL find_node_containing_record(shcpep_node *node,
                                                   shcpep_psd *rec)
{
    shcpep_psd *cur;
    short i;

    if ((g_stage_flags & SHCPEP_TRACE_SCAN) != 0) {
        stock_printf(g_fmt_cnode_start, rec, node);
    }
    while (node != 0) {
        cur = node->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, cur++) {
            if (cur == rec) {
                return node;
            }
        }
        node = node->next;
    }
    return 0;
}
