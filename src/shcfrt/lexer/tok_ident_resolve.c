// Identifier classification across macros, C/directive keywords, built-in
// IEEE infinity/NaN constants, and scoped C declarations, plus prototype
// parameter-list detection.
#include "shcfrt/trace.h"
#include "shcfrt_crt.h"
#include "shcfrt_io.h"
#include "shcfrt_lexer.h"
#include "shcfrt_macro.h"
#include "shcfrt_sema.h"

#define NAME_EXPR_FLAGS 0x03
#define NAME_DECL_FLAGS 0x87

void SHC_CDECL resolve_ident_tok(void)
{
    short i;
    // Where idx is declared decides the copy loops' registers under VC4.0
    // and VC4.1. R03's original needs it first: declared last, idx is in
    // ESI and dst in EDX, where the original has EDX and ESI. R10's to
    // R32's need it last. R01's and those of R04 and later match either
    // way.
#if SHC_RELEASE == 5103
    int idx;
#endif
    char *src;
    char *dst;
    char *buf;
#if SHC_RELEASE != 5103
    int idx;
#endif

    g_lex_mode = SHCFRT_LEX_IDENT;
    g_scan_tok->hash = hash_ident_name(g_ident_buf, g_ident_len);
    if (g_scan_macro_mode == 0) {
        g_scan_tok->sym.scanner =
            lookup_sym(g_scan_tok->hash,
                       SHCFRT_FIND_MACRO | SHCFRT_FIND_KEYWORD |
                           SHCFRT_FIND_LOCAL | SHCFRT_FIND_GLOBAL,
                       g_ident_buf, g_ident_len, 0);
    } else {
        g_scan_tok->sym.scanner = lookup_sym(
            g_scan_tok->hash,
            SHCFRT_FIND_KEYWORD | SHCFRT_FIND_LOCAL | SHCFRT_FIND_GLOBAL,
            g_ident_buf, g_ident_len, 0);
    }
    g_last_sym = g_scan_tok->sym.scanner;
    // The originals test the token's symbol here, and read it through
    // g_last_sym below. With g_last_sym here, VC4.0 and VC4.1 emit one byte
    // fewer. Under VC6, 1319 or 1320 of 1488 bytes differ.
    if (g_scan_tok->sym.scanner != 0) {
        if (g_last_sym->link.kind == SHCFRT_BIND_MACRO) {
            g_scan_tok->kind = SHCFRT_MACRO_NAME;
            g_scan_tok->text = g_last_sym->macro.bucket->name_ptr;
            g_scan_tok->len = g_last_sym->macro.bucket->name_len;
        } else if (g_last_sym->link.kind == SHCFRT_BIND_KEYWORD) {
            if (g_last_sym->keyword.flags == SHCFRT_KW_FLOAT) {
                bswap32_to_ptr(&g_last_sym->keyword.value[0],
                               &g_scan_tok->fp.words[0]);
                g_scan_tok->expr_flags |= SHCFRT_EXPR_START;
                g_scan_tok->lit_kind = SHCFRT_FLOAT;
                g_scan_tok->const_type = TB_FLOAT;
                g_scan_tok->kind = 0;
            } else if (g_last_sym->keyword.flags == SHCFRT_KW_DOUBLE) {
                for (i = 0; i < 2; ++i) {
                    bswap32_to_ptr(&g_last_sym->keyword.value[i],
                                   &g_scan_tok->fp.words[i]);
                }
                g_scan_tok->expr_flags |= SHCFRT_EXPR_START;
                g_scan_tok->lit_kind = SHCFRT_FLOAT;
                g_scan_tok->const_type = TB_DOUBLE;
                g_scan_tok->kind = 0;
            } else if (g_last_sym->keyword.flags == SHCFRT_KW_LONG_DOUBLE) {
                for (i = 0; i < 3; ++i) {
                    bswap32_to_ptr(&g_last_sym->keyword.value[i],
                                   &g_scan_tok->fp.words[i]);
                }
                g_scan_tok->expr_flags |= SHCFRT_EXPR_START;
                g_scan_tok->lit_kind = SHCFRT_FLOAT;
                g_scan_tok->const_type = TB_LDOUBLE;
                g_scan_tok->kind = 0;
            } else if (g_scan_sub_mode == SHCFRT_SCAN_SUBTOKEN &&
                       g_kw_suppress_flag == 1) {
                if (g_last_sym->keyword.dir_code == SHCFRT_DIR_DEFINED) {
                    g_scan_tok->op_sub = SHCFRT_DEFINED;
                } else if (g_last_sym->keyword.dir_code != 0) {
                    g_scan_tok->op_sub = SHCFRT_DIRECTIVE;
                    g_scan_tok->dir_code =
                        (signed char)g_last_sym->keyword.dir_code;
                }
                g_scan_tok->text = g_ident_buf;
                g_scan_tok->len = g_ident_len;
                copy_dwords(&g_last_sym->keyword.value[0], &g_scan_tok->kind,
                            1);
                copy_dwords(&g_last_sym->keyword.value[1],
                            &g_scan_tok->assign_op, 2);
                g_scan_tok->kind = 0;
            } else if ((g_last_sym->keyword.flags & SHCFRT_KW_C) == 0) {
                // Directive-only keywords such as "include" or "section" may
                // also name ordinary C declarations outside directives.
                g_scan_tok->sym.scanner = lookup_sym(
                    g_scan_tok->hash, SHCFRT_FIND_LOCAL | SHCFRT_FIND_GLOBAL,
                    g_ident_buf, g_ident_len, 0);
                g_scan_tok->decl_flags = NAME_DECL_FLAGS;
                g_scan_tok->expr_flags = NAME_EXPR_FLAGS;
                g_scan_tok->kind = SHCFRT_NAME;
                if (g_scan_tok->sym.scanner == 0) {
                    if (g_kw_suppress_flag != 1) {
#if !defined(_MSC_VER)
                        // lookup_sym sets SHCFRT_TOK_HAS_BUCKET when a bucket
                        // exists, so downstream callers do not free text;
                        // borrow the bucket's spelling on native builds rather
                        // than leaking a duplicate copy.
                        g_scan_tok->text = g_cur_bucket->name_ptr;
                        g_scan_tok->len = g_ident_len;
#else
                        g_scan_tok->text = (char *)stock_malloc(
                            (unsigned int)((g_ident_len + 3) & ~3));
                        if (g_scan_tok->text == 0) {
                            report_cmn_message(g_cur_file_ctx->file_rec->name,
                                               g_cur_file_ctx->line_no,
                                               SHC_MSG_MEMORY_OVERFLOW, 0);
                            fatal_exit(SHC_STAGE_STATUS_FATAL);
                        }
                        dst = g_scan_tok->text;
                        src = g_ident_buf;
                        for (idx = 0; idx < g_ident_len; ++idx) {
                            *dst = *src;
                            ++dst;
                            ++src;
                        }
                        while (idx < ((g_ident_len + 3) & ~3)) {
                            *dst = '\0';
                            ++dst;
                            ++idx;
                        }
                        g_scan_tok->len = g_ident_len;
#endif
                    }
                } else {
                    g_last_sym = g_scan_tok->sym.scanner;
                    if (g_last_sym->link.kind == SHCFRT_BIND_LABEL) {
                        g_scan_tok->text = g_last_sym->label.ltnamsp->name_ptr;
                        g_scan_tok->len = g_ident_len;
                    } else if (g_last_sym->link.kind != SHCFRT_BIND_KEYWORD) {
                        if (g_scan_tok->sym.scanner->object.vtnamec ==
                            SHCFRT_NAME_TYPEDEF) {
                            g_scan_tok->type_spec = SHCFRT_SPEC_TYPEDEF_NAME;
                        }
                        g_scan_tok->text = g_last_sym->object.vtnamsp->name_ptr;
                        g_scan_tok->len = g_ident_len;
                    } else {
                        g_scan_tok->text = g_ident_buf;
                        g_scan_tok->len = g_ident_len;
                    }
                }
            } else {
                copy_dwords(&g_last_sym->keyword.value[0], &g_scan_tok->kind,
                            1);
                copy_dwords(&g_last_sym->keyword.value[1],
                            &g_scan_tok->assign_op, 2);
                g_scan_tok->kind = 0;
            }
        } else {
            g_scan_tok->kind = SHCFRT_NAME;
            if (g_scan_tok->sym.scanner->link.kind != SHCFRT_BIND_LABEL &&
                g_scan_tok->sym.scanner->object.vtnamec ==
                    SHCFRT_NAME_TYPEDEF) {
                g_scan_tok->type_spec = SHCFRT_SPEC_TYPEDEF_NAME;
            }
            if (g_last_sym->link.kind == SHCFRT_BIND_LABEL) {
                g_scan_tok->text = g_last_sym->label.ltnamsp->name_ptr;
                g_scan_tok->len = g_ident_len;
            } else {
                g_scan_tok->text = g_last_sym->object.vtnamsp->name_ptr;
                g_scan_tok->len = g_ident_len;
            }
            g_scan_tok->decl_flags = NAME_DECL_FLAGS;
            g_scan_tok->expr_flags = NAME_EXPR_FLAGS;
        }
    } else {
        g_scan_tok->kind = SHCFRT_NAME;
        g_scan_tok->decl_flags = NAME_DECL_FLAGS;
        g_scan_tok->expr_flags = NAME_EXPR_FLAGS;
        if (g_kw_suppress_flag != 1) {
#if !defined(_MSC_VER)
            if (g_cur_bucket != 0) {
                g_scan_tok->text = g_cur_bucket->name_ptr;
                g_scan_tok->len = g_ident_len;
                g_lex_mode = SHCFRT_LEX_NORMAL;
                return;
            }
#endif
            buf = (char *)stock_malloc((unsigned int)((g_ident_len + 3) & ~3));
            if (buf == 0) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHC_MSG_MEMORY_OVERFLOW, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
            dst = buf;
            src = g_ident_buf;
            for (idx = 0; idx < g_ident_len; ++idx) {
                *dst = *src;
                ++dst;
                ++src;
            }
            while (idx < ((g_ident_len + 3) & ~3)) {
                *dst = '\0';
                ++dst;
                ++idx;
            }
            g_scan_tok->text = buf;
            g_scan_tok->len = g_ident_len;
        }
    }
    g_lex_mode = SHCFRT_LEX_NORMAL;
}

void SHC_CDECL copy_mb_char_tok(char *dst)
{
    unsigned char n;
    char *p;

    n = (unsigned char)get_mb_char_bytes((int)*g_lex_ptr);
    p = g_lex_ptr;
    for (; n != 0; --n) {
        *dst++ = *p++;
    }
}

short SHC_CDECL sm_argdf(shcfrt_proto_arg *param)
{
    short has_type;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_ARGDF_START);
    }
    has_type = 0;
    while (has_type == 0 && param != 0) {
        if (param->pttypep != 0) {
            has_type = -1;
        }
        param = param->ptnext;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_ARGDF_END);
    }
    return has_type;
}
