// Template for #pragma aligndata8 and (from R01 on) #pragma aligndata32
// identifier-list parsers, included twice by pragma_parse.c.

#define MSG_ALIGN_SYNTAX 2825
#define MSG_BAD_ALIGN_TARGET 2827

void SHC_CDECL ALIGN_PARSER(void)
{
    unsigned char closed_flag;
    short err_flag;
    shcfrt_token id_tok;
    shcfrt_token sep_tok;
    char err_name[SHCFRT_IDENT_MAX + 1];
    shcfrt_sym *sym;
    shcfrt_pragma_name *node;
    shcfrt_pragma_name *p;

    err_flag = 0;
    closed_flag = 0;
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
            // Reject objects already defined (vrmode != VRMODE_EXTERN),
            // enumerators (vtnamec == 4), typedefs (vtnamec == 5), and
            // reserved keywords or built-in names.
            sym = (shcfrt_sym *)lookup_sym(id_tok.hash, SHCFRT_FIND_GLOBAL,
                                           id_tok.text, id_tok.len, 1);
#if SHC_RELEASE == 5010
            if (ALIGN_FIND(id_tok.text, id_tok.len) != 0) {
#else
            if (ALIGN_FIND(id_tok.text, id_tok.len) != 0 ||
#if SHC_RELEASE >= 5101
                ALIGN_OTHER(id_tok.text, id_tok.len) != 0 ||
#endif
                find_pragma_greg_sym(id_tok.text, id_tok.len) != 0) {
#endif
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_DUPLICATE_PLACEMENT, 0);
                err_flag = 1;
            } else if ((sym != 0 &&
                        sym->vtnamec != SHCFRT_NAME_UNDEFINED_FUNCTION &&
                        sym->vtnamec != SHCFRT_NAME_TAG &&
                        (sym->vtnamec != SHCFRT_NAME_OBJECT ||
                         sym->vrmode != VRMODE_EXTERN)) ||
                       is_reserved_keyword(id_tok.text, id_tok.len) != 0) {
                stock_strncpy(err_name, id_tok.text, (unsigned int)id_tok.len);
                err_name[id_tok.len] = '\0';
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_BAD_ALIGN_TARGET, err_name);
                err_flag = 1;
            }
            if (err_flag != 0) {
                continue;
            }
            node =
                (shcfrt_pragma_name *)stock_malloc(sizeof(shcfrt_pragma_name));
            if (node == 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                abort_listing_line(SHC_STAGE_STATUS_FATAL);
            }
            zero_dwords(node, (int)(sizeof(shcfrt_pragma_name) / 4));
            node->name = (char *)stock_malloc((unsigned int)(id_tok.len + 1));
            if (node->name == 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                abort_listing_line(SHC_STAGE_STATUS_FATAL);
            }
            node->name_len = id_tok.len;
            stock_strncpy(node->name, id_tok.text,
                          (unsigned int)node->name_len);
            node->name[node->name_len] = '\0';
            g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
            while (sep_tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
            }
            if (sep_tok.delim_kind != SHCFRT_RPAREN &&
                sep_tok.delim_kind != SHCFRT_COMMA) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_ALIGN_SYNTAX, 0);
                stock_free(node->name);
                stock_free(node);
                err_flag = 1;
            } else {
                g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
                while (id_tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
                }
                if (ALIGN_SYMBOLS == 0) {
                    ALIGN_SYMBOLS = node;
                } else {
                    for (p = ALIGN_SYMBOLS; p->next != 0; p = p->next) {
                    }
                    p->next = node;
                }
                if (sep_tok.delim_kind == SHCFRT_RPAREN) {
                    closed_flag = 1;
                    break;
                }
            }
        }
        if (err_flag == 0 &&
            (closed_flag == 0 || id_tok.tok_class != SHCFRT_NEWLINE)) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_ALIGN_SYNTAX,
                                 0);
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_ALIGN_SYNTAX, 0);
    }
}

#undef MSG_BAD_ALIGN_TARGET
#undef MSG_ALIGN_SYNTAX
#undef ALIGN_OTHER
#undef ALIGN_FIND
#undef ALIGN_SYMBOLS
#undef ALIGN_PARSER
