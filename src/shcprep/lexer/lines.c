// Physical lines become logical ones, with a record of where each piece was.
#include "shc_cmn_options.h"
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_io.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_pragma.h"
#include "shcprep_pragma_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

#include <string.h>

void SHC_CDECL free_line_nodes(shcprep_line_node *node)
{
    if (node->next != 0) {
        free_line_nodes(node->next);
    } else {
        g_cur_file_ctx->line_no = node->line_no;
        g_cur_file_ctx->list_no = node->list_no;
    }
    stock_free(node);
}

void SHC_CDECL free_trigraph_nodes(shcprep_trigraph_node *node)
{
    if (node->next != 0) {
        free_trigraph_nodes(node->next);
    }
    stock_free(node);
}

void SHC_CDECL replace_trigraphs_in_line(char *p, char **end, int *room)
{
    shcprep_trigraph_node *tail SHCPREP_NATIVE_INIT(0);
    shcprep_trigraph_node *cur;
    char *last;
    // VC4.1 builds R26's original, which R32 shares, only with src
    // declared in the replacement block and nul after dst. It builds R01's
    // only with nul in that block and src before node. Either way it
    // compares src in EAX with nul in EBX. R03's build, which R28 shares,
    // declares both after found, as VC6 does. In that order, VC4.1
    // exchanges the two registers in R26 and R01. No number of names
    // undoes that in R26.
#if SHC_VC4 && SHC_RELEASE == 5101
    char *src;
#endif
    shcprep_trigraph_node *node;
    char *dst;
#if SHC_VC4 && SHC_RELEASE < 5101
    char *nul;
#endif
    int i;
    int found;
#if !SHC_VC4 || SHC_RELEASE >= 5103
    char *nul;
    char *src;
#endif

    if (g_cmn_info->cpp_info->browser || g_cmn_info->debug_enabled) {
        cur = g_trigraph_list;
        while (cur != 0) {
            tail = cur;
            cur = cur->next;
        }
    }
    if (g_cur_line_len >= 3) {
        last = &g_input_line_buf[g_cur_line_len - 3];
        for (; last >= p; ++p) {
            if (p[0] != '?' || p[1] != '?') {
                continue;
            }
            found = 0;
            i = 0;
            while (g_trigraph_table[i].trig != ' ' && !found) {
                if (p[2] == g_trigraph_table[i].trig) {
                    found = 1;
                }
                ++i;
            }
            if (found == 1) {
#if SHC_VC4 && SHC_RELEASE < 5101
                char *src;
#elif SHC_VC4 && SHC_RELEASE == 5101
                char *nul;
#endif
                *p = g_trigraph_table[i - 1].repl;
                dst = p + 1;
                nul = last + 3;
                for (src = p + 3; nul >= src; ++src) {
                    *dst++ = *src;
                }
                if (g_cmn_info->cpp_info->browser ||
                    g_cmn_info->debug_enabled) {
                    // After the shift, last points to the last byte. A
                    // backslash just before the newline will disappear.
                    if (!(*last == '\n' && *p == '\\' && last == p + 1)) {
                        node = stock_malloc(sizeof(*node));
                        if (node == 0) {
                            fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
                        } else {
                            node->next = 0;
                            node->col = (short)(p - g_input_line_buf + 1);
                            if (g_trigraph_list == 0) {
                                g_trigraph_list = node;
                                node->prev = 0;
                            } else {
                                tail->next = node;
                                node->prev = tail;
                            }
                            tail = node;
                        }
                    }
                }
#if defined(_MSC_VER)
                last -= 2;
#else
                // If fewer than three bytes remain, the next p is
                // past every start. Keep last inside the array.
                last = g_cur_line_len >= 5 ? last - 2 : g_input_line_buf;
#endif
                g_cur_line_len -= 2;
                *end -= 2;
                *room += 2;
            }
        }
    }
}

unsigned char SHC_CDECL check_sjis_line_splice(void)
{
    unsigned char scanning;
    const char *p;

    scanning = 1;
    p = g_input_line_buf;
    if (g_cmn_info->input_encoding != SHC_ENCODING_EUC) {
        do {
            if (((unsigned char)*p & 0x80) != 0 &&
                ((unsigned char)*p < SHCPREP_SJIS_SINGLE_MIN ||
                 (unsigned char)*p > SHCPREP_SJIS_SINGLE_MAX)) {
                p += 2;
            } else if (*p == '\n' || (*p == '\\' && p[1] == '\n')) {
                scanning = 0;
            } else {
                ++p;
            }
        } while (scanning == 1);
        if (*p == '\\') {
            return 1;
        }
        return 0;
    }
    return 1;
}

#if SHC_RELEASE >= 5031
// From R31 on the line reader defines this counter, a 4-byte common
// symbol. The VC6 link takes it from here. The other counters come from
// shcprep_data.c.
int g_splice_count;
#endif

int SHC_CDECL read_logical_line(void)
{
    char *end;
    int room;
    int splice;
    int continued;
    char *start;
    shcprep_line_node *last SHCPREP_NATIVE_INIT(&g_line_node_head);
    shcprep_line_node *line;
    int n;
    int status;
    unsigned int name_len;

    g_cur_line_len = 0;
    splice = 0;
    start = g_input_line_buf;
    end = g_input_line_buf;
    room = SHCPREP_LINE_ROOM;
    if (g_line_node_head.next != 0) {
        free_line_nodes(g_line_node_head.next);
    }
    if (g_cur_file_ctx->line_no != SHCPREP_LINE_NO_MAX) {
        ++g_cur_file_ctx->line_no;
        ++g_cur_file_ctx->list_no;
    }
    g_line_map_cur = 0;
    continued = 0;
    if (g_cmn_info->cpp_info->browser || g_cmn_info->debug_enabled) {
        if (g_trigraph_list != 0) {
            free_trigraph_nodes(g_trigraph_list);
            g_trigraph_list = 0;
        }
    }

#if SHC_RELEASE >= 5031
    // The newlines that splices took out of the last logical line
    // follow it in the preprocessed text.
    if (g_splice_count && g_cmn_info->cpp_info->preprocessor == 1) {
        while (g_splice_count-- != 0) {
            emit_pp_raw_line(g_str_splice_newline, 1, 0, SHCPREP_PP_TEXT);
        }
    }
    g_splice_count = 0;
#endif

    do {
        if (splice) {
#if SHC_RELEASE >= 5031
            ++g_splice_count;
#endif
            end -= 2;
            room += 2;
            start = end;
            continued = 1;
        }
        splice = 1;
        if (g_line_map_cur == 0) {
            g_line_map_cur = &g_line_node_head;
            g_line_node_head.next = 0;
            g_line_node_head.line_ptr = end;
            g_line_node_head.line_no = (unsigned short)g_cur_file_ctx->line_no;
            g_line_node_head.list_no = g_cur_file_ctx->list_no;
        } else {
            line = g_line_node_head.next;
            last = &g_line_node_head;
            while (line != 0) {
                last = line;
                line = line->next;
            }
            last->next = stock_malloc(sizeof(*last));
            if (last->next == 0) {
                fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
            } else {
                last->next->next = 0;
                last->next->line_ptr = end;
                last->next->line_no = (unsigned short)(last->line_no + 1);
                if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
                    last->next->list_no = last->list_no;
                } else {
                    last->next->list_no = last->list_no + 1;
                }
            }
        }

        do {
            n = read_text_line(end, room, g_cur_file_ctx->fp);
            if (n == 0) {
                pop_and_close_file();
                if (g_include_depth == 0) {
                    if (continued == 1) {
                        for (line = g_line_node_head.next; line != 0;
                             line = line->next) {
                            last = line;
                        }
                        emit_diag_by_file_name(g_cur_file_ctx->file_node->name,
                                               last->line_no,
                                               SHCPREP_MSG_SPLICE_AT_EOF, 0);
                    }
                    g_eof_flag = 1;
                    g_input_line_buf[0] = '\n';
                    break;
                }

                // A return to the main file can queue a further synthetic
                // include. All such includes occupy line zero.
                if (g_preinc_cur != 0 &&
                    (name_len = (unsigned int)strlen(g_cmn_info->src_file)) ==
                        strlen(g_cur_file_ctx->file_node->name) &&
                    stock_strncmp(g_cmn_info->src_file,
                                  g_cur_file_ctx->file_node->name,
                                  name_len) == 0) {
                    n = format_preinclude_line();
                    if (n == 0) {
                        if (g_cur_file_ctx->line_no != SHCPREP_LINE_NO_MAX) {
                            ++g_cur_file_ctx->line_no;
                        } else {
                            --g_cur_file_ctx->list_no;
                        }
                    }
                } else if (g_cur_file_ctx->line_no != SHCPREP_LINE_NO_MAX) {
                    ++g_cur_file_ctx->line_no;
                }

                g_line_map_cur = &g_line_node_head;
                g_line_node_head.next = 0;
                g_line_node_head.line_ptr = g_input_line_buf;
                g_line_node_head.line_no =
                    (unsigned short)g_cur_file_ctx->line_no;
                g_line_node_head.list_no = g_cur_file_ctx->list_no;
                if (g_cmn_info->cpp_info->preprocessor == 1 &&
                    !(g_preinc_cur != 0 &&
                      g_cur_file_ctx->file_node->tag == 1 &&
                      g_cur_file_ctx->line_no == 0)) {
                    emit_pp_line_marker();
                }
            } else if (n == SHCPREP_READ_ERROR) {
                emit_diag_by_file_name(g_cur_file_ctx->file_node->name,
                                       g_cur_file_ctx->line_no,
                                       SHCPREP_MSG_SOURCE_READ_FAILED,
                                       g_cur_file_ctx->file_node->name);
                finish_and_exit(SHC_STAGE_STATUS_FATAL);
            } else if (n == SHCPREP_LINE_TOO_LONG) {
                REPORT_LINE(SHCPREP_MSG_LINE_TOO_LONG, 0);
                finish_and_exit(SHC_STAGE_STATUS_FATAL);
            } else {
                ++g_total_lines_read;
                // The original still calls get_src_line_num even though
                // its unsigned result can never be negative.
#if defined(_MSC_VER)
                if (g_cur_file_ctx->line_no > SHCPREP_LINE_NO_MAX ||
                    get_src_line_num(end) < 0) {
#else
                if (g_cur_file_ctx->line_no > SHCPREP_LINE_NO_MAX) {
#endif
                    REPORT_LINE(SHCPREP_MSG_LINE_NUMBER_OVERFLOW, 0);
                    finish_and_exit(SHC_STAGE_STATUS_FATAL);
                }
                if ((g_cmn_info->list_flags & SHC_LIST_SOURCE) != 0) {
                    emit_source_listing_line(end, n, get_src_line_num(end),
                                             SHCPREP_LIST_KEEP_MARK,
                                             get_list_line_num(end));
                }
            }
        } while (n == 0);
        if (g_eof_flag == 1) {
            break;
        }
        room -= n;
        end += n;
        g_cur_line_len = (short)(SHCPREP_LINE_ROOM - room);
        replace_trigraphs_in_line(start, &end, &room);
    } while (n >= 2 && end[-2] == '\\' && check_sjis_line_splice() == 1);

    if (g_eof_flag == 1) {
        status = -1;
        if (g_cur_file_ctx->line_no != SHCPREP_LINE_NO_MAX) {
            --g_cur_file_ctx->line_no;
            --g_cur_file_ctx->list_no;
        }
        g_cmn_info->source_lines = g_cur_file_ctx->line_no;
        g_line_node_head.line_no = (unsigned short)g_cur_file_ctx->line_no;
        g_line_node_head.list_no = g_cur_file_ctx->list_no;
    } else {
        status = 0;
    }

    g_lex_ptr = g_input_line_buf;
    g_line_ptr = g_input_line_buf;
    g_cur_line_buf = g_input_line_buf;
    if (g_str_concat_open != 1 && g_eof_flag != 1 &&
        g_in_macro_expansion != 1 && g_cmn_info->cpp_info->preprocessor == 0 &&
        !(g_preinc_cur != 0 && g_cur_file_ctx->file_node->tag == 1 &&
          g_cur_file_ctx->line_no == 0)) {
        g_line_tracker->cur_line = (unsigned short)g_cur_file_ctx->line_no;
        g_line_tracker->cur_file = g_cur_file_ctx->file_node->tag;
        emit_line_rec_token(g_cur_file_ctx->line_no,
                            g_cur_file_ctx->file_node->tag);
    }
    return status;
}

// Ten bytes before the name, a closing quote and a newline after it.
#define INCLUDE_OVERHEAD 12

int SHC_CDECL format_preinclude_line(void)
{
    int len;

    len = 0;
    if (g_preinc_first_flag == 0 && g_preinc_cur != 0) {
        g_preinc_cur = g_preinc_cur->next;
    }
    g_preinc_first_flag = 0;
    if (g_preinc_cur != 0) {
        strcpy(g_input_line_buf, "#include \"");
        strcat(g_input_line_buf, g_preinc_cur->str);
        // This first NUL falls where strcat puts the newline.
        g_input_line_buf[g_preinc_cur->len + INCLUDE_OVERHEAD - 1] = '\0';
        strcat(g_input_line_buf, "\"\n");
        len = g_preinc_cur->len;
        len += INCLUDE_OVERHEAD;
        g_input_line_buf[len] = '\0';
    }
    return len;
}

// Assembly and comments accept multibyte text under the same rules.
#define CHECK_COMMENT_CHAR()                                                   \
    do {                                                                       \
        if (classify_cur_char() == SHCPREP_CLASS_OTHER) {                      \
            saved = (signed char)g_lex_mode;                                   \
            g_lex_mode = SHCPREP_LEX_COMMENT;                                  \
            handle_mb_or_invalid_char();                                       \
            g_lex_mode = (unsigned char)saved;                                 \
        }                                                                      \
    } while (0)

#define PP_OUTSIDE_ASM()                                                       \
    (g_cmn_info->cpp_info->preprocessor == 1 && g_asmb_active == 0 &&          \
     g_inlasm_capturing == 0)

#define LIST_COMMENT(pos)                                                      \
    emit_source_listing_line(g_cur_line_buf,                                   \
                             (int)(g_lex_ptr - g_cur_line_buf) + 1,            \
                             get_src_line_num(pos),                            \
                             g_cond_skip_state == 1 ? SHCPREP_LIST_SKIPPED     \
                                                    : SHCPREP_LIST_KEEP_MARK,  \
                             get_list_line_num(pos))

int SHC_CDECL refill_input_line(void)
{
    int status;
    short saved;
    unsigned int name_len;
    short saw_comment;
    short done;

    name_len = (unsigned int)strlen(g_cmn_info->src_file);
    if (name_len == strlen(g_cur_file_ctx->file_node->name) &&
        g_cur_file_ctx->file_node->tag == 1) {
        if (stock_strncmp(g_cmn_info->src_file, g_cur_file_ctx->file_node->name,
                          name_len) == 0 &&
            format_preinclude_line() != 0) {
            g_lex_ptr = g_input_line_buf + 1;
            g_line_ptr = g_input_line_buf + 1;
            g_cur_line_buf = g_input_line_buf;
            return 1;
        }
        if (g_cmn_info->cpp_info->preprocessor == 1 &&
            g_cur_file_ctx->line_no == 0 && g_preinc_cur == 0 &&
            g_cmn_info->preincludes != 0) {
            emit_pp_line_marker();
        }
    }

#if !defined(_MSC_VER)
    // The original can read an unset status on the first inline
    // assembly line in comment mode.
    status = 0;
#endif
    if (g_eof_flag != 1) {
        if (g_inlasm_capturing == 1 && g_cur_inlasm != 0) {
            if (g_cur_inlasm->in_first_line == 0) {
                status = read_logical_line();
            }
        } else {
            status = read_logical_line();
        }
    }
    if (g_eof_flag == 1) {
        status = -1;
    }
    if (g_lex_mode != SHCPREP_LEX_COMMENT && g_eof_flag != 1) {
        do {
            while (*g_lex_ptr == ' ' || *g_lex_ptr == '\t' ||
                   *g_lex_ptr == '\v' || *g_lex_ptr == '\f') {
                ++g_lex_ptr;
            }
            saw_comment = 0;

            if (g_inlasm_capturing == 1) {
                while (*g_lex_ptr != '\n') {
                    CHECK_COMMENT_CHAR();
                    if (*g_lex_ptr == '/' &&
                        (g_lex_ptr[1] == '*' || g_lex_ptr[1] == '/')) {
                        break;
                    }
                    if (*g_lex_ptr == '}' ||
                        (*g_lex_ptr == '%' && g_lex_ptr[1] == '>')) {
                        g_inlasm_end_ptr = g_lex_ptr;
                        break;
                    }
                    if (*g_lex_ptr == '*' && g_lex_ptr[1] == '/') {
                        REPORT_LINE(SHCPREP_MSG_STRAY_COMMENT_END, "*/");
                        ++g_lex_ptr;
                    }
                    ++g_lex_ptr;
                }
            }

            if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
                if (g_cmn_info->cpp_info->preprocessor == 1 &&
                    g_in_macro_expansion == 0 && g_asmb_active == 0 &&
                    g_inlasm_capturing == 0) {
                    emit_pp_raw_line(g_cur_line_buf,
                                     (int)(g_lex_ptr - g_cur_line_buf), 0,
                                     SHCPREP_PP_TEXT);
                    emit_pp_raw_line(" ", 1, 0, SHCPREP_PP_TEXT);
                }
                if (g_cmn_info->nested_comments) {
                    g_comment_depth = 1;
                }
                saw_comment = 1;
                g_lex_ptr += 2;
                done = 0;
                while (done == 0) {
                    CHECK_COMMENT_CHAR();
                    if (*g_lex_ptr == '*' && g_lex_ptr[1] == '/') {
                        g_lex_ptr += 2;
                        if (g_cmn_info->nested_comments) {
                            // The first close clears the overflow marker
                            // and closes one level of nesting.
                            if (g_comment_depth == SHCPREP_COMMENT_OVERFLOW) {
                                --g_comment_depth;
                            }
                            --g_comment_depth;
                            if (g_comment_depth == 0) {
                                done = 1;
                                if (PP_OUTSIDE_ASM()) {
                                    g_cur_line_buf = g_lex_ptr;
                                }
                            }
                        } else {
                            done = 1;
                            if (PP_OUTSIDE_ASM()) {
                                g_cur_line_buf = g_lex_ptr;
                            }
                        }
                    } else if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
                        ++g_lex_ptr;
                        if (g_cmn_info->nested_comments) {
                            if (g_comment_depth <=
                                SHCPREP_COMMENT_OVERFLOW - 1) {
                                ++g_comment_depth;
                                if (g_comment_depth ==
                                    SHCPREP_COMMENT_OVERFLOW) {
                                    REPORT_LINE(SHCPREP_MSG_COMMENT_DEPTH, 0);
                                }
                            }
                            ++g_lex_ptr;
                        } else {
                            REPORT_LINE(SHCPREP_MSG_COMMENT_DELIMITER, "/*");
                        }
                    } else if (*g_lex_ptr == '\n') {
                        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) &&
                            g_in_macro_expansion == 0) {
                            LIST_COMMENT(g_lex_ptr);
#if SHC_RELEASE < 5031
                        } else if (g_cmn_info->cpp_info->preprocessor == 1) {
#else
                        }
                        if (g_cmn_info->cpp_info->preprocessor == 1) {
#endif
                            if (g_asmb_active == 0 && g_inlasm_capturing == 0) {
                                emit_pp_raw_line("\n", 1, 0,
                                                 SHCPREP_PP_BLANK_LINE);
                            } else {
                                emit_pp_raw_line(
                                    g_cur_line_buf,
                                    (int)(g_lex_ptr - g_cur_line_buf) + 1, 0,
                                    SHCPREP_PP_TEXT);
                            }
                        }
                        if (g_asmb_active == 1) {
                            write_asm_source_line();
                        }
                        if (g_inlasm_capturing == 1) {
                            write_inlasm_source_line();
                        }
                        if (read_logical_line() == -1) {
                            REPORT_LINE(SHCPREP_MSG_UNCLOSED_COMMENT, 0);
                            break;
                        }
                    } else {
                        g_lex_ptr += get_mb_char_bytes(*g_lex_ptr);
                    }
                }
                // EOF sets the flag to 1. This test therefore misses it,
                // and the next pass sees the synthetic final newline.
                if (g_eof_flag == -1) {
                    break;
                }
            } else if (*g_lex_ptr == '/' && g_lex_ptr[1] == '/') {
                if (PP_OUTSIDE_ASM()) {
                    emit_pp_raw_line(g_cur_line_buf,
                                     (int)(g_lex_ptr - g_cur_line_buf), 0,
                                     SHCPREP_PP_TEXT);
                    emit_pp_raw_line(" ", 1, 0, SHCPREP_PP_TEXT);
                }
                saw_comment = 1;
                g_lex_ptr += 2;
                done = 0;
                while (done == 0) {
                    CHECK_COMMENT_CHAR();
                    if (*g_lex_ptr == '\n') {
                        // The line comment takes its position from the
                        // start of the segment. A block uses its end.
                        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) &&
                            g_in_macro_expansion == 0) {
                            LIST_COMMENT(g_cur_line_buf);
#if SHC_RELEASE < 5031
                        } else if (g_cmn_info->cpp_info->preprocessor == 1) {
#else
                        }
                        if (g_cmn_info->cpp_info->preprocessor == 1) {
#endif
                            if (g_asmb_active == 0 && g_inlasm_capturing == 0) {
                                emit_pp_raw_line("\n", 1, 0, SHCPREP_PP_TEXT);
                            } else {
                                emit_pp_raw_line(
                                    g_cur_line_buf,
                                    (int)(g_lex_ptr - g_cur_line_buf) + 1, 0,
                                    SHCPREP_PP_TEXT);
                            }
                        }
                        if (g_asmb_active == 1) {
                            write_asm_source_line();
                        } else if (g_inlasm_capturing == 1) {
                            write_inlasm_source_line();
                        }
                        if (read_logical_line() == -1) {
                            break;
                        }
                        done = 1;
                    } else if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
                        ++g_lex_ptr;
                        REPORT_LINE(SHCPREP_MSG_COMMENT_DELIMITER, "/*");
                    } else if (*g_lex_ptr == '*' && g_lex_ptr[1] == '/') {
                        ++g_lex_ptr;
                        REPORT_LINE(SHCPREP_MSG_COMMENT_DELIMITER, "*/");
                    } else {
                        g_lex_ptr += get_mb_char_bytes(*g_lex_ptr);
                    }
                }
                if (g_eof_flag == 1) {
                    break;
                }
            }
            g_line_ptr = g_lex_ptr;
        } while (saw_comment == 1);

        if (g_eof_flag == 1) {
            status = -1;
        } else if (*g_lex_ptr == '#') {
            ++g_lex_ptr;
            g_line_ptr = g_lex_ptr;
            status = 1;
        } else {
            status = 0;
            g_lex_ptr = g_line_ptr;
        }
    }
    return status;
}

unsigned short SHC_CDECL get_src_line_num(const char *pos)
{
    shcprep_line_node *line;
    shcprep_line_node *next;

    line = &g_line_node_head;
    next = line->next;
#if defined(_MSC_VER)
    while (next != 0 && next->line_ptr <= pos) {
#else
    // C orders two pointers only within one array, and pos can lie in
    // another.
    while (next != 0 && (size_t)next->line_ptr <= (size_t)pos) {
#endif
        line = next;
        next = next->next;
    }
    return line->line_no;
}

int SHC_CDECL get_list_line_num(const char *pos)
{
    shcprep_line_node *line;
    shcprep_line_node *next;

    line = &g_line_node_head;
    next = line->next;
#if defined(_MSC_VER)
    while (next != 0 && next->line_ptr <= pos) {
#else
    // The addresses compare as integers, as in get_src_line_num.
    while (next != 0 && (size_t)next->line_ptr <= (size_t)pos) {
#endif
        line = next;
        next = next->next;
    }
    return line->list_no;
}

short SHC_CDECL get_src_col_attr(const char *tok_end, int tok_len)
{
#if SHC_VC4 && SHC_RELEASE == 5028
    // VC4.1 builds R28's original only in this order, which keeps the
    // trigraph cursor in ECX and the line column in BP. The default order
    // puts the cursor in EBP and the column in CX.
    const char *start;
    shcprep_line_node *line;
    shcprep_line_node *next;
    shcprep_trigraph_node *trig;
    short trig_col;
    short tok_col;
    short line_col;
    short extra;
#elif SHC_VC4 && SHC_RELEASE == 5103
    // VC4.1 builds R03's original only in this order, which compares CX
    // with BX. In the default order, it compares BX with CX.
    const char *start;
    short line_col;
    shcprep_line_node *line;
    shcprep_line_node *next;
    short tok_col;
    short trig_col;
    short extra;
    shcprep_trigraph_node *trig;
#else
    short line_col;
    shcprep_line_node *line;
    shcprep_line_node *next;
    short trig_col;
    const char *start;
    shcprep_trigraph_node *trig;
    short tok_col;
    short extra;
#endif

    extra = 0;
    start = tok_end - tok_len;
    line = g_line_map_cur;
    for (next = line->next; next != 0; next = next->next) {
        if (line->line_ptr <= start && start < next->line_ptr) {
            break;
        }
        line = next;
    }

    if (g_trigraph_list != 0) {
        // extra is still 0. VC4.1 builds R26 to R03, and VC6 builds R04 to
        // R13, only with it cleared again. Without that, VC4.1 is 3 bytes
        // shorter, and VC6 is 5 bytes longer.
        extra = 0;
        // The recorded columns count from the logical line's start.
        tok_col = (short)(tok_end - g_input_line_buf - tok_len + 1);
        line_col = (short)(line->line_ptr - g_input_line_buf + 1);
        trig = g_trigraph_list;
        while (trig != 0 && line_col > (unsigned short)trig->col) {
            trig = trig->next;
        }
        if (trig != 0) {
            trig_col = trig->col;
        }
        while (trig != 0) {
            if (line_col <= tok_col && tok_col <= trig_col) {
                break;
            }
            if (line_col > trig_col) {
                break;
            }
            line_col = trig_col;
            trig = trig->next;
            if (trig != 0) {
                trig_col = trig->col;
            }
            extra += 2;
        }
    }
    return (short)(start - line->line_ptr + extra + 1);
}
