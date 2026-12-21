// The remap mark changes how later passes test a call for register writes.
#include "shcpep_crt.h"
#include "shcpep_mask.h"
#include "shcpep_reorder.h"
#include "shcpep_state.h"

#define MARK_CHANGE(old, reg) ((old) != (reg) && !IS_CALL_ARG_REG(old))

void SHC_CDECL shift_record_registers(shcpep_psd *rec)
{
    signed char scratch;
    signed char first;
    signed char second;

    if ((g_stage_flags & SHCPEP_TRACE_REMAP) != 0) {
        stock_printf(g_fmt_before_shift_ea1);
        stock_printf(g_fmt_shift_psdop, (int)(signed char)rec->op);
        stock_printf(g_fmt_expno, rec->expno);
        stock_printf(g_fmt_tempreg_nl, (int)(signed char)rec->tmp);
        if (rec->u1.ea1 != 0) {
            stock_printf(g_fmt_basereg_sp, rec->u1.ea1->base);
            stock_printf(g_fmt_indexreg_sp, rec->u1.ea1->index);
        }
        if (rec->u2.ea2 != 0) {
            stock_printf(g_fmt_before_shift_ea2);
            stock_printf(g_fmt_basereg_sp, rec->u2.ea2->base);
            stock_printf(g_fmt_indexreg_nl, rec->u2.ea2->index);
        }
    }
    scratch = (signed char)rec->tmp;
    if (scratch != (signed char)SHCPEP_NO_TMP) {
        rec->tmp = (unsigned char)g_reg_remap_table[scratch];
    }
    if (rec->u1.ea1 != 0) {
        first = rec->u1.ea1->base;
        shift_ea_registers(rec->u1.ea1);
    }
    if (rec->u2.ea2 != 0) {
        second = rec->u2.ea2->base;
        shift_ea_registers(rec->u2.ea2);
    }
    if (MARK_CHANGE(scratch, (signed char)rec->tmp)) {
        rec->misc |= SHCPEP_REMAP_MARK;
    } else if ((rec->u1.ea1 != 0 && MARK_CHANGE(first, rec->u1.ea1->base)) ||
               (rec->u2.ea2 != 0 && MARK_CHANGE(second, rec->u2.ea2->base))) {
        rec->misc |= SHCPEP_REMAP_MARK;
    }

    if ((g_stage_flags & SHCPEP_TRACE_REMAP) != 0) {
        stock_printf(g_fmt_after_shift_ea1);
        stock_printf(g_fmt_tempreg_nl, (int)(signed char)rec->tmp);
        if (rec->u1.ea1 != 0) {
            stock_printf(g_fmt_basereg_sp, rec->u1.ea1->base);
            stock_printf(g_fmt_indexreg_sp, rec->u1.ea1->index);
        }
        if (rec->u2.ea2 != 0) {
            stock_printf(g_fmt_after_shift_ea2);
            stock_printf(g_fmt_basereg_sp, rec->u2.ea2->base);
            stock_printf(g_fmt_indexreg_nl, rec->u2.ea2->index);
        }
    }
}
