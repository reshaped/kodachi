// Format an 8-byte non-NUL-terminated reversed-decimal synthetic symbol name
// for unnamed tags and automatic aggregate initializer statics.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

char *SHC_CDECL mk_dnm(int num)
{
    char *buf;
    char *p;
    short i;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_DNM_START);
    }
    p = (char *)stock_malloc(8U);
    buf = p;
    if (buf == (char *)0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    for (i = 0; i < 8; i++) {
        *p++ = (char)((num % 10) + '0');
        num /= 10;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_DNM_END);
    }
    return buf;
}
