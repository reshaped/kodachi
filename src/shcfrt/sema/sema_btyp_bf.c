// Validate combinations of declaration type specifiers and qualifiers, and
// check bit-field base types, widths, and union membership.
#include "shcfrt/trace.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

short SHC_CDECL sm_btyp(short cur_bits, short new_bit)
{
    short err;
    short combined;
    short i;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_BTYP_START);
    }

    if (cur_bits == 0) {
        err = 0;
    } else if ((cur_bits & new_bit) != 0) {
        err = -1;
    } else if ((cur_bits & SHCFRT_TYPE_BITS_OWN_TYPE) == 0 &&
               (new_bit & SHCFRT_TYPE_BITS_OWN_TYPE) == 0) {
        combined = (short)(new_bit | cur_bits);
        err = -1;
        for (i = 0; g_btyptbl[i].btybit != -1; i++) {
            if (combined == g_btyptbl[i].btybit) {
                err = 0;
                break;
            }
        }
    } else {
        err = 0;
        if ((cur_bits & SHCFRT_TYPE_BIT_STRUCT) == 0 &&
            (cur_bits & SHCFRT_TYPE_BIT_UNION) == 0 &&
            (cur_bits & SHCFRT_TYPE_BIT_ENUM) == 0 &&
            (cur_bits & SHCFRT_TYPE_BIT_TYPEDEF_NAME) == 0) {
            if ((cur_bits & ~SHCFRT_TYPE_BIT_QUALIFIERS) != 0) {
                err = -1;
            }
        } else if ((new_bit & ~SHCFRT_TYPE_BIT_QUALIFIERS) != 0) {
            err = -1;
        }
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_BTYP_END);
    }
    return err;
}

short SHC_CDECL sm_dits(shcfrt_type *ty, const shcfrt_decl_name *name,
                        int *width_ptr, short is_union)
{
    short err;
    short max_bits;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_DITS_START);
    }

    err = 0;
    if (is_union != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_UNION_BITFIELD, 0);
        err = -1;
    } else if (*width_ptr < 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_BITFIELD_WIDTH, 0);
        err = -1;
    } else {
#if SHC_RELEASE >= 5031
        max_bits = get_bitfield_max_bits(effective_type(ty));
#else
        max_bits = get_bitfield_max_bits((char)ty->tbtype);
#endif
        if (max_bits == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_INVALID_BITFIELD_TYPE, 0);
            err = -1;
#if SHC_RELEASE < 5103
            // An enum bit-field reports SHCFRT_MSG_INVALID_BITFIELD_TYPE
            // too, through R01. R03 and later accept one.
        } else if ((ty->tbflag & TF_KIND) == TF_ENUM) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_INVALID_BITFIELD_TYPE, 0);
            err = -1;
#endif
        } else if ((int)max_bits < *width_ptr) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BITFIELD_TOO_WIDE, 0);
            err = -1;
        } else if (name->name_ptr != 0 && *width_ptr == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_ZERO_WIDTH_BITFIELD, 0);
            err = -1;
        }
    }

    if (err != 0) {
        *width_ptr = -1;
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_DITS_END);
    }
    return err;
}
