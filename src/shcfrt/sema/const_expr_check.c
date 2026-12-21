// Section-scoped string-literal pooling, constant-expression AST predicates,
// address/dereference pair cancellation, and predefined macro startup.
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

int SHC_CDECL intern_str_lit(short len, const char *str, short type_byte,
                             short *out_sym_no)
{
    int is_new;
    unsigned int hash;
    short sec_no;
    short sym_no;
    int cstr_len;

    is_new = 0;
    sec_no = g_cur_secno;
    if (g_cmn_info->strings_in_data == 0) {
        hash = hash_string_lit(str, len);
        sym_no = find_str_lit_pool(len, str, hash, sec_no);
        if (sym_no == 0) {
            g_cmn_info->label_count++;
            if (g_cmn_info->label_count > SHCFRT_MAX_LABEL_ID) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_TOO_MANY_LABELS, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
            cstr_len = 0;
            while (str[cstr_len] != '\0') {
                cstr_len++;
            }
            emit_string_lit_rec(g_cmn_info->label_count, type_byte, len,
                                cstr_len + 1);
            sym_no = (short)g_cmn_info->symbol_count;
            insert_string_lit(sym_no, g_cmn_info->label_count, sec_no, len, str,
                              hash);
            is_new = 1;
        }
    } else {
        g_cmn_info->label_count++;
        if (g_cmn_info->label_count > SHCFRT_MAX_LABEL_ID) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_TOO_MANY_LABELS, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        cstr_len = 0;
        while (str[cstr_len] != '\0') {
            cstr_len++;
        }
        emit_string_lit_rec(g_cmn_info->label_count, type_byte, len,
                            cstr_len + 1);
        sym_no = (short)g_cmn_info->symbol_count;
        is_new = 1;
    }

    *out_sym_no = sym_no;
    return is_new;
}

void SHC_CDECL insert_string_lit(short sym_no, int label_no, short sec_no,
                                 short len, const char *str, unsigned int hash)
{
    shcfrt_string_node *entry;
    shcfrt_string_node *cur;

    entry = (shcfrt_string_node *)stock_malloc(sizeof(*entry));
    if (entry == 0) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    entry->str = (char *)stock_malloc((unsigned int)len);
    if (entry->str == 0) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    c_memmove(entry->str, str, (unsigned int)len);
    entry->str[len - 1] = '\0';
    entry->sym_no = sym_no;
    entry->label_no = (short)label_no;
    entry->sec_no = sec_no;
    entry->len = len;
    entry->next = 0;
    if (g_str_hash_tbl[hash] != 0) {
        cur = g_str_hash_tbl[hash];
        while (cur->next != 0) {
            cur = cur->next;
        }
        cur->next = entry;
    } else {
        g_str_hash_tbl[hash] = entry;
    }
}

unsigned int SHC_CDECL hash_string_lit(const char *str, int len)
{
    unsigned int sum;
    int i;

    sum = 0;
    for (i = 1; i <= len; i++) {
        sum += (unsigned int)(unsigned char)*str++ * (unsigned int)i;
    }
    return sum % SHCFRT_STRING_BUCKETS;
}

// has_no_side_effects, check_int_const_nodes and is_const_cond_expr step
// node to its sibling before they pass it on. VC6 builds their originals
// only with that step. With node->next_sib passed, 2 bytes of each function
// differ. VC4.1 builds either.
int SHC_CDECL has_no_side_effects(shcfrt_expr *node)
{
    short ok;

    ok = 1;
    if (node != 0) {
        if (ast_count_children(node) != 0) {
            if (node->op == AST_CALL ||
                (node->op >= AST_PRE_INC && node->op <= AST_POST_DEC) ||
                node->op == AST_COMMA ||
                (node->op >= AST_ADD_ASSIGN && node->op <= AST_ASSIGN)) {
                ok = 0;
            }
        }
        if (ok != 0) {
            ok = (short)has_no_side_effects(node->first_child);
            if (ok != 0) {
                node = node->next_sib;
                ok = (short)has_no_side_effects(node);
            }
        }
    }
    return (int)ok;
}

int SHC_CDECL check_int_const_expr(shcfrt_expr *node)
{
    short ok;

    ok = (short)has_no_side_effects(node);
    if (ok != 0) {
        ok = (short)check_int_const_nodes(node);
    }
    return (int)ok;
}

int SHC_CDECL check_int_const_nodes(shcfrt_expr *node)
{
    short ok;

    ok = 1;
    if (node != 0) {
        if (ast_count_children(node) != 0) {
            if (node->op == AST_MEMBER || node->op == AST_BIT_FIELD ||
                node->op == AST_ADDRESS || node->op == AST_DEREF ||
                (node->op == AST_CAST && !TB_IS_INTEGER(node->tbtype))) {
                ok = 0;
            }
        } else {
            if (node->op != AST_CONSTANT || !TB_IS_INTEGER(node->tbtype)) {
                ok = 0;
            }
        }
        if (ok != 0) {
            ok = (short)check_int_const_nodes(node->first_child);
            if (ok != 0) {
                node = node->next_sib;
                ok = (short)check_int_const_nodes(node);
            }
        }
    }
    return (int)ok;
}

void SHC_CDECL strip_addr_deref_pairs(shcfrt_expr **node_ptr)
{
    shcfrt_expr *child;
    shcfrt_expr *sibling;
    shcfrt_expr *inner;

    if (*node_ptr != 0) {
        child = (*node_ptr)->first_child;
        if (child != 0) {
            while (((*node_ptr)->op == AST_ADDRESS && child->op == AST_DEREF) ||
                   ((*node_ptr)->op == AST_DEREF && child->op == AST_ADDRESS)) {
                inner = child->first_child;
                if (ast_unlink_splice_node(*node_ptr) == -1) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_SPLICE_FAILED, 0);
                    fatal_exit(SHC_STAGE_STATUS_INTERNAL);
                } else if (ast_unlink_splice_node(child) == -1) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_CHILD_SPLICE_FAILED, 0);
                    fatal_exit(SHC_STAGE_STATUS_INTERNAL);
                } else {
                    *node_ptr = inner;
                    child = (*node_ptr)->first_child;
                }
            }
        }
        strip_addr_deref_pairs(&child);
        sibling = (*node_ptr)->next_sib;
        strip_addr_deref_pairs(&sibling);
    }
}

int SHC_CDECL check_init_const_expr(shcfrt_expr **node_ptr)
{
    short ok;

    ok = (short)has_no_side_effects(*node_ptr);
    if (ok != 0) {
        strip_addr_deref_pairs(node_ptr);
        g_in_addr_of = 0;
#if SHC_RELEASE >= 5104
        ok = (short)check_const_addr_expr(*node_ptr);
#else
        ok = (short)check_init_const_nodes(*node_ptr);
#endif
    }
    return (int)ok;
}

#if SHC_RELEASE < 5104
int SHC_CDECL check_init_const_nodes(shcfrt_expr *node)
{
    short saved_in_addr;
    short ok;

    ok = 1;
    saved_in_addr = g_in_addr_of;
    if (node != 0) {
        if (ast_count_children(node) != 0) {
            if (node->op == AST_BIT_FIELD) {
                ok = 0;
            } else if (node->op == AST_MEMBER) {
                if (!TB_IS_ARRAY(node->tbtype) && g_in_addr_of == 0) {
                    if (!TB_IS_RECORD(node->tbtype) || node->parent == 0 ||
                        node->parent->op != AST_MEMBER) {
                        ok = 0;
                    }
                }
            } else if (node->op == AST_ADDRESS) {
                g_in_addr_of = 1;
            } else if (node->op == AST_DEREF) {
                if (!TB_IS_ARRAY(node->tbtype)) {
                    if (!TB_IS_ARRAY(node->first_child->tbtype) &&
                        TB_BASE(node->first_child->tbtype) != TB_FUNCTION) {
                        g_in_addr_of = 0;
                    }
                    if (TB_BASE(node->tbtype) != TB_FUNCTION &&
                        (!TB_IS_RECORD(node->tbtype) || node->parent == 0 ||
                         node->parent->op != AST_MEMBER)) {
                        ok = 0;
                    }
                }
            }
        } else if (node->op == AST_SYMBOL) {
            if (TB_BASE(node->tbtype) != TB_FUNCTION) {
                if (node->data.extra.flags.variable_mode < VRMODE_GLOBAL ||
                    node->data.extra.flags.variable_mode >
                        VRMODE_BLOCK_STATIC) {
                    ok = 0;
                } else if (!TB_IS_ARRAY(node->tbtype) &&
                           (!TB_IS_RECORD(node->tbtype) || node->parent == 0 ||
                            node->parent->op != AST_MEMBER) &&
                           g_in_addr_of == 0) {
                    ok = 0;
                }
            }
        }
        if (ok != 0) {
            ok = (short)check_init_const_nodes(node->first_child);
            if (ok != 0) {
                ok = (short)check_init_const_nodes(node->next_sib);
            }
        }
    }
    g_in_addr_of = saved_in_addr;
    return (int)ok;
}
#endif

int SHC_CDECL is_const_cond_expr(shcfrt_expr *node)
{
    short ok;

    ok = 1;
    if (node != 0) {
        if (ast_count_children(node) == 0 && node->op != AST_CONSTANT) {
            ok = 0;
        }
        if (ok != 0) {
            ok = (short)is_const_cond_expr(node->first_child);
            if (ok != 0) {
                node = node->next_sib;
                ok = (short)is_const_cond_expr(node);
            }
        }
    }
    return (int)ok;
}

void SHC_CDECL init_predefined_macros(void)
{
    int i;
    shcfrt_macro *sym;
    shc_cmn_str_node *opt;
    char *p;
    char *val_start;
    char *copied;
    int name_len;
    int val_len;
    int h;
    unsigned char dup_err;

    // Predefined macros point body at their g_predef_macros entry so macro
    // dispatch can identify which predefined macro is expanding.
    g_macro_tok = &g_macro_tok_storage;
    for (i = 0; i <= 4; i++) {
        name_len = g_predef_macros[i].len;
        copied = alloc_aligned_copy(name_len, g_predef_macros[i].name);
        sym =
            (shcfrt_macro *)insert_sym(hash_ident_name(copied, name_len),
                                       SHCFRT_BIND_MACRO, copied, name_len, 0);
        sym->subkind = SHCFRT_MACRO_PREDEFINED;
        sym->body = g_predef_macros[i].name;
        sym->body_len = (short)name_len;
        sym->param_cnt = 0;
    }
    for (opt = g_cmn_info->macro_options; opt != 0; opt = opt->next) {
        p = opt->str;
        name_len = 0;
        while (*p != '\0' && *p != '=') {
            p++;
            name_len++;
        }
        if (name_len != 0) {
            if (name_len > SHCFRT_MACRO_NAME_LIMIT) {
                name_len = SHCFRT_MACRO_NAME_LIMIT;
            }
            h = hash_ident_name(opt->str, name_len);
            sym = (shcfrt_macro *)lookup_sym(
                h, SHCFRT_FIND_MACRO | SHCFRT_FIND_KEYWORD, opt->str, name_len,
                0);
            dup_err = 0;
            if (sym != 0) {
                if (sym->kind == SHCFRT_BIND_MACRO) {
                    if (sym->subkind == SHCFRT_MACRO_PREDEFINED) {
                        report_cmn_message("", 0, SHCFRT_MSG_RESERVED_MACRO, 0);
                        dup_err = 1;
                    }
                } else if (sym->attr_0b == SHCFRT_DIR_DEFINED) {
                    report_cmn_message("", 0, SHCFRT_MSG_RESERVED_MACRO, 0);
                    dup_err = 1;
                }
            }
            if (dup_err == 0) {
                copied = alloc_aligned_copy(name_len, opt->str);
                sym = (shcfrt_macro *)insert_sym(
                    hash_ident_name(copied, name_len), SHCFRT_BIND_MACRO,
                    copied, name_len, 0);
                if (*p == '=') {
                    p++;
                    val_len = 0;
                    val_start = p;
                    while (*p != '\0') {
                        p++;
                        val_len++;
                    }
                    if (val_len != 0) {
                        sym->subkind = SHCFRT_MACRO_OBJECT;
                        sym->body =
                            (char *)stock_malloc((unsigned int)(val_len + 1));
                        if (sym->body == 0) {
                            report_cmn_message("", 0, SHC_MSG_MEMORY_OVERFLOW,
                                               0);
                            fatal_exit(SHC_STAGE_STATUS_FATAL);
                        }
                        strcpy(sym->body, val_start);
                    } else {
                        sym->subkind = SHCFRT_MACRO_EMPTY;
                        sym->body = 0;
                    }
                    sym->body_len = (short)val_len;
                } else {
                    sym->subkind = SHCFRT_MACRO_EMPTY;
                    sym->body = 0;
                    sym->body_len = 0;
                }
                sym->param_cnt = 0;
            }
        }
    }
}
