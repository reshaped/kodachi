// Track inline-candidate AST node counts during .ila serialization and append
// eligible C and `#pragma inline_asm` entries to the request's inline lists.
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

#if SHC_VC6
// VC6, R04 to R13, builds record_inline_func_entry only with the count
// defined in this file. From an extern, it loads the count with a 16-bit mov,
// where the original has mov eax and and eax,0xffff. The function is then 272
// bytes, not 274.
unsigned short g_inline_node_cnt = 0;
#endif

void SHC_CDECL track_inline_func_ast(shcfrt_expr *ast)
{
    shcfrt_pragma_attr *attr_p;

    if (ast == 0) {
        return;
    }
    switch (g_inline_track_state) {
    case SHCFRT_INLINE_IDLE:
#if SHC_RELEASE >= 5026
        g_inline_node_cnt = 0;
#endif
        if (ast->op == AST_FUNCTION) {
            g_cur_inline_pragma = g_pragma_func_inline_list;
            while (g_cur_inline_pragma != 0 &&
                   g_cur_inline_pragma->definition_pending == 0) {
                g_cur_inline_pragma = g_cur_inline_pragma->next;
            }
            g_cur_func_ast = ast;
            // Clear the first pending register-save pragma attribute entry as
            // each function definition starts.
            attr_p = g_pragma_attr_list;
            while (attr_p != 0 && attr_p->definition_pending == 0) {
                attr_p = attr_p->next;
            }
            if (attr_p != 0) {
                attr_p->definition_pending = 0;
            }
            if (g_cur_inline_pragma != 0 &&
                g_cur_inline_pragma->definition_pending != 0) {
                g_inline_track_state = SHCFRT_INLINE_EXPLICIT;
                buf_flush(g_buf_ila);
                g_inline_func_offset = stock_ftell(g_buf_ila->fp);
#if SHC_RELEASE >= 5026
                g_inline_node_cnt = 1;
#endif
            } else if (g_cur_inlasm != 0) {
                g_inline_func_offset = stock_ftell(g_asm_out_buf->fp);
                record_inline_func_entry(ast);
            } else if (attr_p == 0 &&
                       (unsigned short)g_cmn_info->inline_limit != 0) {
                g_inline_track_state = SHCFRT_INLINE_AUTOMATIC;
                buf_flush(g_buf_ila);
                g_inline_func_offset = stock_ftell(g_buf_ila->fp);
                g_inline_node_cnt = 1;
            }
        } else if (ast->op == AST_UNIT_END) {
            free_pragma_inlasm_lists();
        }
        break;
    case SHCFRT_INLINE_EXPLICIT:
#if SHC_RELEASE >= 5026
        g_inline_node_cnt++;
#endif
        if (ast->op == AST_END_BLOCK && g_block_level == 1) {
            if (can_inline_call(g_cur_func_ast) != 0) {
                record_inline_func_entry(g_cur_func_ast);
            } else {
                emit_diag_by_file_id(
                    g_cur_func_ast->data.file_no, g_cur_func_ast->data.line_no,
                    SHCFRT_MSG_INLINE_NOT_EXPANDED, g_cur_inline_pragma->name);
            }
            g_inline_track_state = SHCFRT_INLINE_IDLE;
            g_cur_inline_pragma->definition_pending = 0;
        } else if (g_asmb_head != 0) {
            // Any queued #pragma asm block disqualifies the candidate.
            g_inline_track_state = SHCFRT_INLINE_IDLE;
            g_cur_inline_pragma->definition_pending = 0;
        }
        break;
    case SHCFRT_INLINE_AUTOMATIC:
        // An automatic candidate whose node count passes the request's
        // inline_limit leaves this state unlisted. So does one where a
        // #pragma asm block waits. R10 counts nodes only in this state, and
        // zeroes the count when it leaves. Later releases count an explicit
        // candidate's nodes too, for the request's total_inline_nodes.
        g_inline_node_cnt++;
        if (g_inline_node_cnt <= (unsigned short)g_cmn_info->inline_limit) {
            if (ast->op == AST_END_BLOCK && g_block_level == 1) {
                if (can_inline_call(g_cur_func_ast) != 0) {
                    record_inline_func_entry(g_cur_func_ast);
                }
#if SHC_RELEASE == 5010
                g_inline_node_cnt = 0;
#endif
                g_inline_track_state = SHCFRT_INLINE_IDLE;
            } else if (g_asmb_head != 0) {
#if SHC_RELEASE == 5010
                g_inline_node_cnt = 0;
#endif
                g_inline_track_state = SHCFRT_INLINE_IDLE;
            }
        } else {
#if SHC_RELEASE == 5010
            g_inline_node_cnt = 0;
#endif
            g_inline_track_state = SHCFRT_INLINE_IDLE;
        }
        break;
    }
}

void SHC_CDECL record_inline_func_entry(shcfrt_expr *func_ast)
{
    shc_cmn_inline *node;
    shc_cmn_inline *tail;

    node = stock_malloc(sizeof(*node));
    if (node == 0) {
        emit_diag_by_file_id(func_ast->data.file_no, func_ast->data.line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        abort_listing_line(SHC_STAGE_STATUS_FATAL);
    }
    node->next = 0;
    // The .ila offset where the function's AST_FUNCTION starts, or for an
    // inline_asm function the .asl stream's position.
    node->body_offset = g_inline_func_offset;
    node->sym_id = (short)func_ast->data.value.variable.number;
    node->automatic = 0;
    if (g_inline_track_state == SHCFRT_INLINE_IDLE) {
        node->asm_size = g_cur_inlasm->declared_size;
        if (g_cmn_info->inlasm_list == 0) {
            g_cmn_info->inlasm_list = node;
        } else {
            for (tail = g_cmn_info->inlasm_list; tail->next != 0;
                 tail = tail->next) {
            }
            tail->next = node;
        }
    } else {
#if !defined(_MSC_VER)
        // Windows leaves asm_size uninitialized on C inline_list nodes; zero
        // it on native hosts so rewritten .cmn bytes stay deterministic.
        node->asm_size = 0;
#endif
        if (g_inline_track_state == SHCFRT_INLINE_AUTOMATIC) {
            node->automatic = 1;
        }
        if (g_cmn_info->inline_list == 0) {
            g_cmn_info->inline_list = node;
#if SHC_RELEASE >= 5026
            g_cmn_info->total_inline_nodes = (unsigned int)g_inline_node_cnt;
#endif
        } else {
            for (tail = g_cmn_info->inline_list; tail->next != 0;
                 tail = tail->next) {
            }
            tail->next = node;
#if SHC_RELEASE >= 5026
            if (0xffffffffU - g_cmn_info->total_inline_nodes >=
                (unsigned int)g_inline_node_cnt) {
                g_cmn_info->total_inline_nodes +=
                    (unsigned int)g_inline_node_cnt;
            } else {
                g_cmn_info->total_inline_nodes = 0xffffffffU;
            }
#endif
        }
    }
}
