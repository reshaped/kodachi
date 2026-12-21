// Parse cast and unary expressions and build their nodes.
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

#define POINTER_SIZE 4

#if !defined(_MSC_VER)
// Whether expr is a variable's leaf with its symbol. In a constant
// initializer, a string literal's leaf holds the literal's text where the
// symbol would be. The native build refuses that leaf, and the originals
// before R31 don't, as build_addr_expr notes.
static int has_symbol(shcfrt_expr *expr)
{
    return expr->op == AST_SYMBOL && (expr->flags_01 & EXPR_STRING) == 0 &&
           expr->data.value.variable.symbol != 0;
}
#else
#define has_symbol(expr)                                                       \
    ((expr)->op == AST_SYMBOL && (expr)->data.value.variable.symbol != 0)
#endif

shcfrt_expr *SHC_CDECL parse_cast_expr(void)
{
    shcfrt_type *tp;
    shcfrt_expr *expr;

    if (g_cur_tok->delim_kind != SHCFRT_LPAREN) {
        return parse_unary_expr();
    }
    next_parser_tok();
    if (g_cur_tok->type_spec == 0) {
        unget_parser_tok();
        return parse_unary_expr();
    }
    tp = type_name();
    if (tp != 0) {
        if (g_cur_tok->delim_kind == SHCFRT_RPAREN) {
            next_parser_tok();
            expr = parse_cast_expr();
            if (expr != 0) {
                expr = build_cast_expr(tp, expr);
            }
            return expr;
        }
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        // This is SHCFRT_SKIP_EXPR spelled as an if chain, here and in
        // parse_unary_expr. From the macro's one condition, VC4.1 changes R10's
        // and R26's build_deref_expr and two builders after it.
        while (g_cur_tok->delim_kind != SHCFRT_SEMICOLON) {
            if (g_cur_tok->delim_kind == SHCFRT_LBRACE ||
                g_cur_tok->delim_kind == SHCFRT_RBRACE) {
                break;
            }
            if (g_cur_tok->stmt_kw != 0) {
                break;
            }
            if (g_cur_tok->eof_flag == -1) {
                break;
            }
            next_parser_tok();
        }
        // VC4.1 builds the originals only with a separate return here and in
        // parse_unary_expr. With the later return, it emits 207 bytes instead
        // of 212, and 589 instead of 597 in parse_unary_expr. VC6 builds
        // either.
        return 0;
    }
    return 0;
}

// build_deref_expr stands before parse_unary_expr, though the image holds it
// after build_unary_plus_minus_expr. After parse_unary_expr, VC4.1 swaps ESI
// and EDI through R10's and R26's build_deref_expr.
shcfrt_expr *SHC_CDECL build_deref_expr(shcfrt_expr *expr)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_DEREF;
    switch (TB_BASE(expr->tbtype)) {
    case TB_POINTER:
        if (!is_void_ptr_expr(expr)) {
            node->typep = expr->typep->link.next_type;
#if SHC_RELEASE >= 5031
            node->tbtype = effective_type(node->typep);
#else
            node->tbtype = (signed char)node->typep->tbtype;
#endif
            if (TB_BASE(node->tbtype) != TB_FUNCTION) {
                node->flags_01 |= EXPR_LVALUE;
                if (!TB_IS_ARRAY(node->tbtype) &&
                    (node->tbtype & TB_CONST) == 0) {
                    node->flags_01 |= EXPR_MODIFIABLE;
                }
                if (TB_IS_RECORD(node->tbtype) &&
                    get_struct_members(node->typep) == 0) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_INCOMPLETE_TAG_USE, 0);
                    node->tbtype = TB_INT;
                }
            } else {
                node->flags_01 |= EXPR_FUNCTION;
            }
            link_ast_children(1, node, expr, 0, 0);
        } else {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_DEREF_POINTER, 0);
            node = expr;
        }
        break;
    case TB_ARRAY_ALIGN1:
    case TB_ARRAY_ALIGN2:
    case TB_ARRAY_ALIGN4:
        node->typep = expr->typep->link.next_type;
#if SHC_RELEASE >= 5031
        {
            unsigned int type = ((unsigned char)expr->tbtype & 3U) |
                                (unsigned char)effective_type(node->typep);
            node->tbtype = (signed char)type;
        }
#else
        node->tbtype =
            (signed char)((expr->tbtype & TB_QUAL_MASK) | node->typep->tbtype);
#endif
        node->flags_01 |= EXPR_LVALUE;
        if (!TB_IS_ARRAY(node->tbtype) && (node->tbtype & TB_CONST) == 0) {
            node->flags_01 |= EXPR_MODIFIABLE;
        }
        if (TB_IS_RECORD(node->tbtype) &&
            get_struct_members(node->typep) == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_INCOMPLETE_TAG_USE, 0);
            node->tbtype = TB_INT;
        }
        link_ast_children(1, node, expr, 0, 0);
        break;
    case TB_FUNCTION:
        expr->flags_01 |= EXPR_FUNCTION;
        node = expr;
        break;
    default:
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_DEREF_POINTER, 0);
        node = expr;
        break;
    }
    return node;
}

shcfrt_expr *SHC_CDECL parse_unary_expr(void)
{
    signed char op;
    shcfrt_expr *expr SHCFRT_NATIVE_INIT(0);
    shcfrt_type *tp;

    if ((g_cur_tok->unary_flags & SHCFRT_UNARY_PREFIX) == 0) {
        return parse_postfix_expr();
    }
    switch ((signed char)g_cur_tok->punct_op) {
    case SHCFRT_PUNCT_INC:
    case SHCFRT_PUNCT_DEC:
        op = (signed char)g_cur_tok->punct_op;
        next_parser_tok();
        expr = parse_unary_expr();
        if (expr != 0) {
            return build_inc_dec_expr(op, expr);
        }
        break;
    case SHCFRT_PUNCT_STAR:
        next_parser_tok();
        expr = parse_cast_expr();
        if (expr != 0) {
            return build_deref_expr(expr);
        }
        break;
    case SHCFRT_PUNCT_AMP:
        next_parser_tok();
        expr = parse_cast_expr();
        if (expr != 0) {
            return build_addr_expr(expr);
        }
        break;
    case SHCFRT_PUNCT_SIZEOF:
        next_parser_tok();
        if (g_cur_tok->delim_kind != SHCFRT_LPAREN) {
            expr = parse_unary_expr();
            if (expr != 0) {
                expr = build_sizeof_expr(expr);
            }
            break;
        }
        next_parser_tok();
        if (g_cur_tok->type_spec != 0) {
            tp = type_name();
            if (tp != 0) {
                if (g_cur_tok->delim_kind == SHCFRT_RPAREN) {
                    next_parser_tok();
                    return build_sizeof_type(tp);
                }
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                while (g_cur_tok->delim_kind != SHCFRT_SEMICOLON) {
                    if (g_cur_tok->delim_kind == SHCFRT_LBRACE ||
                        g_cur_tok->delim_kind == SHCFRT_RBRACE) {
                        break;
                    }
                    if (g_cur_tok->stmt_kw != 0) {
                        break;
                    }
                    if (g_cur_tok->eof_flag == -1) {
                        break;
                    }
                    next_parser_tok();
                }
                return 0;
            }
            return 0;
        }
        unget_parser_tok();
        expr = parse_unary_expr();
        if (expr != 0) {
            expr = build_sizeof_expr(expr);
        }
        break;
    case SHCFRT_PUNCT_NOT:
        next_parser_tok();
        expr = parse_cast_expr();
        if (expr != 0) {
            return build_lnot_expr(expr);
        }
        break;
    case SHCFRT_PUNCT_COMPLEMENT:
        next_parser_tok();
        expr = parse_cast_expr();
        if (expr != 0) {
            return build_bnot_expr(expr);
        }
        break;
    case SHCFRT_PUNCT_PLUS:
    case SHCFRT_PUNCT_MINUS:
        op = (signed char)g_cur_tok->punct_op;
        next_parser_tok();
        expr = parse_cast_expr();
        if (expr != 0) {
            return build_unary_plus_minus_expr(op, expr);
        }
        break;
    default:
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_UNARY_OP, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        return expr;
    }
    return expr;
}

// build_cast_expr follows parse_unary_expr, though the image holds it before.
// Before parse_unary_expr, VC4.1 swaps EBX and EDI through R10's and R26's
// build_cast_expr. EXPR_TBTYPE reads a type code as an unsigned char, from
// which VC4.1 keeps the code in AL across the calls as the originals do.
#define EXPR_TBTYPE(e) (*(unsigned char *)&(e)->tbtype)
shcfrt_expr *SHC_CDECL build_cast_expr(shcfrt_type *dst_tp, shcfrt_expr *expr)
{
    unsigned char child_kind;
    signed char dst_kind;
    shcfrt_expr *child;

    dst_kind = (signed char)dst_tp->tbtype;
    // The first test admits arrays and a later test rejects them, as in
    // the originals. With TB_BASE(dst_kind) < TB_FUNCTION alone, VC4.0 and
    // VC4.1 emit 35 to 37 fewer bytes. VC6 emits 464 instead of 476.
    if ((TB_BASE(dst_kind) <= TB_FUNCTION || TB_IS_ARRAY(dst_kind)) &&
        TB_BASE(dst_kind) != TB_FUNCTION && !TB_IS_ARRAY(dst_kind) &&
        (TB_BASE(EXPR_TBTYPE(expr)) <= TB_FUNCTION ||
         TB_IS_ARRAY(EXPR_TBTYPE(expr)))) {
        if (TB_IS_FLOATING(dst_kind) &&
            is_pointer_or_array_type((signed char)EXPR_TBTYPE(expr))) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_FLOAT_CAST, 0);
        } else {
            expr = insert_type_cast_expr(dst_tp, expr);
            child = expr->first_child;
            child_kind = EXPR_TBTYPE(child);
            if (TB_BASE(child_kind) != TB_FUNCTION &&
                !TB_IS_ARRAY(child_kind)) {
                if ((is_pointer_or_array_type(
                         (signed char)EXPR_TBTYPE(child)) &&
                     is_pointer_or_array_type(
                         (signed char)EXPR_TBTYPE(expr))) ||
                    (((TB_IS_INTEGER(EXPR_TBTYPE(child)) &&
                       is_pointer_or_array_type(
                           (signed char)EXPR_TBTYPE(expr))) ||
                      (is_pointer_or_array_type(
                           (signed char)EXPR_TBTYPE(child)) &&
                       TB_IS_INTEGER(EXPR_TBTYPE(expr))) ||
                      (TB_IS_INTEGER(EXPR_TBTYPE(child)) &&
                       TB_IS_INTEGER(EXPR_TBTYPE(expr))) ||
                      (TB_IS_FLOATING(EXPR_TBTYPE(child)) &&
                       TB_IS_FLOATING(EXPR_TBTYPE(expr)))) &&
                     child->typep != 0 &&
#if SHC_RELEASE >= 5031
                     (((unsigned char)effective_type(child->typep) ^
                       EXPR_TBTYPE(child)) &
                      0xf8) == 0 &&
#else
                     ((child->typep->tbtype ^ EXPR_TBTYPE(child)) & 0xf8) ==
                         0 &&
#endif
                     get_type_size(child->typep) ==
                         get_type_size(expr->typep))) {
                    if ((child->flags_01 & EXPR_LVALUE) != 0) {
                        expr->flags_01 |= EXPR_LVALUE;
                        if ((child->flags_01 & EXPR_MODIFIABLE) != 0 &&
                            (EXPR_TBTYPE(expr) & TB_CONST) == 0) {
                            expr->flags_01 |= EXPR_MODIFIABLE;
                        }
                    }
                }
            }
        }
    } else if (TB_BASE(dst_kind) == TB_VOID) {
        expr = insert_type_cast_expr(dst_tp, expr);
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_CAST, 0);
        expr = insert_cast_expr(TB_INT, expr);
    }
    return expr;
}
#undef EXPR_TBTYPE

shcfrt_expr *SHC_CDECL build_inc_dec_expr(int op_kind, shcfrt_expr *expr)
{
    shcfrt_expr *node;
    const char *op_str;

    node = alloc_expr_node();
    if ((signed char)op_kind == SHCFRT_PUNCT_INC) {
        node->op = AST_PRE_INC;
        op_str = "++";
    } else {
        node->op = AST_PRE_DEC;
        op_str = "--";
    }
    if (TB_IS_ARITHMETIC(expr->tbtype) || is_indexable_expr(expr)) {
        node->tbtype = expr->tbtype;
        node->typep = expr->typep;
        if ((expr->flags_01 & EXPR_MODIFIABLE) == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_INC_DEC_LVALUE, op_str);
        } else if (is_pointer_or_array_type((signed char)expr->tbtype)) {
            node->data.value.integer =
                get_type_size(expr->typep->link.next_type);
        }
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_PREFIX_OPERAND, op_str);
        node->tbtype = TB_INT;
    }
    link_ast_children(1, node, expr, 0, 0);
    return node;
}

shcfrt_expr *SHC_CDECL build_lnot_expr(shcfrt_expr *expr)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_LOGICAL_NOT;
    node->tbtype = TB_INT;
    if (TB_BASE(expr->tbtype) > TB_FUNCTION && !TB_IS_ARRAY(expr->tbtype)) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_LNOT_SCALAR, "!");
    }
    link_ast_children(1, node, expr, 0, 0);
    return node;
}

shcfrt_expr *SHC_CDECL build_bnot_expr(shcfrt_expr *expr)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_BIT_NOT;
    if (TB_IS_INTEGER(expr->tbtype)) {
        if ((signed char)TB_RANK(expr->tbtype) < TB_INT) {
            node->tbtype = TB_INT;
            expr = insert_cast_expr(TB_INT, expr);
        } else {
            node->tbtype = expr->tbtype;
        }
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BNOT_INTEGER, "~");
        node->tbtype = TB_INT;
    }
    link_ast_children(1, node, expr, 0, 0);
    return node;
}

shcfrt_expr *SHC_CDECL build_unary_plus_minus_expr(int op_kind,
                                                   shcfrt_expr *expr)
{
    shcfrt_expr *node;
    const char *op_str;

    node = alloc_expr_node();
    if ((signed char)op_kind == SHCFRT_PUNCT_PLUS) {
        node->op = AST_UNARY_PLUS;
        op_str = "+";
    } else {
        node->op = AST_UNARY_MINUS;
        op_str = "-";
    }
    if (TB_IS_ARITHMETIC(expr->tbtype)) {
        if (TB_IS_INTEGER(expr->tbtype) &&
            (signed char)TB_RANK(expr->tbtype) < TB_INT) {
            node->tbtype = TB_INT;
            expr = insert_cast_expr(TB_INT, expr);
        } else {
            node->tbtype = expr->tbtype;
        }
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_UNARY_ARITHMETIC, op_str);
        node->tbtype = TB_INT;
    }
    link_ast_children(1, node, expr, 0, 0);
    return node;
}

shcfrt_expr *SHC_CDECL build_addr_expr(shcfrt_expr *expr)
{
    shcfrt_expr *node;
    shcfrt_expr *saved_cast;

    node = alloc_expr_node();
    node->op = AST_ADDRESS;
    node->tbtype = TB_POINTER;
    if ((expr->flags_01 & EXPR_ADDRESSABLE) == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_ADDRESS_LVALUE, "&");
#if !defined(_MSC_VER)
        free_expr_tree(0, node);
#endif
        node = expr;
    } else {
#if !defined(_MSC_VER)
        if ((expr->flags_01 & EXPR_FUNCTION) == 0) {
            node->typep = alloc_expression_pointer(expr->typep);
        }
#else
        node->typep = alloc_type_node(TB_POINTER, expr->typep);
#endif
        if (expr->op == AST_CAST) {
            saved_cast = expr;
            while (expr->op == AST_CAST &&
                   (expr->flags_01 & EXPR_LVALUE) != 0) {
                expr = expr->first_child;
            }
        } else {
            saved_cast = 0;
        }
        if (expr->op == AST_BIT_FIELD) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BITFIELD_ADDRESS, 0);
        }
        // Before R31 the original takes a string literal's leaf in a
        // constant initializer for a variable's, and its marks go to bytes
        // 14 and 15 of the literal's text.
#if SHC_RELEASE >= 5031
        if (expr->op == AST_SYMBOL && (expr->flags_01 & EXPR_STRING) == 0 &&
            expr->data.value.variable.symbol != 0) {
#else
        if (has_symbol(expr)) {
#endif
            if ((unsigned char)expr->data.extra.flags.variable_mode ==
                    VRMODE_REGISTER ||
                (unsigned char)expr->data.extra.flags.variable_mode ==
                    VRMODE_REG_PARAM) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_REGISTER_ADDRESS, 0);
            } else {
                expr->data.value.variable.symbol->vrflag |= VR_ADDRESS_TAKEN;
                if ((expr->data.value.variable.symbol->vrflag2 &
                     VR2_GLOBAL_REG) != 0) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_BAD_GLOBAL_REGISTER_TYPE,
                                         0);
                    expr->data.value.variable.symbol->vrflag2 &=
                        (signed char)~VR2_GLOBAL_REG;
                }
            }
        }
        if (saved_cast != 0) {
            expr = saved_cast;
        }
        if ((expr->flags_01 & EXPR_FUNCTION) != 0) {
            expr->flags_01 &= (unsigned char)~EXPR_FUNCTION;
#if !defined(_MSC_VER)
            free_expr_tree(0, node);
#endif
            node = expr;
        } else {
            link_ast_children(1, node, expr, 0, 0);
        }
    }
    return node;
}

shcfrt_expr *SHC_CDECL build_sizeof_expr(shcfrt_expr *expr)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_CONSTANT;
    node->tbtype = TB_ULONG;
    switch (TB_BASE(expr->tbtype)) {
    case TB_RECORD_ALIGN1:
    case TB_RECORD_ALIGN2:
    case TB_RECORD_ALIGN4:
        node->data.value.integer = get_type_size(expr->typep);
        break;
    case TB_ARRAY_ALIGN1:
    case TB_ARRAY_ALIGN2:
    case TB_ARRAY_ALIGN4:
        if (expr->op != AST_SYMBOL && expr->op != AST_DEREF &&
            expr->op != AST_MEMBER) {
            node->data.value.integer = POINTER_SIZE;
        } else if (has_symbol(expr) &&
                   expr->data.value.variable.symbol->vrmode == VRMODE_EXTERN &&
                   expr->typep->info_08.tbeleno == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_SIZEOF, 0);
            node->data.value.integer = SHCFRT_INVALID_SIZE;
        } else if (expr->op == AST_DEREF && expr->typep->info_08.tbeleno == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_SIZEOF, 0);
            node->data.value.integer = SHCFRT_INVALID_SIZE;
        } else {
            node->data.value.integer = get_type_size(expr->typep);
        }
        break;
    case TB_FUNCTION:
        if (expr->op == AST_SYMBOL &&
            (expr->data.value.variable.symbol->vrmode == VRMODE_PARAM ||
             expr->data.value.variable.symbol->vrmode == VRMODE_REG_PARAM)) {
            node->data.value.integer = POINTER_SIZE;
        } else {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_SIZEOF, 0);
            node->data.value.integer = SHCFRT_INVALID_SIZE;
        }
        break;
    case TB_VOID:
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_SIZEOF, 0);
        node->data.value.integer = SHCFRT_INVALID_SIZE;
        break;
    case TB_POINTER:
        node->data.value.integer = POINTER_SIZE;
        break;
    default:
        if (expr->op != AST_BIT_FIELD) {
            g_tmp_basic_type.tbtype = (unsigned char)expr->tbtype;
            node->data.value.integer = get_type_size(&g_tmp_basic_type);
        } else {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_SIZEOF, 0);
            node->data.value.integer = SHCFRT_INVALID_SIZE;
        }
        break;
    }
    free_expr_tree(0, expr);
    return node;
}
