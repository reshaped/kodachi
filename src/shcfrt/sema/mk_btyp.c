// Incrementally combine declaration type-specifier and qualifier bitmasks into
// their canonical basic, tagged, or typedef-derived type descriptor.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

// SIMPLE_SPECIFIER and TABLE_SPECIFIER both hold when bits names no struct,
// union, enum or typedef. The original tests the four bits one by one in
// SIMPLE_SPECIFIER's places and together in TABLE_SPECIFIER's. With the
// one-by-one test in both, mk_btyp differs in every release.
#define SIMPLE_SPECIFIER(bits)                                                 \
    (((bits) & SHCFRT_TYPE_BIT_STRUCT) == 0 &&                                 \
     ((bits) & SHCFRT_TYPE_BIT_UNION) == 0 &&                                  \
     ((bits) & SHCFRT_TYPE_BIT_ENUM) == 0 &&                                   \
     ((bits) & SHCFRT_TYPE_BIT_TYPEDEF_NAME) == 0)
#define TABLE_SPECIFIER(bits) (((bits) & SHCFRT_TYPE_BITS_OWN_TYPE) == 0)

shcfrt_type *SHC_CDECL mk_btyp(short *spec_bits_p, short new_bit,
                               shcfrt_type *cur_tp, shcfrt_type *new_tp)
{
    short cur_bits;
    short i;
    short combined;
    shcfrt_type *res;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_BTYP_START);
    }

    cur_bits = *spec_bits_p;
    res = 0;

    if (sm_btyp(cur_bits, new_bit) != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_TYPE_COMBINATION, 0);
        res = cur_tp;
    } else {
        if (cur_bits == 0) {
            if (SIMPLE_SPECIFIER(new_bit)) {
                res = alc_bty(new_bit);
            } else {
                res = new_tp;
            }
        } else if (TABLE_SPECIFIER(cur_bits) && TABLE_SPECIFIER(new_bit)) {
            combined = (short)(cur_bits | new_bit);
            for (i = 0; g_btyptbl[i].btybit != -1; i++) {
                if (combined == g_btyptbl[i].btybit) {
                    res = g_btyptbl[i].typep;
                    break;
                }
            }
            if (res == 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_NO_SPECIFIER_TYPE, 0);
                fatal_exit(SHC_STAGE_STATUS_INTERNAL);
            }
        } else if (SIMPLE_SPECIFIER(cur_bits)) {
            // Because SIMPLE_SPECIFIER and TABLE_SPECIFIER test the same four
            // bits, new_bit always carries its own type here and the first
            // branch is unreachable.
            if (SIMPLE_SPECIFIER(new_bit)) {
                res = add_ty(cur_tp, new_bit);
            } else {
                res = cpy_ty(new_tp);
                if ((cur_bits & SHCFRT_TYPE_BIT_CONST) != 0) {
                    res = add_ty(res, SHCFRT_TYPE_BIT_CONST);
                }
                if ((cur_bits & SHCFRT_TYPE_BIT_VOLATILE) != 0) {
                    res = add_ty(res, SHCFRT_TYPE_BIT_VOLATILE);
                }
            }
        } else {
            res = cpy_ty(cur_tp);
            res = add_ty(res, new_bit);
        }
        *spec_bits_p = (short)(*spec_bits_p | new_bit);
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_BTYP_END);
    }
    return res;
}
