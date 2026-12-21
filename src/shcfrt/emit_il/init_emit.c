// Keep the stack of frames an aggregate's initializer walks, and test
// whether a type is a struct or an array once its unions are unwrapped.

#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"

void SHC_CDECL set_inbt(shcfrt_type *tp)
{
    shcfrt_init_frame *blk;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_INBT_START);
    }
    // The loop makes this test too, and the originals make it twice. Without
    // it here, VC4.1 emits 315 bytes instead of 323, and VC6 emits 304 instead
    // of 308.
    if ((tp->tbflag & TF_KIND) == TF_UNION) {
        while (tp != 0 && (tp->tbflag & TF_KIND) == TF_UNION) {
            tp = get_struct_members(tp)->sttypep;
        }
    }
    blk = (shcfrt_init_frame *)stock_malloc(sizeof(*blk));
    if (blk == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    blk->typep = tp;
    blk->remaining_bytes = get_size(tp);
    blk->braced = (unsigned char)(g_cur_tok->delim_kind == SHCFRT_LBRACE);
    blk->elements = 0;
    blk->flags = 0;
    if (g_union_pad_flag == 1) {
        blk->union_padding = g_union_pad_size;
        g_union_pad_flag = 0;
    } else {
        g_union_pad_size = 0;
        blk->union_padding = 0;
    }
    if (TB_IS_ARRAY(tp->tbtype)) {
        blk->dimensions = tp->tbdmno;
        if (tp->info_08.tbeleno == 0) {
            blk->remaining_bytes = 0;
        }
    } else if ((tp->tbflag & TF_KIND) == TF_STRUCT) {
        g_bf_accum = 0;
        g_bf_type = 0;
    }
    if (g_inbt_top != 0) {
        g_inbt_top->child = blk;
        blk->parent = g_inbt_top;
        blk->child = 0;
    } else {
        blk->child = 0;
        blk->parent = 0;
    }
    g_inbt_top = blk;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_INBT_END);
    }
}

short SHC_CDECL rst_inbt(void)
{
    shcfrt_init_frame *parent;
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_RST_INBT_START);
    }
    if (g_inbt_top != 0) {
        parent = g_inbt_top->parent;
        if (parent != 0) {
            stock_free(g_inbt_top);
            g_inbt_top = parent;
            // parent can't be 0 here. The original tests it again, so this
            // test stays.
            if (parent != 0) {
                parent->child = 0;
                g_union_pad_size = g_inbt_top->union_padding;
            }
        }
        status = 0;
    } else {
        status = -1;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_RST_INBT_END);
    }
    return status;
}

short SHC_CDECL sub_inbt(shcfrt_type *tp)
{
    int rem;
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SUB_INBT_START);
    }
    if (g_inbt_top != 0 && g_bf_cont_flag == 0) {
        rem = g_inbt_top->remaining_bytes - get_size(tp);
        if (rem >= 0) {
            g_inbt_top->remaining_bytes = rem;
            status = 0;
        } else {
            status = -1;
        }
    } else {
        status = -1;
    }
    g_bf_cont_flag = 0;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SUB_INBT_END);
    }
    return status;
}

int SHC_CDECL get_gap(void)
{
    int gap;
    shcfrt_init_frame *cur;
    shcfrt_type *tp;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_GET_GAP_START);
    }
    gap = 0;
    cur = g_inbt_top;
    if (cur != 0 && (cur->typep->tbflag & TF_KIND) == TF_STRUCT &&
        g_bf_type != 0) {
        buf_write(g_init_stream, &g_bf_type, 1);
        buf_write(g_init_stream, &g_bf_accum, 4);
        g_bf_accum = 0;
        g_bf_type = 0;
        g_inbt_top->remaining_bytes -= get_size(g_bf_type_blk);
        g_bf_cont_flag = 0;
    }
    while (cur != 0) {
        tp = cur->typep;
        // An array of one element with more dimensions adds no gap of its
        // own. So a partly initialized outer array of one element gets no
        // zeros after it.
        if (!TB_IS_ARRAY(tp->tbtype) || tp->tbdmno == 1 ||
            tp->info_08.tbeleno != 1) {
            gap += cur->remaining_bytes;
        }
        if (cur->braced != 0) {
            break;
        }
        cur = cur->parent;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_GET_GAP_END);
    }
    return gap;
}

// is_STRCT and is_ARRY test for a union before the loop does. They test the
// result in each branch, as the originals do. With the loop alone and one
// test, each emits fewer bytes than its original:
//
//              VC4.1                VC6
//   is_STRCT   103 instead of 125   112 instead of 129
//   is_ARRY    104 instead of 129   112 instead of 134
short SHC_CDECL is_STRCT(shcfrt_type *tp)
{
    short res;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_IS_STRCT_START);
    }
    if ((tp->tbflag & TF_KIND) == TF_UNION) {
        while (tp != 0 && (tp->tbflag & TF_KIND) == TF_UNION) {
            tp = get_struct_members(tp)->sttypep;
        }
        if (tp != 0 && (tp->tbflag & TF_KIND) == TF_STRUCT) {
            res = 1;
        } else {
            res = 0;
        }
    } else {
        res = (short)((tp->tbflag & TF_KIND) == TF_STRUCT);
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_IS_STRCT_END);
    }
    return res;
}

short SHC_CDECL is_ARRY(shcfrt_type *tp)
{
    short res;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_IS_ARRY_START);
    }
    if ((tp->tbflag & TF_KIND) == TF_UNION) {
        while (tp != 0 && (tp->tbflag & TF_KIND) == TF_UNION) {
            tp = get_struct_members(tp)->sttypep;
        }
        if (tp != 0 && TB_IS_ARRAY(tp->tbtype)) {
            res = 1;
        } else {
            res = 0;
        }
    } else {
        res = (short)TB_IS_ARRAY(tp->tbtype);
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_IS_ARRY_END);
    }
    return res;
}
