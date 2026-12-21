// Write the .db1 records of a scope, a label and a symbol, and the records
// that frame a symbol's type. From R31 on, pass each symbol and tag to the
// .dwi file too.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_disc.h"
#include "shcfrt_io.h"

void SHC_CDECL emit_dbg_scope_record(signed char scope_code)
{
    signed char rec_tag;
    signed char len_byte;
    signed char nested;

    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDPS_START);
        stock_printf(TRACE_DPS_FLG, scope_code);
    }
    if (g_cmn_info->debug_enabled != 0 && g_cmn_info->err_count == 0 &&
        (scope_code != SHCFRT_DB1_SCOPE_FILE || g_dps_file_emitted == 0) &&
        (scope_code != (signed char)SHCFRT_DB1_SCOPE_FILE_END ||
         g_dps_end_emitted == 0)) {
        rec_tag = SHCFRT_DB1_SCOPE;
        emit_dbg_bytes(&rec_tag, 1);
        len_byte = 0;
        emit_dbg_bytes(&len_byte, 1);
        emit_dbg_bytes(&scope_code, 1);
        if ((scope_code & (signed char)SHCFRT_DB1_END) == 0) {
            if (scope_code == SHCFRT_DB1_SCOPE_FILE) {
                g_dps_file_emitted = 1;
                nested = 0;
            } else {
                nested = 1;
            }
            emit_dbg_bytes(&nested, 1);
            emit_dbg_bytes(&g_db1_magic_1001, 2);
            emit_dbg_bytes(&g_db1_zero_word, 2);
        } else if (scope_code == (signed char)SHCFRT_DB1_SCOPE_FILE_END) {
            g_dps_end_emitted = 1;
        }
        flush_dbg_record();
    }
    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDPS_END);
    }
}

void SHC_CDECL emit_dbg_label_record(shcfrt_label_sym *lp)
{
    signed char rec_tag;
    signed char len_byte;
    signed char sym_kind;
    unsigned char name_len;
    signed char label_storage;
    int zero_offset;
    char *name_ptr;

    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDLBL_START);
        dump_label_symbol(lp, "outDLBL");
    }
    if (g_cmn_info->debug_enabled != 0 && g_cmn_info->err_count == 0) {
        rec_tag = SHCFRT_DB1_SYMBOL;
        emit_dbg_bytes(&rec_tag, 1);
        len_byte = 0;
        emit_dbg_bytes(&len_byte, 1);
        sym_kind = SHCFRT_DB1_KIND_LABEL;
        emit_dbg_bytes(&sym_kind, 1);
        emit_dbg_bytes(&lp->ltsymtno, 2);
        name_len = (unsigned char)lp->ltnamsp->name_len;
        emit_dbg_bytes(&name_len, 1);
        name_ptr = lp->ltnamsp->name_ptr;
        label_storage = SHCFRT_DB1_STORE_STATIC;
        emit_dbg_bytes(&label_storage, 1);
        zero_offset = 0;
        emit_dbg_bytes(&zero_offset, 4);
        emit_dbg_bytes(&lp->ltfileno, 2);
        emit_dbg_bytes(&lp->ltlineno, 2);
        emit_dbg_bytes(&g_db1_magic_1001, 2);
        flush_dbg_record();
        buf_write(g_db1_stream, name_ptr, (int)name_len);
    }
    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDLBL_END);
    }
}

void SHC_CDECL emit_dbg_sym_record(shcfrt_sym *sp)
{
    signed char rec_tag;
    signed char len_byte;
    signed char sym_kind;
    unsigned char name_len;
    signed char storage SHCFRT_NATIVE_INIT(0);
    signed char tag_kind SHCFRT_NATIVE_INIT(0);
    signed char val_len;
#if SHC_RELEASE >= 5031
    short sym_no;
#endif
    int type_size;
    int enum_val;
    int val_buf;
    char *name_ptr SHCFRT_NATIVE_INIT(0);
    shcfrt_type *tp;

    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDSY_START);
        dump_symbol_entry(sp, "outDSY");
    }
    if (g_cmn_info->debug_enabled != 0 && g_cmn_info->err_count == 0 &&
        sp->vrsymtno > g_min_dbg_sym_no) {
        if (g_dps_file_emitted == 0) {
            emit_dbg_scope_record(SHCFRT_DB1_SCOPE_FILE);
        }
        g_cur_dbg_sym = sp;
        rec_tag = SHCFRT_DB1_SYMBOL;
        emit_dbg_bytes(&rec_tag, 1);
        len_byte = 0;
        emit_dbg_bytes(&len_byte, 1);
        switch (sp->vtnamec) {
        case SHCFRT_NAME_OBJECT:
        case SHCFRT_NAME_UNDEFINED_FUNCTION:
            tp = sp->vttypep;
            if (TB_BASE(tp->tbtype) == TB_FUNCTION) {
                sym_kind = SHCFRT_DB1_KIND_FUNCTION;
            } else {
                sym_kind = SHCFRT_DB1_KIND_VARIABLE;
            }
            emit_dbg_bytes(&sym_kind, 1);
#if SHC_RELEASE >= 5031
            sym_no = sp->vrsymtno;
#endif
            emit_dbg_bytes(&sp->vrsymtno, 2);
            name_len = (unsigned char)sp->vtnamsp->name_len;
            emit_dbg_bytes(&name_len, 1);
            name_ptr = sp->vtnamsp->name_ptr;
            switch (sp->vrmode) {
            case VRMODE_GLOBAL:
                storage = SHCFRT_DB1_STORE_GLOBAL;
                break;
            case VRMODE_EXTERN:
                storage = SHCFRT_DB1_STORE_EXTERN;
                break;
            case VRMODE_FILE_STATIC:
            case VRMODE_BLOCK_STATIC:
                storage = SHCFRT_DB1_STORE_STATIC;
                break;
            case VRMODE_AUTO:
                storage = SHCFRT_DB1_STORE_STACK;
                break;
            case VRMODE_REGISTER:
                storage = SHCFRT_DB1_STORE_REGISTER;
                break;
            default:
                emit_diag_by_file_id(sp->vtfileno, sp->vtlineno,
                                     SHCFRT_MSG_DBG_SYMBOL_STORAGE, 0);
                fatal_exit(SHC_STAGE_STATUS_INTERNAL);
                break;
            }
            emit_dbg_bytes(&storage, 1);
            if (TB_BASE(tp->tbtype) == TB_FUNCTION ||
                TB_BASE(tp->tbtype) == TB_VOID) {
                type_size = 0;
            } else {
                type_size = get_type_size(tp);
            }
            emit_dbg_bytes(&type_size, 4);
            emit_dbg_bytes(&sp->vtfileno, 2);
            emit_dbg_bytes(&sp->vtlineno, 2);
            emit_dbg_bytes(&g_db1_magic_1001, 2);
            break;
        case SHCFRT_NAME_TYPEDEF:
            tp = sp->vttypep;
            sym_kind = SHCFRT_DB1_KIND_TYPEDEF;
            emit_dbg_bytes(&sym_kind, 1);
#if SHC_RELEASE >= 5031
            sym_no = sp->vrsymtno;
#endif
            emit_dbg_bytes(&sp->vrsymtno, 2);
            name_len = (unsigned char)sp->vtnamsp->name_len;
            emit_dbg_bytes(&name_len, 1);
            name_ptr = sp->vtnamsp->name_ptr;
            emit_dbg_bytes(&sp->vtfileno, 2);
            emit_dbg_bytes(&sp->vtlineno, 2);
            emit_dbg_bytes(&g_db1_magic_1001, 2);
            break;
        case SHCFRT_NAME_TAG:
            tp = sp->vttypep;
            sym_kind = SHCFRT_DB1_KIND_TAG;
            emit_dbg_bytes(&sym_kind, 1);
#if SHC_RELEASE >= 5031
            sym_no = sp->vrsymtno;
#endif
            emit_dbg_bytes(&sp->vrsymtno, 2);
            if ((sp->vrflag & VR_UNNAMED) != 0) {
                name_len = 0;
                emit_dbg_bytes(&name_len, 1);
            } else {
                name_len = (unsigned char)sp->vtnamsp->name_len;
                emit_dbg_bytes(&name_len, 1);
                name_ptr = sp->vtnamsp->name_ptr;
            }
            emit_dbg_bytes(&sp->vtfileno, 2);
            emit_dbg_bytes(&sp->vtlineno, 2);
            emit_dbg_bytes(&g_db1_magic_1001, 2);
            switch (sp->vrintrno) {
            case SHCFRT_TAG_STRUCT:
                tag_kind = SHCFRT_TAG_STRUCT;
                break;
            case SHCFRT_TAG_UNION:
                tag_kind = SHCFRT_TAG_UNION;
                break;
            case SHCFRT_TAG_ENUM:
                tag_kind = SHCFRT_TAG_ENUM;
                break;
            default:
                emit_diag_by_file_id(sp->vtfileno, sp->vtlineno,
                                     SHCFRT_MSG_DBG_TAG_KIND, 0);
                fatal_exit(SHC_STAGE_STATUS_INTERNAL);
                break;
            }
            emit_dbg_bytes(&tag_kind, 1);
            break;
        case SHCFRT_NAME_ENUMERATOR:
            tp = sp->vttypep;
            sym_kind = SHCFRT_DB1_KIND_ENUMERATOR;
            emit_dbg_bytes(&sym_kind, 1);
#if SHC_RELEASE >= 5031
            sym_no = sp->vrsymtno;
#endif
            emit_dbg_bytes(&sp->vrsymtno, 2);
            name_len = (unsigned char)sp->vtnamsp->name_len;
            emit_dbg_bytes(&name_len, 1);
            name_ptr = sp->vtnamsp->name_ptr;
            val_len = 4;
            emit_dbg_bytes(&val_len, 1);
            enum_val = ((shcfrt_enum_sym *)sp)->emmenbrc;
            if (bswap32_to_ptr(&enum_val, &val_buf) != 0) {
                emit_diag_by_file_id(sp->vtfileno, sp->vtlineno,
                                     SHCFRT_MSG_DBG_SWAP_FAILED, 0);
                fatal_exit(SHC_STAGE_STATUS_INTERNAL);
            }
            emit_dbg_bytes(&val_buf, val_len);
            emit_dbg_bytes(&sp->vtfileno, 2);
            emit_dbg_bytes(&sp->vtlineno, 2);
            emit_dbg_bytes(&g_db1_magic_1001, 2);
            break;
        default:
            emit_diag_by_file_id(sp->vtfileno, sp->vtlineno,
                                 SHCFRT_MSG_DBG_NAME_CLASS, 0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
            // A test may link a fatal_exit that returns. The native build
            // then writes nothing more, since sym_kind and tp hold no
            // symbol's values.
#if !defined(_MSC_VER) || defined(__clang__)
            return;
#else
            break;
#endif
        }
        flush_dbg_record();
        if (name_len != 0) {
            buf_write(g_db1_stream, name_ptr, (int)name_len);
        }
#if SHC_RELEASE >= 5031
        emit_dbg_type_record(tp, sym_kind, sym_no);
#else
        emit_dbg_type_record(tp, sym_kind);
#endif
    }
    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDSY_END);
    }
}

#if SHC_RELEASE >= 5031
void SHC_CDECL emit_dbg_type_record(shcfrt_type *tp, signed char sym_kind,
                                    short sym_no)
#else
void SHC_CDECL emit_dbg_type_record(shcfrt_type *tp, int sym_kind)
#endif
{
    signed char rec_tag;
    signed char len_byte;
    signed char end_flg;

    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDTY_START);
    }
    rec_tag = SHCFRT_DB1_TYPE;
    emit_dbg_bytes(&rec_tag, 1);
    len_byte = 0;
    emit_dbg_bytes(&len_byte, 1);
    end_flg = 0;
    emit_dbg_bytes(&end_flg, 1);
    emit_dbg_bytes(&g_db1_magic_1001, 2);
    emit_dbg_bytes(&g_db1_zero_word, 2);
    flush_dbg_record();
#if SHC_RELEASE >= 5031
    if (g_cmn_info->dwi_enabled != 0) {
        if (sym_kind == SHCFRT_DB1_KIND_TAG) {
            if (TB_IS_RECORD(tp->tbtype)) {
                update_disc_tag(tp);
            }
        } else if (sym_kind != SHCFRT_DB1_KIND_ENUMERATOR) {
            write_disc_symbol(sym_no, tp);
        }
    }
#endif
    emit_dbg_base_type(tp, (signed char)sym_kind);
    emit_dbg_bytes(&rec_tag, 1);
    emit_dbg_bytes(&len_byte, 1);
    end_flg = (signed char)SHCFRT_DB1_END;
    emit_dbg_bytes(&end_flg, 1);
    flush_dbg_record();
    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDTY_END);
    }
}
