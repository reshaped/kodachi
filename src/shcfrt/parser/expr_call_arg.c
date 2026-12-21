// Build sizeof's constant for a type name, parse a declaration's
// qualifier, and check each call argument against its parameter.
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

shcfrt_expr *SHC_CDECL build_sizeof_type(shcfrt_type *tp)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_CONSTANT;
    node->tbtype = TB_ULONG;
    if (TB_BASE(tp->tbtype) == TB_FUNCTION || TB_BASE(tp->tbtype) == TB_VOID) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_SIZEOF, 0);
        node->data.value.integer = SHCFRT_INVALID_SIZE;
    } else if (TB_IS_RECORD(tp->tbtype) && get_struct_members(tp) == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_INCOMPLETE_TAG_USE, 0);
        node->data.value.integer = SHCFRT_INVALID_SIZE;
    } else if (TB_IS_ARRAY(tp->tbtype) && tp->info_08.tbeleno == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_SIZEOF, 0);
        node->data.value.integer = SHCFRT_INVALID_SIZE;
    } else {
        node->data.value.integer = get_type_size(tp);
    }
    free_type_node(tp);
    return node;
}

shcfrt_type *SHC_CDECL parse_type_qualifier(shcfrt_type *cur_tp,
                                            short *spec_bits_p, short *flag_out)
{
    short qual_bit;
#if defined(_MSC_VER) && !defined(__clang__)
    shcfrt_type *unused_tp[1];
#endif

    (void)flag_out;
    switch (g_cur_tok->type_spec) {
    case SHCFRT_SPEC_CONST:
        qual_bit = SHCFRT_TYPE_BIT_CONST;
        next_parser_tok();
        break;
    case SHCFRT_SPEC_VOLATILE:
        qual_bit = SHCFRT_TYPE_BIT_VOLATILE;
        next_parser_tok();
        break;
    default:
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_TYPE_TOKEN, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        // fatal_exit never returns, but its declaration doesn't say so. The
        // native build returns rather than read qual_bit unset.
#if !defined(_MSC_VER) || defined(__clang__)
        return 0;
#else
        break;
#endif
    }
    // mk_btyp ignores new_tp for const and volatile bits; Windows builds pass
    // an uninitialized stack slot while native builds pass null.
#if !defined(_MSC_VER) || defined(__clang__)
    return mk_btyp(spec_bits_p, qual_bit, cur_tp, 0);
#else
    return mk_btyp(spec_bits_p, qual_bit, cur_tp,
                   *(shcfrt_type **)&unused_tp[0]);
#endif
}

shcfrt_expr *SHC_CDECL check_and_attach_arg(shcfrt_expr *arg_root,
                                            shcfrt_expr *arg, signed char idx)
{
    signed char prm_tb;
    shcfrt_type *prm_tp;

    if ((arg_root->data.value.arguments.function_type->info_08.fn.tbfunflg &
         FN_PROTOTYPE) != 0) {
        if (arg_root->data.value.arguments.prototype != 0) {
#if SHC_RELEASE >= 5031
            prm_tb = effective_type(
                arg_root->data.value.arguments.prototype->pttypep);
#else
            prm_tb =
                (signed char)
                    arg_root->data.value.arguments.prototype->pttypep->tbtype;
#endif
            if (TB_IS_ARITHMETIC(arg->tbtype) && TB_IS_ARITHMETIC(prm_tb)) {
                if (((prm_tb ^ arg->tbtype) & TB_UNQUALIFIED) != 0) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_ARGUMENT_CONVERTED, 0);
                    arg = insert_cast_expr(
                        (signed char)(prm_tb & TB_UNQUALIFIED), arg);
                }
            } else if (is_pointer_or_array_type((signed char)prm_tb)) {
                if (is_pointer_or_array_type((signed char)arg->tbtype)) {
                    if (!types_compatible_init(arg->typep,
                                               arg_root->data.value.arguments
                                                   .prototype->pttypep)) {
                        prm_tp =
                            arg_root->data.value.arguments.prototype->pttypep;
                        if (is_void_ptr_expr(arg) ||
                            (TB_BASE(prm_tb) == TB_POINTER &&
                             TB_BASE(prm_tp->link.next_type->tbtype) ==
                                 TB_VOID)) {
                            emit_diag_by_file_id(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_ARGUMENT_CONVERTED, 0);
                        } else {
                            emit_diag_by_file_id(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_ARGUMENT_MISMATCH,
                                format_arg_index((int)idx + 1));
                        }
                    }
                } else if (is_int_zero_const_expr(arg)) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_ARGUMENT_CONVERTED, 0);
                } else {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_ARGUMENT_NOT_CONVERTIBLE,
                                         format_arg_index((int)idx + 1));
                }
            } else if (TB_IS_RECORD(prm_tb) && TB_IS_RECORD(arg->tbtype)) {
                if (!same_struct_type(
                        arg_root->data.value.arguments.prototype->pttypep,
                        arg->typep)) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_ARGUMENT_NOT_CONVERTIBLE,
                                         format_arg_index((int)idx + 1));
                }
            } else if (TB_BASE(arg->tbtype) == TB_VOID) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_ARGUMENT_TYPE, 0);
            } else {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_ARGUMENT_NOT_CONVERTIBLE,
                                     format_arg_index((int)idx + 1));
            }
            arg_root->data.value.arguments.prototype =
                arg_root->data.value.arguments.prototype->ptnext;
        } else if ((arg_root->data.value.arguments.function_type->info_08.fn
                        .tbfunflg &
                    FN_VARIADIC) == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_ARGUMENT_COUNT, 0);
            SHCFRT_SKIP_EXPR();
            free_expr_tree(0, arg);
            arg = 0;
        } else {
            if (TB_IS_INTEGER(arg->tbtype)) {
                if ((signed char)TB_RANK(arg->tbtype) < TB_INT) {
                    arg = insert_cast_expr(TB_INT, arg);
                }
            } else if (TB_BASE(arg->tbtype) == TB_FLOAT) {
                arg = insert_cast_expr(TB_DOUBLE, arg);
            } else if (TB_BASE(arg->tbtype) == TB_VOID) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_ARGUMENT_TYPE, 0);
            }
        }
    } else {
        if (TB_IS_INTEGER(arg->tbtype)) {
            if ((signed char)TB_RANK(arg->tbtype) < TB_INT) {
                arg = insert_cast_expr(TB_INT, arg);
            }
        } else if (TB_BASE(arg->tbtype) == TB_FLOAT) {
            arg = insert_cast_expr(TB_DOUBLE, arg);
        } else if (TB_BASE(arg->tbtype) == TB_VOID) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_ARGUMENT_TYPE, 0);
        }
    }
    if (arg != 0) {
        attach_ast_child(SHCFRT_ATTACH_FIRST, arg_root, arg);
    } else {
        arg_root = 0;
    }
    return arg_root;
}
