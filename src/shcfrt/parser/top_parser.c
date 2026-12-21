// Emit a unit without declarations, and parse declaration lists,
// specifiers, storage classes and type specifiers.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

void SHC_CDECL emit_empty_tu(void)
{
    shcfrt_expr *root_node;
    shcfrt_expr *prag_node;
    shcfrt_asm_block *p;

    root_node = alloc_expr_node();
    root_node->op = AST_UNIT_BEGIN;
    emit_ast_expr_stmt(root_node);
    emit_dbg_scope_record(SHCFRT_DB1_SCOPE_FILE);
    while (g_asmb_head != 0) {
        SHCFRT_EMIT_QUEUED_ASM(prag_node, p);
    }
    free_expr_tree(0, root_node);
    root_node = alloc_expr_node();
    root_node->op = AST_UNIT_END;
    emit_ast_expr_stmt(root_node);
    emit_dbg_scope_record(SHCFRT_DB1_SCOPE_FILE_END);
    free_expr_tree(0, root_node);
}

void SHC_CDECL dnls(shcfrt_proto_arg *kr_args)
{
    short is_label;
    short has_decl;
    short decl_flag;
    signed char scls;
    shcfrt_type *tp;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_DNLS_START);
    }
    is_label = 0;
    do {
        has_decl = 0;
        g_decl_syntax_err = 0;
        // A typedef identifier followed immediately by ':' is a statement
        // label at the end of the block's declaration list.
        if (g_cur_tok->kind != 0 && g_cur_tok->type_spec != 0) {
            next_parser_tok();
            if (g_cur_tok->delim_kind == SHCFRT_COLON) {
                is_label = 1;
            }
            unget_parser_tok();
        }
        if (is_label == 0) {
            tp = dnspecls(&scls, &decl_flag);
            if (kr_args != 0 && (scls & ~SHCFRT_CLASS_BIT_REGISTER) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_PARAM_STORAGE_CLASS, 0);
                scls = 0;
            }
            if (tp == 0) {
                if (scls == 0 && g_decl_syntax_err == 0) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_NO_TYPE_OR_CLASS, 0);
                }
                tp = alc_bty(SHCFRT_TYPE_BIT_INT);
            }
            if ((g_cur_tok->decl_flags & SHCFRT_DECL_START) != 0) {
                has_decl = 1;
                initdrls(tp, &scls, kr_args, &decl_flag);
            }
            if (g_cur_tok->eof_flag == 0) {
                if (g_cur_tok->delim_kind != SHCFRT_SEMICOLON) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    skp_tk(SHCFRT_DELIM_SEMICOLON,
                           (SHCFRT_DELIM_LBRACE | SHCFRT_DELIM_RBRACE));
                } else {
                    if (has_decl == 0 && decl_flag == 0 &&
                        g_decl_syntax_err == 0) {
                        emit_diag_by_file_id(
                            g_cur_tok->file_no, g_cur_tok->line_no,
                            (kr_args != 0) ? 0x859
                                           : SHCFRT_MSG_EMPTY_DECLARATION,
                            0);
                    }
                    next_parser_tok();
                }
            }
        }
    } while (g_cur_tok->storage_class != 0 ||
             (g_cur_tok->type_spec != 0 && is_label == 0));
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_DNLS_END);
    }
}

shcfrt_type *SHC_CDECL dnspecls(signed char *scls_out, short *flag_out)
{
    short qual_bits;
    shcfrt_type *tp;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_DNSPECLS_START);
    }
    *scls_out = 0;
    *flag_out = 0;
    qual_bits = 0;
    tp = 0;
    do {
        if (g_cur_tok->storage_class != 0) {
            sscspec(scls_out);
        } else if (g_cur_tok->type_spec == SHCFRT_SPEC_CONST ||
                   g_cur_tok->type_spec == SHCFRT_SPEC_VOLATILE) {
            tp = parse_type_qualifier(tp, &qual_bits, flag_out);
        } else {
            tp = tyspec(tp, &qual_bits, flag_out);
        }
    } while (g_cur_tok->storage_class != 0 || g_cur_tok->type_spec != 0);
    // Before R31, a qualifier on a struct, union or enum wraps the tag's type
    // in an indirect node, TF_INDIRECT, and an incomplete struct or union
    // reports SHCFRT_MSG_QUALIFIED_INCOMPLETE first.
#if SHC_RELEASE < 5031
    if (tp != 0 &&
        (TB_IS_RECORD(tp->tbtype) || (tp->tbflag & TF_KIND) == TF_ENUM) &&
        (tp->tbtype & TB_QUAL_MASK) != 0 && (tp->tbflag & TF_INDIRECT) == 0) {
        if (TB_IS_RECORD(tp->tbtype) && tp->link.next_type == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_QUALIFIED_INCOMPLETE, 0);
        }
        tp = alloc_type_node((signed char)tp->tbtype, tp);
        tp->tbflag |= TF_INDIRECT;
    }
#endif
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_DNSPECLS_END);
    }
    return tp;
}

void SHC_CDECL sscspec(signed char *scls_out)
{
    signed char cls_bit;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SSCSPEC_START);
    }
    switch (g_cur_tok->storage_class) {
    case SHCFRT_STORAGE_TYPEDEF:
        cls_bit = SHCFRT_CLASS_BIT_TYPEDEF;
        break;
    case SHCFRT_STORAGE_EXTERN:
        cls_bit = SHCFRT_CLASS_BIT_EXTERN;
        break;
    case SHCFRT_STORAGE_STATIC:
        cls_bit = SHCFRT_CLASS_BIT_STATIC;
        break;
    case SHCFRT_STORAGE_AUTO:
        cls_bit = SHCFRT_CLASS_BIT_AUTO;
        break;
    case SHCFRT_STORAGE_REGISTER:
        cls_bit = SHCFRT_CLASS_BIT_REGISTER;
        break;
    default:
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_STORAGE_TOKEN, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        // fatal_exit never returns, but its declaration doesn't say so. The
        // native build returns rather than read cls_bit unset, here and in
        // tyspec.
#if !defined(_MSC_VER) || defined(__clang__)
        return;
#else
        break;
#endif
    }
    next_parser_tok();
    if (sm_class(cls_bit, scls_out) != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_MULTIPLE_STORAGE_CLASSES, 0);
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SSCSPEC_END);
    }
}

shcfrt_type *SHC_CDECL tyspec(shcfrt_type *tp, short *spec_bits_p,
                              short *flag_out)
{
    // mk_btyp reads new_tp only for struct, union, enum, or typedef
    // specifiers; native builds initialize it to null.
    shcfrt_type *new_tp SHCFRT_NATIVE_INIT(0);
    short bit SHCFRT_NATIVE_INIT(0);
    short err;
    short skip;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_TYSPEC_START);
    }
    err = 0;
    skip = 0;
    switch (g_cur_tok->type_spec) {
    case SHCFRT_SPEC_CHAR:
        bit = SHCFRT_TYPE_BIT_CHAR;
        next_parser_tok();
        break;
    case SHCFRT_SPEC_INT:
        bit = SHCFRT_TYPE_BIT_INT;
        next_parser_tok();
        break;
    case SHCFRT_SPEC_SHORT:
        bit = SHCFRT_TYPE_BIT_SHORT;
        next_parser_tok();
        break;
    case SHCFRT_SPEC_LONG:
        bit = SHCFRT_TYPE_BIT_LONG;
        next_parser_tok();
        break;
    case SHCFRT_SPEC_SIGNED:
        bit = SHCFRT_TYPE_BIT_SIGNED;
        next_parser_tok();
        break;
    case SHCFRT_SPEC_UNSIGNED:
        bit = SHCFRT_TYPE_BIT_UNSIGNED;
        next_parser_tok();
        break;
    case SHCFRT_SPEC_FLOAT:
        bit = SHCFRT_TYPE_BIT_FLOAT;
        next_parser_tok();
        break;
    case SHCFRT_SPEC_DOUBLE:
        bit = SHCFRT_TYPE_BIT_DOUBLE;
        next_parser_tok();
        break;
    case SHCFRT_SPEC_VOID:
        bit = SHCFRT_TYPE_BIT_VOID;
        next_parser_tok();
        break;
    case SHCFRT_SPEC_STRUCT:
        bit = SHCFRT_TYPE_BIT_STRUCT;
        new_tp = storunspec(flag_out);
        if (new_tp == 0) {
            err = -1;
        }
        break;
    case SHCFRT_SPEC_UNION:
        bit = SHCFRT_TYPE_BIT_UNION;
        new_tp = storunspec(flag_out);
        if (new_tp == 0) {
            err = -1;
        }
        break;
    case SHCFRT_SPEC_ENUM:
        bit = SHCFRT_TYPE_BIT_ENUM;
        new_tp = enumspec(flag_out);
        if (new_tp == 0) {
            err = -1;
        }
        break;
    case SHCFRT_SPEC_TYPEDEF_NAME:
        if ((*spec_bits_p & ~SHCFRT_TYPE_BIT_QUALIFIERS) != 0) {
            skip = 1;
            g_cur_tok->type_spec = 0;
        } else {
            bit = SHCFRT_TYPE_BIT_TYPEDEF_NAME;
            *flag_out = 1;
            new_tp = get_tydef();
            next_parser_tok();
        }
        break;
    default:
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_TYPE_TOKEN, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
#if !defined(_MSC_VER) || defined(__clang__)
        return tp;
#else
        break;
#endif
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_TYSPEC_END);
    }
    if (err == 0 && skip == 0) {
        return mk_btyp(spec_bits_p, bit, tp, new_tp);
    }
    return tp;
}
