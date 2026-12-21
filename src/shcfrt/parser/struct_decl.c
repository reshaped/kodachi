// Parse a member declaration's declarators and bit-field widths.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

void SHC_CDECL stdrls(shcfrt_type *st_tp, shcfrt_type *mem_base, int *bit_off_p,
                      int *byte_off_p, int *unit_bits_p, short is_union)
{
    int bf_width;
    shcfrt_const_value ival;
    shcfrt_decl_name nm;
    short first_done;
    short err;
    shcfrt_type *mem_tp;
    shcfrt_expr *expr;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_STDRLS_START);
    }
    first_done = 0;
    err = 0;

    do {
        if (first_done != 0) {
            next_parser_tok();
            if (g_cur_tok->eof_flag != 0) {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                err = SHCFRT_ERR_FAILED;
            }
        }
        if (err == 0) {
            nm.name_ptr = 0;
            if (g_cur_tok->delim_kind != SHCFRT_COLON) {
                mem_tp = dr(mem_base, &nm);
                if (g_cur_tok->eof_flag != 0) {
                    err = SHCFRT_ERR_FAILED;
                }
            } else {
                mem_tp = mem_base;
            }

            if (g_cur_tok->delim_kind == SHCFRT_COLON) {
                next_parser_tok();
                if ((g_cur_tok->expr_flags & SHCFRT_EXPR_START) != 0) {
                    expr = parse_const_expr_top();
                    if (expr != 0) {
                        err = sm_cnst(expr, 0, &ival);
                        if (err != 0) {
                            // A width that parses but isn't an integer
                            // constant ends the list without a member.
                            emit_diag_by_file_id(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_BAD_BITFIELD_WIDTH, 0);
                            bf_width = -1;
                        } else {
                            bf_width = ival.value.integer;
                            // -1 marks a non-bit-field member; remap a written
                            // width of -1 to -2 so sm_dits still diagnoses
                            // negative width.
                            if (bf_width == -1) {
                                bf_width--;
                            }
                        }
                        if (bf_width != -1) {
                            sm_dits(mem_tp, &nm, &bf_width, is_union);
                        }
                    } else {
                        // A width that fails to parse is dropped, and a named
                        // member is added without one.
                        bf_width = -1;
                    }
                } else {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = skp_tk(
                        0, (SHCFRT_DELIM_SEMICOLON | SHCFRT_DELIM_RBRACE));
                    g_decl_syntax_err = 1;
                }
            } else {
                bf_width = -1;
            }

            if (err == 0) {
                if (nm.name_ptr == 0 && (bf_width == -1 || bf_width == 0)) {
                    if (bf_width == 0 && *bit_off_p != 0) {
                        *byte_off_p += *unit_bits_p / 8;
                        *unit_bits_p = 0;
                        *bit_off_p = 0;
                    }
                } else {
                    mk_member(st_tp, mem_tp, &nm, bit_off_p, byte_off_p,
                              unit_bits_p, bf_width, is_union);
                }
            }
        }
        first_done = 1;
    } while (err == 0 && g_cur_tok->delim_kind == SHCFRT_COMMA);

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_STDRLS_END);
    }
}
