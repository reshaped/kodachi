// Parse the translation unit, and check that an initializer's address is
// constant.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

// Set to 1 while check_const_addr_expr walks beneath '&'. Defined in
// standalone/shcfrt_data.c on VC4 and native builds, and in this unit's BSS
// on VC6 builds.
#if SHC_VC6
short g_in_addr_of = 0;
#endif

int SHC_CDECL check_const_addr_expr(shcfrt_expr *node)
{
    short saved_ctx;
    short ok;

    ok = 1;
    saved_ctx = g_in_addr_of;
    if (node != 0) {
        if (ast_count_children(node) != 0) {
            if (node->op == AST_BIT_FIELD) {
                ok = 0;
            } else if (node->op == AST_MEMBER) {
                if (!TB_IS_ARRAY(node->tbtype) && g_in_addr_of == 0 &&
                    (!TB_IS_RECORD(node->tbtype) || node->parent == 0 ||
                     node->parent->op != AST_MEMBER)) {
                    ok = 0;
                }
            } else if (node->op == AST_ADDRESS) {
                // g_in_addr_of remains 1 while walking node->next_sib below,
                // so "&x + y" visits y with g_in_addr_of set and accepts it
                // (later dropping y from the offset), whereas "y + &x"
                // rejects y while g_in_addr_of is still 0.
                g_in_addr_of = 1;
            } else if (node->op == AST_DEREF) {
                if (!TB_IS_ARRAY(node->tbtype)) {
                    if (!TB_IS_ARRAY(node->first_child->tbtype) &&
                        TB_BASE(node->first_child->tbtype) != TB_FUNCTION) {
                        g_in_addr_of = 0;
                    }
                    if (TB_BASE(node->tbtype) != TB_FUNCTION &&
                        (!TB_IS_RECORD(node->tbtype) || node->parent == 0 ||
                         node->parent->op != AST_MEMBER)) {
                        ok = 0;
                    }
                }
            }
        } else if (node->op == AST_SYMBOL) {
            if (TB_BASE(node->tbtype) != TB_FUNCTION) {
                if (node->data.extra.flags.variable_mode < VRMODE_GLOBAL ||
                    node->data.extra.flags.variable_mode >
                        VRMODE_BLOCK_STATIC ||
                    (!TB_IS_ARRAY(node->tbtype) &&
                     (!TB_IS_RECORD(node->tbtype) || node->parent == 0 ||
                      node->parent->op != AST_MEMBER) &&
                     g_in_addr_of == 0)) {
                    ok = 0;
                }
            }
        }

        if (ok != 0) {
            ok = (short)check_const_addr_expr(node->first_child);
            if (ok != 0) {
                // VC6 builds the originals of R04 and later only with node
                // stepped before the call. With node->next_sib passed, 2 of
                // the function's 315 bytes differ. VC4.1 builds either.
                node = node->next_sib;
                ok = (short)check_const_addr_expr(node);
            }
        }
    }
    g_in_addr_of = saved_ctx;
    return (int)ok;
}

void SHC_CDECL file_parse(void)
{
    shcfrt_expr *tu_node;
    shcfrt_expr *asm_node;
    shcfrt_asm_block *cur;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_FILE_START);
    }

    next_parser_tok();
    if (g_cur_tok->eof_flag != 0) {
        if (g_asmb_head == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_EMPTY_TRANSLATION_UNIT, 0);
        } else {
            emit_empty_tu();
        }
    } else {
        tu_node = alloc_expr_node();
        tu_node->op = AST_UNIT_BEGIN;
        emit_ast_expr_stmt(tu_node);
        emit_dbg_scope_record(SHCFRT_DB1_SCOPE_FILE);
        while (g_cur_tok->eof_flag == 0) {
            extdef();
#if !defined(_MSC_VER)
            // Reclaim expression-scoped string literal and pointer descriptors
            // tracked on native builds once each external declaration ends.
            release_expression_literals();
            release_expression_pointers();
#endif
        }
        while (g_asmb_head != 0) {
            SHCFRT_EMIT_QUEUED_ASM(asm_node, cur);
        }
        free_expr_tree(0, tu_node);
        tu_node = alloc_expr_node();
        tu_node->op = AST_UNIT_END;
        emit_ast_expr_stmt(tu_node);
        emit_dbg_scope_record(SHCFRT_DB1_SCOPE_FILE_END);
        free_expr_tree(0, tu_node);
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_FILE_END);
    }
}
