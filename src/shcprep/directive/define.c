// #define, and the check of a second #define against the first.
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_pragma_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

shcprep_macro_param *SHC_CDECL find_macro_param_exact(shcprep_macro_param *head,
                                                      const shcprep_token *tok)
{
    shcprep_macro_param *param;

    for (param = head; param; param = param->next) {
        if (param->name_len == tok->len &&
            stock_strncmp(param->name, tok->text, param->name_len) == 0) {
            break;
        }
    }
    return param;
}

void SHC_CDECL handle_define_directive(void)
{
    shcprep_xref_macro extent;
    shcprep_token name;
    shcprep_xref_node record;
    shcprep_token tok;
    shcprep_macro_param *last_param;
    shcprep_xref_param *last_pos;
    shcprep_xref_param *positions;
    int count;
    shcprep_macro_param *params;

    // VC4.1 and VC4.0 pick the base registers of body[len - 1] and out[len]
    // by the order of these three declarations. VC4.1 builds R26's original
    // only in the first order, which tests with ESI as base and writes with
    // EDI. VC4.1 builds R32's original only in the second, which writes with
    // ESI. VC4.0 builds R01's original only in the third, which writes with
    // EDI. In the default order, the R26, R32 and R01 builds exchange the
    // base and index of out[len]. The R26 and R32 builds also reverse a
    // comparison with a stack slot. VC4.1 builds R28's original in either the
    // second order or the default.
#if SHC_VC4 && SHC_RELEASE == 5026
    char *out;
    int len;
    SHCPREP_LINE_BUFFER(body);
#elif SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    int len;
    char *out;
    SHCPREP_LINE_BUFFER(body);
#elif SHC_VC4 && SHC_RELEASE == 5101
    char *out;
    SHCPREP_LINE_BUFFER(body);
    int len;
#else
    SHCPREP_LINE_BUFFER(body);
    int len;
    char *out;
#endif
    shcprep_symbol *macro;
    short after_hash;
    short record_len;
    short after_paste;
    short after_comma;
    short redefinition;
    unsigned char reject;
    unsigned char echo;
    char *start;
    // VC4.1 builds R26, R28 and R32, and VC4.0 builds R01, only with i
    // declared after src, which counts the copy in DX. VC4.1 builds R03's
    // original in the default order, which counts it in AX. VC4.1 in R28
    // and R32 keeps size in EDI only in the first order below. VC4.0 in
    // R01 keeps size in ESI only with size first. VC6 builds R04 to R13
    // only with a short size, which it masks with AND AL. An int size
    // makes that AND EDI.
#if SHC_VC4 && SHC_RELEASE < 5101
    char *dst;
    char *src;
    int size;
    short i;
#elif SHC_VC4 && SHC_RELEASE == 5101
    int size;
    char *dst;
    char *src;
    short i;
#else
    short size;
    char *dst;
    short i;
    char *src;
#endif
    shcprep_token *current;
#if SHC_VC4 && SHC_RELEASE == 5026
    // VC4.1 builds R26's original, which frees param from EDI, only with
    // next_param declared first. With param first, VC4.1 holds param in
    // ESI.
    shcprep_macro_param *next_param;
    shcprep_macro_param *param;
#else
    shcprep_macro_param *param;
    shcprep_macro_param *next_param;
#endif
    shcprep_xref_param *pos SHCPREP_NATIVE_INIT(0);
    shcprep_xref_param *next_pos;

    echo = 0;
    SHCPREP_ACQUIRE_LINE(body);
    last_pos = 0;
    positions = 0;
    record_len = 0;
    redefinition = 0;
    reject = 0;
    after_comma = 0;
    after_hash = 0;
    after_paste = 0;
    last_param = 0;
    params = 0;
    count = 0;

    start = g_line_ptr;
    SCAN(name, SHCPREP_FIND_MACROS);
    while (name.sidc == SHCPREP_SPACE) {
        start = g_line_ptr;
        SCAN(name, SHCPREP_FIND_MACROS);
    }
    if (name.varc == SHCPREP_WORD_MACRO) {
        echo = (unsigned char)check_macro_redefinition(&name);
        redefinition = 1;
    } else if (name.pcdc == SHCPREP_DEFINED) {
        REPORT(SHCPREP_MSG_RESERVED_MACRO);
        echo = 1;
    } else if (SHCPREP_IS_MACRO_NAME(name)) {
        if (g_cmn_info->cpp_info->browser != 0) {
            zero_dwords(&record, sizeof(record) / 4);
            record.attr = get_src_col_attr(g_line_ptr, name.len);
        }
        src = scan_token(start, &name, SHCPREP_FIND_MACROS, SHCPREP_SCAN_VALUE);
        while (name.sidc == SHCPREP_SPACE) {
            src =
                scan_token(src, &name, SHCPREP_FIND_MACROS, SHCPREP_SCAN_VALUE);
        }
        if (SHCPREP_IS_KEYWORD(name)) {
            // The token borrows a keyword's name from the table.
            // The keyword must survive an #undef of the macro.
            size = (short)SHCPREP_WORD_BYTES(name.len + 1);
            dst = stock_malloc(size);
            if (dst == 0) {
                emit_diag_by_file_id(name.file_no, name.line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                finish_and_exit(SHC_STAGE_STATUS_FATAL);
            }
            src = name.text;
            name.text = dst;
            for (i = 0; i < name.len; ++i) {
                *dst = *src;
                ++dst;
                ++src;
            }
            for (i = 0; i < size - name.len; ++i) {
                *dst++ = '\0';
            }
        }
        macro =
            insert_symbol(name.hash, SHCPREP_SYM_MACRO, name.text, name.len, 0);
        macro->subkind = SHCPREP_MACRO_OBJECT;
        macro->params = 0;
        if (g_cmn_info->cpp_info->browser != 0) {
#if SHC_VC4 && SHC_RELEASE >= 5031
            // VC4.1 builds R32 and R03, and VC4.0 builds R01, only through
            // this pointer. They then store next before they fetch the name
            // length. VC4.1 builds R26 and R28 only with direct field
            // assignments, which store next after that fetch. VC6 builds
            // R04 to R13 only with them too. Through the pointer, VC6
            // moves the stores to flags and extra.definition ahead of
            // those to file_no and line_no.
            shcprep_xref_node *definition = &record;
            char *spelling;

            definition->next = 0;
            definition->name_len = (short)name.len;
            definition->flags = SHCPREP_XREF_KIND_DEFINITION;
            spelling = name.text;
            definition->extra.definition = 0;
            definition->name = spelling;
            definition->file_no = name.file_no;
            definition->line_no = name.line_no;
#else
            record.next = 0;
            record.name_len = (short)name.len;
            record.name = name.text;
            record.file_no = name.file_no;
            record.line_no = name.line_no;
            record.flags = SHCPREP_XREF_KIND_DEFINITION;
            record.extra.definition = 0;
#endif
            record_len = (short)(record.name_len + SHCPREP_XREF_FIELD_BYTES);
        }

        SCAN(tok, SHCPREP_FIND_MACROS);
        if (tok.delc == SHCPREP_LPAREN) {
            SCAN(tok, SHCPREP_NO_MACROS);
            // This pointer also reads the first replacement token. VC6 builds
            // R04 to R13 only with tok tested through it. With tok.sidc tested
            // directly, VC6 loads varc before sidc after truncating an
            // identifier.
            current = &tok;
            while (current->sidc == SHCPREP_SPACE) {
                SCAN(tok, SHCPREP_NO_MACROS);
            }
            while (SHCPREP_IS_MACRO_NAME(tok)) {
                if (g_cmn_info->cpp_info->browser != 0) {
                    pos = stock_malloc(sizeof(*pos));
                    CHECK_SPACE(pos);
                    zero_dwords(pos, sizeof(*pos) / 4);
                    pos->next = 0;
                    pos->col = get_src_col_attr(g_line_ptr, tok.len);
                    pos->line_no = tok.line_no;
                }
                if (tok.len > SHCPREP_MACRO_NAME_LIMIT) {
                    REPORT(SHCPREP_MSG_IDENTIFIER_TRUNCATED);
                    tok.len = SHCPREP_MACRO_NAME_LIMIT;
                }
                after_comma = 0;
                ++count;
                if (count > SHCPREP_MACRO_PARAM_LIMIT) {
                    REPORT(SHCPREP_MSG_TOO_MANY_PARAMS);
                    abort_listing_line(SHC_STAGE_STATUS_FATAL);
                }
                if (find_macro_param_exact(params, &tok) != 0) {
                    REPORT(SHCPREP_MSG_DUPLICATE_PARAMETER);
                }
                param = stock_malloc(sizeof(*param));
                CHECK_SPACE(param);
                param->next = 0;
                param->name = stock_malloc(tok.len);
                CHECK_SPACE(param->name);
                stock_strncpy(param->name, tok.text, tok.len);
                param->name_len = (short)tok.len;
                if (g_cmn_info->cpp_info->browser != 0) {
                    pos->name_len = param->name_len;
                    pos->name = param->name;
                    record_len = (short)(record_len + pos->name_len +
                                         SHCPREP_XREF_PARAM_BYTES);
                    if (last_pos == 0) {
                        positions = pos;
                    } else {
                        last_pos->next = pos;
                    }
                    last_pos = pos;
                }
                if (last_param == 0) {
                    params = param;
                } else {
                    last_param->next = param;
                }
                last_param = param;
                READ_RAW(tok);
                if (tok.delc == SHCPREP_COMMA) {
                    READ_RAW(tok);
                    after_comma = 1;
                } else if (SHCPREP_IS_MACRO_NAME(tok)) {
                    REPORT(SHCPREP_MSG_MISSING_COMMA);
                    echo = 1;
                }
            }
            if (tok.delc == SHCPREP_RPAREN && after_comma == 0) {
                macro->params = params;
                macro->subkind = SHCPREP_MACRO_FUNCTION;
                READ_RAW(tok);
            } else {
                REPORT(SHCPREP_MSG_SYNTAX);
                reject = 1;
            }
        }

        if (reject == 0) {
            out = body;
            len = 0;
            if (tok.sidc == SHCPREP_SPACE) {
                READ_RAW(tok);
            }
            if (g_cmn_info->cpp_info->browser != 0) {
                current = &tok;
                zero_dwords(&extent, sizeof(extent) / 4);
                extent.start_line = current->line_no;
                extent.start_col = get_src_col_attr(g_line_ptr, current->len);
                extent.param_cnt = (short)count;
                extent.params = positions;
            }
            if (tok.pcdc == SHCPREP_PASTE) {
                reject = 1;
                REPORT(SHCPREP_MSG_SYNTAX);
            }
            while (tok.sidc != SHCPREP_NEWLINE && tok.sidc != SHCPREP_EOF &&
                   reject == 0) {
                if (tok.varc == SHCPREP_WORD_IDENT &&
                    tok.len > SHCPREP_MACRO_NAME_LIMIT) {
                    REPORT(SHCPREP_MSG_IDENTIFIER_TRUNCATED);
                    tok.len = SHCPREP_MACRO_NAME_LIMIT;
                }
                if (tok.sidc == SHCPREP_SPACE) {
                    if (out > body && out[-1] != ' ') {
                        *out++ = ' ';
                        ++len;
                    }
                } else {
                    if (after_hash == 1 &&
                        !(SHCPREP_IS_MACRO_NAME(tok) &&
                          find_macro_param(&tok, macro) != 0)) {
                        REPORT(SHCPREP_MSG_SYNTAX);
                        after_hash = 0;
                        reject = 1;
                        len = 0;
                    } else {
                        after_hash = 0;
                        after_paste = 0;
                        if (tok.pcdc == SHCPREP_STRINGIZE) {
                            after_hash = 1;
                        } else if (tok.pcdc == SHCPREP_PASTE) {
                            after_paste = 1;
                        }
                        stock_strncpy(out, tok.text, tok.len);
                        out += tok.len;
                        len += tok.len;
                    }
                }
                SCAN(tok, SHCPREP_NO_MACROS);
            }
            if (after_hash == 1 || after_paste == 1) {
                REPORT(SHCPREP_MSG_SYNTAX);
                reject = 1;
                len = 0;
            }
            if (len > 0) {
                if (body[len - 1] == ' ') {
                    --len;
                }
                out = stock_malloc(len + 1);
                macro->body = out;
                CHECK_SPACE(out);
                stock_strncpy(out, body, len);
                out[len] = '\n';
            } else if (reject == 0) {
                if (macro->subkind != SHCPREP_MACRO_FUNCTION) {
                    macro->subkind = SHCPREP_MACRO_EMPTY;
                }
                macro->body = 0;
            }
            macro->body_len = (short)len;
            macro->param_cnt = (short)count;
            if (g_cmn_info->cpp_info->browser != 0) {
                extent.end_line = tok.line_no;
                record.extra.definition = &extent;
                record_len += SHCPREP_XREF_DEFINITION_BYTES;
            }
        }
        if (reject == 1) {
            param = params;
            while (param != 0) {
                next_param = param->next;
                if (param->name != 0) {
                    stock_free(param->name);
                }
                stock_free(param);
                param = next_param;
            }
            unlink_macro_sym(macro);
        }
    } else {
        REPORT(SHCPREP_MSG_SYNTAX);
        echo = 1;
    }

    if (g_cmn_info->cpp_info->preprocessor == 1) {
        if (reject == 0 && echo == 0) {
            emit_pp_raw_line(g_str_directive_newline, 1, 0,
                             SHCPREP_PP_BLANK_LINE);
        } else {
            emit_pp_raw_line(g_cur_line_buf, (int)strlen(g_cur_line_buf), 0,
                             SHCPREP_PP_TEXT);
        }
    }
    if (g_cmn_info->cpp_info->browser != 0 && redefinition == 0) {
        if (reject == 0 && echo == 0) {
            record.rec_len = record_len;
            write_xref_symbol_list(&record);
        }
        pos = positions;
        while (pos != 0) {
            next_pos = pos->next;
            stock_free(pos);
            pos = next_pos;
        }
    }
    g_line_read_status = flush_listing_and_read_line();
    SHCPREP_RELEASE_LINE(body);
}

// The original has a scan for each grammar. Branching to a single loop
// removes the object-like case's scan.
#define READ_REPLACEMENT(tok, body, out, len)                                  \
    do {                                                                       \
        (out) = (body);                                                        \
        (len) = 0;                                                             \
        while ((tok).sidc != SHCPREP_NEWLINE && (tok).sidc != SHCPREP_EOF) {   \
            if ((tok).sidc == SHCPREP_SPACE) {                                 \
                if ((out) > (body) && (out)[-1] != ' ') {                      \
                    *(out)++ = ' ';                                            \
                    ++(len);                                                   \
                }                                                              \
            } else {                                                           \
                if ((tok).varc == SHCPREP_WORD_IDENT &&                        \
                    (tok).len > SHCPREP_MACRO_NAME_LIMIT) {                    \
                    REPORT(SHCPREP_MSG_IDENTIFIER_TRUNCATED);                  \
                    (tok).len = SHCPREP_MACRO_NAME_LIMIT;                      \
                }                                                              \
                stock_strncpy(out, (tok).text, (tok).len);                     \
                (out) += (tok).len;                                            \
                (len) += (tok).len;                                            \
            }                                                                  \
            SCAN(tok, SHCPREP_NO_MACROS);                                      \
        }                                                                      \
    } while (0)

int SHC_CDECL check_macro_redefinition(shcprep_token *name_tok)
{
    char *out;
    shcprep_xref_node record;
    int i;
    int predefined;
    shcprep_xref_param *last;
    shcprep_token tok;
    shcprep_xref_macro extent;
    shcprep_xref_param *first;
    int remaining;
    SHCPREP_LINE_BUFFER(body);
    int differs;
    short record_len;
    shcprep_symbol *macro;
    int len;
    shcprep_macro_param *param;
    shcprep_macro_param *earlier;
    shcprep_xref_param *position;
    shcprep_xref_param *next;
    int name_len;

    SHCPREP_ACQUIRE_LINE(body);

    last = 0;
    first = 0;
    record_len = 0;
    predefined = 0;
    differs = 0;
    macro = name_tok->symbol;
    if (g_cmn_info->cpp_info->browser != 0) {
        zero_dwords(&record, sizeof(record) / 4);
        record.next = 0;
        record.attr = name_tok->attr;
        record.name_len = (short)name_tok->len;
        record.name = alloc_aligned_copy(name_tok->len, name_tok->text);
        record.file_no = name_tok->file_no;
        record.line_no = name_tok->line_no;
        record.flags = SHCPREP_XREF_KIND_DEFINITION;
        record.extra.definition = 0;
        record_len = (short)(record.name_len + SHCPREP_XREF_FIELD_BYTES);
    }
    if (name_tok->raw_len > SHCPREP_MACRO_NAME_LIMIT) {
        REPORT(SHCPREP_MSG_IDENTIFIER_TRUNCATED);
    }

    switch (macro->subkind) {
    case SHCPREP_MACRO_UNDEFINED:
        // insert_symbol clears subkind. Its callers give a macro a
        // nonzero subkind before the next directive.
        unlink_macro_sym(macro);
        break;
    case SHCPREP_MACRO_PREDEFINED:
        REPORT(SHCPREP_MSG_RESERVED_MACRO);
        predefined = 1;
        break;
    case SHCPREP_MACRO_FUNCTION:
        SCAN(tok, SHCPREP_NO_MACROS);
        if (tok.delc != SHCPREP_LPAREN) {
            differs = 1;
            break;
        }
        READ_RAW(tok);
        if (macro->param_cnt > 0) {
            remaining = macro->param_cnt;
            param = macro->params;
            for (; remaining > 0 && differs == 0; --remaining) {
                if (!SHCPREP_IS_MACRO_NAME(tok)) {
                    differs = 1;
                    continue;
                }
                name_len = tok.len <= SHCPREP_MACRO_NAME_LIMIT
                               ? tok.len
                               : SHCPREP_MACRO_NAME_LIMIT;
                if (name_len != param->name_len ||
                    stock_strncmp(param->name, tok.text, param->name_len)) {
                    differs = 1;
                    continue;
                }
                if (tok.len > SHCPREP_MACRO_NAME_LIMIT) {
                    REPORT(SHCPREP_MSG_IDENTIFIER_TRUNCATED);
                }
                // The first definition can contain duplicate names.
                // Each repeat gets a diagnostic here too.
                earlier = macro->params;
                for (i = 0; i < macro->param_cnt - remaining; ++i) {
                    if (earlier->name_len == param->name_len &&
                        stock_strncmp(earlier->name, param->name,
                                      param->name_len) == 0) {
                        REPORT(SHCPREP_MSG_DUPLICATE_PARAMETER);
                        break;
                    }
                    earlier = earlier->next;
                }
                if (g_cmn_info->cpp_info->browser != 0) {
                    position = stock_malloc(sizeof(*position));
                    CHECK_SPACE(position);
                    zero_dwords(position, sizeof(*position) / 4);
                    position->next = 0;
                    position->name_len = param->name_len;
                    position->name = param->name;
                    position->line_no = tok.line_no;
                    position->col = get_src_col_attr(g_line_ptr, tok.len);
                    record_len = (short)(record_len + position->name_len +
                                         SHCPREP_XREF_PARAM_BYTES);
                    if (last == 0) {
                        first = position;
                    } else {
                        last->next = position;
                    }
                    last = position;
                }
                param = param->next;
                READ_RAW(tok);
                if (remaining > 1 && tok.delc == SHCPREP_COMMA) {
                    READ_RAW(tok);
                } else if (remaining == 1 && tok.delc == SHCPREP_RPAREN) {
                    READ_RAW(tok);
                } else {
                    differs = 1;
                }
            }
        } else if (tok.delc != SHCPREP_RPAREN) {
            differs = 1;
        } else {
            READ_RAW(tok);
        }
        if (differs == 0) {
            if (g_cmn_info->cpp_info->browser != 0) {
                zero_dwords(&extent, sizeof(extent) / 4);
                extent.start_line = tok.line_no;
                extent.start_col = get_src_col_attr(g_line_ptr, tok.len);
                extent.param_cnt = macro->param_cnt;
                extent.params = first;
            }
            READ_REPLACEMENT(tok, body, out, len);
            if (out > body && out[-1] == ' ') {
                --len;
            }
            if (len != macro->body_len ||
                stock_strncmp(body, macro->body, len)) {
                differs = 1;
            }
            if (differs == 0 && g_cmn_info->cpp_info->browser != 0) {
                extent.end_line = tok.line_no;
                record.extra.definition = &extent;
                record_len += SHCPREP_XREF_DEFINITION_BYTES;
            }
        }
        break;
    case SHCPREP_MACRO_OBJECT:
        READ_RAW(tok);
        if (g_cmn_info->cpp_info->browser != 0) {
            zero_dwords(&extent, sizeof(extent) / 4);
            extent.start_line = tok.line_no;
            extent.start_col = get_src_col_attr(g_line_ptr, tok.len);
            extent.param_cnt = macro->param_cnt;
            extent.params = 0;
        }
        READ_REPLACEMENT(tok, body, out, len);
        if (out > body && out[-1] == ' ') {
            --len;
        }
        if (len != macro->body_len || stock_strncmp(body, macro->body, len)) {
            differs = 1;
        }
        if (differs == 0 && g_cmn_info->cpp_info->browser != 0) {
            extent.end_line = tok.line_no;
            record.extra.definition = &extent;
            record_len += SHCPREP_XREF_DEFINITION_BYTES;
        }
        break;
    case SHCPREP_MACRO_EMPTY:
        READ_SPELLING(tok);
        if (tok.sidc != SHCPREP_NEWLINE) {
            differs = 1;
        }
        if (differs == 0 && g_cmn_info->cpp_info->browser != 0) {
            zero_dwords(&extent, sizeof(extent) / 4);
            extent.start_line = tok.line_no;
            extent.start_col = get_src_col_attr(g_line_ptr, tok.len);
            extent.end_line = tok.line_no;
            extent.param_cnt = 0;
            extent.params = 0;
            record.extra.definition = &extent;
            record_len += SHCPREP_XREF_DEFINITION_BYTES;
        }
        break;
    default:
        REPORT(SHCPREP_MSG_BAD_MACRO_KIND);
        abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
        break;
    }

    if (differs == 1) {
        REPORT(SHCPREP_MSG_REDEFINITION);
    } else if (predefined == 0 && g_cmn_info->cpp_info->browser != 0) {
        record.rec_len = record_len;
        write_xref_symbol_list(&record);
        position = first;
        while (position != 0) {
            next = position->next;
            stock_free(position);
            position = next;
        }
        stock_free(record.name);
    }
    SHCPREP_RELEASE_LINE(body);
    return predefined;
}
