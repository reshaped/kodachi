// Populate and update object and function symbol bindings, record source
// positions, duplicate prototype parameter lists, and emit struct-initializer
// zero-padding runs.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

#define CLASS_BITS_AUTOMATIC (SHCFRT_CLASS_BIT_AUTO | SHCFRT_CLASS_BIT_REGISTER)

void SHC_CDECL set_vart(shcfrt_sym *sym, shcfrt_type *tp, signed char scls,
                        shcfrt_decl_name *nb)
{
    (void)nb;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_VART_START);
    }
    sym->vrflag = 0;
    if (tp != 0) {
        sym->vttypep = tp;
        tp->tbrefcnt++;
    } else {
        sym->vttypep = 0;
    }
    sym->vrflag2 = 0;
    if ((scls & SHCFRT_CLASS_BIT_REGISTER) != 0) {
        sym->vrmode = VRMODE_REGISTER;
    } else if ((scls & SHCFRT_CLASS_BIT_STATIC) != 0) {
        sym->vrmode = (signed char)((g_block_level != 0) ? VRMODE_BLOCK_STATIC
                                                         : VRMODE_FILE_STATIC);
    } else if ((scls & SHCFRT_CLASS_BIT_EXTERN) != 0) {
        sym->vrmode = VRMODE_EXTERN;
    } else {
        sym->vrmode =
            (signed char)((g_block_level != 0) ? VRMODE_AUTO : VRMODE_GLOBAL);
    }
    if ((scls & SHCFRT_CLASS_BIT_STATIC) != 0) {
        g_cmn_info->label_count++;
        if (g_cmn_info->label_count > SHCFRT_MAX_LABEL_ID) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_TOO_MANY_LABELS, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        sym->vrintrno = (short)g_cmn_info->label_count;
    } else {
        sym->vrintrno = 0;
    }
    if (sym->vrmode == VRMODE_GLOBAL || sym->vrmode == VRMODE_FILE_STATIC ||
        sym->vrmode == VRMODE_BLOCK_STATIC) {
        SHCFRT_SECTION_NO(sym) = g_cur_secno;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_VART_END);
    }
}

void SHC_CDECL rst_vart(shcfrt_sym *sym, shcfrt_type *tp, signed char scls)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_RST_VART_START);
    }
    if (sym->vrmode == VRMODE_EXTERN && scls == 0) {
        sym->vrmode = VRMODE_GLOBAL;
    }
    free_type_node(sym->vttypep);
    if (tp != 0) {
        sym->vttypep = tp;
        tp->tbrefcnt++;
    } else {
        sym->vttypep = 0;
    }
    if ((sym->vrflag2 & VR2_HIDDEN) != 0) {
        sym->vrflag2 &= (signed char)~VR2_HIDDEN;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_RST_VART_END);
    }
}

void SHC_CDECL set_varl(shcfrt_sym *sym, shcfrt_type *tp,
                        shcfrt_decl_name *name)
{
    (void)name;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_VARL_START);
    }
    sym->vrflag = 0;
    if (tp != 0) {
        sym->vttypep = tp;
        tp->tbrefcnt++;
    } else {
        sym->vttypep = 0;
    }
    sym->vrflag2 = 0;
    sym->vrmode = VRMODE_EXTERN;
    sym->vrintrno = 0;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_VARL_END);
    }
}

void SHC_CDECL set_prtg(shcfrt_sym *sym, shcfrt_type *tp, signed char scls,
                        shcfrt_decl_name *nb)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_PRTG_START);
    }
    sym->vrflag = 0;
    sym->vrflag2 = 0;
    if (tp != 0) {
        sym->vttypep = tp;
        tp->tbrefcnt++;
    } else {
        sym->vttypep = 0;
    }
    sym->vrflag = VR_FUNCTION;
    if ((scls & SHCFRT_CLASS_BIT_STATIC) != 0) {
        if (g_block_level != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_FUNCTION_DECL, 0);
            sym->vrmode = VRMODE_EXTERN;
            sym->vrintrno = 0;
        }
        sym->vrmode = VRMODE_FILE_STATIC;
        g_cmn_info->label_count++;
        if (g_cmn_info->label_count > SHCFRT_MAX_LABEL_ID) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_TOO_MANY_LABELS, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        sym->vrintrno = (short)g_cmn_info->label_count;
    } else {
        if ((scls & CLASS_BITS_AUTOMATIC) != 0) {
            emit_diag_by_file_id(nb->file_no, nb->line_no,
                                 (g_block_level != 0)
                                     ? SHCFRT_MSG_BAD_FUNCTION_DECL
                                     : SHCFRT_MSG_BAD_STORAGE_CLASS,
                                 0);
        }
        sym->vrmode = VRMODE_EXTERN;
        sym->vrintrno = 0;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_PRTG_END);
    }
}

void SHC_CDECL set_prtl(shcfrt_sym *sym, shcfrt_type *tp, signed char scls,
                        shcfrt_decl_name *nb)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_PRTL_START);
    }
    sym->vrflag = 0;
    sym->vrflag2 = 0;
    if (tp != 0) {
        sym->vttypep = tp;
        tp->tbrefcnt++;
    } else {
        sym->vttypep = 0;
    }
    sym->vrflag = VR_FUNCTION;
    sym->vrflag2 |= VR2_NO_RECORD;
    if (scls != 0 && (scls & SHCFRT_CLASS_BIT_EXTERN) == 0) {
        emit_diag_by_file_id(nb->file_no, nb->line_no,
                             SHCFRT_MSG_BAD_FUNCTION_DECL, 0);
    }
    sym->vrmode = VRMODE_EXTERN;
    sym->vrintrno = 0;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_PRTL_END);
    }
}

void SHC_CDECL rst_prtg(shcfrt_sym *sym, shcfrt_type *tp, signed char scls,
                        shcfrt_decl_name *nb)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_RST_PRTG_START);
    }
    // Replaces vttypep without releasing sym's previous type reference.
    sym->vrflag = 0;
    if (tp != 0) {
        sym->vttypep = tp;
        tp->tbrefcnt++;
    } else {
        sym->vttypep = 0;
    }
    sym->vrflag = VR_FUNCTION;
    if ((sym->vrflag2 & VR2_HIDDEN) != 0) {
        sym->vrflag2 &= (signed char)~VR2_HIDDEN;
    }
    if ((scls & SHCFRT_CLASS_BIT_STATIC) != 0) {
        sym->vrmode = VRMODE_FILE_STATIC;
        g_cmn_info->label_count++;
        if (g_cmn_info->label_count > SHCFRT_MAX_LABEL_ID) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_TOO_MANY_LABELS, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        sym->vrintrno = (short)g_cmn_info->label_count;
    } else {
        if ((scls & CLASS_BITS_AUTOMATIC) != 0) {
            emit_diag_by_file_id(nb->file_no, nb->line_no,
                                 SHCFRT_MSG_BAD_STORAGE_CLASS, 0);
        }
        sym->vrmode = VRMODE_EXTERN;
        sym->vrintrno = 0;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_RST_PRTG_END);
    }
}

void SHC_CDECL set_fnct(shcfrt_sym *sym, shcfrt_type *tp, signed char scls,
                        shcfrt_decl_name *nb)
{
    (void)nb;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_FNCT_START);
    }
    sym->vrflag = 0;
    if (tp != 0) {
        sym->vttypep = tp;
        tp->tbrefcnt++;
    } else {
        sym->vttypep = 0;
    }
    if ((scls & SHCFRT_CLASS_BIT_STATIC) != 0) {
        sym->vrmode = VRMODE_FILE_STATIC;
        g_cmn_info->label_count++;
        if (g_cmn_info->label_count > SHCFRT_MAX_LABEL_ID) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_TOO_MANY_LABELS, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        sym->vrintrno = (short)g_cmn_info->label_count;
    } else {
        sym->vrmode = VRMODE_GLOBAL;
        sym->vrintrno = 0;
    }
    SHCFRT_SECTION_NO(sym) = g_cur_secno;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_FNCT_END);
    }
}

void SHC_CDECL rst_fnct(shcfrt_sym *sym, shcfrt_type *tp, signed char scls)
{
    (void)scls;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_RST_FNCT_START);
    }
    sym->vtnamec = SHCFRT_NAME_OBJECT;
    if (sym->vrmode == VRMODE_EXTERN) {
        sym->vrmode = VRMODE_GLOBAL;
    }
    SHCFRT_SECTION_NO(sym) = g_cur_secno;
    tp->info_08.fn.tbpargno = sym->vttypep->info_08.fn.tbpargno;
    if ((sym->vttypep->info_08.fn.tbfunflg & FN_PROTOTYPE) == 0 ||
        sym->vttypep->info_0c.proto_args == 0 ||
        TB_BASE(sym->vttypep->info_0c.proto_args->pttypep->tbtype) != TB_VOID ||
        ((tp->info_08.fn.tbfunflg & FN_PROTOTYPE) != 0 &&
         (tp->info_08.fn.tbfunflg & FN_VARIADIC) != 0) ||
        tp->info_08.fn.tbargno != 0) {
        tp->info_08.fn.tbfunflg |=
            (signed char)(sym->vttypep->info_08.fn.tbfunflg & FN_PROTOTYPE);
        free_type_node(sym->vttypep);
        if (tp != 0) {
            sym->vttypep = tp;
            tp->tbrefcnt++;
        } else {
            sym->vttypep = 0;
        }
    }
    if ((sym->vrflag2 & VR2_HIDDEN) != 0) {
        sym->vrflag2 &= (signed char)~VR2_HIDDEN;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_RST_FNCT_END);
    }
}

void SHC_CDECL set_defn(shcfrt_sym *sym)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_DEFN_START);
    }
    if (sym->vrmode == VRMODE_EXTERN) {
        sym->vrmode = VRMODE_GLOBAL;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_DEFN_END);
    }
}

void SHC_CDECL put_struct_init_gap(shcfrt_type *tp, int has_prev)
{
    shcfrt_member *cur;
    shcfrt_member *prev;
    int idx;

    if (((tp->tbflag & TF_KIND) == TF_STRUCT || TB_IS_ARRAY(tp->tbtype)) &&
        (g_inbt_top->typep->tbflag & TF_KIND) == TF_STRUCT) {
        cur = get_struct_members(g_inbt_top->typep);
        prev = 0;
        for (idx = 1; idx < g_inbt_top->elements; idx++) {
            prev = cur;
            cur = cur->stnextp;
        }
        if (has_prev != 0 && prev != 0) {
            g_gap_bytes =
                cur->ststroff - get_size(prev->sttypep) - prev->ststroff;
            if (g_gap_bytes > 0) {
                buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
                buf_write(g_init_stream, &g_gap_bytes, 4);
                g_inbt_top->remaining_bytes -= g_gap_bytes;
            }
        } else if (cur->ststroff != 0) {
            g_gap_bytes = cur->ststroff;
            buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
            buf_write(g_init_stream, &g_gap_bytes, 4);
            g_inbt_top->remaining_bytes -= g_gap_bytes;
        }
    }
}

void SHC_CDECL set_line(shcfrt_sym *sym, shcfrt_decl_name *nb)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_LINE_START);
    }
    if (sym != 0) {
        if (nb != 0) {
            sym->vtfileno = nb->file_no;
            sym->vtlineno = (unsigned short)nb->line_no;
            sym->vtlistno = nb->list_no;
        } else {
            sym->vtfileno = g_cur_tok->file_no;
            sym->vtlineno = g_cur_tok->line_no;
            sym->vtlistno = (short)g_cur_tok->list_no;
        }
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_LINE_END);
    }
}

int SHC_CDECL get_ungap(void)
{
    int gap;
    shcfrt_init_frame *cur;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_GET_UNGAP_START);
    }
    gap = 0;
    if (g_union_pad_size != 0) {
        cur = g_inbt_top;
    } else if (g_inbt_top != 0 && g_inbt_top->braced == 0) {
        cur = g_inbt_top->parent;
    } else {
        cur = 0;
    }
    while (cur != 0) {
        gap += cur->union_padding;
        cur->union_padding = 0;
        if (cur->braced != 0) {
            break;
        }
        cur = cur->parent;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_GET_UNGAP_END);
    }
    return gap;
}

shcfrt_proto_arg *SHC_CDECL cpy_prtls(shcfrt_proto_arg *args)
{
    shcfrt_proto_arg *head;
    shcfrt_proto_arg *prev;
    shcfrt_proto_arg *node;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CPY_PRTLS_START);
    }
    head = 0;
    prev = 0;
    while (args != 0) {
        node = (shcfrt_proto_arg *)stock_malloc(sizeof(shcfrt_proto_arg));
        if (node == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_MEMORY_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        } else {
            if (prev != 0) {
                prev->ptnext = node;
            } else {
                head = node;
            }
            copy_dwords(args, node, (int)(sizeof(shcfrt_proto_arg) / 4));
            node->ptnext = 0;
            if (args->pttypep != 0) {
                node->pttypep = args->pttypep;
                args->pttypep->tbrefcnt++;
            } else {
                node->pttypep = 0;
            }
        }
        prev = node;
        args = args->ptnext;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CPY_PRTLS_END);
    }
    return head;
}
