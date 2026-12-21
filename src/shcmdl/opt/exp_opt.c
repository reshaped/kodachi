// The expression pass over each block's trees, with constant folding.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"
#include "shcmdl_io.h"
#include "shcmdl_opt.h"

void SHC_CDECL opt_exp_all_blocks(void)
{
    bblock *block;

    for (block = g_f_chain->f_next; block != 0; block = block->f_next) {
        opt_exp_block(block);
    }
    g_opt_exp_pass++;
}

void SHC_CDECL opt_exp_block(bblock *block)
{
    node_list *stmt;

    for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
        if ((g_debug_flags & SHCMDL_DEBUG_EXPRESSION_TRACES) != 0) {
            dump_tree(stmt->node, 1, "cnt_expblk");
        }
        stmt->node = opt_exp(stmt->node);
        if ((g_debug_flags & SHCMDL_DEBUG_EXPRESSION_TRACES) != 0) {
            dump_tree(stmt->node, 1, TRACE_OPT_EXP_AFTER);
        }
        if (g_opt_exp_pass == 0) {
            report_fold_warnings(stmt->node);
        }
    }
}

// Count res's nodes, and return it with IL_HAS_CALL where it or an operand has
// a call. The originals repeat this at the end of both of opt_exp's paths.
// With one shared tail, VC4.1 makes 38 bytes fewer and VC6 36.
#define RETURN_COUNTED(res, child)                                             \
    {                                                                          \
        (res)->nodes = 1;                                                      \
        if ((res)->op == IL_CALL) {                                            \
            (res)->flag |= IL_HAS_CALL;                                        \
        }                                                                      \
        for ((child) = (res)->child; (child) != 0; (child) = (child)->next) {  \
            (res)->nodes = (unsigned char)((res)->nodes + (child)->nodes);     \
            (res)->flag |= (short)((child)->flag & IL_HAS_CALL);               \
        }                                                                      \
        return (res);                                                          \
    }

il_node *SHC_CDECL opt_exp(il_node *node)
{
    il_node *res;
    il_node *child;

    // R03's path below keeps node when the target isn't the SH-1.
    res = node;
    node->flag &= ~IL_HAS_SIDE_EFFECT;
    node->flag &= ~IL_HAS_VOLATILE;
    node->flag &= ~IL_HAS_CALL;

    if (g_opt_exp_identical_only != 0) {
        res = simplify_identical_operands(node);
        if (res == node) {
            for (child = res->child; child != 0; child = child->next) {
                child = opt_exp(child);
                // VC6 builds R04's to R13's originals only with res on the
                // left here and below, and node left of res after the loop.
                // From the other orders it compares ECX with ESI, not ESI with
                // ECX. VC4.1 takes either.
                if (res != child->parent) {
                    res = child;
                    break;
                }
            }
        }
        RETURN_COUNTED(res, child);
    }

    // R03 alone runs optimize_array_index only for the SH-1. From R04 on it
    // runs for every CPU, and narrows the multiply only for the SH-1.
#if SHC_RELEASE == 5103
    if (g_cmn_info->cpu == SHCMDL_CPU_SH1) {
        res = optimize_array_index(node);
    }
    res = narrow_expression_size(res);
#else
    res = narrow_expression_size(optimize_array_index(node));
#endif
    set_value_used_flag(res);
    for (child = res->child; child != 0; child = child->next) {
        child = opt_exp(child);
        if (res != child->parent) {
            res = child;
            break;
        }
    }

    if (node == res && res->op >= IL_CAST) {
        res = discard_unused_values(res);
        if (res->op != IL_ID && res->op != IL_CONST && res->op != IL_NULL) {
            res = fold_constants(res);
            res = optimize_shift_chain(res);
            res = reassociate_expression(res);
            res = apply_pattern_rule(res);
            // The target has an FPU if it is the SH-3E or the SH-4 through
            // R28, and if fpu_flags has SHC_FPU_PRESENT from R31 on.
            if (g_cmn_info->optimize != 0 && g_function_aborted == 0 &&
#if SHC_RELEASE == 5010
                ((g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
                  g_cmn_info->fpu_flags == SHCMDL_FPU_SH3E)
                     ? 1
                     : (g_cmn_info->cpu == SHCMDL_CPU_SH4 ? 2 : 0)) != 0) {
#elif SHC_RELEASE >= 5031
                (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0) {
#else
                (g_cmn_info->cpu == SHCMDL_CPU_SH4 ||
                 (g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
                  g_cmn_info->fpu_flags == SHCMDL_FPU_SH3E))) {
#endif
                res = expand_unsigned_float_assign(res);
            }
            res = discard_unused_values(res);
        }
    }

    RETURN_COUNTED(res, child);
}

il_node *SHC_CDECL fold_constants(il_node *node)
{
    il_node *res;
    int cls;
    short warn;

    res = node;
    if ((g_fold_op_table[(int)node->op] != 0 || node->op == IL_CAST) &&
        node->child->op == IL_CONST &&
        (node->child->next == 0 || node->child->next->op == IL_CONST)) {
        if ((g_debug_flags & SHCMDL_DEBUG_FOLDING) != 0) {
            dump_tree(node, 1, "folding");
        }
        if ((node->type & TY_BASE_MASK) == TY_VOID) {
            return node;
        }
        if ((node->type & TY_KIND_MASK) == TY_ARRAY) {
            node->type = TY_ULONG;
        }
        res = new_node(IL_CONST,
                       (unsigned char)(node->type & TY_UNQUALIFIED_MASK));
        res->filn = node->filn;
        res->line = node->line;
        res->listno = node->listno;
        if (node->op == IL_CAST) {
            convert_constant((char)node->type, (char)node->child->type,
                             &node->child->val, &res->val);
        } else {
            // A comparison and a logical negation yield an int, so their
            // operand's type picks the folder's class.
            if (IS_COMPARISON(node->op) || node->op == IL_NOT) {
                cls = type_arith_class((char)node->child->type);
            } else {
                cls = type_arith_class((char)node->type);
            }
            if (node->child->next != 0) {
                warn = shcmdl_fold_binary((int)node->op, cls, &node->child->val,
                                          &node->child->next->val, &res->val);
                switch (warn) {
                case SHCMDL_FP_STATUS_INVALID:
                    g_fold_warnings |= FOLD_WARN_INVALID;
                    break;
                case SHCMDL_FP_STATUS_DIV_ZERO:
                    g_fold_warnings |= FOLD_WARN_FLOAT_DIV_ZERO;
                    break;
                case SHCMDL_FP_STATUS_INT_DIV_ZERO:
                    g_fold_warnings |= FOLD_WARN_DIV_ZERO;
                    break;
                }
            } else {
                shcmdl_fold_unary((int)node->op, cls, &node->child->val,
                                  &res->val);
            }
            convert_constant((char)node->type, (char)node->type, &res->val,
                             &res->val);
        }
        replace_and_free_node(node, res);
        if ((g_debug_flags & SHCMDL_DEBUG_FOLDING) != 0) {
            dump_tree(res, 1, TRACE_FOLDING_CHANGE);
        }
    }
    return res;
}

void SHC_CDECL convert_constant(int dst_type, int src_type, void *src,
                                void *dst)
{
    int dst_cls;
    int src_cls;
    shcmdl_convert_fn fn;
    unsigned int *s;
    unsigned int *d;
    char dt;

    dt = (char)dst_type;
    dst_cls = type_arith_class(dt);
    src_cls = type_arith_class((char)src_type);
    fn = g_convert_table[src_cls][dst_cls];
    d = (unsigned int *)dst;
    if (fn != 0) {
        fn(src, dst);
    } else {
        s = (unsigned int *)src;
        d[0] = s[0];
        if (dst_cls == ARITH_DOUBLE) {
            d[1] = s[1];
        }
        if (dst_cls == ARITH_LDOUBLE) {
            d[1] = s[1];
            d[2] = s[2];
        }
    }

    // VC6 builds R04's to R13's originals only with the zero extension tested
    // first: from the sign extension first, it lays the two arms out in the
    // other order. VC4.1 takes either.
    if ((dt & TY_BASE_MASK) == TY_CHAR) {
        if (((dt & TY_KIND_MASK) == TY_INTEGER && (dt & TY_UNSIGNED) != 0) ||
            (d[0] & 0x80) == 0) {
            d[0] &= 0xffU;
        } else {
            d[0] |= 0xffffff00U;
        }
    }
    if ((dt & TY_BASE_MASK) == TY_SHORT) {
        if (((dt & TY_KIND_MASK) == TY_INTEGER && (dt & TY_UNSIGNED) != 0) ||
            (d[0] & 0x8000) == 0) {
            d[0] &= 0xffffU;
        } else {
            d[0] |= 0xffff0000U;
        }
    }
}

void SHC_CDECL report_fold_warnings(il_node *node)
{
    if ((g_fold_warnings & FOLD_WARN_INVALID) != 0) {
        report_message(SHCMDL_MSG_FLOAT_INVALID, node, 0);
    }
    if ((g_fold_warnings & FOLD_WARN_FLOAT_DIV_ZERO) != 0) {
        report_message(SHCMDL_MSG_FLOAT_DIV_ZERO, node, 0);
    }
    if ((g_fold_warnings & FOLD_WARN_DIV_ZERO) != 0) {
        report_message(SHCMDL_MSG_DIV_ZERO, node, 0);
    }
    g_fold_warnings = 0;
}

il_node *SHC_CDECL expand_unsigned_float_assign(il_node *node)
{
    if (node->op == IL_ASSIGN) {
        if ((node->type & TY_BASE_MASK) == TY_FLOAT) {
            return expand_unsigned_to_float(node);
        }
        if ((node->type & TY_KIND_MASK) == TY_INTEGER &&
            (node->type & TY_BASE_MASK) != TY_CHAR &&
            (node->type & TY_BASE_MASK) != TY_SHORT &&
            (node->type & TY_UNSIGNED) != 0) {
            return expand_float_to_unsigned(node);
        }
    }
    return node;
}

il_node *SHC_CDECL expand_unsigned_to_float(il_node *node)
{
    // VC4.1 builds R10's code, which R28, R32 and R01 take too, only with rhs
    // declared last: from rhs first, 17 of its 355 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5010
    il_node *conv;
    il_node *tmp_id;
    il_node *assign_node;
    il_node *zero_f;
    il_node *cond;
    il_node *tmp_use;
    il_node *rhs;
#else
    il_node *rhs;
    il_node *conv;
    il_node *tmp_id;
    il_node *assign_node;
    il_node *zero_f;
    il_node *cond;
    il_node *tmp_use;
#endif
    il_node *cnode;
    il_node *add_node;
    il_node *cond_expr;
    float fbits;

    rhs = node->child->next;
    if (rhs->op == IL_CAST && (rhs->type & TY_BASE_MASK) == TY_FLOAT &&
        (rhs->child->type & TY_KIND_MASK) == TY_INTEGER &&
        (rhs->child->type & TY_BASE_MASK) != TY_CHAR &&
        (rhs->child->type & TY_BASE_MASK) != TY_SHORT &&
        (rhs->child->type & TY_UNSIGNED) != 0) {
        conv = copy_tree(COPY_SIBLING_LIST, rhs->child);
        conv = make_node(IL_CAST, TY_LONG, conv, 0, 0);
        conv = make_node(IL_CAST, (char)rhs->type, conv, 0, 0);
        tmp_id = new_temp_id((char)rhs->type);
        assign_node = make_node(IL_ASSIGN, (char)rhs->type, tmp_id, conv, 0);
        zero_f = new_const_node(TY_INT, 0);
        zero_f = make_node(IL_CAST, (char)rhs->type, zero_f, 0, 0);
        cond = make_node(IL_LT, TY_INT, assign_node, zero_f, 0);
        tmp_use = copy_tree(COPY_NODE, tmp_id);
        cnode = new_node(IL_CONST, TY_FLOAT);
        // The original copies the float a byte at a time. With memcpy, VC4.1
        // has 334 bytes, not 355. VC6 has 304, not 320.
        fbits = 4294967296.0F;
        ((char *)&cnode->val)[0] = ((char *)&fbits)[0];
        ((char *)&cnode->val)[1] = ((char *)&fbits)[1];
        ((char *)&cnode->val)[2] = ((char *)&fbits)[2];
        ((char *)&cnode->val)[3] = ((char *)&fbits)[3];
        add_node = make_node(IL_ADD, (char)rhs->type, tmp_use, cnode, 0);
        cond_expr = make_node(IL_COND, (char)rhs->type, cond, add_node,
                              copy_tree(COPY_NODE, tmp_use));
        replace_and_free_node(rhs->child, cond_expr);
    }
    return node;
}

il_node *SHC_CDECL expand_float_to_unsigned(il_node *node)
{
    unsigned char ty;
    // VC4.1 builds R10's original only with rhs declared first: from rhs
    // last, 15 of its 363 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5010
    il_node *rhs;
    il_node *tmp;
    il_node *copy;
#else
    il_node *copy;
    il_node *tmp;
    il_node *rhs;
#endif
    il_node *asgn;
    il_node *cnode;
    il_node *gt;
    il_node *sub;
    il_node *cond;
    il_node *cast_nd;
    float fbits;

    rhs = node->child->next;
    if (rhs->op == IL_CAST) {
        if (((ty = rhs->type) & TY_KIND_MASK) == TY_INTEGER &&
            (ty & TY_BASE_MASK) != TY_CHAR && (ty & TY_BASE_MASK) != TY_SHORT &&
            (ty & TY_UNSIGNED) != 0 &&
            (rhs->child->type & TY_BASE_MASK) == TY_FLOAT) {
            copy = copy_tree(COPY_SIBLING_LIST, rhs->child);
            tmp = new_temp_id((char)rhs->child->type);
            asgn = make_node(IL_ASSIGN, (char)rhs->child->type, tmp, copy, 0);
            cnode = new_node(IL_CONST, TY_FLOAT);
            // VC6 builds R04's to R13's originals only with each constant
            // copied out of a float local. From its bits as an unsigned int,
            // it stores the four bytes as immediates. VC4.1 takes either.
            fbits = 2147483648.0F;
            ((unsigned char *)&cnode->val)[0] = ((unsigned char *)&fbits)[0];
            ((unsigned char *)&cnode->val)[1] = ((unsigned char *)&fbits)[1];
            ((unsigned char *)&cnode->val)[2] = ((unsigned char *)&fbits)[2];
            ((unsigned char *)&cnode->val)[3] = ((unsigned char *)&fbits)[3];
            gt = make_node(IL_GT, TY_INT, asgn, cnode, 0);
            tmp = copy_tree(COPY_NODE, tmp);
            cnode = new_node(IL_CONST, TY_FLOAT);
            fbits = 4294967296.0F;
            ((unsigned char *)&cnode->val)[0] = ((unsigned char *)&fbits)[0];
            ((unsigned char *)&cnode->val)[1] = ((unsigned char *)&fbits)[1];
            ((unsigned char *)&cnode->val)[2] = ((unsigned char *)&fbits)[2];
            ((unsigned char *)&cnode->val)[3] = ((unsigned char *)&fbits)[3];
            sub = make_node(IL_SUB, (char)rhs->child->type, tmp, cnode, 0);
            cond = make_node(IL_COND, (char)rhs->child->type, gt, sub,
                             copy_tree(COPY_NODE, tmp));
            cast_nd = make_node(IL_CAST, TY_LONG, cond, 0, 0);
            replace_and_free_node(rhs->child, cast_nd);
        }
    }
    return node;
}
