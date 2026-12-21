// Directive dispatch, the short directives and the step to the next line.
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_expr.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_pragma.h"
#include "shcprep_pragma_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

// The listing marks a line passed over by a conditional.
#define SKIP_MARK                                                              \
    (g_cond_skip_state == 1 ? SHCPREP_LIST_SKIPPED : SHCPREP_LIST_KEEP_MARK)

void SHC_CDECL blank_and_advance(void)
{
    if (g_cmn_info->cpp_info->preprocessor == 1) {
        emit_pp_raw_line(g_str_directive_newline, 1, 0, SHCPREP_PP_BLANK_LINE);
    }
    g_line_read_status = flush_listing_and_read_line();
}

void SHC_CDECL skip_to_next_line(void)
{
    // The directive's location belongs to its first token. The lines it
    // excludes take their locations directly from the source file.
    if (g_cmn_info->list_flags & SHC_LIST_EXPANSION) {
        emit_source_listing_line(g_cur_line_buf, (int)strlen(g_cur_line_buf),
                                 g_tok_line_no, SKIP_MARK, g_tok_list_no);
    } else if (g_cmn_info->cpp_info->preprocessor == 1) {
        emit_pp_raw_line(g_str_directive_newline, 1, 0, SHCPREP_PP_BLANK_LINE);
    }
    g_cond_skip_state = 1;
    g_line_read_status = refill_input_line();
    while (g_line_read_status != 1 && g_line_read_status != -1) {
        if (g_cmn_info->list_flags & SHC_LIST_EXPANSION) {
            emit_source_listing_line(
                g_cur_line_buf, (int)strlen(g_cur_line_buf),
                g_cur_file_ctx->line_no, SHCPREP_LIST_SKIPPED,
                g_cur_file_ctx->list_no);
        } else if (g_cmn_info->cpp_info->preprocessor == 1) {
            emit_pp_raw_line(g_str_directive_newline, 1, 0,
                             SHCPREP_PP_BLANK_LINE);
        }
        g_line_read_status = refill_input_line();
    }
}

void SHC_CDECL abort_listing_line(int status)
{
    if (g_cmn_info->list_flags & SHC_LIST_EXPANSION) {
        emit_source_listing_line(g_cur_line_buf, (int)strlen(g_cur_line_buf),
                                 g_tok_line_no, SHCPREP_LIST_KEEP_MARK,
                                 g_tok_list_no);
    } else if (g_cmn_info->cpp_info->preprocessor == 1) {
        emit_pp_raw_line(g_cur_line_buf, (int)strlen(g_cur_line_buf), 0,
                         SHCPREP_PP_TEXT);
    }
    g_cur_line_buf += strlen(g_cur_line_buf);
    finish_and_exit(status);
}

int SHC_CDECL flush_listing_and_read_line(void)
{
    if (g_cmn_info->list_flags & SHC_LIST_EXPANSION) {
        emit_source_listing_line(g_cur_line_buf, (int)strlen(g_cur_line_buf),
                                 g_cur_file_ctx->line_no, SKIP_MARK,
                                 g_cur_file_ctx->list_no);
    }
    g_line_read_status = refill_input_line();
    return g_line_read_status;
}

int SHC_CDECL process_directive_line(void)
{
    shcprep_token directive;

    g_macro_tok = &g_macro_exp_tok_buf;
    g_line_read_status = 1;
    do {
        READ_RAW(directive);
        g_tok_file_id = directive.file_no;
        // VC6 builds R04 to R13 only with line_no assigned before list_no.
        // The original stores list_no first even so. With list_no assigned
        // first, VC6 loads line_no after that store, not before it.
        g_tok_line_no = directive.line_no;
        g_tok_list_no = directive.list_no;
        // VC6 lays out these cases in source order. The originals of R04 to
        // R13 put #ifdef, #ifndef and #include after #endif. VC4.1 builds
        // either order.
        switch (directive.keyc) {
        case SHCPREP_DIR_DEFINE:
            handle_define_directive();
            break;
        case SHCPREP_DIR_UNDEF:
            handle_undef_directive();
            break;
        case SHCPREP_DIR_IF:
            handle_if_directive();
            break;
        case SHCPREP_DIR_ELIF:
            handle_elif_directive();
            break;
        case SHCPREP_DIR_ELSE:
            handle_else_directive();
            break;
        case SHCPREP_DIR_ENDIF:
            handle_endif_directive();
            break;
        case SHCPREP_DIR_IFDEF:
            handle_ifdef_directive();
            break;
        case SHCPREP_DIR_IFNDEF:
            handle_ifndef_directive();
            break;
        case SHCPREP_DIR_INCLUDE:
            handle_include_directive();
            break;
        case SHCPREP_DIR_LINE:
            handle_line_directive();
            break;
        case SHCPREP_DIR_PRAGMA:
            handle_pragma_directive();
            break;
        case SHCPREP_DIR_ERROR:
            handle_error_directive();
            break;
        default:
            // A '#' alone on its line is the null directive.
            if (directive.sidc == SHCPREP_NEWLINE) {
                blank_and_advance();
            } else {
                REPORT(SHCPREP_MSG_UNKNOWN_DIRECTIVE);
                ECHO_AND_ADVANCE();
            }
            break;
        }

        while (g_cond_skip_state == 1) {
            if (g_line_read_status == 1) {
                READ_RAW(directive);
                g_tok_file_id = directive.file_no;
                g_tok_line_no = directive.line_no;
                g_tok_list_no = directive.list_no;
                switch (directive.keyc) {
                case SHCPREP_DIR_IF:
                    handle_if_directive();
                    break;
                case SHCPREP_DIR_ELIF:
                    handle_elif_directive();
                    break;
                case SHCPREP_DIR_ELSE:
                    handle_else_directive();
                    break;
                case SHCPREP_DIR_ENDIF:
                    handle_endif_directive();
                    break;
                case SHCPREP_DIR_IFDEF:
                    handle_ifdef_directive();
                    break;
                case SHCPREP_DIR_IFNDEF:
                    handle_ifndef_directive();
                    break;
                default:
                    skip_to_next_line();
                    break;
                }
            } else if (g_eof_flag == 1) {
                g_cond_skip_state = 0;
                g_line_read_status = -1;
            }
        }
    } while (g_line_read_status == 1);
    return g_line_read_status;
}

void SHC_CDECL handle_undef_directive(void)
{
    shcprep_token end;
    shcprep_token spelling;
    shcprep_token name;
    shcprep_xref_node removal;
    shcprep_macro_param *param;
    shcprep_macro_param *next;
    char *after;
    unsigned char error;

    error = 0;
    // Keep the spelling to read the name's column and to recognize defined.
    // VC6 builds R04 to R13 only with the cursor passed through after, in
    // EAX. With g_line_ptr passed directly, VC6 loads it into ECX.
    after = g_line_ptr;
    after = scan_token(after, &spelling, SHCPREP_FIND_MACROS,
                       SHCPREP_SCAN_SPELLING);
    while (spelling.sidc == SHCPREP_SPACE) {
        g_line_ptr = after;
        after = scan_token(g_line_ptr, &spelling, SHCPREP_FIND_MACROS,
                           SHCPREP_SCAN_SPELLING);
    }
    READ_VALUE(name);
    READ_SPELLING(end);
    if (end.sidc != SHCPREP_NEWLINE) {
        REPORT(SHCPREP_MSG_SYNTAX);
        error = 1;
    } else if (name.varc == SHCPREP_WORD_MACRO) {
        if (name.symbol->subkind == SHCPREP_MACRO_PREDEFINED) {
            REPORT(SHCPREP_MSG_RESERVED_MACRO);
            error = 1;
        } else {
            param = name.symbol->params;
            while (param != 0) {
                next = param->next;
                stock_free(param);
                param = next;
            }
            if (name.symbol->body != 0) {
                stock_free(name.symbol->body);
            }
            if (g_cmn_info->cpp_info->browser != 0) {
                removal.name_len = (short)name.len;
#if SHC_RELEASE >= 5031
                removal.name = stock_malloc(name.len + 1);
                CHECK_SPACE(removal.name);
                stock_strncpy(removal.name, name.text, name.len);
                removal.name[name.len] = '\0';
#else
                removal.name = name.text;
#endif
                removal.file_no = name.file_no;
                removal.line_no = name.line_no;
                removal.attr = spelling.attr;
                removal.flags = SHCPREP_XREF_KIND_UNDEF;
                removal.next = 0;
                removal.extra.definition = 0;
                removal.rec_len =
                    (short)(removal.name_len + SHCPREP_XREF_FIELD_BYTES);
#if SHC_RELEASE < 5031 && !defined(_MSC_VER)
                // Before R31 the native build writes the record here,
                // before unlink_macro_sym can free the borrowed name.
                write_xref_symbol_list(&removal);
#endif
            }
            unlink_macro_sym(name.symbol);
        }
    } else if (spelling.pcdc == SHCPREP_DEFINED) {
        REPORT(SHCPREP_MSG_RESERVED_MACRO);
        error = 1;
    } else if (!SHCPREP_IS_MACRO_NAME(name)) {
        REPORT(SHCPREP_MSG_SYNTAX);
        error = 1;
    }
    if (g_cmn_info->cpp_info->preprocessor == 1) {
        if (error) {
            emit_pp_raw_line(g_cur_line_buf, (int)strlen(g_cur_line_buf), 0,
                             SHCPREP_PP_TEXT);
        } else {
            emit_pp_raw_line(g_str_directive_newline, 1, 0,
                             SHCPREP_PP_BLANK_LINE);
        }
    }
#if SHC_RELEASE >= 5031 || defined(_MSC_VER)
    if (g_cmn_info->cpp_info->browser != 0 && error == 0 &&
        name.varc == SHCPREP_WORD_MACRO) {
        write_xref_symbol_list(&removal);
#if !defined(_MSC_VER)
        stock_free(removal.name);
#endif
    }
#endif
    g_line_read_status = flush_listing_and_read_line();
}

void SHC_CDECL handle_error_directive(void)
{
    shcprep_token literal;
    shcprep_token tok;
    char *out;
    SHCPREP_LINE_BUFFER(message);
    char *start;
    char *after;

    SHCPREP_ACQUIRE_LINE(message);
    out = message;
    start = g_line_ptr;
    g_line_ptr =
        scan_token(start, &tok, SHCPREP_NO_MACROS, SHCPREP_SCAN_SPELLING);
    while (tok.sidc == SHCPREP_SPACE) {
        SCAN(tok, SHCPREP_NO_MACROS);
    }
    while (tok.sidc != SHCPREP_NEWLINE && tok.sidc != SHCPREP_EOF) {
        if (tok.sidc == SHCPREP_SPACE) {
            if (message < out && out[-1] != ' ') {
                *out++ = ' ';
            }
        } else if (*tok.text == '\'' || *tok.text == '"') {
            stock_strncpy(out, tok.text, tok.len);
            out += tok.len;
            // Decode for the scanner's diagnostics. Its string buffer
            // must not carry over to a string on the next line.
            after = scan_token(start, &literal, SHCPREP_FIND_MACROS,
                               SHCPREP_SCAN_VALUE);
            while (literal.sidc == SHCPREP_SPACE) {
                after = scan_token(after, &literal, SHCPREP_FIND_MACROS,
                                   SHCPREP_SCAN_VALUE);
            }
            if (literal.conc == SHCPREP_CONST_STRING) {
                g_str_concat_open = 0;
                stock_free(literal.text);
            }
        } else {
            stock_strncpy(out, tok.text, tok.len);
            out += tok.len;
        }
        start = g_line_ptr;
        g_line_ptr =
            scan_token(start, &tok, SHCPREP_NO_MACROS, SHCPREP_SCAN_SPELLING);
    }
    if (tok.sidc != SHCPREP_NEWLINE) {
        REPORT(SHCPREP_MSG_SYNTAX);
    } else {
        while (out > message && out[-1] == ' ') {
            --out;
        }
        *out = '\0';
        REPORT_WITH(SHCPREP_MSG_ERROR_DIRECTIVE, message);
    }
    if (g_cmn_info->cpp_info->preprocessor == 1) {
        emit_pp_raw_line(g_str_directive_newline, 1, 0, SHCPREP_PP_BLANK_LINE);
    }
    g_line_read_status = flush_listing_and_read_line();
    SHCPREP_RELEASE_LINE(message);
}

char *SHC_CDECL expand_directive_tokens_to_buf(shcprep_token *tok, char *buf)
{
    char *out;

    out = buf;
    while (tok->sidc != SHCPREP_NEWLINE && tok->sidc != SHCPREP_EOF) {
        if (tok->varc == SHCPREP_WORD_MACRO) {
            copy_dwords(tok, g_macro_tok, sizeof(*tok) / 4);
            while (expand_macro_token(SHCPREP_EXPAND_DIRECTIVE) == 0) {
                stock_strncpy(out, g_macro_tok->text, g_macro_tok->len);
                out += g_macro_tok->len;
                *out++ = ' ';
            }
            if (out > buf) {
                --out;
            }
        } else if (tok->sidc == SHCPREP_SPACE) {
            *out++ = ' ';
        } else {
            stock_strncpy(out, tok->text, tok->len);
            out += tok->len;
        }
        g_line_ptr = scan_token(g_line_ptr, tok, SHCPREP_FIND_MACROS,
                                SHCPREP_SCAN_SPELLING);
    }
    *out = '\n';
    out[1] = '\0';
    return buf;
}

// The reader increments the saved number before it returns the next
// line. Every mapping still on the chain gets that same starting point.
#define REMAP_LINE(number)                                                     \
    do {                                                                       \
        line = (number) - 1;                                                   \
        for (map = g_line_map_cur; map; map = map->next) {                     \
            map->line_no = (short)line;                                        \
        }                                                                      \
    } while (0)

void SHC_CDECL handle_line_directive(void)
{
    shcprep_token end;
    shcprep_token number;
    shcprep_token name;
    shc_cmn_file_tag *file;
    int length;
    SHCPREP_LINE_BUFFER(text);
    int line;
    short expanded;
    shcprep_line_node *map;
    char *src;
    char *dst;

    SHCPREP_ACQUIRE_LINE(text);
    expanded = 0;
    file = g_cur_file_ctx->file_node;
    line = g_cur_file_ctx->line_no;
    // VC4.0 builds R28's original only with the NUL stored through dst. With
    // *text = '\0', it loads g_line_ptr sooner. The others build either.
    dst = text;
    *dst = '\0';

    READ_SPELLING(number);
    if (number.varc == SHCPREP_WORD_MACRO) {
        g_line_ptr = expand_directive_tokens_to_buf(&number, text);
        expanded = 1;
        READ_SPELLING(number);
    }
    if (number.conc == SHCPREP_CONST_INT && number.text[0] != '0' &&
        number.invalf == 0 && number.int_val > 0 &&
        number.int_val <= SHCPREP_LINE_NUMBER_LIMIT) {
        READ_SPELLING(name);
        if (expanded == 0 && name.varc == SHCPREP_WORD_MACRO) {
            g_line_ptr = expand_directive_tokens_to_buf(&name, text);
            expanded = 1;
            READ_SPELLING(name);
        }
        if (name.sidc == SHCPREP_NEWLINE) {
            REMAP_LINE(number.int_val);
        } else if (name.text[0] == '"') {
            src = name.text;
            name.text = stock_malloc(SHCPREP_FILE_NAME_LIMIT + 4);
            dst = name.text;
            if (name.text) {
                ++src;
                length = 0;
                while (*src != '"') {
                    if (*src == '\n') {
                        break;
                    }
                    // Preserve both bytes of an escape. An escaped quote
                    // cannot close the name.
                    if (*src == '\\') {
                        if (src[1] == '\\' || src[1] == '"') {
                            if (length < SHCPREP_FILE_NAME_LIMIT) {
                                *dst++ = *src;
                            }
                            ++length;
                            ++src;
                            if (length < SHCPREP_FILE_NAME_LIMIT) {
                                *dst++ = *src;
                            }
                        } else if (length < SHCPREP_FILE_NAME_LIMIT) {
                            *dst++ = *src;
                        }
                    } else if (length < SHCPREP_FILE_NAME_LIMIT) {
                        *dst++ = *src;
                    }
                    ++src;
                    ++length;
                }
                ++length;
                *dst = '\0';
                name.len = length;
                if (*src != '"') {
                    REPORT(SHCPREP_MSG_UNCLOSED_FILE_NAME);
                }
            } else {
                REPORT(SHC_MSG_MEMORY_OVERFLOW);
                abort_listing_line(SHC_STAGE_STATUS_FATAL);
            }
            if (name.len > SHCPREP_FILE_NAME_LIMIT + 1) {
                REPORT(SHCPREP_MSG_FILE_NAME_TRUNCATED);
                name.len = SHCPREP_FILE_NAME_LIMIT + 1;
                name.text[SHCPREP_FILE_NAME_LIMIT] = '\0';
            }
            g_str_concat_open = 0;
            READ_SPELLING(end);
            if (expanded == 0 && end.varc == SHCPREP_WORD_MACRO) {
                g_line_ptr = expand_directive_tokens_to_buf(&end, text);
                READ_SPELLING(end);
            }
            if (end.sidc == SHCPREP_NEWLINE) {
                REMAP_LINE(number.int_val);
                file = intern_file_name(name.text, name.len);
            } else {
                REPORT(SHCPREP_MSG_SYNTAX);
            }
            stock_free(name.text);
        } else {
            REPORT(SHCPREP_MSG_SYNTAX);
        }
    } else if (number.conc == SHCPREP_CONST_INT && number.invalf == 0 &&
               ((number.text[0] != '0' &&
                 number.int_val > SHCPREP_LINE_NUMBER_LIMIT) ||
                number.int_val == 0)) {
        REPORT(SHCPREP_MSG_LINE_RANGE);
    } else {
        REPORT(SHCPREP_MSG_SYNTAX);
    }

    if (g_cmn_info->list_flags & SHC_LIST_EXPANSION) {
        emit_source_listing_line(g_cur_line_buf, (int)strlen(g_cur_line_buf),
                                 g_cur_file_ctx->line_no,
                                 SHCPREP_LIST_KEEP_MARK,
                                 g_cur_file_ctx->list_no);
    } else if (g_cmn_info->cpp_info->preprocessor == 1) {
        emit_pp_raw_line(g_cur_line_buf, (int)strlen(g_cur_line_buf), 0,
                         SHCPREP_PP_DROP_DEFERRED);
    }
    g_cur_file_ctx->file_node = file;
    g_cur_file_ctx->line_no = line;
    g_line_read_status = refill_input_line();
    SHCPREP_RELEASE_LINE(text);
}
