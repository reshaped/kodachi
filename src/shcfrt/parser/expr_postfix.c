// Parse postfix expressions and build their nodes, and order a call's
// arguments for the registers SuperH passes them in.
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

#if SHC_RELEASE >= 5031
#define TYPE_CODE(tp) effective_type(tp)
#else
#define TYPE_CODE(tp) ((signed char)(tp)->tbtype)
#endif

#if SHC_RELEASE == 5010
#define HAS_FPU                                                                \
    ((g_cmn_info->cpu == SHCFRT_CPU_SH3 &&                                     \
      g_cmn_info->fpu_flags == SHCFRT_FPU_SH3E)                                \
         ? 1                                                                   \
         : (g_cmn_info->cpu == SHCFRT_CPU_SH4 ? 2 : 0))
#elif SHC_RELEASE >= 5031
#define HAS_FPU ((g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0)
#else
#define HAS_FPU                                                                \
    ((g_cmn_info->cpu == SHCFRT_CPU_SH3 &&                                     \
      g_cmn_info->fpu_flags == SHCFRT_FPU_SH3E) ||                             \
     g_cmn_info->cpu == SHCFRT_CPU_SH4)
#endif

#define GENERAL_ARG_REGS 4

// GPR tests ignore fpu_precision (which SHCFRT_IS_FLT reads from R26 on) and
// treat double as a 4-byte float only when double_as_float bit 0 is set.
#define FLOAT_ARG(node)                                                        \
    (TB_BASE((node)->tbtype) == TB_FLOAT ||                                    \
     ((g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) != 0 &&           \
      TB_BASE((node)->tbtype) == TB_DOUBLE))

shcfrt_expr *SHC_CDECL parse_postfix_expr(void)
{
    shcfrt_expr *expr;
    shcfrt_expr *sub;
    // VC4.1 builds the originals only with the token's file number read
    // through tok. With g_cur_tok, it emits 1066 bytes instead of 1074. VC6
    // builds either.
    shcfrt_token *tok;

    expr = parse_primary_expr();
    while ((g_cur_tok->unary_flags & SHCFRT_UNARY_POSTFIX) != 0) {
        if (g_cur_tok->delim_kind == SHCFRT_LBRACKET) {
            next_parser_tok();
            sub = parse_comma_expr();
            if (sub != 0) {
                if (g_cur_tok->delim_kind == SHCFRT_RBRACKET) {
                    next_parser_tok();
                    expr = build_subscript_expr(expr, sub);
                } else {
                    tok = g_cur_tok;
                    emit_diag_with_len_str(tok->file_no, g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    free_expr_tree(0, expr);
                    free_expr_tree(0, sub);
                    SHCFRT_SKIP_EXPR();
                    expr = 0;
                }
            } else {
                free_expr_tree(0, expr);
                expr = 0;
            }
        } else if (g_cur_tok->delim_kind == SHCFRT_LPAREN) {
            sub = check_callee_expr(expr);
            if (sub != 0) {
                next_parser_tok();
                if (g_cur_tok->delim_kind == SHCFRT_RPAREN) {
                    next_parser_tok();
                    expr = build_call_expr(sub, 0);
                } else {
                    expr = alloc_expr_node();
                    expr->op = AST_ARGUMENTS;
                    // check_and_attach_arg advances this copy of the cursor
                    // rather than mutating the function type's parameters.
                    expr->data.value.arguments.prototype =
                        sub->typep->info_0c.proto_args;
                    expr->data.value.arguments.function_type = sub->typep;
                    expr = parse_arg_list(expr);
                    if (expr != 0) {
                        if (g_cur_tok->delim_kind == SHCFRT_RPAREN) {
                            next_parser_tok();
                            expr = build_call_expr(sub, expr);
                        } else {
                            tok = g_cur_tok;
                            emit_diag_with_len_str(
                                tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                g_cur_tok->len);
                            free_expr_tree(0, sub);
                            free_expr_tree(0, expr);
                            SHCFRT_SKIP_EXPR();
                            expr = 0;
                        }
                    } else {
                        free_expr_tree(0, sub);
                        expr = 0;
                    }
                }
            } else {
                // Non-callable recovery scans to the first ')' without
                // balancing nested parentheses, then resumes parsing.
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_CALL, 0);
                while (g_cur_tok->delim_kind != SHCFRT_RPAREN &&
                       g_cur_tok->delim_kind != SHCFRT_SEMICOLON &&
                       g_cur_tok->delim_kind != SHCFRT_LBRACE &&
                       g_cur_tok->delim_kind != SHCFRT_RBRACE &&
                       g_cur_tok->stmt_kw == 0 && g_cur_tok->eof_flag != -1) {
                    next_parser_tok();
                }
                if (g_cur_tok->delim_kind == SHCFRT_RPAREN) {
                    next_parser_tok();
                } else {
                    free_expr_tree(0, expr);
                    expr = 0;
                }
            }
        } else if (g_cur_tok->punct_op == SHCFRT_PUNCT_DOT) {
            next_parser_tok();
            if (g_cur_tok->kind == SHCFRT_NAME) {
                expr = build_dot_member_expr(expr);
                next_parser_tok();
            } else {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                free_expr_tree(0, expr);
                SHCFRT_SKIP_EXPR();
                expr = 0;
            }
        } else if (g_cur_tok->punct_op == SHCFRT_PUNCT_ARROW) {
            next_parser_tok();
            if (g_cur_tok->kind == SHCFRT_NAME) {
                expr = build_arrow_member_expr(expr);
                next_parser_tok();
            } else {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                free_expr_tree(0, expr);
                SHCFRT_SKIP_EXPR();
                expr = 0;
            }
        } else if (g_cur_tok->punct_op == SHCFRT_PUNCT_INC ||
                   g_cur_tok->punct_op == SHCFRT_PUNCT_DEC) {
            // VC4.1 builds the originals only with the operator in a local of
            // its own. With the cast passed straight, it widens the operator in
            // EAX, where they have ECX. No count of names settles it.
            signed char op = (signed char)g_cur_tok->punct_op;
            expr = build_postinc_expr(op, expr);
            next_parser_tok();
        } else {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_POSTFIX_OP, 0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        }
    }
    return expr;
}

shcfrt_expr *SHC_CDECL check_callee_expr(shcfrt_expr *expr)
{
    if (TB_BASE(expr->tbtype) != TB_FUNCTION &&
        (TB_BASE(expr->tbtype) != TB_POINTER ||
         TB_BASE(expr->typep->link.next_type->tbtype) != TB_FUNCTION)) {
        return 0;
    }
    if (TB_BASE(expr->tbtype) != TB_FUNCTION) {
        expr = build_deref_expr(expr);
    }
    return expr;
}

shcfrt_expr *SHC_CDECL build_call_expr(shcfrt_expr *callee, shcfrt_expr *args)
{
    shcfrt_expr *call_node;
    shcfrt_expr *end_node;
    shcfrt_inline_asm *inlasm;

    call_node = alloc_expr_node();
    call_node->op = AST_CALL;
    // Calls to #pragma inline_asm functions and builtins other than
    // _builtin_strcmp preserve the caller's leaf-function status.
    if (callee->op == AST_SYMBOL &&
        ((inlasm = find_pragma_inlasm_sym(
              callee->data.value.variable.symbol->vtnamsp->name_ptr,
              (int)callee->data.value.variable.symbol->vtnamsp->name_len)) !=
             0 ||
         (stock_strncmp("_builtin_",
                        callee->data.value.variable.symbol->vtnamsp->name_ptr,
                        9) == 0 &&
          stock_strncmp("_builtin_strcmp",
                        callee->data.value.variable.symbol->vtnamsp->name_ptr,
                        15) != 0))) {
        // The branch tests callee->op again, as the originals do. Without
        // those tests, VC4.1 emits 14 fewer bytes, and VC6 emits 480 instead
        // of 481.
        if (callee->op == AST_SYMBOL &&
            callee->data.value.variable.number == (int)g_trapa_svc_sym_no) {
            g_cur_func_flags |= SHCFRT_CALL_TRAPA_CALLER;
        } else if (callee->op == AST_SYMBOL && inlasm != 0) {
            g_cur_func_flags |= SHCFRT_CALL_INLINE_ASM_CALLER;
        }
    } else {
        g_leaf_func_flag = 0;
    }
    call_node->typep = callee->typep->link.next_type;
    call_node->tbtype = TYPE_CODE(call_node->typep);
    call_node->data.value.call.flags = 0;
    if (FN_NONFIXED(callee->typep->info_08.fn)) {
        call_node->data.value.call.flags = SHCFRT_CALL_NONFIXED;
    }
    if ((callee->typep->info_08.fn.tbfunflg & FN_VARIADIC) != 0) {
        call_node->data.value.call.flags |= SHCFRT_CALL_VARIADIC;
    }
    if (callee->op == AST_SYMBOL &&
        (callee->typep->info_08.fn.tbfunflg & FN_PROTOTYPE) == 0 &&
        callee->data.value.variable.number != (int)g_trapa_svc_sym_no) {
        emit_diag_by_file_id(callee->data.file_no, callee->data.line_no,
                             SHCFRT_MSG_NO_PROTOTYPE, 0);
    }
    if (TB_IS_RECORD(call_node->tbtype) &&
        get_struct_members(call_node->typep) == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_INCOMPLETE_TAG_USE, 0);
        call_node->tbtype = TB_INT;
    }
    // The count comes from the prototype, not from the arguments the call
    // passes.
    call_node->data.value.call.count =
        (unsigned char)callee->typep->info_08.fn.tbpargno;
    if (args == 0) {
        args = alloc_expr_node();
        args->op = AST_ARGUMENTS;
        if (callee->typep->info_08.fn.tbargno != 0) {
            if (callee->typep->info_08.fn.tbargno != 1 ||
                TB_BASE(callee->typep->info_0c.proto_args->pttypep->tbtype) !=
                    TB_VOID) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_ARGUMENT_COUNT, 0);
            }
        }
    }
    // AST_END_ARGUMENTS closes every list, "()"'s included.
    end_node = alloc_expr_node();
    end_node->op = AST_END_ARGUMENTS;
    attach_ast_child(SHCFRT_ATTACH_LAST, args, end_node);
    link_ast_children(2, call_node, callee, args, 0);
    reorder_call_args(args);
    return call_node;
}

int SHC_CDECL reorder_call_args(shcfrt_expr *args)
{
    shcfrt_expr *first;
    shcfrt_expr *tail;
    shcfrt_expr *cur;
    shcfrt_expr *prev;
#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5104
    shcfrt_expr *callee;
#endif
    shcfrt_expr *head;
    short gpr_slots;
    short fpu_slots;
#if SHC_RELEASE >= 5031
    signed char vararg_pos;
    short arg_idx;
    signed char fpu_flag;
#else
    short arg_idx;
    signed char vararg_pos;
#endif

    first = args->first_child;
    if (first->next_sib == 0 || first->next_sib->next_sib == 0) {
        return 0;
    }
    // Only R26 to R03 read the callee through a local. With the plain read,
    // VC4.1 emits 1157 bytes instead of 1129 in R26 and R28. In R32 to R03 it
    // emits 1088 instead of 1101.
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5104
    if ((args->parent->first_child->typep->info_08.fn.tbfunflg &
         FN_PROTO_MASK) == (FN_PROTOTYPE | FN_VARIADIC)) {
        vararg_pos = args->parent->first_child->typep->info_08.fn.tbargno;
#else
    callee = args->parent->first_child;
    if ((callee->typep->info_08.fn.tbfunflg & FN_PROTO_MASK) ==
        (FN_PROTOTYPE | FN_VARIADIC)) {
        vararg_pos = callee->typep->info_08.fn.tbargno;
#endif
    } else {
        vararg_pos = 0;
    }
    if (HAS_FPU) {
        fpu_slots = (short)(signed char)g_cmn_info->extra_reg;
    } else {
        fpu_slots = 0;
    }
    gpr_slots = GENERAL_ARG_REGS;
    // The four arms below spell the same walk two ways: where tail starts,
    // how the loop stops at the first argument, and how the last float test
    // reads. VC4.1, R10 to R03, builds the originals only from the #else
    // spellings: from any one VC6 spelling, it has 1 to 16 bytes more or
    // fewer. VC6, R04 to R13, builds the original only from the VC6
    // spellings: from the others, it has 1054 bytes for 1035.
#if SHC_VC6
    tail = args->first_child;
#else
    tail = first;
#endif
    while (tail->next_sib->next_sib != 0) {
        tail = tail->next_sib;
    }
    cur = tail;
    arg_idx = 0;
    // The earlier read of first's link already requires first != 0. VC4.1
    // builds the originals only with the test. Without it, VC4.1 emits 8 to
    // 10 fewer bytes. VC6 builds either.
    if (first != 0) {
#if SHC_VC6
        prev = 0;
        while (prev != args->first_child &&
               (int)fpu_slots + (int)gpr_slots != 0) {
#else
        while ((int)fpu_slots + (int)gpr_slots != 0) {
#endif
            // For a variadic prototype, register assignment stops before the
            // last named parameter so it and all variadic arguments stay on the
            // stack.
            if (vararg_pos != 0) {
                arg_idx++;
                if ((short)vararg_pos <= arg_idx) {
                    return 0;
                }
            }
            prev = args->first_child;
            while (prev->next_sib != cur) {
                prev = prev->next_sib;
            }
            if (TB_IS_INTEGER(cur->tbtype) ||
                TB_BASE(cur->tbtype) == TB_POINTER ||
                TB_IS_ARRAY(cur->tbtype) ||
                TB_BASE(cur->tbtype) == TB_FUNCTION ||
#if SHC_RELEASE >= 5031
                ((fpu_flag = (signed char)(g_cmn_info->fpu_flags &
                                           SHC_FPU_PRESENT)) == 0 &&
                 FLOAT_ARG(cur))) {
#else
                (!HAS_FPU && FLOAT_ARG(cur))) {
#endif
                if (cur == tail) {
                    if (gpr_slots != 0) {
                        tail = prev;
                        gpr_slots--;
                    }
                } else {
                    if (gpr_slots != 0) {
                        prev->next_sib = cur->next_sib;
                        cur->next_sib = tail->next_sib;
                        tail->next_sib = cur;
                        gpr_slots--;
                    }
                }
#if SHC_RELEASE == 5010
            } else if (HAS_FPU && FLOAT_ARG(cur)) {
#else
            } else if (SHCFRT_IS_FLT(cur->tbtype)) {
#endif
                if (cur == tail) {
                    if (fpu_slots != 0) {
                        fpu_slots--;
                        tail = prev;
                    }
                } else {
                    if (fpu_slots != 0) {
                        prev->next_sib = cur->next_sib;
                        cur->next_sib = tail->next_sib;
                        tail->next_sib = cur;
                        fpu_slots--;
                    }
                }
#if SHC_RELEASE >= 5026
            } else if (SHCFRT_IS_DBL(cur->tbtype) ||
                       SHCFRT_IS_LDBL(cur->tbtype)) {
                // Single-precision FPUs (SH2E and SH3E) pass 64-bit doubles on
                // the stack rather than in FPR pairs.
#if SHC_RELEASE >= 5031
                if (!(g_cmn_info->cpu == SHCFRT_CPU_SH2 && HAS_FPU) &&
                    !(g_cmn_info->cpu == SHCFRT_CPU_SH3 && fpu_flag != 0) &&
#else
                if (!SHCFRT_IS_SH3E(g_cmn_info) &&
#endif
                    fpu_slots >= 2) {
                    if (cur == tail && fpu_slots != 0) {
                        tail = prev;
                    } else {
                        prev->next_sib = cur->next_sib;
                        cur->next_sib = tail->next_sib;
                        tail->next_sib = cur;
                    }
                    fpu_slots -= 2;
                }
#endif
            }
            cur = prev;
#if !SHC_VC6
            if (args->first_child == prev) {
                break;
            }
#endif
        }
    }
    if (gpr_slots != 0 && (head = args->first_child) != tail &&
        (vararg_pos == 0 || (int)vararg_pos > (int)arg_idx + 1)) {
        if (TB_IS_INTEGER(head->tbtype) ||
            TB_BASE(head->tbtype) == TB_POINTER || TB_IS_ARRAY(head->tbtype) ||
            (!HAS_FPU && FLOAT_ARG(head)) ||
            TB_BASE(head->tbtype) == TB_FUNCTION) {
            args->first_child = cur->next_sib;
            cur->next_sib = tail->next_sib;
            tail->next_sib = cur;
        }
    }
#if SHC_VC6
    if (fpu_slots != 0 && (head = args->first_child) != tail &&
        (vararg_pos == 0 || (int)vararg_pos > (int)arg_idx + 1) &&
        SHCFRT_IS_FLT(head->tbtype)) {
        args->first_child = cur->next_sib;
        cur->next_sib = tail->next_sib;
        tail->next_sib = cur;
        return 0;
    }
#else
    if (fpu_slots != 0 && (head = args->first_child) != tail &&
        (vararg_pos == 0 || (int)vararg_pos > (int)arg_idx + 1)) {
        if (SHCFRT_IS_FLT(head->tbtype)) {
            args->first_child = cur->next_sib;
            cur->next_sib = tail->next_sib;
            tail->next_sib = cur;
#if SHC_RELEASE >= 5026
            return 0;
#endif
        }
    }
#endif
#if SHC_RELEASE >= 5026
#if SHC_RELEASE >= 5031
    if (!(g_cmn_info->cpu == SHCFRT_CPU_SH3 && HAS_FPU) &&
        !(g_cmn_info->cpu == SHCFRT_CPU_SH2 && HAS_FPU) && fpu_slots >= 2 &&
#else
    if (!SHCFRT_IS_SH3E(g_cmn_info) && fpu_slots >= 2 &&
#endif
        (head = args->first_child) != tail &&
        (vararg_pos == 0 || (int)vararg_pos > (int)arg_idx + 1)) {
        if (SHCFRT_IS_DBL(head->tbtype) || SHCFRT_IS_LDBL(head->tbtype)) {
            args->first_child = cur->next_sib;
            cur->next_sib = tail->next_sib;
            tail->next_sib = cur;
        }
    }
#endif
    return 0;
}

shcfrt_expr *SHC_CDECL build_subscript_expr(shcfrt_expr *base, shcfrt_expr *idx)
{
    if (!TB_IS_INTEGER(idx->tbtype)) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_INDEX_NOT_INTEGER, 0);
        idx->tbtype = TB_INT;
    }
    // VC4.1, R10 to R03, builds the originals only with a return from each
    // branch: from one return of base, it has 179 bytes for 171, with two
    // MOV EDI,EAX and MOV EAX,EDI pairs more. VC6, R04 to R13, builds the
    // original only from the one return: from a return in each branch, 43 of
    // its 146 bytes differ.
#if SHC_VC6
    if (TB_IS_ARRAY(base->tbtype)) {
        base = build_deref_expr(build_add_expr(base, idx));
    } else if (TB_BASE(base->tbtype) == TB_POINTER &&
               TB_BASE(base->typep->link.next_type->tbtype) != TB_FUNCTION &&
               TB_BASE(base->typep->link.next_type->tbtype) != TB_VOID) {
        base = build_deref_expr(build_add_expr(base, idx));
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_SUBSCRIPT, 0);
    }
#else
    if (TB_IS_ARRAY(base->tbtype)) {
        return build_deref_expr(build_add_expr(base, idx));
    }
    if (TB_BASE(base->tbtype) == TB_POINTER &&
        TB_BASE(base->typep->link.next_type->tbtype) != TB_FUNCTION &&
        TB_BASE(base->typep->link.next_type->tbtype) != TB_VOID) {
        return build_deref_expr(build_add_expr(base, idx));
    }
    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                         SHCFRT_MSG_BAD_SUBSCRIPT, 0);
#endif
    return base;
}

// build_dot_member_expr precedes build_arrow_member_expr, against the image's
// order. With the arrow builder first, VC4.1 gives R10's and R01's
// build_dot_member_expr other registers.
shcfrt_expr *SHC_CDECL build_dot_member_expr(shcfrt_expr *base)
{
    shcfrt_expr *mem_node;
    shcfrt_member *mem;
    int cmp;

    if (TB_IS_RECORD(base->tbtype) &&
        (base->op == AST_CALL || (base->flags_01 & EXPR_LVALUE) != 0)) {
        mem_node = alloc_expr_node();
        mem = get_struct_members(base->typep);
        while (mem != 0) {
            if (g_cur_tok->len == (int)mem->stnamel) {
                cmp = stock_strncmp(g_cur_tok->text, mem->stnamep,
                                    (unsigned int)g_cur_tok->len);
            } else {
                cmp = 1;
            }
            if (cmp == 0) {
                break;
            }
            mem = mem->stnextp;
        }
        if ((g_cur_tok->flags_34 & SHCFRT_TOK_HAS_BUCKET) == 0) {
            stock_free(g_cur_tok->text);
        }
        if (mem != 0) {
            if ((mem->stbitflg & 1) == 0) {
                mem_node->op = AST_MEMBER;
            } else {
                mem_node->op = AST_BIT_FIELD;
                mem_node->data.value.member.bit_offset =
                    (unsigned char)mem->stbitoff;
                mem_node->data.value.member.bit_size =
                    (unsigned char)mem->stbitsz;
            }
            mem_node->data.value.member.offset.bytes = mem->ststroff;
            mem_node->typep = mem->sttypep;
            mem_node->tbtype =
                (signed char)((base->tbtype & TB_QUAL_MASK) |
                              (unsigned char)TYPE_CODE(mem_node->typep));
            if (base->op != AST_CALL) {
                mem_node->flags_01 |= EXPR_LVALUE;
                if (!TB_IS_ARRAY(mem_node->tbtype) &&
                    (mem_node->tbtype & TB_CONST) == 0) {
                    mem_node->flags_01 |= EXPR_MODIFIABLE;
                }
            }
            link_ast_children(1, mem_node, base, 0, 0);
        } else {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_UNDEFINED_MEMBER, 0);
            mem_node = base;
        }
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_DOT_MEMBER, 0);
        mem_node = base;
    }
    return mem_node;
}

shcfrt_expr *SHC_CDECL build_arrow_member_expr(shcfrt_expr *base)
{
    shcfrt_expr *object;
    shcfrt_expr *result;
    shcfrt_member *mem;
    int cmp;

    result = base;
    if (TB_BASE(base->tbtype) != TB_POINTER && !TB_IS_ARRAY(base->tbtype)) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_ARROW_MEMBER, 0);
    } else {
        object = build_deref_expr(base);
        if (TB_IS_RECORD(object->tbtype)) {
            result = alloc_expr_node();
            mem = get_struct_members(object->typep);
            while (mem != 0) {
                if (g_cur_tok->len == (int)mem->stnamel) {
                    cmp = stock_strncmp(g_cur_tok->text, mem->stnamep,
                                        (unsigned int)g_cur_tok->len);
                } else {
                    cmp = 1;
                }
                if (cmp == 0) {
                    break;
                }
                mem = mem->stnextp;
            }
            if ((g_cur_tok->flags_34 & SHCFRT_TOK_HAS_BUCKET) == 0) {
                stock_free(g_cur_tok->text);
            }
            if (mem != 0) {
                if ((mem->stbitflg & 1) == 0) {
                    result->op = AST_MEMBER;
                } else {
                    result->op = AST_BIT_FIELD;
                    result->data.value.member.bit_offset =
                        (unsigned char)mem->stbitoff;
                    result->data.value.member.bit_size =
                        (unsigned char)mem->stbitsz;
                }
                result->data.value.member.offset.bytes = mem->ststroff;
                result->typep = mem->sttypep;
                result->tbtype =
                    (signed char)((object->tbtype & TB_QUAL_MASK) |
                                  (unsigned char)TYPE_CODE(result->typep));
                result->flags_01 |= EXPR_LVALUE;
                if (!TB_IS_ARRAY(result->tbtype) &&
                    (result->tbtype & TB_CONST) == 0) {
                    result->flags_01 |= EXPR_MODIFIABLE;
                }
                link_ast_children(1, result, object, 0, 0);
            } else {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_UNDEFINED_MEMBER, 0);
                result = object;
            }
        } else {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_ARROW_MEMBER, 0);
            result = object;
        }
    }
    return result;
}

shcfrt_expr *SHC_CDECL build_postinc_expr(int op_code, shcfrt_expr *operand)
{
    shcfrt_expr *node;
    const char *op_str;

    node = alloc_expr_node();
    if ((signed char)op_code == SHCFRT_PUNCT_INC) {
        node->op = AST_POST_INC;
        op_str = "++";
    } else {
        node->op = AST_POST_DEC;
        op_str = "--";
    }
    if (!TB_IS_ARITHMETIC(operand->tbtype) && !is_indexable_expr(operand)) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_POSTFIX_OPERAND, op_str);
        node->tbtype = TB_INT;
    } else {
        node->typep = operand->typep;
        node->tbtype = operand->tbtype;
        if ((operand->flags_01 & EXPR_MODIFIABLE) == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_INC_DEC_LVALUE, op_str);
        } else if (is_pointer_or_array_type((signed char)operand->tbtype)) {
            node->data.value.integer =
                get_type_size(operand->typep->link.next_type);
        }
    }
    link_ast_children(1, node, operand, 0, 0);
    return node;
}
