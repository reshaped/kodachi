// Allocate and append a parameter descriptor to a function prototype or K&R
// identifier parameter list.
#include "shcfrt/trace.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

shcfrt_proto_arg *SHC_CDECL mk_prtls(shcfrt_proto_arg *head, shcfrt_type *ty,
                                     shcfrt_decl_name *name,
                                     unsigned char flags)
{
    shcfrt_proto_arg *node;
    shcfrt_proto_arg *cur;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_PRTLS_START);
    }

    node = stock_malloc(sizeof(*node));
    if (node == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }

    node->ptarg = 2;
    node->ptstrgc =
        (flags & SHCFRT_CLASS_BIT_REGISTER) ? VRMODE_REG_PARAM : VRMODE_PARAM;
    node->ptargnp = name;
    if (ty != 0) {
        node->pttypep = ty;
        ty->tbrefcnt++;
    } else {
        node->pttypep = 0;
    }
    // Both VC4 and VC6 retain this redundant store to pttypep.
    node->pttypep = ty;
    node->ptsymep = 0;
    node->ptnext = 0;

    if (head != 0) {
        cur = head;
        while (cur->ptnext != 0) {
            cur = cur->ptnext;
        }
        cur->ptnext = node;
    } else {
        head = node;
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_PRTLS_END);
    }
    return head;
}
