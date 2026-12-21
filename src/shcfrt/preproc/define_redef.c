// Macro redefinition checking against an existing #define binding's grammar,
// parameter names, and normalized replacement text.
#include "shcfrt_io.h"
#include "shcfrt_pragma.h"

#define MSG_BAD_MACRO_KIND 4105

void SHC_CDECL check_macro_redefinition(shcfrt_token *name_tok)
{
    shcfrt_token tok;
    shcfrt_macro_param *param;
    int rem_params;
    char *body_ptr;
#if SHC_RELEASE >= 5031
    char body_buf[SHCFRT_LINE_SIZE];
#else
    char *body_buf;
#endif
    int mismatch;
    shcfrt_macro *def;
    int body_len;
    int cmp_len;

#if SHC_RELEASE < 5031
    body_buf = (char *)stock_malloc(SHCFRT_LINE_SIZE);
    if (body_buf == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
#endif

    mismatch = 0;
    def = name_tok->sym.macro;
    if (name_tok->raw_len > SHCFRT_MACRO_NAME_LIMIT) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_IDENTIFIER_TRUNCATED, 0);
    }

    // Re-parse the new line according to the existing macro's subkind, keeping
    // the existing definition in force. Defining object-like "#define X (a) a"
    // and then "#define X(a) a" therefore scans "(a) a" as an identical
    // object-like body without warning 2006, whereas the reverse order fails
    // the adjacent-'(' test. The cases stand in the order the originals of
    // R04 and later lay them out.
    switch (def->subkind) {
    case SHCFRT_MACRO_UNDEFINED:
        unlink_macro_sym(def);
        break;
    case SHCFRT_MACRO_PREDEFINED:
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_RESERVED_MACRO, 0);
        break;
    case SHCFRT_MACRO_FUNCTION:
        g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
        if (tok.delim_kind != SHCFRT_LPAREN) {
            mismatch = 1;
        } else {
            g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
            while (tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
            }
            if (def->param_cnt > 0) {
                rem_params = def->param_cnt;
                param = def->params;
                while (rem_params > 0 && mismatch == 0) {
                    if (tok.kind == SHCFRT_NAME) {
                        cmp_len = tok.len <= SHCFRT_MACRO_NAME_LIMIT
                                      ? tok.len
                                      : SHCFRT_MACRO_NAME_LIMIT;
                        if (cmp_len == param->name_len &&
                            stock_strncmp(param->name, tok.text,
                                          (unsigned int)param->name_len) == 0) {
                            if (tok.len > SHCFRT_MACRO_NAME_LIMIT) {
                                emit_diag_by_file_id(
                                    g_tok_file_id, g_tok_line_no,
                                    SHCFRT_MSG_IDENTIFIER_TRUNCATED, 0);
                            }
                            param = param->next;
                            g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                            while (tok.tok_class == SHCFRT_SPACE) {
                                g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                            }
                            if (rem_params > 1 &&
                                tok.delim_kind == SHCFRT_COMMA) {
                                g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                                while (tok.tok_class == SHCFRT_SPACE) {
                                    g_line_ptr =
                                        scan_token(g_line_ptr, &tok, 1, 1);
                                }
                            } else if (rem_params == 1 &&
                                       tok.delim_kind == SHCFRT_RPAREN) {
                                g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                                while (tok.tok_class == SHCFRT_SPACE) {
                                    g_line_ptr =
                                        scan_token(g_line_ptr, &tok, 1, 1);
                                }
                            } else {
                                mismatch = 1;
                            }
                        } else {
                            mismatch = 1;
                        }
                    } else {
                        mismatch = 1;
                    }
                    rem_params--;
                }
            } else {
                if (tok.delim_kind != SHCFRT_RPAREN) {
                    mismatch = 1;
                } else {
                    g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                    while (tok.tok_class == SHCFRT_SPACE) {
                        g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                    }
                }
            }
            if (mismatch == 0) {
                body_ptr = body_buf;
                body_len = 0;
                while (tok.tok_class != SHCFRT_NEWLINE &&
                       tok.tok_class != SHCFRT_COMMENT_EOF) {
                    if (tok.tok_class == SHCFRT_SPACE) {
                        *body_ptr++ = ' ';
                        body_len++;
                    } else {
                        if (tok.kind == SHCFRT_NAME &&
                            tok.len > SHCFRT_MACRO_NAME_LIMIT) {
                            emit_diag_by_file_id(
                                g_tok_file_id, g_tok_line_no,
                                SHCFRT_MSG_IDENTIFIER_TRUNCATED, 0);
                            tok.len = SHCFRT_MACRO_NAME_LIMIT;
                        }
                        stock_strncpy(body_ptr, tok.text,
                                      (unsigned int)tok.len);
                        body_ptr += tok.len;
                        body_len += tok.len;
                    }
                    g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                }
                if (body_len != def->body_len ||
                    stock_strncmp(body_buf, def->body,
                                  (unsigned int)body_len) != 0) {
                    mismatch = 1;
                }
            }
        }
        break;
    case SHCFRT_MACRO_OBJECT:
        g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
        while (tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
        }
        body_ptr = body_buf;
        body_len = 0;
        while (tok.tok_class != SHCFRT_NEWLINE &&
               tok.tok_class != SHCFRT_COMMENT_EOF) {
            if (tok.tok_class == SHCFRT_SPACE) {
                *body_ptr++ = ' ';
                body_len++;
            } else {
                if (tok.kind == SHCFRT_NAME &&
                    tok.len > SHCFRT_MACRO_NAME_LIMIT) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHCFRT_MSG_IDENTIFIER_TRUNCATED, 0);
                    tok.len = SHCFRT_MACRO_NAME_LIMIT;
                }
                stock_strncpy(body_ptr, tok.text, (unsigned int)tok.len);
                body_ptr += tok.len;
                body_len += tok.len;
            }
            g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
        }
        if (body_len != def->body_len ||
            stock_strncmp(body_buf, def->body, (unsigned int)body_len) != 0) {
            mismatch = 1;
        }
        break;
    case SHCFRT_MACRO_EMPTY:
        g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
        while (tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
        }
        if (tok.tok_class != SHCFRT_NEWLINE) {
            mismatch = 1;
        }
        break;
    default:
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_BAD_MACRO_KIND,
                             0);
        abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
        break;
    }

    if (mismatch == 1) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_MACRO_REDEFINED, 0);
    }
#if SHC_RELEASE < 5031
    stock_free(body_buf);
#endif
}
