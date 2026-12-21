// Parse primary expressions, string literals among them with their Shift JIS
// and EUC conversion, and a call's argument list.
#include "shcfrt_debug.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

#if SHC_RELEASE >= 5101
#define EP_LITERAL_LEN int
#define EP_LITERAL_LIMIT 0x7fff
#else
#define EP_LITERAL_LEN short
#define EP_LITERAL_LIMIT 0x200
#endif

#define EUC_SS2 0x8e
#define EUC_SS3 0x8f

// Make the implicit function's file-scope symbol, or its block's, an int
// object, once its name turns out not to be called.
#define RETYPE_IMPLICIT_GLOBAL()                                               \
    {                                                                          \
        g_impl_fn_global_sym->vttypep = alc_bty(SHCFRT_TYPE_BIT_INT);          \
        g_impl_fn_global_sym->vrflag2 &= (signed char)~VR2_HIDDEN;             \
        g_impl_fn_global_sym->vtnamec = SHCFRT_NAME_OBJECT;                    \
    }
#define RETYPE_IMPLICIT_LOCAL()                                                \
    {                                                                          \
        g_impl_fn_local_sym->vttypep = alc_bty(SHCFRT_TYPE_BIT_INT);           \
        g_impl_fn_local_sym->vtnamec = SHCFRT_NAME_OBJECT;                     \
    }

#if !defined(_MSC_VER)
// Downgrade an uncalled implicit function leaf to its int return type and
// release the synthetic function type references from build_ident_expr.
static void discard_implicit_function(shcfrt_expr *node)
{
    node->typep = node->typep->link.next_type;
    if (g_impl_fn_had_global == 0) {
        free_type_node(g_impl_fn_global_sym->vttypep);
    }
    free_type_node(g_impl_fn_local_sym->vttypep);
}
#endif

shcfrt_expr *SHC_CDECL parse_primary_expr(void)
{
    shcfrt_expr *expr;

    if (g_cur_tok->kind == SHCFRT_NAME) {
        expr = build_ident_expr();
        g_paren_ident_flag = 0;
    } else if (g_cur_tok->lit_kind != 0) {
        if (g_cur_tok->lit_kind != SHCFRT_STRING) {
            expr = build_const_lit_expr();
        } else {
            expr = build_string_lit_expr();
        }
        next_parser_tok();
    } else if (g_cur_tok->delim_kind == SHCFRT_LPAREN) {
        next_parser_tok();
        g_paren_ident_flag = 0;
        if (g_cur_tok->kind == SHCFRT_NAME) {
            g_paren_ident_flag = 1;
        }
        expr = parse_comma_expr();
        if (expr != 0) {
            if (g_cur_tok->delim_kind == SHCFRT_RPAREN) {
                next_parser_tok();
                // Before R13, a second ')', as in "if ((f))", skips the
                // refusal of an uncalled implicit function, and f stays an
                // extern function, tested by its address.
                if (g_cur_tok->delim_kind != SHCFRT_RPAREN &&
                    (expr->flags_01 & EXPR_PENDING_CALL) != 0) {
                    expr->flags_01 &= (unsigned char)~EXPR_PENDING_CALL;
                    if (g_cur_tok->delim_kind != SHCFRT_LPAREN) {
                        emit_diag_with_len_str(g_cur_tok->file_no,
                                               g_cur_tok->line_no,
                                               SHCFRT_MSG_UNDECLARED_NAME,
                                               g_cur_tok->text, g_cur_tok->len);
#if !defined(_MSC_VER)
                        discard_implicit_function(expr);
#endif
                        expr->tbtype = TB_INT;
                        if (g_impl_fn_had_global == 0) {
                            RETYPE_IMPLICIT_GLOBAL();
                        }
                        RETYPE_IMPLICIT_LOCAL();
                    } else if (g_impl_fn_had_global == 1) {
                        if (!types_compatible_decl(
                                g_impl_fn_global_sym->vttypep,
                                g_impl_fn_local_sym->vttypep)) {
                            emit_diag_by_file_id(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_HIDDEN_TYPE_MISMATCH, 0);
                        }
                    }
                }
            } else {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                free_expr_tree(0, expr);
                SHCFRT_SKIP_EXPR();
                expr = 0;
            }
        }
    } else {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        SHCFRT_SKIP_EXPR();
        expr = 0;
    }
    return expr;
}

shcfrt_expr *SHC_CDECL build_string_lit_expr(void)
{
    shcfrt_expr *node;
    shcfrt_type *arr_tp;
    short arr_tb;
    short sym_no;
    int conv_len SHCFRT_NATIVE_INIT(0);
    char *conv_ptr SHCFRT_NATIVE_INIT(0);
    int is_new;

    node = alloc_expr_node();
    node->op = AST_SYMBOL;
    if (g_cmn_info->strings_in_data == 1) {
        arr_tb = TB_ARRAY_ALIGN1;
    } else {
        arr_tb = TB_ARRAY_ALIGN1 | TB_CONST;
    }
    node->tbtype = (signed char)arr_tb;
    node->flags_01 |= EXPR_LVALUE | EXPR_STRING;
    arr_tp = alloc_type_node((int)arr_tb, alc_bty(SHCFRT_TYPE_BIT_CHAR));
    arr_tp->info_0c.tbelesz = 1;
    arr_tp->info_08.tbeleno = g_cur_tok->len;
    node->typep = arr_tp;
#if !defined(_MSC_VER)
    bind_literal_array_type(g_cur_tok->text, arr_tp);
#endif
    if (g_block_level == 0) {
        node->data.extra.flags.variable_mode = VRMODE_FILE_STATIC;
    } else {
        node->data.extra.flags.variable_mode = VRMODE_BLOCK_STATIC;
    }
    if ((g_expr_err_flags & SHCFRT_EXPR_INITIALIZER) != 0) {
        if (g_cmn_info->input_encoding ==
            (short)(signed char)g_cmn_info->output_encoding) {
            node->data.extra.string.length = (EP_LITERAL_LEN)g_cur_tok->len;
            node->data.value.ref.high.text = g_cur_tok->text;
        } else {
            node->data.value.ref.high.text = g_tok_buf_ptr;
            if (g_cmn_info->input_encoding != 0) {
                node->data.extra.string.length =
                    (EP_LITERAL_LEN)convert_sjis_to_euc(
                        (unsigned char *)g_tok_buf_ptr,
                        (unsigned char *)g_cur_tok->text, g_cur_tok->len,
                        g_cur_tok->file_no, g_cur_tok->line_no);
            } else {
                node->data.extra.string.length =
                    (EP_LITERAL_LEN)convert_euc_to_sjis(
                        (unsigned char *)g_tok_buf_ptr,
                        (unsigned char *)g_cur_tok->text, g_cur_tok->len,
                        g_cur_tok->file_no, g_cur_tok->line_no);
            }
            if (node->data.extra.string.length > EP_LITERAL_LIMIT) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_STRING_LITERAL_OVERFLOW, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
            g_tok_buf_ptr += node->data.extra.string.length;
        }
    } else {
        if (g_cmn_info->input_encoding ==
            (short)(signed char)g_cmn_info->output_encoding) {
            is_new = intern_str_lit(g_cur_tok->len, g_cur_tok->text,
#if SHC_RELEASE >= 5031
                                    effective_type(arr_tp), &sym_no);
#else
                                    (signed char)arr_tp->tbtype, &sym_no);
#endif
        } else {
            conv_ptr = g_tok_buf_ptr;
            if (g_cmn_info->input_encoding != 0) {
                conv_len = convert_sjis_to_euc(
                    (unsigned char *)g_tok_buf_ptr,
                    (unsigned char *)g_cur_tok->text, g_cur_tok->len,
                    g_cur_tok->file_no, g_cur_tok->line_no);
            } else {
                conv_len = convert_euc_to_sjis(
                    (unsigned char *)g_tok_buf_ptr,
                    (unsigned char *)g_cur_tok->text, g_cur_tok->len,
                    g_cur_tok->file_no, g_cur_tok->line_no);
            }
            if (conv_len > EP_LITERAL_LIMIT) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_STRING_LITERAL_OVERFLOW, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
            is_new = intern_str_lit(
#if SHC_RELEASE >= 5031
                conv_len, conv_ptr, effective_type(arr_tp), &sym_no);
#else
                conv_len, conv_ptr, (signed char)arr_tp->tbtype, &sym_no);
#endif
            g_tok_buf_ptr += conv_len;
        }
        node->data.value.variable.number = (int)sym_no;
        if (is_new != 0) {
            buf_write(g_init_stream, &sym_no, 2);
            if (g_cmn_info->input_encoding ==
                (short)(signed char)g_cmn_info->output_encoding) {
                put_istr(0, g_cur_tok->len, g_cur_tok->text);
            } else {
                put_istr(0, conv_len, conv_ptr);
            }
        }
    }
    return node;
}

shcfrt_expr *SHC_CDECL build_ident_expr(void)
{
    shcfrt_expr *node;
    shcfrt_type *fn_tp;

    if (g_cur_tok->sym.symbol != 0) {
        switch (g_cur_tok->sym.identifier->object.vtnamec) {
        case SHCFRT_NAME_OBJECT:
        case SHCFRT_NAME_UNDEFINED_FUNCTION:
            if (g_cur_tok->sym.symbol->vrsymtno == g_builtin_asm_sym_no) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_SYSTEM_IDENT_REDEFINED,
                                     g_cur_tok->text);
            }
            node = alloc_expr_node();
            node->op = AST_SYMBOL;
            node->typep = g_cur_tok->sym.symbol->vttypep;
#if SHC_RELEASE >= 5031
            node->tbtype = effective_type(node->typep);
#else
            node->tbtype = (signed char)node->typep->tbtype;
#endif
            node->data.value.variable.number =
                (int)g_cur_tok->sym.symbol->vrsymtno;
            node->data.extra.flags.variable_mode =
                g_cur_tok->sym.symbol->vrmode;
            node->data.value.variable.symbol = g_cur_tok->sym.symbol;
            // From R31 on, this marks the symbol used. The .sym writer warns
            // of a block's object left unmarked.
#if SHC_RELEASE >= 5031
            node->data.value.variable.symbol->vrflag3 |= VR3_USED;
#endif
            if (TB_BASE(node->tbtype) == TB_FUNCTION) {
                node->flags_01 |= EXPR_FUNCTION;
                g_cur_tok->sym.symbol->function_used = 1;
                if (find_pragma_intr_sym(g_cur_tok->text, g_cur_tok->len) !=
                    0) {
                    node->flags_01 |= EXPR_INTERRUPT_FN;
                }
            } else {
                node->flags_01 |= EXPR_LVALUE;
                if (!TB_IS_ARRAY(node->tbtype) &&
                    (node->tbtype & TB_CONST) == 0) {
                    node->flags_01 |= EXPR_MODIFIABLE;
                }
            }
            next_parser_tok();
            break;
        case SHCFRT_NAME_ENUMERATOR:
            node = alloc_expr_node();
            node->op = AST_CONSTANT;
            node->tbtype = TB_INT;
            node->data.value.integer =
                g_cur_tok->sym.identifier->enumerator.emmenbrc;
            next_parser_tok();
            break;
        default:
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_TYPEDEF_IN_EXPR, 0);
            SHCFRT_SKIP_EXPR();
            node = 0;
            break;
        }
    } else {
        g_impl_fn_had_global = 0;
        g_impl_fn_global_sym =
            (shcfrt_sym *)lookup_sym(g_cur_tok->hash, SHCFRT_FIND_GLOBAL,
                                     g_cur_tok->text, g_cur_tok->len, 1);
        if (g_impl_fn_global_sym != 0) {
            g_impl_fn_had_global = 1;
            g_impl_fn_local_sym = (shcfrt_sym *)insert_sym(
                g_cur_tok->hash, SHCFRT_BIND_LOCAL, g_cur_tok->text,
                g_cur_tok->len, SHCFRT_NAME_UNDEFINED_FUNCTION);
            g_cmn_info->symbol_count--;
            g_impl_fn_local_sym->vrsymtno = g_impl_fn_global_sym->vrsymtno;
            g_impl_fn_local_sym->vrmode = VRMODE_EXTERN;
            fn_tp = alloc_type_node(TB_FUNCTION, alc_bty(SHCFRT_TYPE_BIT_INT));
            fn_tp->tbflag |= TF_DERIVED;
            g_impl_fn_local_sym->vttypep = fn_tp;
            fn_tp->tbrefcnt++;
            g_impl_fn_local_sym->vtfileno = g_cur_tok->file_no;
            g_impl_fn_local_sym->vtlineno = g_cur_tok->line_no;
            g_impl_fn_local_sym->vtlistno = (short)g_cur_tok->list_no;
            g_impl_fn_local_sym->vrflag2 |= VR2_NO_RECORD;
            node = alloc_expr_node();
            node->op = AST_SYMBOL;
            node->typep = fn_tp;
#if SHC_RELEASE >= 5031
            node->tbtype = effective_type(fn_tp);
#else
            node->tbtype = (signed char)fn_tp->tbtype;
#endif
            node->data.value.variable.number =
                (int)g_impl_fn_local_sym->vrsymtno;
            node->data.value.variable.symbol = g_impl_fn_local_sym;
            node->data.extra.flags.variable_mode = VRMODE_EXTERN;
            node->flags_01 |= EXPR_FUNCTION;
            next_parser_tok();
            if (g_cur_tok->delim_kind != SHCFRT_LPAREN) {
#if SHC_RELEASE < 5113
                if (g_cur_tok->delim_kind == SHCFRT_RPAREN &&
                    g_paren_ident_flag == 1) {
                    node->flags_01 |= EXPR_PENDING_CALL;
                } else
#endif
                {
                    emit_diag_with_len_str(
                        g_cur_tok->file_no, g_cur_tok->line_no,
                        SHCFRT_MSG_UNDECLARED_NAME,
                        g_impl_fn_local_sym->vtnamsp->name_ptr,
                        (int)g_impl_fn_local_sym->vtnamsp->name_len);
#if !defined(_MSC_VER)
                    discard_implicit_function(node);
#endif
                    RETYPE_IMPLICIT_LOCAL();
                    node->tbtype = TB_INT;
                }
            } else if (!types_compatible_decl(g_impl_fn_global_sym->vttypep,
                                              g_impl_fn_local_sym->vttypep)) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_HIDDEN_TYPE_MISMATCH, 0);
            }
            if (TB_BASE(node->tbtype) == TB_FUNCTION) {
                emit_dbg_sym_record(g_impl_fn_local_sym);
            }
        } else {
            fn_tp = alloc_type_node(TB_FUNCTION, alc_bty(SHCFRT_TYPE_BIT_INT));
            fn_tp->tbflag |= TF_DERIVED;
            g_impl_fn_local_sym = (shcfrt_sym *)insert_sym(
                g_cur_tok->hash, SHCFRT_BIND_LOCAL, g_cur_tok->text,
                g_cur_tok->len, SHCFRT_NAME_UNDEFINED_FUNCTION);
            g_impl_fn_local_sym->vrmode = VRMODE_EXTERN;
            g_impl_fn_local_sym->vttypep = fn_tp;
            fn_tp->tbrefcnt++;
            g_impl_fn_local_sym->vtfileno = g_cur_tok->file_no;
            g_impl_fn_local_sym->vtlineno = g_cur_tok->line_no;
            g_impl_fn_local_sym->vtlistno = (short)g_cur_tok->list_no;
            g_impl_fn_local_sym->vrflag2 |= VR2_NO_RECORD;
            g_cmn_info->symbol_count--;
            g_impl_fn_global_sym = (shcfrt_sym *)insert_sym(
                g_cur_tok->hash, SHCFRT_BIND_GLOBAL, g_cur_tok->text,
                g_cur_tok->len, SHCFRT_NAME_UNDEFINED_FUNCTION);
            g_impl_fn_global_sym->vrmode = VRMODE_EXTERN;
            g_impl_fn_global_sym->vttypep = fn_tp;
            fn_tp->tbrefcnt++;
            g_impl_fn_global_sym->vtfileno = g_cur_tok->file_no;
            g_impl_fn_global_sym->vtlineno = g_cur_tok->line_no;
            g_impl_fn_global_sym->vtlistno = (short)g_cur_tok->list_no;
            g_impl_fn_global_sym->vrflag2 |= VR2_HIDDEN;
            node = alloc_expr_node();
            node->op = AST_SYMBOL;
            node->typep = fn_tp;
#if SHC_RELEASE >= 5031
            node->tbtype = effective_type(fn_tp);
#else
            node->tbtype = (signed char)fn_tp->tbtype;
#endif
            node->data.value.variable.number =
                (int)g_impl_fn_local_sym->vrsymtno;
            node->data.value.variable.symbol = g_impl_fn_local_sym;
            node->data.extra.flags.variable_mode = VRMODE_EXTERN;
            next_parser_tok();
            if (g_cur_tok->delim_kind != SHCFRT_LPAREN) {
#if SHC_RELEASE < 5113
                if (g_cur_tok->delim_kind == SHCFRT_RPAREN &&
                    g_paren_ident_flag == 1) {
                    node->flags_01 |= EXPR_PENDING_CALL;
                } else
#endif
                {
                    emit_diag_with_len_str(
                        g_cur_tok->file_no, g_cur_tok->line_no,
                        SHCFRT_MSG_UNDECLARED_NAME,
                        g_impl_fn_local_sym->vtnamsp->name_ptr,
                        (int)g_impl_fn_local_sym->vtnamsp->name_len);
#if !defined(_MSC_VER)
                    discard_implicit_function(node);
#endif
                    RETYPE_IMPLICIT_GLOBAL();
                    RETYPE_IMPLICIT_LOCAL();
                    node->tbtype = TB_INT;
                }
            }
            if (TB_BASE(node->tbtype) == TB_FUNCTION) {
                emit_dbg_sym_record(g_impl_fn_local_sym);
            }
        }
    }
    return node;
}

shcfrt_expr *SHC_CDECL build_const_lit_expr(void)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_CONSTANT;
    node->tbtype = (signed char)g_cur_tok->const_type;
    if (TB_IS_INTEGER(node->tbtype)) {
        node->data.value.integer = g_cur_tok->int_val;
#if SHC_RELEASE >= 5101
    } else if (node->tbtype == TB_DOUBLE ||
               g_cmn_info->fpu_precision == SHCFRT_PRECISION_DOUBLE) {
        // Under -fpu=double a float literal holds an 8-byte double. Native
        // R01's lexer writes only a float constant's first 4 bytes. The
        // token's other 4 are zero, as are the original R01's in the
        // node.
        c_memmove(&node->data, g_cur_tok->fp.bytes, 8);
#endif
    } else if (node->tbtype == TB_FLOAT) {
        c_memmove(&node->data, g_cur_tok->fp.bytes, 4);
#if SHC_RELEASE < 5101
    } else if (node->tbtype == TB_DOUBLE) {
        c_memmove(&node->data, g_cur_tok->fp.bytes, 8);
#endif
    } else if (node->tbtype == TB_LDOUBLE) {
        c_memmove(&node->data, g_cur_tok->fp.bytes, 12);
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_FLOAT_CONSTANT, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
    return node;
}

shcfrt_expr *SHC_CDECL parse_arg_list(shcfrt_expr *arg_root)
{
    shcfrt_expr *res;
    signed char count;

    count = 0;
    do {
        if (count != 0) {
            next_parser_tok();
        }
        res = parse_assign_expr();
        if (res != 0) {
            // A pending name that ends the list isn't called.
            if (g_cur_tok->delim_kind == SHCFRT_RPAREN &&
                (res->flags_01 & EXPR_PENDING_CALL) != 0) {
                res->flags_01 &= (unsigned char)~EXPR_PENDING_CALL;
                emit_diag_with_len_str(
                    g_cur_tok->file_no, g_cur_tok->line_no,
                    SHCFRT_MSG_UNDECLARED_NAME,
                    g_impl_fn_local_sym->vtnamsp->name_ptr,
                    (int)g_impl_fn_local_sym->vtnamsp->name_len);
#if !defined(_MSC_VER)
                discard_implicit_function(res);
#endif
                res->tbtype = TB_INT;
                if (g_impl_fn_had_global == 0) {
                    RETYPE_IMPLICIT_GLOBAL();
                }
                RETYPE_IMPLICIT_LOCAL();
            }
            res = check_and_attach_arg(arg_root, res, count);
            if (res != 0) {
                count++;
            } else {
                free_expr_tree(0, arg_root);
            }
        } else {
            // res is 0 already. The originals store it again. Without the
            // store, VC4.1 emits 362 bytes instead of 366, and 128 of VC6's
            // 358 bytes differ.
            res = 0;
        }
    } while (g_cur_tok->delim_kind == SHCFRT_COMMA &&
             count <= SHCFRT_MAX_FUNC_PARAMS && res != 0);
    if (count > SHCFRT_MAX_FUNC_PARAMS) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_MAX_FUNC_PARAMS, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    } else if (res != 0 &&
               (arg_root->data.value.arguments.function_type->info_08.fn
                    .tbfunflg &
                FN_PROTOTYPE) != 0 &&
               res->data.value.arguments.prototype != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_ARGUMENT_COUNT, 0);
    }
    return res;
}

char *SHC_CDECL format_arg_index(int n)
{
    short len;
    short i;
    short j;
    char tmp;

    if (n <= 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_ARG_INDEX, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
    len = 0;
    while (n > 0) {
        g_arg_idx_buf[len] = (char)(n % 10 + '0');
        n /= 10;
        len++;
    }
    i = 0;
    j = (short)(len - 1);
    while (i < j) {
        tmp = g_arg_idx_buf[i];
        g_arg_idx_buf[i] = g_arg_idx_buf[j];
        g_arg_idx_buf[j] = tmp;
        i++;
        j--;
    }
    g_arg_idx_buf[len] = '\0';
    return g_arg_idx_buf;
}

int SHC_CDECL classify_euc_char(unsigned char *s)
{
    int kind;

    kind = 0;
    if (s[0] <= 0x7f) {
        kind = 1;
    } else if (s[0] == EUC_SS2) {
        if (s[1] >= 0xa1 && s[1] <= 0xdf) {
            kind = 2;
        }
    } else if (s[0] >= 0xa1 && s[0] <= 0xfe) {
        if (s[1] >= 0xa1 && s[1] <= 0xfe) {
            kind = 3;
        }
    } else if (s[0] == EUC_SS3) {
        kind = 4;
    }
    return kind;
}

int SHC_CDECL convert_euc_to_sjis(unsigned char *dst, unsigned char *src,
                                  int len, int file_no, int line_no)
{
    int out_len;
    int step;
    int mb_len;
    unsigned char c1;
    unsigned char c2;
    char hex_buf[8];

    out_len = 0;
    while (len != 0) {
        switch (classify_euc_char(src)) {
        case 1:
            dst[0] = src[0];
            step = 1;
            break;
        case 2:
            dst[0] = src[1];
            step = 1;
            break;
        case 3:
            c1 = (unsigned char)(src[0] + 0x80);
            c2 = (unsigned char)(src[1] + 0x80);
            dst[0] =
                (unsigned char)(((c1 + 1) >> 1) + (c1 < 0x5f ? 0x70 : 0xb0));
            dst[1] =
                (unsigned char)(c2 + ((c1 % 2) != 0 ? (c2 > 0x5f ? 0x20 : 0x1f)
                                                    : 0x7e));
            step = 2;
            break;
        default:
            dst[0] = ' ';
            step = 1;
            mb_len = get_mb_char_bytes(src[0]);
            switch (mb_len) {
            case 3:
                format_byte_hex((const char *)src + 2, hex_buf + 4);
                // FALLTHROUGH
            case 2:
                format_byte_hex((const char *)src + 1, hex_buf + 2);
                // FALLTHROUGH
            case 1:
                format_byte_hex((const char *)src, hex_buf);
                break;
            }
            hex_buf[mb_len * 2] = '\0';
            emit_diag_by_file_id((short)file_no, (unsigned short)line_no,
                                 SHCFRT_MSG_INVALID_MULTIBYTE, hex_buf);
            break;
        }
        out_len += step;
        dst += step;
        // The originals measure the character twice. With one call's result
        // kept in mb_len, VC4.1 emits 332 bytes instead of 345. Under VC6, 46
        // of 364 bytes differ.
        len -= get_mb_char_bytes(src[0]);
        src += get_mb_char_bytes(src[0]);
    }
    return out_len;
}

int SHC_CDECL classify_sjis_char(unsigned char *s)
{
    int kind;

    kind = 0;
    if (s[0] <= 0x7f) {
        kind = 1;
    } else if (s[0] >= 0xa1 && s[0] <= 0xdf) {
        kind = 2;
    } else if ((s[0] >= 0x81 && s[0] <= 0x9f) ||
               (s[0] >= 0xe0 && s[0] <= 0xef)) {
        if (s[1] >= 0x40 && s[1] <= 0xfc && s[1] != 0x7f) {
            kind = 3;
        }
    }
    return kind;
}
