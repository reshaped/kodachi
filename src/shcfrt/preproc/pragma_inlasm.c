// #pragma inline and #pragma inline_asm identifier-list parsers, (size=...)
// option parsing, raw .asl function-body capture, synthetic _builtin_asm AST
// call emission, and list teardown.
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

#define MSG_BAD_INLINE_TARGET 2805
#define MSG_INLINE_SYNTAX 2807

#define BUILTIN_ASM_NAME_LEN 12
#define ASM_SIZE_LIMIT 0x1000

#if SHC_RELEASE >= 5031
#define INLASM_TYPE(tp) effective_type(tp)
#else
#define INLASM_TYPE(tp) ((signed char)(tp)->tbtype)
#endif

shcfrt_inline_asm *SHC_CDECL find_pragma_inlasm_sym(const char *name, int len)
{
    shcfrt_inline_asm *cur;

    cur = 0;
    if (name != 0 && len >= 0) {
        for (cur = g_inlasm_list; cur != 0; cur = cur->next) {
            if (len == (int)cur->name_len &&
                stock_strncmp(name, cur->name, (unsigned int)len) == 0) {
                break;
            }
        }
    }
    return cur;
}

#if !defined(_MSC_VER)
void SHC_CDECL release_directive_ident(shcfrt_token *tok)
{
    if (tok->kind == SHCFRT_NAME && tok->sym.macro == 0 &&
        (tok->flags_34 & SHCFRT_TOK_HAS_BUCKET) == 0) {
        stock_free(tok->text);
    }
}
#endif

void SHC_CDECL parse_pragma_inline_list(void)
{
    shcfrt_token id_tok;
    shcfrt_token sep_tok;
    char err_name[SHCFRT_IDENT_MAX + 1];
    shcfrt_sym *sym;
    shcfrt_pragma_attr *attr_node;
    shcfrt_inline_pragma *node;
    shcfrt_inline_pragma *p;
    short err_flag;

    err_flag = 0;
    g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
    while (sep_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
    }
    if (sep_tok.delim_kind == SHCFRT_LPAREN) {
        g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
        while (id_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
        }
        while (id_tok.kind == SHCFRT_NAME || id_tok.kind == SHCFRT_MACRO_NAME) {
            if (err_flag != 0) {
                break;
            }
            sym = (shcfrt_sym *)lookup_sym(id_tok.hash, SHCFRT_FIND_GLOBAL,
                                           id_tok.text, id_tok.len, 1);
            if (find_pragma_intr_sym(id_tok.text, id_tok.len) != 0 ||
                find_pragma_inline_sym(id_tok.text, id_tok.len) != 0 ||
                find_pragma_inlasm_sym(id_tok.text, id_tok.len) != 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_PRAGMA_ATTR_CONFLICT, 0);
                err_flag = 1;
                continue;
            }
            attr_node = find_pragma_attr_sym(id_tok.text, id_tok.len);
            if (attr_node != 0 &&
                (attr_node->attr & SHCFRT_ATTR_REGSAVE) != 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_PRAGMA_ATTR_CONFLICT, 0);
                err_flag = 1;
                continue;
            }
            if ((sym != 0 && sym->vtnamec != SHCFRT_NAME_UNDEFINED_FUNCTION &&
                 (sym->vtnamec != SHCFRT_NAME_OBJECT ||
                  sym->vrmode != VRMODE_EXTERN)) ||
                is_reserved_keyword(id_tok.text, id_tok.len) != 0) {
                stock_strncpy(err_name, id_tok.text, (unsigned int)id_tok.len);
                err_name[id_tok.len] = '\0';
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_BAD_INLINE_TARGET, err_name);
                err_flag = 1;
                continue;
            }
            if (err_flag != 0) {
                continue;
            }
            node = (shcfrt_inline_pragma *)stock_malloc(
                sizeof(shcfrt_inline_pragma));
            if (node == 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                abort_listing_line(SHC_STAGE_STATUS_FATAL);
            }
            zero_dwords(node, (int)(sizeof(shcfrt_inline_pragma) / 4));
            node->name = (char *)stock_malloc((unsigned int)(id_tok.len + 1));
            if (node->name == 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                abort_listing_line(SHC_STAGE_STATUS_FATAL);
            }
            node->name_len = (int)(short)id_tok.len;
            stock_strncpy(node->name, id_tok.text,
                          (unsigned int)node->name_len);
            node->name[node->name_len] = '\0';
            node->definition_pending = 0;
            g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
            while (sep_tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
            }
            if (err_flag != 0) {
                continue;
            }
            // ')' separates names just like ','.
            if (sep_tok.delim_kind != SHCFRT_RPAREN &&
                sep_tok.delim_kind != SHCFRT_COMMA) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_INLINE_SYNTAX, 0);
                stock_free(node->name);
                stock_free(node);
                err_flag = 1;
            } else {
#if !defined(_MSC_VER)
                release_directive_ident(&id_tok);
#endif
                g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
                while (id_tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
                }
                if (g_pragma_func_inline_list == 0) {
                    g_pragma_func_inline_list = node;
                } else {
                    for (p = g_pragma_func_inline_list; p->next != 0;
                         p = p->next) {
                    }
                    p->next = node;
                }
            }
        }
#if !defined(_MSC_VER)
        release_directive_ident(&id_tok);
#endif
        if (err_flag == 0 && id_tok.tok_class != SHCFRT_NEWLINE) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 MSG_INLINE_SYNTAX, 0);
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_INLINE_SYNTAX,
                             0);
    }
#if !defined(_MSC_VER)
    release_directive_ident(&sep_tok);
#endif
}

void SHC_CDECL parse_pragma_inlasm_list(void)
{
    shcfrt_token id_tok;
    shcfrt_token sep_tok;
    char err_name[SHCFRT_IDENT_MAX + 1];
    shcfrt_sym *sym;
    shcfrt_inline_asm *node;
    shcfrt_inline_asm *p;
    short err_flag;

    err_flag = 0;
    g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
    while (sep_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
    }
    if (sep_tok.delim_kind == SHCFRT_LPAREN) {
        g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
        while (id_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
        }
        while (id_tok.kind == SHCFRT_NAME || id_tok.kind == SHCFRT_MACRO_NAME) {
            if (err_flag != 0) {
                break;
            }
            sym = (shcfrt_sym *)lookup_sym(id_tok.hash, SHCFRT_FIND_GLOBAL,
                                           id_tok.text, id_tok.len, 1);
            if (find_pragma_intr_sym(id_tok.text, id_tok.len) != 0 ||
                find_pragma_attr_sym(id_tok.text, id_tok.len) != 0 ||
                find_pragma_inline_sym(id_tok.text, id_tok.len) != 0 ||
                find_pragma_inlasm_sym(id_tok.text, id_tok.len) != 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_PRAGMA_ATTR_CONFLICT, 0);
                err_flag = 1;
                continue;
            }
            if ((sym != 0 && sym->vtnamec != SHCFRT_NAME_UNDEFINED_FUNCTION &&
                 (sym->vtnamec != SHCFRT_NAME_OBJECT ||
                  sym->vrmode != VRMODE_EXTERN)) ||
                is_reserved_keyword(id_tok.text, id_tok.len) != 0) {
                stock_strncpy(err_name, id_tok.text, (unsigned int)id_tok.len);
                err_name[id_tok.len] = '\0';
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_BAD_INLINE_TARGET, err_name);
                err_flag = 1;
                continue;
            }
            if (err_flag != 0) {
                continue;
            }
            node = (shcfrt_inline_asm *)stock_malloc(sizeof(shcfrt_inline_asm));
            if (node == 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                abort_listing_line(SHC_STAGE_STATUS_FATAL);
            }
            zero_dwords(node, (int)(sizeof(shcfrt_inline_asm) / 4));
            node->name = (char *)stock_malloc((unsigned int)(id_tok.len + 1));
            if (node->name == 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                abort_listing_line(SHC_STAGE_STATUS_FATAL);
            }
            node->name_len = (short)id_tok.len;
            stock_strncpy(node->name, id_tok.text,
                          (unsigned int)(int)node->name_len);
            node->name[node->name_len] = '\0';
            node->in_first_line = 0;
            node->file_no = 0;
            node->line_no = 0;
            node->list_no = 0;
            node->body_offset = 0;
            g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
            while (sep_tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
            }
            if (sep_tok.delim_kind == SHCFRT_LPAREN) {
                err_flag = parse_inlasm_size_arg(&node->declared_size);
                if (err_flag == 0) {
                    g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
                    while (sep_tok.tok_class == SHCFRT_SPACE) {
                        g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
                    }
                } else {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         MSG_INLINE_SYNTAX, 0);
                    stock_free(node->name);
                    stock_free(node);
                    node = 0;
                }
            } else {
                node->declared_size = 0;
            }
            if (err_flag != 0) {
                continue;
            }
            // ')' separates names just like ','.
            if (sep_tok.delim_kind != SHCFRT_RPAREN &&
                sep_tok.delim_kind != SHCFRT_COMMA) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_INLINE_SYNTAX, 0);
                stock_free(node->name);
                stock_free(node);
                err_flag = 1;
            } else {
#if !defined(_MSC_VER)
                release_directive_ident(&id_tok);
#endif
                g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
                while (id_tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
                }
                if (g_inlasm_list == 0) {
                    g_inlasm_list = node;
                } else {
                    for (p = g_inlasm_list; p->next != 0; p = p->next) {
                    }
                    p->next = node;
                }
            }
        }
#if !defined(_MSC_VER)
        release_directive_ident(&id_tok);
#endif
        if (err_flag == 0 && id_tok.tok_class != SHCFRT_NEWLINE) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 MSG_INLINE_SYNTAX, 0);
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_INLINE_SYNTAX,
                             0);
    }
#if !defined(_MSC_VER)
    release_directive_ident(&sep_tok);
#endif
}

void SHC_CDECL capture_inlasm_body(void)
{
    int i;
    int done;
    char sp_ch;
    char nl_ch;
    int read_stat;
    int brace_at;

    nl_ch = '\n';
    sp_ch = ' ';
    read_stat = 0;
    done = 0;
    g_inlasm_end_ptr = 0;
    // Replace characters preceding '{' on the opening line with spaces so the
    // assembly text keeps its source column alignment; unlike #pragma asm, an
    // empty {} body still writes a zero-length record header to .asl.
    g_inlasm_skip_cnt = (int)(g_line_ptr - g_input_line_buf);
    g_cur_inlasm->in_first_line = 1;
    if (*g_line_ptr == '\n' || *g_line_ptr == '}') {
        if (*g_line_ptr == '}') {
            g_inlasm_end_ptr = g_line_ptr;
        } else {
            g_inlasm_skip_cnt = 0;
        }
    } else {
        read_stat = refill_input_line();
        g_cur_inlasm->in_first_line = 0;
    }

    while (done == 0) {
        if (g_inlasm_end_ptr != 0) {
            done = 1;
            if (g_inlasm_capturing == 1) {
                if (g_asmb_size_pos == 0) {
                    buf_write(g_asm_out_buf, &g_cur_inlasm->file_no, 2);
                    buf_write(g_asm_out_buf, &g_cur_inlasm->line_no, 2);
                    buf_write(g_asm_out_buf, &g_cur_inlasm->list_no, 2);
                    buf_flush(g_asm_out_buf);
                    g_asmb_size_pos = (int)stock_ftell(g_asm_out_buf->fp);
                    buf_write(g_asm_out_buf, &g_asmb_body_len, 4);
                }
                brace_at = (int)(g_inlasm_end_ptr - g_input_line_buf);
                if (brace_at != 0 && g_cur_inlasm->in_first_line == 0) {
                    for (i = 0; i < g_inlasm_skip_cnt; i++) {
                        buf_write(g_asm_out_buf, &sp_ch, 1);
                    }
                    buf_write(g_asm_out_buf,
                              g_input_line_buf + g_inlasm_skip_cnt,
                              brace_at - g_inlasm_skip_cnt);
                    buf_write(g_asm_out_buf, &nl_ch, 1);
                    g_asmb_body_len += brace_at + 1;
                }
            }
            g_inlasm_capturing = 0;
        }
        if (read_stat != SHCFRT_LINE_EOF) {
            if (g_inlasm_capturing == 1) {
                if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
                    emit_source_listing_line(
                        g_cur_line_buf, (int)strlen(g_cur_line_buf),
                        g_cur_file_ctx->line_no, 0, g_cur_file_ctx->list_no);
                }
                if (g_asmb_size_pos == 0) {
                    buf_write(g_asm_out_buf, &g_cur_inlasm->file_no, 2);
                    buf_write(g_asm_out_buf, &g_cur_inlasm->line_no, 2);
                    buf_write(g_asm_out_buf, &g_cur_inlasm->list_no, 2);
                    buf_flush(g_asm_out_buf);
                    g_asmb_size_pos = (int)stock_ftell(g_asm_out_buf->fp);
                    buf_write(g_asm_out_buf, &g_asmb_body_len, 4);
                }
                if (g_cur_inlasm->in_first_line == 0) {
                    for (i = 0; i < g_inlasm_skip_cnt; i++) {
                        buf_write(g_asm_out_buf, &sp_ch, 1);
                    }
                    buf_write(
                        g_asm_out_buf, g_input_line_buf + g_inlasm_skip_cnt,
                        (int)strlen(g_input_line_buf + g_inlasm_skip_cnt));
                    g_asmb_body_len += (int)strlen(g_input_line_buf);
                }
            }
            if (done == 1 && g_asmb_size_pos != 0) {
                buf_flush(g_asm_out_buf);
                stock_fseek(g_asm_out_buf->fp, g_asmb_size_pos,
                            SHCFRT_SEEK_SET);
                buf_write(g_asm_out_buf, &g_asmb_body_len, 4);
                buf_flush(g_asm_out_buf);
                stock_fseek(g_asm_out_buf->fp, 0, SHCFRT_SEEK_END);
            }
        }
        g_cur_inlasm->in_first_line = 0;
        g_inlasm_skip_cnt = 0;
        if (done == 0) {
            read_stat = refill_input_line();
            if (read_stat == SHCFRT_LINE_EOF) {
                emit_diag_by_file_id(g_cur_file_ctx->file_rec->tag,
                                     g_cur_file_ctx->line_no, SHCFRT_MSG_SYNTAX,
                                     0);
                if (g_asmb_size_pos != 0) {
                    buf_flush(g_asm_out_buf);
                    stock_fseek(g_asm_out_buf->fp, g_asmb_size_pos,
                                SHCFRT_SEEK_SET);
                    buf_write(g_asm_out_buf, &g_asmb_body_len, 4);
                    buf_flush(g_asm_out_buf);
                    stock_fseek(g_asm_out_buf->fp, 0, SHCFRT_SEEK_END);
                }
                g_asmb_size_pos = 0;
                g_asmb_body_len = 0;
                g_inlasm_capturing = 0;
                break;
            }
        }
    }
}

void SHC_CDECL emit_builtin_asm_call(void)
{
    shcfrt_sym *sym;
    shcfrt_expr *callee;
    shcfrt_expr *args_node;
    shcfrt_expr *offset_node;
    shcfrt_expr *size_node;
    shcfrt_expr *call_node;
    shcfrt_expr *end_node;

    if (g_cur_inlasm == 0) {
        return;
    }
    sym = (shcfrt_sym *)lookup_sym(
        hash_ident_name(g_builtin_asm_name, BUILTIN_ASM_NAME_LEN),
        SHCFRT_FIND_GLOBAL, g_builtin_asm_name, BUILTIN_ASM_NAME_LEN, 1);
    callee = alloc_expr_node();
    callee->op = AST_SYMBOL;
    callee->typep = sym->vttypep;
    callee->tbtype = INLASM_TYPE(callee->typep);
    callee->data.value.variable.number = sym->vrsymtno;
    callee->data.extra.flags.variable_mode = sym->vrmode;
    callee->data.value.variable.symbol = sym;
    callee->flags_01 |= EXPR_FUNCTION;

    args_node = alloc_expr_node();
    args_node->op = AST_ARGUMENTS;
    args_node->data.value.arguments.prototype =
        callee->typep->info_0c.proto_args;
    args_node->data.value.arguments.function_type = callee->typep;

    offset_node = alloc_expr_node();
    offset_node->op = AST_CONSTANT;
    offset_node->data.value.integer = g_cur_inlasm->body_offset;
    offset_node->tbtype = TB_ULONG;

    size_node = alloc_expr_node();
    size_node->op = AST_CONSTANT;
    size_node->data.value.integer = g_cur_inlasm->declared_size;
    size_node->tbtype = TB_ULONG;

    call_node = alloc_expr_node();
    call_node->op = AST_CALL;
    call_node->typep = callee->typep->link.next_type;
    call_node->tbtype = INLASM_TYPE(call_node->typep);
    call_node->data.value.call.flags = 0;
    call_node->data.value.call.count =
        (unsigned char)callee->typep->info_08.fn.tbargno;

    end_node = alloc_expr_node();
    end_node->op = AST_END_ARGUMENTS;

    link_ast_children(3, args_node, offset_node, size_node, end_node);
    link_ast_children(2, call_node, callee, args_node, 0);
    emit_ast_expr_stmt(call_node);
    free_expr_tree(0, call_node);
    g_cur_inlasm = 0;
}

void SHC_CDECL free_pragma_inlasm_lists(void)
{
    shcfrt_inline_pragma *np;
    shcfrt_inline_pragma *nnext;
#if SHC_RELEASE == 5010
    shcfrt_inline_asm *ip;
    shcfrt_inline_asm *inext;
#else
    shcfrt_inline_asm *inext;
    shcfrt_inline_asm *ip;
#endif

    // Both global list heads are left dangling after their nodes are freed.
    if (g_pragma_func_inline_list != 0) {
        for (np = g_pragma_func_inline_list; np != 0; np = nnext) {
            nnext = np->next;
            if (np->name != 0) {
                stock_free(np->name);
            }
            stock_free(np);
        }
    }
    if (g_inlasm_list != 0) {
        for (ip = g_inlasm_list; ip != 0; ip = inext) {
            inext = ip->next;
            if (ip->name != 0) {
                stock_free(ip->name);
            }
            stock_free(ip);
        }
    }
}

short SHC_CDECL parse_inlasm_size_arg(int *out_size)
{
    shcfrt_token val_tok;
    shcfrt_token tok;
#if SHC_RELEASE >= 5031
    char buf[SHCFRT_LINE_SIZE];
#else
    char *buf;
#endif
    char *out;
    char *scan_pos;
    short err_flag;

#if SHC_RELEASE < 5031
    buf = (char *)stock_malloc(SHCFRT_LINE_SIZE);
    if (buf == 0) {
        emit_diag_by_file_id((int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
#endif

    err_flag = 0;
    out = buf;
    g_line_ptr = scan_token(g_line_ptr, &tok, 0, 0);
    while (tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &tok, 0, 0);
    }
    if ((tok.kind == SHCFRT_NAME || tok.kind == SHCFRT_MACRO_NAME) &&
        tok.len == 4) {
        if (stock_strncmp(tok.text, g_size_kw_str, 4U) == 0) {
            g_line_ptr = scan_token(g_line_ptr, &tok, 0, 0);
            while (tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &tok, 0, 0);
            }
            if (tok.assign_op == 1) {
                g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                while (tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                }
                while (tok.tok_class != SHCFRT_NEWLINE &&
                       tok.tok_class != SHCFRT_COMMENT_EOF &&
                       tok.delim_kind != SHCFRT_RPAREN) {
                    if (tok.kind == SHCFRT_MACRO_NAME) {
                        copy_dwords(&tok, g_macro_tok, SHCFRT_TOKEN_WORDS);
                        while (expand_macro_token(1) == 0) {
                            stock_strncpy(out, g_macro_tok->text,
                                          (unsigned int)g_macro_tok->len);
                            out += g_macro_tok->len;
                            *out = ' ';
                            out++;
                        }
                    } else if (tok.tok_class == SHCFRT_SPACE) {
                        *out = ' ';
                        out++;
                    } else {
                        stock_strncpy(out, tok.text, (unsigned int)tok.len);
                        out += tok.len;
                    }
                    g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                }
                if (tok.delim_kind != SHCFRT_RPAREN) {
                    err_flag = 1;
                } else {
                    *out = '\n';
                    scan_pos = buf;
                    scan_pos = scan_token(scan_pos, &val_tok, 0, 1);
                    while (val_tok.tok_class == SHCFRT_SPACE) {
                        scan_pos = scan_token(scan_pos, &val_tok, 0, 1);
                    }
                    if (val_tok.lit_kind == SHCFRT_INTEGER) {
                        // Values >= 4096 reset *out_size to 0; nonpositive
                        // 32-bit signed values (including 2147483648) fail.
                        if (val_tok.int_val > 0) {
                            if (val_tok.int_val < ASM_SIZE_LIMIT) {
                                *out_size = val_tok.int_val;
                            } else {
                                *out_size = 0;
                            }
                            scan_pos = scan_token(scan_pos, &val_tok, 0, 1);
                            while (val_tok.tok_class == SHCFRT_SPACE) {
                                scan_pos = scan_token(scan_pos, &val_tok, 0, 1);
                            }
                            if (val_tok.tok_class != SHCFRT_NEWLINE) {
                                err_flag = 1;
                            }
                        } else {
                            err_flag = 1;
                        }
                    } else {
                        err_flag = 1;
                    }
                }
            } else {
                err_flag = 1;
            }
        }
        if (err_flag == 0 && tok.delim_kind != SHCFRT_RPAREN) {
            err_flag = 1;
        }
    } else {
        err_flag = 1;
    }
#if SHC_RELEASE < 5031
    stock_free(buf);
#endif
    return err_flag;
}
