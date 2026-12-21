// Macro expansion as a stack of replacement lists, each read in turn.
#include "shc_cmn_options.h"
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_pragma.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

void SHC_CDECL push_macro_hide_entry(const shcprep_token *tok, char *end,
                                     char *buffer)
{
    if (g_hide_sp > &g_hide_stack[SHCPREP_HIDE_LIMIT - 1]) {
        REPORT(SHCPREP_MSG_MACRO_DEPTH);
        abort_listing_line(SHC_STAGE_STATUS_FATAL);
    }
    g_hide_sp->name_len = tok->len;
    g_hide_sp->name = stock_malloc(tok->len);
    CHECK_SPACE(g_hide_sp->name);
    stock_strncpy(g_hide_sp->name, tok->text, tok->len);
    g_hide_sp->end = end;
    g_hide_sp->buffer = buffer;
    g_hide_sp->depth = g_macro_depth;
    ++g_hide_sp;
}

void SHC_CDECL pop_finished_macros(char *cursor, char *buffer)
{
    shcprep_hide_entry *entry;
    shcprep_hide_entry *top;

    for (entry = g_hide_stack; entry < g_hide_sp; ++entry) {
        if (entry->depth > g_macro_depth ||
            (entry->buffer == buffer && entry->end < cursor)) {
            top = g_hide_sp - 1;
            g_hide_sp = entry;
            while (top >= g_hide_sp) {
                stock_free(top->name);
#if !defined(_MSC_VER)
                // At the base of the stack, --top would form a pointer
                // one entry before the array.
                if (top == entry) {
                    return;
                }
#endif
                --top;
            }
        }
    }
}

char *SHC_CDECL prepend_macro_expansion(char *unread, const char *replacement,
                                        char *buffer)
{
    int len;
    char *start;

    // The original scans replacement twice with REPNZ SCASB and discards
    // the first count. VC4.1 builds R26, R32 and R03, and VC4.0 builds R28
    // and R01, only with this discarded strlen. VC6 drops the call and
    // builds either.
    (void)strlen(replacement);
    len = (int)strlen(replacement);
    start = unread - len - SHCPREP_MARK_LEN;
    if (start >= buffer) {
        stock_strncpy(start, replacement, len);
        stock_strncpy(start + len, g_macro_end_marker, SHCPREP_MARK_LEN);
        g_end_markers_enabled = 1;
    } else {
        REPORT(SHCPREP_MSG_MACRO_OVERFLOW);
        g_line_overflow_flag = 1;
        start = unread;
    }
    return start;
}

void SHC_CDECL expand_object_macro(char *out, shcprep_symbol *def)
{
    shcprep_token tok;
    char *scan;
    char *join;
    unsigned char pasting;

    pasting = 0;
    if (def->body_len) {
        scan = def->body;
        scan[def->body_len] = '\n';
        join = out;
        scan = scan_token(scan, &tok, SHCPREP_NO_MACROS, SHCPREP_SCAN_SPELLING);
        while (tok.sidc != SHCPREP_NEWLINE) {
            if (tok.pcdc != SHCPREP_PASTE) {
                if (pasting == 0 || tok.sidc != SHCPREP_SPACE) {
                    stock_strncpy(out, tok.text, tok.len);
                    out += tok.len;
                    pasting = 0;
                    if (tok.sidc != SHCPREP_SPACE) {
                        join = out;
                    }
                }
            } else {
                pasting = 1;
                out = join;
            }
            scan = scan_token(scan, &tok, SHCPREP_NO_MACROS,
                              SHCPREP_SCAN_SPELLING);
        }
    }
    *out = '\0';
}

char *SHC_CDECL dispatch_macro_expand(char *scan, char *out, shcprep_token *tok,
                                      int *expanded, char *limit, char *buffer,
                                      short *unexpanded)
{
    const shcprep_xref_node *before;
    int visible;
    char *resume;
    const shcprep_hide_entry *hidden;
    shcprep_symbol *def;
    int index;
    shcprep_xref_node *use SHCPREP_NATIVE_INIT(0);
#if SHC_RELEASE >= 5031
    int count;
#endif
    int len;

    before = 0;
    def = tok->symbol;
    visible = 1;
    resume = scan;
    len = tok->len < SHCPREP_MACRO_NAME_LIMIT ? tok->len
                                              : SHCPREP_MACRO_NAME_LIMIT;
    if (SHCPREP_IS_HIDE_MARKER(scan)) {
        visible = 0;
        scan += SHCPREP_MARK_LEN;
        resume += SHCPREP_MARK_LEN;
    }
    for (hidden = g_hide_stack; hidden < g_hide_sp && visible == 1; ++hidden) {
        if (hidden->name_len == len &&
            stock_strncmp(hidden->name, tok->text, len) == 0) {
            visible = 0;
        }
    }

    if (visible && def->subkind != SHCPREP_MACRO_UNDEFINED) {
        ++g_macro_depth;
        if (g_macro_depth > SHCPREP_MACRO_DEPTH_LIMIT) {
            REPORT(SHCPREP_MSG_MACRO_DEPTH);
            abort_listing_line(SHC_STAGE_STATUS_FATAL);
        } else if (def->subkind == SHCPREP_MACRO_FUNCTION) {
            if (g_cmn_info->cpp_info->browser) {
                use = alloc_xref_node();
                init_xref_macro_node(use, tok);
                if (g_xref_head) {
                    // An argument can extend the queue. Its last entry
                    // would give the wrong line for the call.
                    before = g_xref_tail;
                }
            }
            resume =
                expand_func_macro(scan, out, def, limit, buffer, unexpanded);
        } else if (def->subkind == SHCPREP_MACRO_OBJECT) {
            expand_object_macro(out, def);
        } else if (def->subkind == SHCPREP_MACRO_PREDEFINED) {
#if SHC_RELEASE >= 5031
            count = SHC_CMN_IS_CPP(g_cmn_info) ? SHCPREP_PREDEF_COUNT
                                               : SHCPREP_PREDEF_CPLUSPLUS;
            for (index = 0; index < count; ++index) {
#else
            for (index = 0; index < SHCPREP_PREDEF_COUNT; ++index) {
#endif
                if (stock_strncmp(def->body, g_predef_macros[index].name,
                                  def->body_len) == 0) {
                    break;
                }
            }
            switch (index) {
            case SHCPREP_PREDEF_LINE:
                format_line_macro(out);
                break;
            case SHCPREP_PREDEF_FILE:
                format_file_macro(out);
                break;
            case SHCPREP_PREDEF_TIME:
                format_time_macro(out);
                break;
            case SHCPREP_PREDEF_DATE:
                format_date_macro(out);
                break;
            case SHCPREP_PREDEF_STDC:
                format_stdc_macro(out);
                break;
            case SHCPREP_PREDEF_CPLUSPLUS:
                // In C mode from R31 on, a failed search would also
                // reach this index. Every installed name has a match.
                format_cplusplus_macro(out);
                break;
            default:
                REPORT(SHCPREP_MSG_UNKNOWN_PREDEFINED);
                abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
                break;
            }
        } else {
            *out = '\0';
        }
    } else {
        stock_strncpy(out, tok->text, tok->len);
        out[tok->len] = '\0';
    }

    if (visible == 1 && def->subkind != SHCPREP_MACRO_UNDEFINED) {
        if (g_cmn_info->cpp_info->browser) {
            if (def->subkind != SHCPREP_MACRO_FUNCTION) {
                use = alloc_xref_node();
                init_xref_macro_node(use, tok);
            }
            // The two tests of def->subkind are opposites. VC4.1 and VC4.0
            // build R26 to R03, and VC6 builds R04 to R13, only with both.
            // Without the first subkind test, VC4.1 and VC4.0 are 4 bytes
            // short, and VC6 is 24 bytes short.
            if ((def->subkind == SHCPREP_MACRO_FUNCTION &&
                 g_func_macro_unexpanded == 0) ||
                def->subkind != SHCPREP_MACRO_FUNCTION) {
                if (g_xref_head == 0) {
                    g_xref_head = use;
                    use->flags |= SHCPREP_XREF_KIND_USE;
                } else {
                    g_xref_tail->next = use;
                    if (tok->macro_origin == 1) {
                        if (def->subkind == SHCPREP_MACRO_FUNCTION) {
                            use->line_no = before->line_no;
                        } else {
                            use->line_no = g_xref_tail->line_no;
                        }
                        use->flags |= SHCPREP_XREF_USE_IN_EXPANSION;
                    } else {
                        use->flags |= SHCPREP_XREF_KIND_USE;
                    }
                }
                g_xref_tail = use;
            } else {
                // A function-like macro's name without its '(' is no use.
                stock_free(use->name);
                stock_free(use);
            }
        }
        --g_macro_depth;
    }
    *expanded = visible;
    return resume;
}

// The outer rescan keeps spellings for the listing. expand_macro_token
// later scans the saved spelling for its value in program text.
#define SCAN_EXPANSION(pos)                                                    \
    scan_token((pos), tok, SHCPREP_FIND_MACROS, SHCPREP_SCAN_SPELLING)

void SHC_CDECL fetch_next_macro_tok(shcprep_token *tok)
{
    short unexpanded;
    int expanded;
    SHCPREP_EXP_BUFFER(replacement);

    SHCPREP_ACQUIRE_EXP(replacement);
    expanded = 1;
    if (g_macro_span->buf_pos <= g_exp_buf_ptr) {
        g_exp_buf_ptr = g_exp_pool_buf + SHCPREP_EXP_TEXT_MAX;
    }
    g_exp_buf_ptr = SCAN_EXPANSION(g_exp_buf_ptr);
    if (tok->sidc == SHCPREP_SPACE || tok->sidc == SHCPREP_EXPANSION_END) {
        g_exp_space_flag = 1;
        while (tok->sidc == SHCPREP_SPACE ||
               tok->sidc == SHCPREP_EXPANSION_END) {
            if (g_macro_span->buf_pos > g_exp_buf_ptr) {
                g_exp_buf_ptr = SCAN_EXPANSION(g_exp_buf_ptr);
            } else {
                g_exp_buf_ptr = g_exp_pool_buf + SHCPREP_EXP_TEXT_MAX;
                g_exp_buf_ptr = SCAN_EXPANSION(g_exp_buf_ptr);
                break;
            }
        }
    } else {
        g_exp_space_flag = 0;
    }
    pop_finished_macros(g_exp_buf_ptr, g_exp_pool_buf);

    while (tok->varc == SHCPREP_WORD_MACRO && expanded == 1) {
        g_macro_arg_src = 0;
        g_macro_arg_out = 0;
        g_macro_arg_buf[0] = '\0';
        unexpanded = 0;
        g_exp_buf_ptr = dispatch_macro_expand(
            g_exp_buf_ptr, replacement, tok, &expanded,
            replacement + SHCPREP_EXP_TEXT_MAX, g_exp_pool_buf, &unexpanded);
        pop_finished_macros(g_exp_buf_ptr, g_exp_pool_buf);
        if (expanded == 1) {
            push_macro_hide_entry(tok, g_exp_buf_ptr, g_exp_pool_buf);
            push_macro_arg_to_buf(replacement, tok->attr);
            g_exp_buf_ptr = SCAN_EXPANSION(g_exp_buf_ptr);
            if (tok->sidc == SHCPREP_SPACE ||
                tok->sidc == SHCPREP_EXPANSION_END) {
                if (g_macro_span->buf_pos <= g_exp_buf_ptr) {
                    g_exp_buf_ptr = g_exp_pool_buf + SHCPREP_EXP_TEXT_MAX;
                    g_exp_buf_ptr = SCAN_EXPANSION(g_exp_buf_ptr);
                } else {
                    pop_finished_macros(g_exp_buf_ptr, g_exp_pool_buf);
                    g_exp_buf_ptr = SCAN_EXPANSION(g_exp_buf_ptr);
                    if (tok->sidc == SHCPREP_EXPANSION_END) {
                        stock_strncpy(tok->text, "  ", SHCPREP_MARK_LEN);
                    }
                }
            }
        }
    }
    if (g_macro_span->buf_pos <= g_exp_buf_ptr) {
        g_exp_buf_ptr = g_exp_pool_buf + SHCPREP_EXP_TEXT_MAX;
    }
    SHCPREP_RELEASE_EXP(replacement);
}

int SHC_CDECL expand_macro_token(int mode)
{
    char space;
    short unexpanded;
    int expanded;
    char spelling[SHCPREP_EXP_TEXT_MAX + 1];
    int status;
    int len;
    char *end;
    int op;

    space = ' ';
    if (g_in_macro_expansion == 0) {
        if (g_cmn_info->list_flags & SHC_LIST_EXPANSION) {
            emit_source_listing_line(
                g_cur_line_buf,
                (int)(g_line_ptr - g_macro_tok->raw_len - g_cur_line_buf),
                get_src_line_num(g_cur_line_buf), SHCPREP_LIST_KEEP_MARK,
                get_list_line_num(g_cur_line_buf));
            g_cur_line_buf = g_line_ptr - g_macro_tok->raw_len;
        } else if (g_cmn_info->cpp_info->preprocessor == 1) {
            emit_pp_raw_line(
                g_cur_line_buf,
                (int)(g_line_ptr - g_macro_tok->raw_len - g_cur_line_buf), 0,
                SHCPREP_PP_TEXT);
            g_cur_line_buf = g_line_ptr - g_macro_tok->raw_len;
        }
        if (g_macro_tok->symbol->subkind != SHCPREP_MACRO_FUNCTION) {
            g_exp_list_mark = SHCPREP_LIST_EXPANDED;
        } else {
            g_exp_list_mark = SHCPREP_LIST_KEEP_MARK;
        }
        if (mode) {
            g_exp_one_line = 1;
        } else {
            g_exp_one_line = 0;
        }
        g_arg_eof_abort_flag = 0;
        g_tok_file_id = g_macro_tok->file_no;
        g_tok_line_no = g_macro_tok->line_no;
        g_tok_list_no = g_macro_tok->list_no;
        g_exp_pool_buf[SHCPREP_EXP_TEXT_MAX] = '\n';
        g_exp_buf_ptr = g_exp_pool_buf + SHCPREP_EXP_TEXT_MAX;
        g_in_macro_expansion = 1;
        g_hide_sp = g_hide_stack;
        g_macro_arg_out = 0;
        g_macro_arg_src = 0;
        g_macro_arg_buf[0] = '\0';
        g_line_overflow_flag = 0;
        unexpanded = 0;
        zero_dwords(g_macro_span, sizeof(*g_macro_span) / 4);
        g_macro_span->buf_pos = g_exp_pool_buf;
        g_macro_span->invocation_col = g_macro_tok->attr;
        if (g_cmn_info->cpp_info->preprocessor == 0 && mode == 0) {
            g_line_tracker->saved_line = (short)g_macro_tok->line_no;
            g_line_tracker->saved_file = g_macro_tok->file_no;
            g_line_tracker->has_saved = 1;
        }
        g_line_ptr = dispatch_macro_expand(
            g_line_ptr, g_exp_work_buf, g_macro_tok, &expanded,
            g_exp_work_buf + SHCPREP_EXP_TEXT_MAX, g_input_line_buf,
            &unexpanded);

        // The first replacement and the unread source share a newline.
        // A later call can take its '(' from that source.
        end = g_line_ptr;
        if (g_cmn_info->cpp_info->preprocessor == 0 && g_exp_work_buf[0] == 0 &&
            g_line_tracker->has_saved == 1) {
            g_line_tracker->has_saved = 0;
        }
        if (*g_line_ptr == '\n' || !*g_line_ptr) {
            g_macro_span->src_pos = g_line_ptr;
        }
        while (*end != '\n' && *end) {
            ++end;
        }
        len = (int)(end - g_line_ptr);
        if (len > 0) {
            if (len < SHCPREP_EXP_TEXT_MAX) {
                g_exp_buf_ptr -= len;
                stock_strncpy(g_exp_buf_ptr, g_line_ptr, len);
                g_macro_span->src_pos = g_line_ptr;
                g_line_ptr += len;
            } else {
                REPORT(SHCPREP_MSG_MACRO_OVERFLOW);
                g_line_overflow_flag = 1;
            }
        }
        g_cur_line_buf = g_line_ptr;
        push_macro_hide_entry(g_macro_tok, g_exp_buf_ptr, g_exp_pool_buf);
        push_macro_arg_to_buf(g_exp_work_buf, g_macro_tok->attr);
        g_exp_cur_tok = &g_exp_tok_a;
        fetch_next_macro_tok(&g_exp_tok_a);
        while (*g_line_ptr != '\n' && *g_line_ptr) {
            ++g_line_ptr;
        }
        g_exp_end_ptr = g_line_ptr;
        g_cur_line_buf = g_line_ptr;
    }

    // Looking ahead can overwrite even an identifier's spelling. The
    // final scan below needs this token on a line of its own.
    len = g_exp_cur_tok->len;
    if (len < SHCPREP_LINE_ROOM - 1) {
        stock_strncpy(g_exp_work_buf, g_exp_cur_tok->text, len);
        // g_exp_cur_tok->len is len. VC4.1 builds R26 to R03, and VC6 builds
        // R04 to R13, only with the field read again. With len, VC4.1 is 9
        // bytes short, and VC6 is 4 bytes short. VC6 also needs end. Without
        // it, VC6 is 2 bytes longer.
        end = g_exp_work_buf + g_exp_cur_tok->len;
        *end = '\n';
    } else {
        REPORT(SHCPREP_MSG_MACRO_OVERFLOW);
        g_exp_work_buf[0] = '\n';
        len = 0;
        g_line_overflow_flag = 1;
    }
    if (g_exp_cur_tok->sidc == SHCPREP_NEWLINE ||
        g_exp_cur_tok->sidc == SHCPREP_EOF || len <= 0) {
        g_in_macro_expansion = 0;
        g_cur_line_buf = g_line_ptr = g_macro_span->src_pos;
        g_macro_span->active = 0;
        if (g_cmn_info->cpp_info->preprocessor == 0 &&
            g_line_overflow_flag == 1) {
            g_line_tracker->has_saved = 0;
        }
        status = -1;
    } else {
        // VC4.1 builds R26 to R03, and VC6 R04 to R13, only with the old
        // pointer chosen after the swap. VC4.1 then compares the current
        // pointer with &g_exp_tok_a twice. Saving the old pointer first
        // loses that second comparison. It also makes VC6 store ECX in
        // place of the constant address.
        g_exp_cur_tok =
            g_exp_cur_tok == &g_exp_tok_a ? &g_exp_tok_b : &g_exp_tok_a;
        g_exp_prev_tok =
            g_exp_cur_tok == &g_exp_tok_a ? &g_exp_tok_b : &g_exp_tok_a;
        fetch_next_macro_tok(g_exp_cur_tok);
        g_exp_cur_tok->text = stock_strncpy(
            g_exp_tok_copy_buf, g_exp_cur_tok->text, g_exp_cur_tok->len);

        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) ||
            g_cmn_info->cpp_info->preprocessor == 1) {
            if (mode == 0) {
                if (g_exp_prev_tok->varc == SHCPREP_WORD_ALT_OP) {
                    stock_strncpy(
                        spelling,
                        g_alt_word_table[g_exp_prev_tok->kw_index].text,
                        g_alt_word_table[g_exp_prev_tok->kw_index].len);
                    len = g_alt_word_table[g_exp_prev_tok->kw_index].len;
                } else if (g_exp_prev_tok->varc == SHCPREP_WORD_DIGRAPH) {
                    stock_strncpy(
                        spelling,
                        g_digraph_table[g_exp_prev_tok->kw_index].text,
                        g_digraph_table[g_exp_prev_tok->kw_index].len);
                    len = g_digraph_table[g_exp_prev_tok->kw_index].len;
                } else if (g_exp_prev_tok->varc == SHCPREP_WORD_MACRO) {
                    op = lookup_alt_word(g_exp_work_buf, len);
                    if (op) {
                        stock_strncpy(spelling, g_alt_word_table[op].text,
                                      g_alt_word_table[op].len);
                        len = g_alt_word_table[op].len;
                    } else {
                        stock_strncpy(spelling, g_exp_work_buf, len);
                    }
                } else {
                    stock_strncpy(spelling, g_exp_work_buf, len);
                }
                if (g_cmn_info->list_flags & SHC_LIST_EXPANSION) {
                    emit_source_listing_line(spelling, len, g_tok_line_no,
                                             g_exp_list_mark, g_tok_list_no);
                } else if (g_cmn_info->cpp_info->preprocessor == 1) {
                    emit_pp_raw_line(spelling, len, 0, SHCPREP_PP_TEXT);
                }
            } else if (g_cmn_info->list_flags & SHC_LIST_EXPANSION) {
                emit_source_listing_line(g_exp_work_buf, len, g_tok_line_no,
                                         g_exp_list_mark, g_tok_list_no);
            } else if (g_cmn_info->cpp_info->preprocessor == 1) {
                emit_pp_raw_line(g_exp_work_buf, len, 0, SHCPREP_PP_TEXT);
            }
        }
        if (g_exp_space_flag == 1) {
            if (g_cmn_info->list_flags & SHC_LIST_EXPANSION) {
                emit_source_listing_line(&space, 1, g_tok_line_no,
                                         g_exp_list_mark, g_tok_list_no);
            } else if (g_cmn_info->cpp_info->preprocessor == 1) {
                emit_pp_raw_line(&space, 1, 0, SHCPREP_PP_TEXT);
            }
            g_exp_space_flag = 0;
        }
        if (mode) {
            scan_token(g_exp_work_buf, g_macro_tok, SHCPREP_NO_MACROS,
                       SHCPREP_SCAN_SPELLING);
        } else {
            scan_token(g_exp_work_buf, g_macro_tok, SHCPREP_NO_MACROS,
                       SHCPREP_SCAN_VALUE);
        }
        g_macro_tok->attr = g_exp_prev_tok->attr;
        status = 0;
    }

    if (status == -1) {
        while (g_hide_sp > g_hide_stack) {
            stock_free(g_hide_sp[-1].name);
            --g_hide_sp;
        }
        if (g_cmn_info->list_flags & SHC_LIST_EXPANSION) {
            emit_source_listing_line(0, 0, 0, g_exp_list_mark, 0);
        }
        if (g_cmn_info->cpp_info->browser && g_xref_head) {
            write_xref_symbol_list(g_xref_head);
            free_xref_list(g_xref_head);
            g_xref_head = 0;
        }
    }
    return status;
}
