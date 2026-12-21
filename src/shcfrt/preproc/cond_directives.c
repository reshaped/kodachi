// Preprocessor directive dispatcher, #undef handler, and the six conditional
// compilation directives (#if, #elif, #else, #endif, #ifdef, and #ifndef) on
// the 32-level conditional group stack.
#include "shcfrt_io.h"
#include "shcfrt_pragma.h"

#define MSG_UNKNOWN_DIRECTIVE 2000
#define MSG_UNEXPECTED_ELSE 2009
#define MSG_UNEXPECTED_ENDIF 2013
#define MSG_CONDITIONAL_DEPTH 3002
#define MSG_BAD_ELSE_STATE 4103
#define MSG_BAD_ELIF_STATE 4104

// Conditional group states on g_cond_stack. The first two match the 0 and 1
// results of eval_if_expr_line; COND_ALL_SKIPPED tracks conditionals nested
// inside an already-skipped outer group.
#define COND_NONE_TAKEN 0
#define COND_TAKEN 1
#define COND_ALL_SKIPPED 2
#define COND_ELSE_TAKEN 3
#define COND_ELSE_SKIPPED 4
#define COND_PAST_TAKEN 5

int SHC_CDECL process_directive_line(void)
{
    shcfrt_token tok;

    g_macro_tok = &g_macro_tok_storage;
    g_line_read_status = SHCFRT_LINE_DIRECTIVE;
    do {
        g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
        while (tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
        }
        g_tok_file_id = tok.file_no;
        g_tok_line_no = tok.line_no;
        g_tok_list_no = tok.list_no;
        // The originals of R04 and later lay out #ifdef, #ifndef and
        // #include after #endif. VC6 lays out cases in source order, so they
        // follow #endif here. VC4.1 builds its originals from either order.
        switch (tok.dir_code) {
        case SHCFRT_DIR_DEFINE:
            handle_define_directive();
            break;
        case SHCFRT_DIR_UNDEF:
            handle_undef_directive();
            break;
        case SHCFRT_DIR_IF:
            handle_if_directive();
            break;
        case SHCFRT_DIR_ELIF:
            handle_elif_directive();
            break;
        case SHCFRT_DIR_ELSE:
            handle_else_directive();
            break;
        case SHCFRT_DIR_ENDIF:
            handle_endif_directive();
            break;
        case SHCFRT_DIR_IFDEF:
            handle_ifdef_directive();
            break;
        case SHCFRT_DIR_IFNDEF:
            handle_ifndef_directive();
            break;
        case SHCFRT_DIR_INCLUDE:
            handle_include_directive();
            break;
        case SHCFRT_DIR_LINE:
            parse_line_directive();
            break;
        case SHCFRT_DIR_PRAGMA:
            parse_pragma_directive();
            break;
        case SHCFRT_DIR_ERROR:
            handle_error_directive();
            break;
        default:
            if (tok.tok_class == SHCFRT_NEWLINE) {
                read_next_line_and_emit_nl();
            } else {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_UNKNOWN_DIRECTIVE, 0);
                g_line_read_status = flush_listing_and_read_line();
            }
            break;
        }
        // While skipping an inactive group, only conditional directives run;
        // skip_to_next_line advances past other directives and body lines.
        while (g_cond_skip_state == 1) {
            if (g_line_read_status == SHCFRT_LINE_DIRECTIVE) {
                g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                while (tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                }
                g_tok_file_id = tok.file_no;
                g_tok_line_no = tok.line_no;
                g_tok_list_no = tok.list_no;
                switch (tok.dir_code) {
                case SHCFRT_DIR_IF:
                    handle_if_directive();
                    break;
                case SHCFRT_DIR_ELIF:
                    handle_elif_directive();
                    break;
                case SHCFRT_DIR_ELSE:
                    handle_else_directive();
                    break;
                case SHCFRT_DIR_ENDIF:
                    handle_endif_directive();
                    break;
                case SHCFRT_DIR_IFDEF:
                    handle_ifdef_directive();
                    break;
                case SHCFRT_DIR_IFNDEF:
                    handle_ifndef_directive();
                    break;
                default:
                    skip_to_next_line();
                    break;
                }
            } else if (g_eof_flag == 1) {
                // Leave open entries on g_cond_stack for shutdown checking.
                g_line_read_status = SHCFRT_LINE_EOF;
                g_cond_skip_state = 0;
            }
        }
    } while (g_line_read_status == SHCFRT_LINE_DIRECTIVE);
    return g_line_read_status;
}

void SHC_CDECL handle_undef_directive(void)
{
    shcfrt_token eol_tok;
    shcfrt_token peek_tok;
    shcfrt_token ident_tok;
    shcfrt_macro_param *param;
    shcfrt_macro_param *next_param;
    char *p;

    // Scan the spelling once with keyword suppression to recognize defined,
    // then rescan as an ordinary identifier or macro name.
    p = g_line_ptr;
    p = scan_token(p, &peek_tok, 0, 1);
    while (peek_tok.tok_class == SHCFRT_SPACE) {
        p = scan_token(p, &peek_tok, 0, 1);
    }
    g_line_ptr = scan_token(g_line_ptr, &ident_tok, 0, 0);
    while (ident_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &ident_tok, 0, 0);
    }
#if !defined(_MSC_VER)
    release_directive_ident(&ident_tok);
#endif
    g_line_ptr = scan_token(g_line_ptr, &eol_tok, 0, 1);
    while (eol_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &eol_tok, 0, 1);
    }
    if (eol_tok.tok_class != SHCFRT_NEWLINE) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, SHCFRT_MSG_SYNTAX,
                             0);
    } else {
        if (ident_tok.kind == SHCFRT_MACRO_NAME) {
            if (ident_tok.sym.macro->subkind == SHCFRT_MACRO_PREDEFINED) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_RESERVED_MACRO, 0);
            } else {
                // #undef frees the parameter nodes and replacement body; the
                // parameter name buffers themselves remain unfreed.
                param = ident_tok.sym.macro->params;
                while (param != 0) {
                    next_param = param->next;
                    stock_free(param);
                    param = next_param;
                }
                if (ident_tok.sym.macro->body != 0) {
                    stock_free(ident_tok.sym.macro->body);
                }
                unlink_macro_sym(ident_tok.sym.macro);
            }
        } else if (peek_tok.op_sub == SHCFRT_DEFINED) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_RESERVED_MACRO, 0);
        } else if (ident_tok.kind != SHCFRT_NAME &&
                   !SHCFRT_IS_KEYWORD(ident_tok)) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
        }
    }
    g_line_read_status = flush_listing_and_read_line();
}

void SHC_CDECL handle_if_directive(void)
{
    if (g_cond_sp == 0) {
        g_cond_sp = g_cond_stack;
    } else {
        g_cond_sp++;
        if (g_cond_sp > &g_cond_stack[SHCFRT_COND_LIMIT - 1]) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 MSG_CONDITIONAL_DEPTH, 0);
            abort_listing_line(SHC_STAGE_STATUS_FATAL);
        }
    }
    if (g_cond_skip_state == 0) {
        *g_cond_sp = eval_if_expr_line();
        if (*g_cond_sp == COND_NONE_TAKEN) {
            skip_to_next_line();
            g_cond_skip_state = 1;
        } else {
            g_line_read_status = flush_listing_and_read_line();
        }
    } else {
        *g_cond_sp = COND_ALL_SKIPPED;
        skip_to_next_line();
    }
}

void SHC_CDECL handle_elif_directive(void)
{
    if (g_cond_sp != 0) {
        switch (*g_cond_sp) {
        case COND_TAKEN:
        case COND_PAST_TAKEN:
            *g_cond_sp = COND_PAST_TAKEN;
            skip_to_next_line();
            g_cond_skip_state = 1;
            break;
        case COND_NONE_TAKEN:
            *g_cond_sp = eval_if_expr_line();
            if (*g_cond_sp == COND_TAKEN) {
                g_cond_skip_state = 0;
                g_line_read_status = flush_listing_and_read_line();
            } else {
                // Clear g_cond_skip_state across skip_to_next_line so an
                // evaluated #elif line lists without an X mark.
                g_cond_skip_state = 0;
                skip_to_next_line();
                g_cond_skip_state = 1;
            }
            break;
        case COND_ALL_SKIPPED:
            skip_to_next_line();
            break;
        case COND_ELSE_TAKEN:
        case COND_ELSE_SKIPPED:
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_UNEXPECTED_ELIF, 0);
            if (g_cond_skip_state == 1) {
                skip_to_next_line();
            } else {
                g_line_read_status = flush_listing_and_read_line();
            }
            break;
        default:
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 MSG_BAD_ELIF_STATE, 0);
            abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
            break;
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_UNEXPECTED_ELIF, 0);
        g_line_read_status = flush_listing_and_read_line();
    }
}

void SHC_CDECL handle_else_directive(void)
{
    shcfrt_token tok;

    if (g_cond_sp != 0) {
        g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
        while (tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
        }
        if (tok.tok_class == SHCFRT_NEWLINE) {
            switch (*g_cond_sp) {
            case COND_TAKEN:
            case COND_PAST_TAKEN:
                *g_cond_sp = COND_ELSE_SKIPPED;
                skip_to_next_line();
                g_cond_skip_state = 1;
                break;
            case COND_NONE_TAKEN:
                *g_cond_sp = COND_ELSE_TAKEN;
                g_cond_skip_state = 0;
                g_line_read_status = flush_listing_and_read_line();
                break;
            case COND_ALL_SKIPPED:
                skip_to_next_line();
                break;
            case COND_ELSE_TAKEN:
            case COND_ELSE_SKIPPED:
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_UNEXPECTED_ELSE, 0);
                if (g_cond_skip_state == 1) {
                    skip_to_next_line();
                } else {
                    g_line_read_status = flush_listing_and_read_line();
                }
                break;
            default:
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_BAD_ELSE_STATE, 0);
                abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
                break;
            }
        } else {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
            if (g_cond_skip_state == 1) {
                skip_to_next_line();
            } else {
                g_line_read_status = flush_listing_and_read_line();
            }
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_UNEXPECTED_ELSE,
                             0);
        g_line_read_status = flush_listing_and_read_line();
    }
}

void SHC_CDECL handle_endif_directive(void)
{
    shcfrt_token tok;

    if (g_cond_sp == 0) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_UNEXPECTED_ENDIF,
                             0);
        g_line_read_status = flush_listing_and_read_line();
    } else {
        g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
        while (tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
        }
        if (tok.tok_class == SHCFRT_NEWLINE) {
#if defined(_MSC_VER)
            g_cond_sp--;
            if (g_cond_sp < g_cond_stack) {
                g_cond_sp = 0;
#else
            // Keep the native pointer within g_cond_stack when popping the
            // outermost conditional.
            g_cond_sp = g_cond_sp == g_cond_stack ? 0 : g_cond_sp - 1;
            if (g_cond_sp == 0) {
#endif
                g_cond_skip_state = 0;
                g_line_read_status = flush_listing_and_read_line();
            } else if (g_cond_skip_state == 1 &&
                       (*g_cond_sp == COND_ALL_SKIPPED ||
                        *g_cond_sp == COND_PAST_TAKEN ||
                        *g_cond_sp == COND_NONE_TAKEN ||
                        *g_cond_sp == COND_ELSE_SKIPPED)) {
                skip_to_next_line();
            } else {
                g_cond_skip_state = 0;
                g_line_read_status = flush_listing_and_read_line();
            }
        } else {
            // Trailing tokens after #endif report 2001 without popping the
            // active conditional slot.
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
            if (g_cond_skip_state == 1) {
                skip_to_next_line();
            } else {
                g_line_read_status = flush_listing_and_read_line();
            }
        }
    }
}

void SHC_CDECL handle_ifdef_directive(void)
{
    shcfrt_token eol_tok;
    shcfrt_token ident_tok;

    if (g_cond_sp == 0) {
        g_cond_sp = g_cond_stack;
    } else {
        g_cond_sp++;
        if (g_cond_sp > &g_cond_stack[SHCFRT_COND_LIMIT - 1]) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 MSG_CONDITIONAL_DEPTH, 0);
            abort_listing_line(SHC_STAGE_STATUS_FATAL);
        }
    }
    if (g_cond_skip_state == 0) {
        g_line_ptr = scan_token(g_line_ptr, &ident_tok, 0, 0);
        while (ident_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &ident_tok, 0, 0);
        }
#if !defined(_MSC_VER)
        release_directive_ident(&ident_tok);
#endif
        g_line_ptr = scan_token(g_line_ptr, &eol_tok, 0, 1);
        while (eol_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &eol_tok, 0, 1);
        }
        // A malformed #ifdef releases the slot it just pushed so a subsequent
        // #endif closes the enclosing conditional instead.
        if (eol_tok.tok_class != SHCFRT_NEWLINE) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
            if (g_cond_sp == g_cond_stack) {
                g_cond_sp = 0;
            } else {
                g_cond_sp--;
            }
            g_line_read_status = flush_listing_and_read_line();
        } else if (ident_tok.kind == SHCFRT_MACRO_NAME &&
                   ident_tok.sym.macro->subkind == SHCFRT_MACRO_UNDEFINED) {
            *g_cond_sp = COND_NONE_TAKEN;
            skip_to_next_line();
            g_cond_skip_state = 1;
        } else if (ident_tok.kind == SHCFRT_MACRO_NAME) {
            *g_cond_sp = COND_TAKEN;
            g_line_read_status = flush_listing_and_read_line();
        } else if (ident_tok.kind == SHCFRT_NAME ||
                   SHCFRT_IS_KEYWORD(ident_tok)) {
            *g_cond_sp = COND_NONE_TAKEN;
            skip_to_next_line();
            g_cond_skip_state = 1;
        } else {
            if (g_cond_sp == g_cond_stack) {
                g_cond_sp = 0;
            } else {
                g_cond_sp--;
            }
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
            g_line_read_status = flush_listing_and_read_line();
        }
    } else {
        *g_cond_sp = COND_ALL_SKIPPED;
        skip_to_next_line();
    }
}

void SHC_CDECL handle_ifndef_directive(void)
{
    shcfrt_token eol_tok;
    shcfrt_token ident_tok;

    if (g_cond_sp == 0) {
        g_cond_sp = g_cond_stack;
    } else {
        g_cond_sp++;
        if (g_cond_sp > &g_cond_stack[SHCFRT_COND_LIMIT - 1]) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 MSG_CONDITIONAL_DEPTH, 0);
            abort_listing_line(SHC_STAGE_STATUS_FATAL);
        }
    }
    if (g_cond_skip_state == 0) {
        g_line_ptr = scan_token(g_line_ptr, &ident_tok, 0, 0);
        while (ident_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &ident_tok, 0, 0);
        }
#if !defined(_MSC_VER)
        release_directive_ident(&ident_tok);
#endif
        g_line_ptr = scan_token(g_line_ptr, &eol_tok, 0, 1);
        while (eol_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &eol_tok, 0, 1);
        }
        if (eol_tok.tok_class != SHCFRT_NEWLINE) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
            if (g_cond_sp == g_cond_stack) {
                g_cond_sp = 0;
            } else {
                g_cond_sp--;
            }
            g_line_read_status = flush_listing_and_read_line();
        } else if (ident_tok.kind == SHCFRT_MACRO_NAME &&
                   ident_tok.sym.macro->subkind == SHCFRT_MACRO_UNDEFINED) {
            *g_cond_sp = COND_TAKEN;
            g_line_read_status = flush_listing_and_read_line();
        } else if (ident_tok.kind == SHCFRT_MACRO_NAME) {
            *g_cond_sp = COND_NONE_TAKEN;
            skip_to_next_line();
            g_cond_skip_state = 1;
        } else if (ident_tok.kind == SHCFRT_NAME ||
                   SHCFRT_IS_KEYWORD(ident_tok)) {
            *g_cond_sp = COND_TAKEN;
            g_line_read_status = flush_listing_and_read_line();
        } else {
            if (g_cond_sp == g_cond_stack) {
                g_cond_sp = 0;
            } else {
                g_cond_sp--;
            }
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
            g_line_read_status = flush_listing_and_read_line();
        }
    } else {
        *g_cond_sp = COND_ALL_SKIPPED;
        skip_to_next_line();
    }
}
