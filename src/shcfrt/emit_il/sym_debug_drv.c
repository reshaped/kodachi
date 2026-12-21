// Write the .db1 records of a derived type, a function's parameters and a
// record's members, and stage each record's bytes.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"

// The byte a bit-field member's record writes before its width.
#define MEMBER_BIT_FIELD 0x80

shcfrt_type *SHC_CDECL emit_dbg_derived_type(shcfrt_type *tp, int bt_kind)
{
    signed char rec_tag;
    signed char len_byte;
    signed char end_flg;
    signed char dims;
    signed char arg_cnt;
    short i;
    int elem_sz;
    int bound;
    int dim_flag;
    shcfrt_type *elem_tp;
    shcfrt_type *cur;
    shcfrt_enum_member *em;

    (void)bt_kind;
    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDRV_START);
    }
    if (TB_IS_ARRAY(tp->tbtype)) {
        rec_tag = SHCFRT_DB1_ARRAY;
        emit_dbg_bytes(&rec_tag, 1);
        len_byte = 0;
        emit_dbg_bytes(&len_byte, 1);
        elem_tp = tp;
        while (TB_IS_ARRAY(elem_tp->tbtype)) {
            elem_tp = elem_tp->link.next_type;
        }
        elem_sz = get_type_size(elem_tp);
        emit_dbg_bytes(&elem_sz, 4);
        dims = tp->tbdmno;
        emit_dbg_bytes(&dims, 1);
        // The originals start cur at 0 and take tp on the first pass. With
        // cur = tp before the loop, VC4.1 emits 1143 bytes instead of 1155.
        // VC6 emits 1040 instead of 1044.
        for (i = 1, cur = 0; i <= dims; i++) {
            if (cur == 0) {
                cur = tp;
            } else {
                cur = cur->link.next_type;
            }
            emit_dbg_bytes(&g_arr_dim_hdr1, 1);
            emit_dbg_bytes(&g_arr_dim_hdr2, 1);
            bound = cur->info_08.tbeleno;
            emit_dbg_bytes(&bound, 4);
            emit_dbg_bytes(&g_arr_dim_hdr3, 1);
            // dim_flag is 1 for a dimension with a bound and 0 without. VC4.1,
            // R10 to R03, builds the original only from the if: from the
            // conditional, it has 1145 bytes for 1155. VC6, R04 to R13,
            // builds the original's SETNE only from the conditional: from the
            // if, it has 1049 bytes for 1044.
#if SHC_VC6
            dim_flag = bound != 0 ? 1 : 0;
#else
            dim_flag = 1;
            if (bound == 0) {
                dim_flag = 0;
            }
#endif
            emit_dbg_bytes(&dim_flag, 4);
        }
        emit_dbg_bytes(&g_db1_magic_1001, 2);
        emit_dbg_bytes(&g_db1_zero_word, 2);
        flush_dbg_record();
        tp = cur;
    } else if (TB_BASE(tp->tbtype) == TB_POINTER) {
        rec_tag = SHCFRT_DB1_POINTER;
        emit_dbg_bytes(&rec_tag, 1);
        len_byte = 0;
        emit_dbg_bytes(&len_byte, 1);
        emit_dbg_bytes(&g_db1_magic_1001, 2);
        emit_dbg_bytes(&g_db1_zero_word, 2);
        flush_dbg_record();
    } else if (TB_BASE(tp->tbtype) == TB_FUNCTION) {
        rec_tag = SHCFRT_DB1_FUNCTION;
        emit_dbg_bytes(&rec_tag, 1);
        len_byte = 0;
        emit_dbg_bytes(&len_byte, 1);
        end_flg = 0;
        emit_dbg_bytes(&end_flg, 1);
        if (tp->info_08.fn.tbargno != 0) {
            arg_cnt = tp->info_08.fn.tbargno;
            emit_dbg_bytes(&arg_cnt, 1);
            emit_dbg_bytes(&g_db1_magic_1001, 2);
            emit_dbg_bytes(&g_db1_zero_word, 2);
            flush_dbg_record();
            emit_dbg_func_args(tp->info_0c.proto_args,
                               (tp->info_08.fn.tbfunflg & FN_VARIADIC) != 0);
        } else {
            arg_cnt = 0;
            emit_dbg_bytes(&arg_cnt, 1);
            emit_dbg_bytes(&g_db1_magic_1001, 2);
            emit_dbg_bytes(&g_db1_zero_word, 2);
            flush_dbg_record();
        }
        emit_dbg_bytes(&rec_tag, 1);
        emit_dbg_bytes(&len_byte, 1);
        end_flg = (signed char)SHCFRT_DB1_END;
        emit_dbg_bytes(&end_flg, 1);
        flush_dbg_record();
    } else if (TB_IS_RECORD(tp->tbtype)) {
        rec_tag = SHCFRT_DB1_STRUCT;
        emit_dbg_bytes(&rec_tag, 1);
        len_byte = 0;
        emit_dbg_bytes(&len_byte, 1);
        end_flg = 0;
        emit_dbg_bytes(&end_flg, 1);
        emit_dbg_bytes(&g_db1_magic_1001, 2);
        emit_dbg_bytes(&g_db1_zero_word, 2);
        flush_dbg_record();
        emit_dbg_struct_members(get_struct_members(tp));
        emit_dbg_bytes(&rec_tag, 1);
        emit_dbg_bytes(&len_byte, 1);
        end_flg = (signed char)SHCFRT_DB1_END;
        emit_dbg_bytes(&end_flg, 1);
        flush_dbg_record();
    } else if ((tp->tbflag & TF_KIND) == TF_ENUM) {
        rec_tag = SHCFRT_DB1_ENUM;
        emit_dbg_bytes(&rec_tag, 1);
        len_byte = 0;
        emit_dbg_bytes(&len_byte, 1);
        end_flg = 0;
        emit_dbg_bytes(&end_flg, 1);
        emit_dbg_bytes(&g_db1_magic_1001, 2);
        emit_dbg_bytes(&g_db1_zero_word, 2);
        flush_dbg_record();
        for (em = get_enum_members(tp); em != 0; em = em->next_point) {
            emit_dbg_sym_record((shcfrt_sym *)em->syb_point);
        }
        emit_dbg_bytes(&rec_tag, 1);
        emit_dbg_bytes(&len_byte, 1);
        end_flg = (signed char)SHCFRT_DB1_END;
        emit_dbg_bytes(&end_flg, 1);
        flush_dbg_record();
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_DBG_DERIVED_TYPE, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDRV_END);
    }
    return tp;
}

#if SHC_RELEASE >= 5104
void SHC_CDECL emit_dbg_func_args(shcfrt_proto_arg *argp, int varargs_arg)
#else
void SHC_CDECL emit_dbg_func_args(shcfrt_proto_arg *argp, short varargs_flag)
#endif
{
    signed char rec_tag;
    signed char len_byte;
#if SHC_RELEASE >= 5104
    short varargs_flag = (short)varargs_arg;
#endif
    signed char sym_kind;
    signed char storage SHCFRT_NATIVE_INIT(0);
    signed char is_vararg;
    unsigned char name_len;
    short sym_no;
    int type_size;
    // VC4.1 builds R10's and R26's originals only with arg_tp declared last,
    // and R28's to R03's only with it first. In the other order, 23 bytes
    // differ. VC6 builds either.
#if SHC_VC4 && SHC_RELEASE < 5028
    shcfrt_sym *sym;
    shcfrt_proto_arg *next_arg;
    shcfrt_type *arg_tp;
#else
    shcfrt_type *arg_tp;
    shcfrt_sym *sym;
    shcfrt_proto_arg *next_arg;
#endif
    char *name_ptr SHCFRT_NATIVE_INIT(0);

    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDARG_START);
    }
    rec_tag = SHCFRT_DB1_SYMBOL;
    len_byte = 0;
    sym_kind = SHCFRT_DB1_KIND_PARAMETER;
    while (argp != 0) {
        next_arg = argp->ptnext;
        arg_tp = argp->pttypep;
        emit_dbg_bytes(&rec_tag, 1);
        emit_dbg_bytes(&len_byte, 1);
        emit_dbg_bytes(&sym_kind, 1);
        sym = argp->ptsymep;
        if (sym != 0 && g_block_level == 0) {
            sym_no = sym->vrsymtno;
            emit_dbg_bytes(&sym_no, 2);
            name_len = (unsigned char)sym->vtnamsp->name_len;
            emit_dbg_bytes(&name_len, 1);
            name_ptr = sym->vtnamsp->name_ptr;
            switch (sym->vrmode) {
            case VRMODE_PARAM:
                storage = SHCFRT_DB1_STORE_STACK;
                break;
            case VRMODE_REG_PARAM:
                storage = SHCFRT_DB1_STORE_REGISTER;
                break;
            default:
                emit_diag_by_file_id(sym->vtfileno, sym->vtlineno,
                                     SHCFRT_MSG_DBG_PARAM_STORAGE, 0);
                fatal_exit(SHC_STAGE_STATUS_INTERNAL);
                break;
            }
            emit_dbg_bytes(&storage, 1);
            if (TB_BASE(arg_tp->tbtype) == TB_VOID) {
                type_size = 0;
            } else {
                type_size = get_type_size(arg_tp);
            }
            emit_dbg_bytes(&type_size, 4);
            emit_dbg_bytes(&sym->vtfileno, 2);
            emit_dbg_bytes(&sym->vtlineno, 2);
            emit_dbg_bytes(&g_db1_magic_1001, 2);
        } else {
            alloc_neg_sym_id();
            sym_no = (short)g_neg_sym_id;
            emit_dbg_bytes(&sym_no, 2);
            name_len = 0;
            emit_dbg_bytes(&name_len, 1);
            storage = SHCFRT_DB1_STORE_STACK;
            emit_dbg_bytes(&storage, 1);
            if (TB_BASE(arg_tp->tbtype) == TB_VOID) {
                type_size = 0;
            } else {
                type_size = get_type_size(arg_tp);
            }
            emit_dbg_bytes(&type_size, 4);
            emit_dbg_bytes(&g_cur_dbg_sym->vtfileno, 2);
            emit_dbg_bytes(&g_cur_dbg_sym->vtlineno, 2);
            emit_dbg_bytes(&g_db1_magic_1001, 2);
        }
        if (next_arg == 0 && varargs_flag == 1) {
            is_vararg = 1;
        } else {
            is_vararg = 0;
        }
        emit_dbg_bytes(&is_vararg, 1);
        flush_dbg_record();
        if (name_len != 0) {
            buf_write(g_db1_stream, name_ptr, (int)name_len);
        }
#if SHC_RELEASE >= 5031
        emit_dbg_type_record(arg_tp, sym_kind, sym_no);
#else
        emit_dbg_type_record(arg_tp, sym_kind);
#endif
        argp = next_arg;
    }
    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDARG_END);
    }
}

void SHC_CDECL emit_dbg_struct_members(shcfrt_member *mp)
{
    signed char rec_tag;
    signed char len_byte;
    signed char sym_kind;
    signed char bit_flg;
    unsigned char name_len;
    short sym_no;
    int type_size;
    int mem_off;
    int bit_off;
    shcfrt_type *tp;
    char *name_ptr;

    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDMEM_START);
    }
    rec_tag = SHCFRT_DB1_SYMBOL;
    len_byte = 0;
    sym_kind = SHCFRT_DB1_KIND_MEMBER;
    while (mp != 0) {
        tp = mp->sttypep;
        emit_dbg_bytes(&rec_tag, 1);
        emit_dbg_bytes(&len_byte, 1);
        emit_dbg_bytes(&sym_kind, 1);
        sym_no = mp->stsymtno;
        emit_dbg_bytes(&sym_no, 2);
        name_len = (unsigned char)mp->stnamel;
        emit_dbg_bytes(&name_len, 1);
        name_ptr = mp->stnamep;
        if (mp->stbitflg == 1) {
            bit_flg = (signed char)MEMBER_BIT_FIELD;
            emit_dbg_bytes(&bit_flg, 1);
            type_size = (int)mp->stbitsz;
            emit_dbg_bytes(&type_size, 4);
            mem_off = mp->ststroff;
            emit_dbg_bytes(&mem_off, 4);
            bit_off = (int)mp->stbitoff;
            emit_dbg_bytes(&bit_off, 4);
        } else {
            bit_flg = 0;
            emit_dbg_bytes(&bit_flg, 1);
            type_size = get_type_size(tp);
            emit_dbg_bytes(&type_size, 4);
            mem_off = mp->ststroff;
            emit_dbg_bytes(&mem_off, 4);
        }
        emit_dbg_bytes(&mp->stfileno, 2);
        emit_dbg_bytes(&mp->stlineno, 2);
        emit_dbg_bytes(&g_db1_magic_1001, 2);
        flush_dbg_record();
        buf_write(g_db1_stream, name_ptr, (int)name_len);
#if SHC_RELEASE >= 5031
        emit_dbg_type_record(tp, sym_kind, sym_no);
#else
        emit_dbg_type_record(tp, sym_kind);
#endif
        mp = mp->stnextp;
    }
    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDMEM_END);
    }
}

void SHC_CDECL emit_dbg_bytes(const void *src, int len)
{
    int i;
    const unsigned char *p;

    p = (const unsigned char *)src;
    if ((int)(g_dbg_rec_ptr - g_dbg_rec_buf) + len <
        (int)sizeof(g_dbg_rec_buf)) {
        for (i = 0; i < len; i++) {
            *g_dbg_rec_ptr++ = p[i];
        }
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_DBG_RECORD_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
}

void SHC_CDECL flush_dbg_record(void)
{
    unsigned char len;

    if ((int)(g_dbg_rec_ptr - g_dbg_rec_buf) < (int)sizeof(g_dbg_rec_buf)) {
        len = (unsigned char)(g_dbg_rec_ptr - g_dbg_rec_buf);
        g_dbg_rec_buf[1] = len;
        buf_write(g_db1_stream, g_dbg_rec_buf, len);
        g_dbg_rec_ptr = g_dbg_rec_buf;
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_DBG_RECORD_LENGTH, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
}
