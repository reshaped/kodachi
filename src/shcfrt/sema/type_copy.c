// Deep copying of derived pointer/array/function type chains and appending
// enumerator symbols onto an enum type's member list.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"

// VC4.1 builds R01's and R03's cpy_ty only from a for loop over a copy of the
// parameter. From the while loop it keeps tp in EDI and prev in EBX, the
// reverse of the original.
#if SHC_VC4 && SHC_RELEASE >= 5101
shcfrt_type *SHC_CDECL cpy_ty(shcfrt_type *source)
#else
shcfrt_type *SHC_CDECL cpy_ty(shcfrt_type *tp)
#endif
{
    shcfrt_type *prev;
    shcfrt_type *head;
    shcfrt_type *copy;
#if SHC_VC4 && SHC_RELEASE >= 5101
    shcfrt_type *tp;
#endif

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CPY_TY_START);
    }
    prev = 0;
    head = 0;
#if SHC_VC4 && SHC_RELEASE >= 5101
    for (tp = source; tp != 0 && (TB_BASE(tp->tbtype) == TB_FUNCTION ||
                                  TB_IS_ARRAY(tp->tbtype) ||
                                  TB_BASE(tp->tbtype) == TB_POINTER);
         tp = tp->link.next_type) {
#else
    while (tp != 0 &&
           (TB_BASE(tp->tbtype) == TB_FUNCTION || TB_IS_ARRAY(tp->tbtype) ||
            TB_BASE(tp->tbtype) == TB_POINTER)) {
#endif
        copy = (shcfrt_type *)stock_malloc(sizeof(shcfrt_type));
        if (copy == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_MEMORY_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        // Copies the full sizeof(shcfrt_type) record; on Windows builds
        // alloc_type_node allocates shorter blocks for pointers and functions,
        // so this copy reads past their trailing bytes.
        cpy_blk((char *)copy, (char *)tp, (short)sizeof(shcfrt_type));
        if (head == 0) {
            head = copy;
            prev = copy;
            copy->tbrefcnt = 0;
        } else {
            copy->tbrefcnt = 1;
            prev->link.next_type = copy;
            prev = copy;
        }
        if (TB_BASE(copy->tbtype) == TB_FUNCTION) {
            copy->info_0c.proto_args = cpy_prtls(copy->info_0c.proto_args);
        }
#if !(SHC_VC4 && SHC_RELEASE >= 5101)
        tp = tp->link.next_type;
#endif
    }
    if (prev != 0) {
        prev->link.next_type = tp;
        tp->tbrefcnt++;
    } else {
        head = tp;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CPY_TY_END);
    }
    return head;
}

void SHC_CDECL mk_emmem(shcfrt_type *enum_tp, shcfrt_enum_sym *em_sym)
{
    shcfrt_enum_member *node;
    shcfrt_enum_member *cur;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_EMMEM_START);
    }
    node = (shcfrt_enum_member *)stock_malloc(sizeof(shcfrt_enum_member));
    if (node == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    node->syb_point = em_sym;
    node->next_point = 0;
#if SHC_RELEASE >= 5031
    cur = get_enum_members(enum_tp);
#else
    cur = enum_tp->info_08.enmems;
#endif
    while (cur != 0) {
        if (cur->next_point == 0) {
            break;
        }
        cur = cur->next_point;
    }
    if (cur != 0) {
        cur->next_point = node;
    } else {
#if SHC_RELEASE >= 5031
        resolve_enum_type(enum_tp)->info_08.enmems = node;
#else
        enum_tp->info_08.enmems = node;
#endif
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_EMMEM_END);
    }
}
