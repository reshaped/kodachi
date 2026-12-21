// Write the .db1 record of a type's base, then those of the types derived
// from it, outermost first.
#include "shc_release.h"
#include "shcfrt/trace.h"

#include "shcfrt_debug.h"
#include "shcfrt_io.h"

void SHC_CDECL emit_dbg_base_type(shcfrt_type *tp, signed char sym_kind)
{
    signed char rec_tag;
    signed char len_byte;
    signed char bt_kind SHCFRT_NATIVE_INIT(0);
    signed char bt_attr;
    int type_size;
    shcfrt_type *cur;
    shcfrt_sym *tag_sym;

    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDBT_START);
    }
    rec_tag = SHCFRT_DB1_BASE_TYPE;
    emit_dbg_bytes(&rec_tag, 1);
    len_byte = 0;
    emit_dbg_bytes(&len_byte, 1);
    cur = tp;
    while (cur->link.next_type != 0 && !TB_IS_RECORD(cur->tbtype)) {
        cur = cur->link.next_type;
    }
#if SHC_RELEASE >= 5031
    switch (TB_BASE(effective_type(cur))) {
#else
    switch (TB_BASE(cur->tbtype)) {
#endif
    case TB_VOID:
        bt_kind = SHCFRT_DB1_BT_VOID;
        emit_dbg_bytes(&bt_kind, 1);
        type_size = 0;
        emit_dbg_bytes(&type_size, 4);
        bt_attr = -1;
        emit_dbg_bytes(&bt_attr, 1);
        break;
    case TB_CHAR:
        bt_kind = SHCFRT_DB1_BT_CHAR;
        emit_dbg_bytes(&bt_kind, 1);
        type_size = get_type_size(cur);
        emit_dbg_bytes(&type_size, 4);
        bt_attr = (signed char)(((cur->tbtype & TB_UNSIGNED) << 4) | 0x3f);
        emit_dbg_bytes(&bt_attr, 1);
        break;
    case TB_SHORT:
    case TB_INT:
    case TB_LONG:
        if ((cur->tbflag & TF_KIND) == TF_ENUM &&
            sym_kind != SHCFRT_DB1_KIND_ENUMERATOR) {
            tag_sym = get_enum_tag_sym(cur);
            if (sym_kind == SHCFRT_DB1_KIND_TAG) {
                bt_kind = SHCFRT_DB1_BT_ENUM;
                emit_dbg_bytes(&bt_kind, 1);
                type_size = get_type_size(cur);
                emit_dbg_bytes(&type_size, 4);
                bt_attr = -1;
                emit_dbg_bytes(&bt_attr, 1);
            } else {
                bt_kind = SHCFRT_DB1_BT_TAGGED;
                emit_dbg_bytes(&bt_kind, 1);
                type_size = get_type_size(cur);
                emit_dbg_bytes(&type_size, 4);
                bt_attr = -1;
                emit_dbg_bytes(&bt_attr, 1);
                emit_dbg_bytes(&tag_sym->vrsymtno, 2);
            }
        } else {
            bt_kind = SHCFRT_DB1_BT_INTEGER;
            emit_dbg_bytes(&bt_kind, 1);
            type_size = get_type_size(cur);
            emit_dbg_bytes(&type_size, 4);
            bt_attr = (signed char)(((cur->tbtype & TB_UNSIGNED) << 4) | 0x3f);
            emit_dbg_bytes(&bt_attr, 1);
        }
        break;
    case TB_FLOAT:
    case TB_DOUBLE:
    case TB_LDOUBLE:
        bt_kind = SHCFRT_DB1_BT_FLOAT;
        emit_dbg_bytes(&bt_kind, 1);
        type_size = get_type_size(cur);
        emit_dbg_bytes(&type_size, 4);
#if SHC_RELEASE == 5010
        if (TB_BASE(cur->tbtype) == TB_FLOAT) {
            bt_attr = SHCFRT_DB1_PREC_SINGLE;
        } else if (TB_BASE(cur->tbtype) == TB_DOUBLE &&
                   (g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) !=
                       0) {
#else
        if (SHCFRT_IS_FLT(cur->tbtype)) {
#endif
            bt_attr = SHCFRT_DB1_PREC_SINGLE;
        } else {
            bt_attr = SHCFRT_DB1_PREC_DOUBLE;
        }
        emit_dbg_bytes(&bt_attr, 1);
        break;
    case TB_RECORD_ALIGN1:
    case TB_RECORD_ALIGN2:
    case TB_RECORD_ALIGN4:
        tag_sym = get_struct_tag_sym(cur);
        if (tag_sym != 0 && sym_kind != SHCFRT_DB1_KIND_TAG) {
            bt_kind = SHCFRT_DB1_BT_TAGGED;
            emit_dbg_bytes(&bt_kind, 1);
            type_size = get_type_size(cur);
            emit_dbg_bytes(&type_size, 4);
            bt_attr = -1;
            emit_dbg_bytes(&bt_attr, 1);
            emit_dbg_bytes(&tag_sym->vrsymtno, 2);
        } else {
            bt_kind = SHCFRT_DB1_BT_STRUCT;
            emit_dbg_bytes(&bt_kind, 1);
            type_size = get_type_size(cur);
            emit_dbg_bytes(&type_size, 4);
            bt_attr = -1;
            emit_dbg_bytes(&bt_attr, 1);
        }
        break;
    default:
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_DBG_BASE_TYPE, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        break;
    }
    emit_dbg_bytes(&g_db1_magic_1001, 2);
    emit_dbg_bytes(&g_db1_zero_word, 2);
    flush_dbg_record();
    cur = tp;
    while (cur->link.next_type != 0) {
        if (TB_IS_RECORD(cur->tbtype)) {
            if (bt_kind == SHCFRT_DB1_BT_STRUCT) {
                cur = emit_dbg_derived_type(cur, bt_kind);
            }
            break;
        }
        cur = emit_dbg_derived_type(cur, bt_kind);
        cur = cur->link.next_type;
    }
    if ((cur->tbflag & TF_KIND) == TF_ENUM && bt_kind == SHCFRT_DB1_BT_ENUM) {
        emit_dbg_derived_type(cur, bt_kind);
    }
    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        stock_printf(TRACE_OUTDBT_END);
    }
}
