// Preprocessor #define, #include, and #error directive handlers.
#include "shcfrt_io.h"
#include "shcfrt_pragma.h"

// Maximum header name length retained by #include before reporting 2019 and
// truncating. Through R32 hdr_name reserves 132 bytes for a 128-byte limit;
// from R01 on it reserves 252 bytes for a 251-byte limit.
#if SHC_RELEASE >= 5101
#define INCLUDE_NAME_LIMIT 251
#define INCLUDE_NAME_CAPACITY (INCLUDE_NAME_LIMIT + 1)
#else
#define INCLUDE_NAME_LIMIT 128
#define INCLUDE_NAME_CAPACITY (INCLUDE_NAME_LIMIT + 4)
#endif

#define MSG_MISSING_COMMA 2002
#define MSG_BAD_HEADER_KIND 4102

void SHC_CDECL handle_define_directive(void)
{
    shcfrt_token name_tok;
    shcfrt_token tok;
    shcfrt_macro_param *param_tail;
    int param_cnt;
    shcfrt_macro_param *param_head;
    int body_len;
    char *body_ptr;
#if SHC_RELEASE >= 5031
    char body_buf[SHCFRT_LINE_SIZE];
#else
    char *body_buf;
#endif
    shcfrt_macro *def;
    short expect_stringize;
    short expect_param;
    unsigned char err_flag;
    char *saved_ptr;
#if SHC_RELEASE >= 5031
    short alloc_len;
    char *dst;
    char *src;
#else
    char *dst;
    char *src;
    int alloc_len;
#endif
    short i;
    shcfrt_macro_param *p_node;
    shcfrt_macro_param *p_next;

#if SHC_RELEASE < 5031
    body_buf = (char *)stock_malloc(SHCFRT_LINE_SIZE);
    if (body_buf == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
#endif

    err_flag = 0;
    expect_param = 0;
    expect_stringize = 0;
    param_tail = 0;
    param_head = 0;
    param_cnt = 0;

    saved_ptr = g_line_ptr;
    g_line_ptr = scan_token(g_line_ptr, &name_tok, 0, 1);
    while (name_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &name_tok, 0, 1);
    }

    if (name_tok.kind == SHCFRT_MACRO_NAME) {
        check_macro_redefinition(&name_tok);
    } else if (name_tok.op_sub == SHCFRT_DEFINED) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_RESERVED_MACRO, 0);
    } else if (name_tok.kind == SHCFRT_NAME || SHCFRT_IS_KEYWORD(name_tok)) {
        src = scan_token(saved_ptr, &name_tok, 0, 0);
        while (name_tok.tok_class == SHCFRT_SPACE) {
            src = scan_token(src, &name_tok, 0, 0);
        }
        // Keyword tokens borrow their spelling from the keyword table; copy it
        // into a fresh four-byte-padded heap buffer so #undef can free it.
        if (SHCFRT_IS_KEYWORD(name_tok)) {
            alloc_len = (short)((name_tok.len + 4) & ~3);
            dst = (char *)stock_malloc((unsigned int)alloc_len);
            if (dst == 0) {
                emit_diag_by_file_id(name_tok.file_no, name_tok.line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
            src = name_tok.text;
            name_tok.text = dst;
            for (i = 0; i < name_tok.len; i++) {
                *dst = *src;
                dst++;
                src++;
            }
            for (i = 0; i < alloc_len - name_tok.len; i++) {
                *dst = '\0';
                dst++;
            }
        }
        def = (shcfrt_macro *)insert_sym(name_tok.hash, SHCFRT_BIND_MACRO,
                                         name_tok.text, name_tok.len, 0);
        def->subkind = SHCFRT_MACRO_OBJECT;
        def->params = 0;

        // Only a '(' immediately adjacent to the macro name opens a parameter
        // list; whitespace before '(' starts an object-like replacement.
        g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
        if (tok.delim_kind == SHCFRT_LPAREN) {
            g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
            while (tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
            }
            while (tok.kind == SHCFRT_NAME) {
                if (tok.len > SHCFRT_MACRO_NAME_LIMIT) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHCFRT_MSG_IDENTIFIER_TRUNCATED, 0);
                    tok.len = SHCFRT_MACRO_NAME_LIMIT;
                }
                expect_param = 0;
                param_cnt++;
                if (param_cnt > SHCFRT_MACRO_PARAM_LIMIT) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHCFRT_MSG_TOO_MANY_MACRO_PARAMS, 0);
                    abort_listing_line(SHC_STAGE_STATUS_FATAL);
                }
                p_node = (shcfrt_macro_param *)stock_malloc(
                    sizeof(shcfrt_macro_param));
                if (p_node == 0) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHC_MSG_MEMORY_OVERFLOW, 0);
                    abort_listing_line(SHC_STAGE_STATUS_FATAL);
                }
                p_node->next = 0;
                p_node->name = (char *)stock_malloc((unsigned int)tok.len);
                if (p_node->name == 0) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHC_MSG_MEMORY_OVERFLOW, 0);
                    abort_listing_line(SHC_STAGE_STATUS_FATAL);
                }
                stock_strncpy(p_node->name, tok.text, (unsigned int)tok.len);
                p_node->name_len = (short)tok.len;
                if (param_tail == 0) {
                    param_head = p_node;
                } else {
                    param_tail->next = p_node;
                }
                param_tail = p_node;
                g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                while (tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                }
                if (tok.delim_kind == SHCFRT_COMMA) {
                    g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                    while (tok.tok_class == SHCFRT_SPACE) {
                        g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                    }
                    expect_param = 1;
                } else if (tok.kind == SHCFRT_NAME) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         MSG_MISSING_COMMA, 0);
                }
            }
            if (tok.delim_kind == SHCFRT_RPAREN && expect_param == 0) {
                def->params = param_head;
                def->subkind = SHCFRT_MACRO_FUNCTION;
                g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                while (tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                }
            } else {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_SYNTAX, 0);
                err_flag = 1;
            }
        }

        if (err_flag == 0) {
            // Retain raw literal spellings (including quotes) so computed
            // #include directives can recognize expanded header delimiters.
            body_ptr = body_buf;
            body_len = 0;
            if (tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                while (tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
                }
            }
            while (tok.tok_class != SHCFRT_NEWLINE &&
                   tok.tok_class != SHCFRT_COMMENT_EOF && err_flag == 0) {
                if (tok.kind == SHCFRT_NAME &&
                    tok.len > SHCFRT_MACRO_NAME_LIMIT) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHCFRT_MSG_IDENTIFIER_TRUNCATED, 0);
                    tok.len = SHCFRT_MACRO_NAME_LIMIT;
                }
                if (tok.tok_class == SHCFRT_SPACE) {
                    *body_ptr++ = ' ';
                    body_len++;
                } else {
                    if (expect_stringize == 1 &&
                        !(tok.kind == SHCFRT_NAME &&
                          find_macro_param(&tok, def) != 0)) {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             SHCFRT_MSG_SYNTAX, 0);
                        expect_stringize = 0;
                        err_flag = 1;
                        body_len = 0;
                    } else {
                        expect_stringize = 0;
                        if (tok.op_sub == SHCFRT_STRINGIZE) {
                            expect_stringize = 1;
                        }
                        stock_strncpy(body_ptr, tok.text,
                                      (unsigned int)tok.len);
                        body_ptr += tok.len;
                        body_len += tok.len;
                    }
                }
                g_line_ptr = scan_token(g_line_ptr, &tok, 1, 1);
            }
            if (expect_stringize == 1) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_SYNTAX, 0);
                err_flag = 1;
                body_len = 0;
            }
            if (body_len > 0) {
                dst = (char *)stock_malloc((unsigned int)(body_len + 1));
                def->body = dst;
                if (dst == 0) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHC_MSG_MEMORY_OVERFLOW, 0);
                    abort_listing_line(SHC_STAGE_STATUS_FATAL);
                }
                stock_strncpy(dst, body_buf, (unsigned int)body_len);
                dst[body_len] = '\n';
            } else if (err_flag == 0) {
                if (def->subkind != SHCFRT_MACRO_FUNCTION) {
                    def->subkind = SHCFRT_MACRO_EMPTY;
                }
                def->body = 0;
            }
            def->body_len = (short)body_len;
            def->param_cnt = (short)param_cnt;
        }
        if (err_flag == 1) {
            p_node = param_head;
            while (p_node != 0) {
                p_next = p_node->next;
                if (p_node->name != 0) {
                    stock_free(p_node->name);
                }
                stock_free(p_node);
                p_node = p_next;
            }
            unlink_macro_sym(def);
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, SHCFRT_MSG_SYNTAX,
                             0);
    }

    g_line_read_status = flush_listing_and_read_line();
#if SHC_RELEASE < 5031
    stock_free(body_buf);
#endif
}

// process_directive_line enters with g_line_read_status == 1; a failed
// open_include_file leaves it at 1, whereas a successful open reads the new
// file's first non-directive line (or -1 at EOF) and stops the search.
#define SEARCH_INCLUDE_DIRS()                                                  \
    {                                                                          \
        dir = g_cmn_info->include_dirs;                                        \
        while (dir != 0) {                                                     \
            strcpy(path_buf, dir->str);                                        \
            strcat(path_buf, hdr_name);                                        \
            g_line_read_status =                                               \
                open_include_file(path_buf, (int)strlen(dir->str) + hdr_len);  \
            if (g_line_read_status != SHCFRT_LINE_DIRECTIVE) {                 \
                break;                                                         \
            }                                                                  \
            dir = dir->next;                                                   \
        }                                                                      \
    }

#define REPORT_MISSING_INCLUDE()                                               \
    {                                                                          \
        if (g_line_read_status == SHCFRT_LINE_DIRECTIVE) {                     \
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,                 \
                                 SHCFRT_MSG_INCLUDE_FAILED, hdr_name);         \
            g_line_read_status = refill_input_line();                          \
        }                                                                      \
    }

#define SEARCH_ANGLE_INCLUDE()                                                 \
    {                                                                          \
        if ((hdr_name[1] == ':' && hdr_name[2] == '\\') ||                     \
            hdr_name[0] == '\\') {                                             \
            strcpy(path_buf, hdr_name);                                        \
            g_line_read_status = open_include_file(path_buf, hdr_len);         \
        } else {                                                               \
            SEARCH_INCLUDE_DIRS();                                             \
        }                                                                      \
        REPORT_MISSING_INCLUDE();                                              \
    }

// Even inside a nested #include, search_src_dir extracts the directory prefix
// from the main translation unit's src_file, splitting only on '\\' past byte
// 0 (so forward-slash paths fall back to the bare header name in CWD).
#define SEARCH_QUOTED_INCLUDE()                                                \
    {                                                                          \
        if ((hdr_name[1] == ':' && hdr_name[2] == '\\') ||                     \
            hdr_name[0] == '\\') {                                             \
            strcpy(path_buf, hdr_name);                                        \
            g_line_read_status = open_include_file(path_buf, hdr_len);         \
            REPORT_MISSING_INCLUDE();                                          \
        } else {                                                               \
            if (g_cmn_info->search_src_dir != 0) {                             \
                strcpy(path_buf, g_cmn_info->src_file);                        \
                separator = (int)strlen(path_buf);                             \
                separator--;                                                   \
                while (separator > 0 && path_buf[separator] != '\\') {         \
                    separator--;                                               \
                }                                                              \
                if (separator > 0) {                                           \
                    path_buf[separator + 1] = '\0';                            \
                    full_len = (int)strlen(path_buf) + hdr_len;                \
                } else {                                                       \
                    path_buf[0] = '\0';                                        \
                    full_len = hdr_len;                                        \
                }                                                              \
            } else {                                                           \
                path_buf[0] = '\0';                                            \
                full_len = hdr_len;                                            \
            }                                                                  \
            strcat(path_buf, hdr_name);                                        \
            g_line_read_status = open_include_file(path_buf, full_len);        \
            if (g_line_read_status == SHCFRT_LINE_DIRECTIVE) {                 \
                SEARCH_INCLUDE_DIRS();                                         \
                REPORT_MISSING_INCLUDE();                                      \
            }                                                                  \
        }                                                                      \
    }

void SHC_CDECL handle_include_directive(void)
{
    char hdr_name[INCLUDE_NAME_CAPACITY];
    shcfrt_token tok;
    int hdr_len SHCFRT_NATIVE_INIT(0);
#if SHC_RELEASE >= 5031
    char path_buf[SHCFRT_LINE_SIZE];
#else
    char *path_buf;
#endif
    int separator;
    char *expanded_end;
    const shc_cmn_sized_str *dir;
    int full_len;

#if SHC_RELEASE < 5031
    path_buf = (char *)stock_malloc(SHCFRT_LINE_SIZE);
    if (path_buf == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
#endif

    scan_include_header_name(g_line_ptr);
    if (g_inc_hdr_kind == SHCFRT_HDR_NONE) {
        expanded_end = path_buf;
#if SHC_RELEASE >= 5031
        *expanded_end = '\0';
#else
        *path_buf = '\0';
#endif
        g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
        while (tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
        }
        // Expand macro tokens into path_buf without separators, then rescan
        // the concatenated result for a header name before reusing path_buf.
        if (tok.kind == SHCFRT_MACRO_NAME) {
            while (tok.tok_class != SHCFRT_NEWLINE &&
                   tok.tok_class != SHCFRT_COMMENT_EOF) {
                if (tok.kind == SHCFRT_MACRO_NAME) {
                    copy_dwords(&tok, g_macro_tok, SHCFRT_TOKEN_WORDS);
                    while (expand_macro_token(1) == 0) {
                        stock_strncpy(expanded_end, g_macro_tok->text,
                                      (unsigned int)g_macro_tok->len);
                        expanded_end += g_macro_tok->len;
                    }
                } else {
                    stock_strncpy(expanded_end, tok.text,
                                  (unsigned int)tok.len);
                    expanded_end += tok.len;
                }
                g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                while (tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                }
            }
            scan_include_header_name(path_buf);
        }
        if (g_inc_hdr_kind == SHCFRT_HDR_NONE) {
            g_inc_hdr_end = (char *)1;
            g_inc_hdr_start = 0;
        } else {
            hdr_len = (int)(g_inc_hdr_end - g_inc_hdr_start) - 1;
            if (hdr_len > INCLUDE_NAME_LIMIT) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_FILE_NAME_TRUNCATED, 0);
                hdr_len = INCLUDE_NAME_LIMIT;
            }
            stock_strncpy(hdr_name, g_inc_hdr_start + 1, (unsigned int)hdr_len);
            hdr_name[hdr_len] = '\0';
        }
    } else if (g_inc_hdr_kind != SHCFRT_HDR_EOF) {
        hdr_len = (int)(g_inc_hdr_end - g_inc_hdr_start) - 1;
        if (hdr_len > INCLUDE_NAME_LIMIT) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_FILE_NAME_TRUNCATED, 0);
            hdr_len = INCLUDE_NAME_LIMIT;
        }
        stock_strncpy(hdr_name, g_inc_hdr_start + 1, (unsigned int)hdr_len);
        hdr_name[hdr_len] = '\0';
        // Only a directly written header name checks for trailing tokens past
        // the closing delimiter.
        if (g_inc_hdr_kind > 0) {
            g_inc_hdr_end++;
            g_inc_hdr_end = scan_token(g_inc_hdr_end, &tok, 0, 1);
            while (tok.tok_class == SHCFRT_SPACE) {
                g_inc_hdr_end = scan_token(g_inc_hdr_end, &tok, 0, 1);
            }
        } else {
            g_inc_hdr_end = scan_token(g_inc_hdr_end, &tok, 0, 1);
            while (tok.tok_class == SHCFRT_SPACE) {
                g_inc_hdr_end = scan_token(g_inc_hdr_end, &tok, 0, 1);
            }
        }
        if (tok.tok_class != SHCFRT_NEWLINE) {
            g_inc_hdr_kind = SHCFRT_HDR_NONE;
        }
    }

    // Emit the #include line to the listing before opening the header, since
    // open_include_file reads ahead into the included file.
    if (g_inc_hdr_kind != SHCFRT_HDR_EOF) {
        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
            if (g_tok_line_no != 0) {
                emit_source_listing_line(g_cur_line_buf,
                                         (int)strlen(g_cur_line_buf),
                                         (int)get_src_line_num(g_cur_line_buf),
                                         0, get_list_line_num(g_cur_line_buf));
            }
            g_cur_line_buf += strlen(g_cur_line_buf);
        }
    } else {
        g_inc_hdr_kind = SHCFRT_HDR_NONE;
    }

    if (g_inc_hdr_kind == SHCFRT_HDR_NONE) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, SHCFRT_MSG_SYNTAX,
                             0);
        g_line_read_status = refill_input_line();
    } else {
        // A negative kind is a name left unclosed, which reports its message
        // and is still searched for. The cases stand in the order the
        // originals of R04 and later lay them out, which VC6 follows. VC4.1
        // builds its originals from either order.
        switch (g_inc_hdr_kind) {
        case SHCFRT_HDR_QUOTED:
            SEARCH_QUOTED_INCLUDE();
            break;
        case SHCFRT_HDR_ANGLED:
            SEARCH_ANGLE_INCLUDE();
            break;
        case -SHCFRT_HDR_QUOTED:
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_UNCLOSED_FILE_NAME, 0);
            SEARCH_QUOTED_INCLUDE();
            break;
        case -SHCFRT_HDR_ANGLED:
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_MISSING_ANGLE, 0);
            SEARCH_ANGLE_INCLUDE();
            break;
        case SHCFRT_HDR_NONE:
            break;
        default:
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 MSG_BAD_HEADER_KIND, 0);
            abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
            break;
        }
    }
#if SHC_RELEASE < 5031
    stock_free(path_buf);
#endif
}

#undef SEARCH_INCLUDE_DIRS
#undef REPORT_MISSING_INCLUDE
#undef SEARCH_ANGLE_INCLUDE
#undef SEARCH_QUOTED_INCLUDE

void SHC_CDECL handle_error_directive(void)
{
    shcfrt_token message;
    shcfrt_token following;

    // #error accepts only a single string literal without macro expansion;
    // bare words, macro names, or extra tokens report syntax error 2001.
    g_line_ptr = scan_token(g_line_ptr, &message, 0, 0);
    while (message.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &message, 0, 0);
    }
    // Suppress literal decoding on lookahead so a second string literal is not
    // concatenated onto message's buffer.
    g_line_ptr = scan_token(g_line_ptr, &following, 0, 1);
    while (following.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &following, 0, 1);
    }
    if (message.lit_kind == SHCFRT_STRING &&
        following.tok_class == SHCFRT_NEWLINE) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_ERROR_DIRECTIVE, message.text);
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, SHCFRT_MSG_SYNTAX,
                             0);
    }
    if (message.lit_kind == SHCFRT_STRING) {
        g_macro_origin_flag = 0;
        stock_free(message.text);
    }
#if !defined(_MSC_VER)
    else {
        release_directive_ident(&message);
    }
#endif
    g_line_read_status = flush_listing_and_read_line();
}
