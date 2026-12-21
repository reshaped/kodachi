// Find the type an initializer's next value fills, and write the value to
// the .int file: a character array's string, a pooled string's address, a
// bit-field packed into its unit, or a folded constant.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"

shcfrt_type *SHC_CDECL get_mtype(short *in_array)
{
    shcfrt_type *res;
    shcfrt_type *utp;
    shcfrt_member *mem;
    short k;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_GET_MTYPE_START);
    }
    *in_array = 0;

    if (g_inbt_top != 0) {
        if ((g_inbt_top->typep->tbflag & TF_KIND) == TF_STRUCT) {
            g_inbt_top->elements++;
            mem = get_struct_members(g_inbt_top->typep);
            k = 1;
            while (mem != 0 && k < g_inbt_top->elements) {
                k++;
                mem = mem->stnextp;
            }
            if (mem != 0) {
                res = mem->sttypep;
            } else {
                res = 0;
            }
        } else if (TB_IS_ARRAY(g_inbt_top->typep->tbtype) &&
                   TB_BASE(g_inbt_top->typep->link.next_type->tbtype) ==
                       TB_CHAR &&
                   g_cur_tok->lit_kind == SHCFRT_STRING &&
                   ((g_inbt_top->typep->info_08.tbeleno == 0 &&
                     g_inbt_top->elements == 0) ||
                    (g_inbt_top->typep->info_08.tbeleno != 0 &&
                     g_inbt_top->remaining_bytes ==
                         get_size(g_inbt_top->typep)))) {
            *in_array = 1;
            g_inbt_top->flags |= SHCFRT_INIT_ARRAY_STRING;
            res = g_inbt_top->typep;
        } else if (TB_IS_ARRAY(g_inbt_top->typep->tbtype)) {
            *in_array = 1;
            g_inbt_top->elements++;
            utp = g_inbt_top->typep;
            if (utp->info_08.tbeleno != 0 &&
                g_inbt_top->elements > utp->info_08.tbeleno) {
                res = 0;
            } else {
                res = utp->link.next_type;
            }
        } else {
            g_inbt_top->elements++;
            if (g_inbt_top->elements > 1) {
                res = 0;
            } else {
                res = g_inbt_top->typep;
            }
        }
    } else {
        res = 0;
    }

    g_union_pad_flag = 0;
    if (res != 0 && (res->tbflag & TF_KIND) == TF_UNION) {
        utp = res;
        g_union_pad_flag = 1;
        while (res != 0 && (res->tbflag & TF_KIND) == TF_UNION) {
            res = get_struct_members(res)->sttypep;
        }
        g_union_pad_size = get_size(utp) - get_size(res);
        if (!TB_IS_ARRAY(g_inbt_top->typep->tbtype) ||
            g_inbt_top->typep->info_08.tbeleno != 0) {
            g_inbt_top->remaining_bytes -= g_union_pad_size;
        }
        if ((res->tbflag & TF_KIND) != TF_STRUCT && !TB_IS_ARRAY(res->tbtype)) {
            sub_inbt(res);
            set_inbt(res);
            g_inbt_top->elements++;
        }
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_GET_MTYPE_END);
    }
    return res;
}

void SHC_CDECL put_istr(int arr_len, int str_len, const char *str)
{
    int emit_len;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_PUT_ISTR_START);
    }
    if (arr_len != 0) {
        if (arr_len - str_len > 0) {
            emit_len = str_len;
            g_union_pad_size += arr_len - str_len;
        } else {
            emit_len = arr_len;
        }
    } else {
        emit_len = str_len;
    }

    buf_write(g_init_stream, &g_il_tag_init_start, 1);
    g_str_len_word = (short)emit_len;
    if (g_str_len_word != 0) {
        buf_write(g_init_stream, &g_il_tag_str_lit, 1);
        buf_write(g_init_stream, &g_str_len_word, 2);
        buf_write(g_init_stream, str, emit_len);
    }
    if (g_union_pad_size != 0) {
        buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
        buf_write(g_init_stream, &g_union_pad_size, 4);
        g_union_pad_size = 0;
    }
    buf_write(g_init_stream, &g_il_tag_init_end, 1);

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_PUT_ISTR_END);
    }
}

#if !defined(_MSC_VER)
void SHC_CDECL discard_literal_array_type(shcfrt_type *tp)
{
    if (tp != 0 && TB_BASE(tp->tbtype) == TB_ARRAY_ALIGN1 &&
        tp->tbrefcnt == 0) {
        tp->link.next_type->tbrefcnt--;
        stock_free(tp);
    }
}
#endif

short SHC_CDECL put_stre(int str_len, const char *str)
{
    short sym_id;
    short qual;
    shcfrt_type *bty;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_PUT_STRE_START);
    }
    bty = alc_bty(SHCFRT_TYPE_BIT_CHAR);
    if (g_cmn_info->strings_in_data == 1) {
        qual = TB_ARRAY_ALIGN1;
    } else {
        qual = TB_ARRAY_ALIGN1 | TB_CONST;
    }
    bty = alloc_type_node(qual, bty);
#if SHC_RELEASE >= 5031
    if (intern_str_lit(str_len, str, effective_type(bty), &sym_id) != 0) {
#else
    if (intern_str_lit(str_len, str, (signed char)bty->tbtype, &sym_id) != 0) {
#endif
        buf_write(g_buf_tmp, &sym_id, 2);
        buf_write(g_buf_tmp, &g_il_tag_init_start, 1);
        g_str_len_word = (short)str_len;
        if (g_str_len_word != 0) {
            buf_write(g_buf_tmp, &g_il_tag_str_lit, 1);
            buf_write(g_buf_tmp, &g_str_len_word, 2);
            buf_write(g_buf_tmp, str, str_len);
        }
        buf_write(g_buf_tmp, &g_il_tag_init_end, 1);
    }
#if !defined(_MSC_VER)
    discard_literal_array_type(bty);
#endif
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_PUT_STRE_END);
    }
    return sym_id;
}

void SHC_CDECL put_ival(shcfrt_const_value *ival)
{
    short is_bit_field;
    shcfrt_member *mem;
    shcfrt_member *prev_mem;
    shcfrt_member *next_mem;
    shcfrt_init_frame *parent;
    short k;
    int unit_bits;
    int previous_size;
    unsigned int field_value;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_PUT_IVAL_START);
    }
    is_bit_field = 0;

    if ((g_inbt_top->typep->tbflag & TF_KIND) == TF_STRUCT) {
        k = 1;
        mem = get_struct_members(g_inbt_top->typep);
        prev_mem = 0;
        while (k < g_inbt_top->elements && mem != 0) {
            k++;
            prev_mem = mem;
            mem = mem->stnextp;
        }
        if (mem != 0 && mem->stbitflg != 0) {
            if (prev_mem != 0) {
                previous_size = get_size(prev_mem->sttypep);
                g_gap_bytes =
                    mem->ststroff - prev_mem->ststroff - previous_size;
                if (g_gap_bytes > 0) {
                    buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
                    buf_write(g_init_stream, &g_gap_bytes, 4);
                    g_inbt_top->remaining_bytes -= g_gap_bytes;
                }
            } else if (mem->ststroff != 0) {
                g_gap_bytes = mem->ststroff;
                buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
                buf_write(g_init_stream, &g_gap_bytes, 4);
                g_inbt_top->remaining_bytes -= g_gap_bytes;
            }
            if (g_bf_type == 0) {
#if SHC_RELEASE >= 5031
                g_bf_type = (unsigned char)effective_type(mem->sttypep);
#else
                g_bf_type = mem->sttypep->tbtype;
#endif
            }
            g_bf_type_blk = mem->sttypep;
            unit_bits = get_size(mem->sttypep) * 8;
            // stbitoff counts from the unit's top bit. The left shift drops
            // the value's bits above stbitsz, and the right shift then puts
            // the field's top bit stbitoff bits below the unit's.
            field_value = (unsigned int)ival->value.integer;
            field_value <<= (32 - mem->stbitsz);
            field_value >>= (mem->stbitoff - unit_bits + 32);
            g_bf_accum |= field_value;
            is_bit_field = 1;
            next_mem = mem->stnextp;
            if (next_mem != 0 && next_mem->stbitflg != 0 &&
                mem->ststroff == next_mem->ststroff) {
                g_bf_cont_flag = 1;
            } else {
                buf_write(g_init_stream, &g_bf_type, 1);
                buf_write(g_init_stream, &g_bf_accum, 4);
                g_bf_accum = 0;
                g_bf_type = 0;
            }
        } else {
            if (prev_mem != 0 && mem != 0) {
                previous_size = get_size(prev_mem->sttypep);
                g_gap_bytes =
                    mem->ststroff - prev_mem->ststroff - previous_size;
                if (g_gap_bytes > 0) {
                    buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
                    buf_write(g_init_stream, &g_gap_bytes, 4);
                    g_inbt_top->remaining_bytes -= g_gap_bytes;
                }
            } else if (prev_mem == 0 && mem != 0 && mem->ststroff != 0) {
                g_gap_bytes = mem->ststroff;
                buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
                buf_write(g_init_stream, &g_gap_bytes, 4);
                g_inbt_top->remaining_bytes -= g_gap_bytes;
            }
        }
    } else {
        parent = g_inbt_top->parent;
        if (parent != 0 && !TB_IS_ARRAY(g_inbt_top->typep->tbtype) &&
            (parent->typep->tbflag & TF_KIND) == TF_STRUCT) {
            k = 1;
            mem = get_struct_members(parent->typep);
            prev_mem = 0;
            while (k < parent->elements && mem != 0) {
                k++;
                prev_mem = mem;
                mem = mem->stnextp;
            }
            if (prev_mem != 0 && mem != 0) {
                previous_size = get_size(prev_mem->sttypep);
                g_gap_bytes =
                    mem->ststroff - prev_mem->ststroff - previous_size;
                if (g_gap_bytes > 0) {
                    buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
                    buf_write(g_init_stream, &g_gap_bytes, 4);
                    parent->remaining_bytes -= g_gap_bytes;
                }
            } else if (prev_mem == 0 && mem != 0 && mem->ststroff != 0) {
                g_gap_bytes = mem->ststroff;
                buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
                buf_write(g_init_stream, &g_gap_bytes, 4);
                parent->remaining_bytes -= g_gap_bytes;
            }
        }
    }

    if (is_bit_field == 0) {
#if SHC_RELEASE == 5010
        if (TB_BASE(ival->tbtype) == TB_LDOUBLE) {
            ival->tbtype = (unsigned char)((ival->tbtype & 7) | TB_DOUBLE);
        } else if ((g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) !=
                       0 &&
                   TB_BASE(ival->tbtype) == TB_DOUBLE) {
            ival->tbtype = (unsigned char)((ival->tbtype & 7) | TB_FLOAT);
        }
#else
        if (SHCFRT_IS_FLT(ival->tbtype)) {
            ival->tbtype = (unsigned char)((ival->tbtype & 7) | TB_FLOAT);
        } else if (SHCFRT_IS_DBL(ival->tbtype) ||
                   SHCFRT_IS_LDBL(ival->tbtype)) {
            ival->tbtype = (unsigned char)((ival->tbtype & 7) | TB_DOUBLE);
        }
#endif
        buf_write(g_init_stream, &ival->tbtype, 1);
        // A pointer constant writes its 2-byte symbol and 4-byte offset,
        // without the pad between them. A double and a long double each write
        // 8 bytes, from branches of their own. VC6 builds the originals of R04
        // and later only from the two branches. With one test of both, 95 of
        // its 1061 bytes differ. VC4.1 and VC4.2 build either.
        if (TB_BASE(ival->tbtype) == TB_POINTER) {
            buf_write(g_init_stream, &ival->value.address.symbol, 2);
            buf_write(g_init_stream, &ival->value.address.offset, 4);
        } else if (TB_IS_INTEGER(ival->tbtype)) {
            buf_write(g_init_stream, &ival->value.integer, 4);
        } else if (TB_BASE(ival->tbtype) == TB_FLOAT) {
            buf_write(g_init_stream, ival->value.words, 4);
        } else if (TB_BASE(ival->tbtype) == TB_DOUBLE) {
            buf_write(g_init_stream, ival->value.words, 8);
        } else if (TB_BASE(ival->tbtype) == TB_LDOUBLE) {
            buf_write(g_init_stream, ival->value.words, 8);
        }
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_PUT_IVAL_END);
    }
}
