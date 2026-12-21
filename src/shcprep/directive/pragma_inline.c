// #pragma inline and inline_asm, and the assembly text that asm blocks and
// inline_asm bodies copy to the .asl file.
#include "shc_cmn_options.h"
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_pragma.h"
#include "shcprep_pragma_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"

// Write a body's .asl header once a line needs it. The length goes in as zero,
// and g_asmb_size_pos, its place in the file, also says the header is there.
// The numbers are flushed first so that ftell counts them.
#define START_BODY(entry)                                                      \
    do {                                                                       \
        if (g_asmb_size_pos == 0) {                                            \
            buf_write(g_asm_stream, &(entry)->file_no, 2);                     \
            buf_write(g_asm_stream, &(entry)->line_no, 2);                     \
            buf_write(g_asm_stream, &(entry)->list_no, 2);                     \
            buf_flush(g_asm_stream);                                           \
            g_asmb_size_pos = (int)stock_ftell(g_asm_stream->fp);              \
            buf_write(g_asm_stream, &g_asmb_body_len, 4);                      \
        }                                                                      \
    } while (0)

#define PATCH_LENGTH()                                                         \
    do {                                                                       \
        buf_flush(g_asm_stream);                                               \
        stock_fseek(g_asm_stream->fp, g_asmb_size_pos, SHCPREP_SEEK_SET);      \
        buf_write(g_asm_stream, &g_asmb_body_len, 4);                          \
        buf_flush(g_asm_stream);                                               \
        stock_fseek(g_asm_stream->fp, 0, SHCPREP_SEEK_END);                    \
    } while (0)

// The source reader owns the location while the token loop is suspended.
#define BODY_SYNTAX_ERROR()                                                    \
    emit_diag_by_file_id(g_cur_file_ctx->file_node->tag,                       \
                         g_cur_file_ctx->line_no, SHCPREP_MSG_SYNTAX, 0)

#define LIST_BODY_LINE(mark)                                                   \
    do {                                                                       \
        if (g_cmn_info->list_flags & SHC_LIST_EXPANSION) {                     \
            emit_source_listing_line(                                          \
                g_cur_line_buf, (int)strlen(g_cur_line_buf),                   \
                g_cur_file_ctx->line_no, (mark), g_cur_file_ctx->list_no);     \
        } else if (g_cmn_info->cpp_info->preprocessor == 1) {                  \
            emit_pp_raw_line(g_cur_line_buf, (int)strlen(g_cur_line_buf), 0,   \
                             SHCPREP_PP_TEXT);                                 \
        }                                                                      \
    } while (0)

void SHC_CDECL capture_pragma_block_body(void)
{
    shcprep_token directive;
    shcprep_token keyword;
    shcprep_token after;
    SHCPREP_LINE_BUFFER(prefix);
    int closed;
    char newline;
    char *scan;
    char *start;
    int length;
    shcprep_asm_block *last;

    SHCPREP_ACQUIRE_LINE(prefix);
#if SHC_VC4 && SHC_RELEASE >= 5031
    // VC4.1 builds R32's original, which R03 shares, only with this store
    // through a pointer, and VC4.0 builds R01's only with it. They then
    // store newline before they load ESI and EBX. VC4.1 builds R26's
    // original only with the plain store, which it makes after those loads.
    // VC4.1 in R28 and VC6 build either.
    {
        char *end = &newline;

        *end = '\n';
    }
#else
    newline = '\n';
#endif
    closed = 0;
#if SHC_VC6
    // VC6 builds R04 to R13 only with a do loop, which branches back on a
    // clear flag. A while loop reverses the branch at the bottom.
    do {
#else
    while (closed == 0) {
#endif
        scan = g_line_ptr;
        start = scan;
        if (g_line_read_status == 1) {
            READ_NONBLANK(scan, directive, SHCPREP_NO_MACROS,
                          SHCPREP_SCAN_SPELLING);
            if (directive.keyc == SHCPREP_DIR_PRAGMA) {
                READ_NONBLANK(scan, keyword, SHCPREP_NO_MACROS,
                              SHCPREP_SCAN_SPELLING);
                if (keyword.keyc == SHCPREP_PRAGMA_KW_ENDASM) {
                    // start points one byte past '#'. The scanner can
                    // change the input buffer while it reads the token
                    // after endasm.
                    if (start != g_input_line_buf + 1) {
                        length = (int)(start - g_input_line_buf) - 1;
                        stock_strncpy(prefix, g_input_line_buf, length);
                    }
                    READ_NONBLANK(scan, after, SHCPREP_FIND_MACROS,
                                  SHCPREP_SCAN_SPELLING);
                    if (after.sidc == SHCPREP_NEWLINE) {
                        closed = 1;
                        if (g_asmb_active == 1 &&
                            start != g_input_line_buf + 1) {
                            START_BODY(g_asmb_tail);
                            buf_write(g_asm_stream, prefix, length);
                            buf_write(g_asm_stream, &newline, 1);
                            g_asmb_body_len += length + 1;
                        }
                        g_asmb_active = 0;
                        if (g_asmb_tail &&
                            g_cmn_info->cpp_info->preprocessor == 0) {
                            emit_pragma_asm_block(g_asmb_tail->body_offset,
                                                  g_asmb_tail->declared_size);
                        }
                    } else {
                        BODY_SYNTAX_ERROR();
                    }
                } else if (keyword.keyc == SHCPREP_PRAGMA_KW_ASM) {
                    BODY_SYNTAX_ERROR();
                }
            }
        }

        if (g_line_read_status != -1) {
            LIST_BODY_LINE(g_cond_skip_state == 1 ? SHCPREP_LIST_SKIPPED
                                                  : SHCPREP_LIST_KEEP_MARK);
            if (g_asmb_active == 1) {
                START_BODY(g_asmb_tail);
                buf_write(g_asm_stream, g_input_line_buf,
                          (int)strlen(g_input_line_buf));
                g_asmb_body_len += (int)strlen(g_input_line_buf);
            }
            if (closed == 1) {
                if (g_asmb_size_pos) {
                    PATCH_LENGTH();
                } else if (g_asmb_head) {
                    // The token for this empty block has already gone
                    // out, even though there is no header at its offset.
                    --g_asmb_count;
                    if (g_asmb_head != g_asmb_tail) {
                        last = g_asmb_head;
                        while (last && last->next != g_asmb_tail) {
                            last = last->next;
                        }
                        g_asmb_tail = last;
                        stock_free(last->next);
                        last->next = 0;
                    } else {
                        stock_free(g_asmb_tail);
                        g_asmb_tail = 0;
                        g_asmb_head = 0;
                    }
                }
            }
        }

        g_line_read_status = refill_input_line();
        if (g_line_read_status == -1) {
            if (closed == 0) {
                BODY_SYNTAX_ERROR();
                if (g_asmb_size_pos) {
                    PATCH_LENGTH();
                }
                last = g_asmb_head;
                while (last) {
                    g_asmb_head = last->next;
                    stock_free(last);
                    last = g_asmb_head;
                }
                g_asmb_tail = 0;
                g_asmb_head = 0;
                g_asmb_size_pos = 0;
                g_asmb_body_len = 0;
                g_asmb_active = 0;
                g_asmb_count = 0;
            }
            break;
        }
#if SHC_VC6
    } while (closed == 0);
#else
    }
#endif
    SHCPREP_RELEASE_LINE(prefix);
}

shcprep_pragma_name *SHC_CDECL find_pragma_inline(const char *name, int len)
{
    shcprep_pragma_name *node;

    node = 0;
    if (name && len >= 0) {
        node = g_pragma_inline_list;
        while (node) {
            if (len == node->name_len &&
#if SHC_RELEASE >= 5031
                node->parts.count == 1 &&
#endif
                stock_strncmp(name, node->name, len) == 0) {
                break;
            }
            node = node->next;
        }
    }
    return node;
}

#define LIST_PARSER parse_pragma_inline_list(void)
#define LIST_ENTRY shcprep_pragma_name
#define LIST_HEAD g_pragma_inline_list
#define LIST_ID inline_id
#define LIST_ERROR SHCPREP_MSG_INLINE_SYNTAX
#define FUNCTION_LIST
#define INLINE_LIST
#define WRITE_LIST(head) emit_pragma_inline_list(head)
#include "pragma_names.inc"

shcprep_inline_asm *SHC_CDECL find_pragma_inlasm(const char *name, int len)
{
    shcprep_inline_asm *entry;

    entry = 0;
    if (name && len >= 0) {
        for (entry = g_inlasm_list; entry; entry = entry->next) {
            if (len == entry->name_len &&
                stock_strncmp(name, entry->name, len) == 0) {
                break;
            }
        }
    }
    return entry;
}

void SHC_CDECL record_inlasm_entry(void)
{
    shc_cmn_inline *entry;
    shc_cmn_inline *last;

    entry = stock_malloc(sizeof(*entry));
    CHECK_SPACE(entry);
    entry->next = 0;
    entry->body_offset = g_cur_inlasm->body_offset;
    entry->sym_id = g_cur_inlasm->sym_id;
    entry->automatic = 0;
#if !defined(_MSC_VER)
    entry->asm_size = 0;
#endif
    APPEND_ENTRY(g_cmn_info->inlasm_list, last, entry);
}

#define SIZE_LEN 4

short SHC_CDECL parse_inlasm_size_arg(int *out_size)
{
    shcprep_token value;
    shcprep_token token;
    SHCPREP_LINE_BUFFER(text);
    char *out;
    char *scan;
    short error;

    SHCPREP_ACQUIRE_LINE(text);
    error = 0;
    out = text;
    READ_VALUE(token);
    if (IS_NAME(token) && token.len == SIZE_LEN) {
        if (stock_strncmp(token.text, g_str_size, SIZE_LEN) == 0) {
            READ_VALUE(token);
            if (token.assc == SHCPREP_ASSIGN) {
                READ_SPELLING(token);
                while (token.sidc != SHCPREP_NEWLINE &&
                       token.sidc != SHCPREP_EOF &&
                       token.delc != SHCPREP_RPAREN) {
                    COPY_OPTION_TOKEN(out, token);
                }
                if (token.delc != SHCPREP_RPAREN) {
                    error = 1;
                } else {
                    *out = '\n';
                    scan = text;
                    READ_OPTION(scan, value);
                    // Size takes the numeric prefix even on invalf.
                    if (value.conc == SHCPREP_CONST_INT) {
                        if (value.int_val > 0) {
                            if (value.int_val < SHCPREP_ASM_SIZE_LIMIT) {
                                *out_size = value.int_val;
                            } else {
                                *out_size = 0;
                            }
                            READ_OPTION(scan, value);
                            if (value.sidc != SHCPREP_NEWLINE) {
                                error = 1;
                            }
                        } else {
                            error = 1;
                        }
                    } else {
                        error = 1;
                    }
                }
            } else {
                error = 1;
                DISCARD_STRING(token);
            }
        }
        if (error == 0 && token.delc != SHCPREP_RPAREN) {
            error = 1;
        }
    } else {
        error = 1;
        DISCARD_STRING(token);
    }
    SHCPREP_RELEASE_LINE(text);
    return error;
}

void SHC_CDECL parse_pragma_inlasm_list(void)
{
    shcprep_token delimiter;
    shcprep_token name;
    shcprep_inline_asm *previous;
    shcprep_inline_asm *entry;
    shcprep_inline_asm *last;
    char *spelling;
    short error;

    FIND_LAST(previous, g_inlasm_list);
    error = 0;
    READ_VALUE(delimiter);
    if (delimiter.delc == SHCPREP_LPAREN) {
        READ_VALUE(name);
        while (IS_NAME(name)) {
            if (error) {
                break;
            }
            if (find_pragma_interrupt(name.text, name.len) ||
                find_pragma_attr(name.text, name.len) ||
                find_pragma_inline(name.text, name.len) ||
                find_pragma_inlasm(name.text, name.len)) {
                REPORT(SHCPREP_MSG_INLINE_ASM_CONFLICT);
                error = 1;
                continue;
            }

#if SHC_VC4
            // The loop breaks at its top once error is set. A conflict sets it
            // and continues, so error is clear here. VC4.1 builds R26 to R03
            // only with this test. Without it, VC4.1 drops a TEST DI,DI and a
            // JNE.
            if (error) {
                continue;
            }
#endif
            entry = stock_malloc(sizeof(*entry));
            CHECK_SPACE(entry);
            zero_dwords(entry, sizeof(*entry) / 4);
            entry->name = stock_malloc(name.len + 1);
            CHECK_SPACE(entry->name);
            entry->name_len = (short)name.len;
            stock_strncpy(entry->name, name.text, entry->name_len);
            entry->name[entry->name_len] = '\0';
            entry->in_first_line = 0;
            entry->file_no = 0;
            entry->line_no = 0;
            entry->list_no = 0;
            entry->body_offset = 0;
            spelling = alloc_aligned_copy(name.len, name.text);
            entry->sym_id = intern_pragma_sym_id(name.hash, spelling, name.len);

            READ_VALUE(delimiter);
            if (delimiter.delc == SHCPREP_LPAREN) {
                error = parse_inlasm_size_arg(&entry->declared_size);
                if (error == 0) {
                    READ_VALUE(delimiter);
                } else {
                    REPORT(SHCPREP_MSG_INLINE_SYNTAX);
                    stock_free(entry->name);
                    stock_free(entry);
                    // This error ends the list, so entry is never read
                    // again. VC4.1 builds R26 to R03, and VC6 R04 to
                    // R13, only with this store, which clears the entry
                    // register.
                    entry = 0;
                    DISCARD_STRING(delimiter);
                }
            } else {
                entry->declared_size = 0;
            }
            if (error) {
                continue;
            }

            if (delimiter.delc != SHCPREP_RPAREN &&
                delimiter.delc != SHCPREP_COMMA) {
                REPORT(SHCPREP_MSG_INLINE_SYNTAX);
                stock_free(entry->name);
                stock_free(entry);
                error = 1;
                DISCARD_STRING(delimiter);
            } else {
                READ_VALUE(name);
                APPEND_ENTRY(g_inlasm_list, last, entry);
            }
        }
        if (error == 0 && name.sidc != SHCPREP_NEWLINE) {
            REPORT(SHCPREP_MSG_INLINE_SYNTAX);
            DISCARD_STRING(name);
        }
    } else {
        REPORT(SHCPREP_MSG_INLINE_SYNTAX);
        DISCARD_STRING(delimiter);
    }
    if (g_cmn_info->cpp_info->preprocessor == 0) {
        if (previous == 0) {
            emit_pragma_inlasm_list(g_inlasm_list);
        } else {
            emit_pragma_inlasm_list(previous->next);
        }
    }
}

void SHC_CDECL scan_inlasm_body_trigger(shcprep_inline_asm *node)
{
    unsigned char done;
    unsigned char delimiter;
    short depth;
    short id;

    depth = 1;
    g_cur_inlasm = node;
    done = 0;
    advance_token_stream();
    while (g_cur_tok->eof_flag == 0 && done == 0) {
        if (g_cmn_info->cpp_info->preprocessor == 0) {
            sync_line_marker();
        }
        if (g_cur_tok->varc == SHCPREP_WORD_IDENT) {
            id = intern_pragma_sym_id(g_cur_tok->hash, g_cur_tok->text,
                                      g_cur_tok->len);
            if (g_cmn_info->cpp_info->preprocessor == 0) {
                emit_id_ref_token(id, g_cur_tok->attr);
            }
        } else {
            if (g_cmn_info->cpp_info->preprocessor == 0) {
                emit_token_record(g_cur_tok);
            }
            delimiter = g_cur_tok->delc;
            if (delimiter == SHCPREP_SEMICOLON) {
                g_cur_inlasm = 0;
                done = 1;
            } else if (delimiter == SHCPREP_LPAREN) {
                ++depth;
            } else if (delimiter == SHCPREP_RPAREN) {
                --depth;
                if (depth < 0 || (depth == 0 && g_brace_depth)) {
                    done = 1;
                }
            } else if (depth > 0 && delimiter == SHCPREP_LBRACE) {
                ++g_brace_depth;
            } else if (depth > 0 && delimiter == SHCPREP_RBRACE) {
                if (--g_brace_depth < 0) {
                    done = 1;
                }
            } else if (depth == 0 && delimiter == SHCPREP_RBRACE) {
                --g_brace_depth;
                done = 1;
            } else if (depth == 0 && g_brace_depth == 0 &&
                       delimiter == SHCPREP_LBRACE) {
                ++g_brace_depth;
                if (g_cur_inlasm->body_done == 0) {
                    g_inlasm_capturing = 1;
                    g_asmb_size_pos = 0;
                    g_asmb_body_len = 0;
                    buf_flush(g_asm_stream);
                    g_cur_inlasm->body_offset =
                        (int)stock_ftell(g_asm_stream->fp);

                    // The caller has just recorded the name's location.
                    // The .asl header always gets zeroes instead.
                    g_cur_inlasm->file_no = 0;
                    g_cur_inlasm->line_no = 0;
                    capture_inlasm_body();
                    if (g_cur_inlasm->body_done == 1) {
                        record_inlasm_entry();
                    }
                    g_cur_inlasm = 0;
                    done = 1;
                } else {
                    emit_diag_by_file_id(node->file_no, node->line_no,
                                         SHCPREP_MSG_DUPLICATE_BODY,
                                         node->name);
                    done = 1;
                }
            }
        }
        if (done == 0) {
            advance_token_stream();
        }
    }
}

void SHC_CDECL write_asm_source_line(void)
{
    START_BODY(g_asmb_tail);
    buf_write(g_asm_stream, g_input_line_buf, (int)strlen(g_input_line_buf));
    g_asmb_body_len += (int)strlen(g_input_line_buf);
}

void SHC_CDECL write_inlasm_source_line(void)
{
    char space;
    int column;

    space = ' ';
    START_BODY(g_cur_inlasm);
    for (column = 0; column < g_inlasm_col_offset; ++column) {
        buf_write(g_asm_stream, &space, 1);
    }
    buf_write(g_asm_stream, g_input_line_buf + g_inlasm_col_offset,
              (int)strlen(g_input_line_buf + g_inlasm_col_offset));
    g_inlasm_col_offset = 0;
    g_asmb_body_len += (int)strlen(g_input_line_buf);
    // g_cur_inlasm is set while a body is copied. The originals test it all the
    // same. Without the test, VC4.1 is 8 bytes short, and VC6 is 2 bytes
    // short.
    if (g_cur_inlasm != 0) {
        g_cur_inlasm->in_first_line = 0;
    }
}

void SHC_CDECL capture_inlasm_body(void)
{
    int closed;
    char space;
    char newline;
    int status;
    int length;
    // VC4.1 builds R26 to R03 only with i declared last. With i first, VC4.1
    // exchanges the operands of both comparisons with g_inlasm_col_offset
    // and uses JG for JL.
    int i;

    newline = '\n';
    space = ' ';
    status = 0;
    closed = 0;
    g_inlasm_end_ptr = 0;
    g_inlasm_col_offset = (int)(g_line_ptr - g_input_line_buf);
    g_cur_inlasm->in_first_line = 1;
    if (*g_line_ptr == '\n' || *g_line_ptr == '}' ||
        (g_line_ptr[0] == '%' && g_line_ptr[1] == '>')) {
        if (*g_line_ptr == '}' || *g_line_ptr == '%') {
            g_inlasm_end_ptr = g_line_ptr;
        } else {
            g_inlasm_col_offset = 0;
        }
    } else {
        status = refill_input_line();
        g_cur_inlasm->in_first_line = 0;
    }

    while (closed == 0) {
        if (g_inlasm_end_ptr) {
            closed = 1;
            if (g_inlasm_capturing == 1) {
                START_BODY(g_cur_inlasm);
                length = (int)(g_inlasm_end_ptr - g_input_line_buf);
                if (length && g_cur_inlasm->in_first_line == 0) {
                    for (i = 0; i < g_inlasm_col_offset; ++i) {
                        buf_write(g_asm_stream, &space, 1);
                    }
                    buf_write(g_asm_stream,
                              g_input_line_buf + g_inlasm_col_offset,
                              length - g_inlasm_col_offset);
                    buf_write(g_asm_stream, &newline, 1);
                    g_asmb_body_len += length + 1;
                }
            }
            g_inlasm_capturing = 0;
            g_cur_inlasm->body_done = 1;
            // The line above has written through g_cur_inlasm. VC4.1 and VC6
            // build the originals only with it tested here. Without the test,
            // VC4.1 is 7 bytes short, and VC6 is 5 bytes short.
            if (g_cur_inlasm && g_cmn_info->cpp_info->preprocessor == 0) {
                emit_inlasm_body_offset(g_cur_inlasm->sym_id,
                                        g_cur_inlasm->body_offset);
            }
        }

        if (status != -1) {
            if (g_inlasm_capturing == 1) {
                LIST_BODY_LINE(SHCPREP_LIST_KEEP_MARK);
                START_BODY(g_cur_inlasm);
                if (g_cur_inlasm->in_first_line == 0) {
                    for (i = 0; i < g_inlasm_col_offset; ++i) {
                        buf_write(g_asm_stream, &space, 1);
                    }
                    buf_write(
                        g_asm_stream, g_input_line_buf + g_inlasm_col_offset,
                        (int)strlen(g_input_line_buf + g_inlasm_col_offset));
                    g_asmb_body_len += (int)strlen(g_input_line_buf);
                }
            }
            if (closed == 1 && g_asmb_size_pos) {
                PATCH_LENGTH();
            }
        }
        g_cur_inlasm->in_first_line = 0;
        g_inlasm_col_offset = 0;
        if (closed == 0) {
            status = refill_input_line();
            if (status == -1) {
                BODY_SYNTAX_ERROR();
                if (g_asmb_size_pos) {
                    PATCH_LENGTH();
                }
                g_asmb_size_pos = 0;
                g_asmb_body_len = 0;
                g_inlasm_capturing = 0;
                break;
            }
        }
    }
}
