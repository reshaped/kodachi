// The pattern rules for comparisons, logic and casts, with their helpers.
#include "shcmdl_opt.h"
#if defined(SHC_SATURN)
#include "shcmdl_v4_rules.h"
#endif

il_node *SHC_CDECL simplify_negate(il_node *node)
{
    il_node *res;

    res = node;
    // VC6 builds R04's to R13's originals only with node's op on the left:
    // from the other order, it compares CL with AL, not AL with CL. VC4.1
    // takes either.
    if (node->op == node->child->op) {
        res = node->child->child;
        replace_node(node, res);
        free_node(node->child);
        free_node(node);
    } else if (node->op == IL_MINUS && node->child->op == IL_SUB) {
        res = node->child;
        swap_operands(res);
        replace_node(node, res);
        free_node(node);
    }
    return res;
}

il_node *SHC_CDECL simplify_relational(il_node *node)
{
    int is_min;
    int result;
    int range;

    if (node->child->op == IL_CONST) {
        node->op = mirror_or_negate_relop(node->op, 0);
        swap_operands(node);
    }

    if (node->child->next->op == IL_CONST &&
        ((node->child->next->type & TY_KIND_MASK) == TY_INTEGER ||
         (node->child->next->type & TY_BASE_MASK) == TY_POINTER)) {
        is_min = (node->op == IL_LT || node->op == IL_GE) ? 1 : 0;
        result = (node->op == IL_LT || node->op == IL_GT) ? 0 : 1;
        range = const_out_of_range(node->child->next);
        if (range != FOLD_OK) {
            node->child->next->type = TY_INT;
            // VC6 builds R04's to R13's originals only with each result a
            // conditional value: from an if in each arm, it has 304 bytes,
            // not 306. VC4.1 takes either.
            if (range == FOLD_OVERFLOW) {
                node->child->next->val =
                    (node->op == IL_LT || node->op == IL_LE) ? 1 : 0;
                node->op = IL_COMMA;
            } else {
                node->child->next->val =
                    (node->op == IL_LT || node->op == IL_LE) ? 0 : 1;
                node->op = IL_COMMA;
            }
        } else if (is_const_value(node->child->next,
                                  (unsigned int)type_limit(
                                      is_min, (char)node->child->next->type),
                                  (char)node->child->next->type) != 0) {
            node->child->next->val = result;
            node->child->next->type = TY_INT;
            node->op = IL_COMMA;
        }
    }
    return node;
}

int SHC_CDECL type_limit(int is_min, int type)
{
    int res;

    res = 0;
    switch (type) {
    case TY_CHAR:
        res = is_min ? -128 : 127;
        break;
    case TY_UCHAR:
        res = is_min ? 0 : 255;
        break;
    case TY_SHORT:
        res = is_min ? -32768 : 32767;
        break;
    case TY_USHORT:
        res = is_min ? 0 : 65535;
        break;
    // VC4.1 builds R10 to R03 only with the TY_LONG and TY_ULONG cases apart
    // from TY_INT and TY_UINT. Merging the cases shrinks the function from
    // 237 to 217 bytes in each of those releases. VC6 builds R04 to R13 from
    // either.
    case TY_INT:
        res = is_min ? (-2147483647 - 1) : 2147483647;
        break;
    case TY_UINT:
    case TY_POINTER:
        res = is_min ? 0 : -1;
        break;
    case TY_LONG:
        res = is_min ? (-2147483647 - 1) : 2147483647;
        break;
    case TY_ULONG:
        res = is_min ? 0 : -1;
        break;
    }
    return res;
}

il_node *SHC_CDECL simplify_not(il_node *node)
{
    il_node *res;
    signed char inv;

    res = node;
    inv = mirror_or_negate_relop(node->child->op, 1);
    if (inv != -1 && (node->child->child->type & TY_KIND_MASK) == TY_INTEGER &&
        (node->child->child->next->type & TY_KIND_MASK) == TY_INTEGER) {
        res = node->child;
        res->op = inv;
        replace_node(node, res);
        free_node(node);
    }
    return res;
}

signed char SHC_CDECL mirror_or_negate_relop(int op, int negate)
{
    signed char res;

    res = -1;
    switch ((char)op) {
    case IL_EQ:
        res = (signed char)(negate == 1 ? IL_NE : -1);
        break;
    case IL_NE:
        res = (signed char)(negate == 1 ? IL_EQ : -1);
        break;
    case IL_LT:
        res = (signed char)(negate == 1 ? IL_GE : IL_GT);
        break;
    case IL_LE:
        res = (signed char)(negate == 1 ? IL_GT : IL_GE);
        break;
    case IL_GT:
        res = (signed char)(negate == 1 ? IL_LE : IL_LT);
        break;
    case IL_GE:
        res = (signed char)(negate == 1 ? IL_LT : IL_LE);
        break;
    }
    return res;
}

il_node *SHC_CDECL simplify_conditional(il_node *node)
{
    il_node *res;

    res = node;
    if (node->child->op == IL_CONST) {
        res = copy_tree(
            0, is_const_value(node->child, 0, (char)node->child->type) != 0
                   ? node->child->next->next
                   : node->child->next);
        replace_and_free_node(node, res);
    }
    return res;
}

il_node *SHC_CDECL simplify_logical_and_or(il_node *node)
{
    il_node *res;
    short filn;
    short listno;
    unsigned short line;
    int short_val;

    filn = node->filn;
    line = node->line;
    listno = node->listno;
    res = node;
    short_val = (node->op == IL_AND) ? 0 : 1;

    if (node->child->op == IL_CONST) {
        if ((node->op == IL_AND &&
             is_const_value(node->child, 0, (char)node->child->type) != 0) ||
            (node->op == IL_OR &&
             is_const_value(node->child, 0, (char)node->child->type) == 0)) {
            res = new_const_node((char)node->type, short_val);
            res->filn = filn;
            res->line = line;
            res->listno = listno;
            replace_and_free_node(node, res);
        } else {
            if (node->child->next->op != IL_CONST) {
                res = copy_tree(COPY_SUBTREE, node->child->next);
                res = make_node(IL_NOT, (char)node->type, res, 0, 0);
                res = make_node(IL_NOT, (char)node->type, res, 0, 0);
            } else {
                res = new_const_node(
                    (char)node->type,
                    is_const_value(node->child->next, 0,
                                   (char)node->child->next->type) == 0
                        ? 1
                        : 0);
            }
            res->filn = filn;
            res->line = line;
            res->listno = listno;
            replace_and_free_node(node, res);
        }
    } else if (node->op == IL_OR
#if defined(SHC_SATURN)
               && !shcmdl_or_tests()
#endif
    ) {
        res = merge_or_of_bit_tests(node);
        res->filn = filn;
        res->line = line;
        res->listno = listno;
    }
    return res;
}

char SHC_CDECL common_bitop_pair(il_node *left, il_node *right)
{
    if (left->op == IL_B_AND && right->op == IL_B_AND) {
        return IL_B_AND;
    }
    if (left->op == IL_B_OR && right->op == IL_B_OR) {
        return IL_B_OR;
    }
    return 0;
}

il_node *SHC_CDECL postfix_to_prefix_incdec(il_node *node)
{
    if ((node->flag & IL_VALUE_USED) == 0) {
        node->op = (char)(node->op == IL_POI ? IL_PRI : IL_PRD);
    }
    return node;
}

unsigned int SHC_CDECL is_const_value(il_node *node, unsigned int value,
                                      int type)
{
    int res;
    unsigned int fp_buf[3];
    // VC4.1 builds R10's to R03's originals only with the converted
    // constant in a local of its own: from VC6's spelling, R03's has 329
    // bytes, not 331. VC6 builds R04's to R13's only with type's slot
    // reused: from the local, it addresses the result 8 bytes lower.
#if !SHC_VC6
    unsigned int conv;
#endif
    char t;

    res = 0;
    fp_buf[0] = 0;
    fp_buf[1] = 0;
    if (node->op == IL_CONST) {
        t = (char)type;
        if ((t & TY_KIND_MASK) == TY_INTEGER ||
            (t & TY_BASE_MASK) == TY_POINTER) {
#if SHC_VC6
            convert_constant(t, t, &node->val, &type);
            convert_constant(t, t, &value, &value);
            res = ((unsigned int)type == value) ? 1U : 0U;
#else
            convert_constant(t, t, &node->val, &conv);
            convert_constant(t, t, &value, &value);
            res = (conv == value) ? 1U : 0U;
#endif
        } else if ((t & TY_KIND_MASK) == TY_FLOATING &&
                   (t & TY_SIZE_MASK) == TY_SIZE_FLOAT) {
            convert_int_to_float(&value, fp_buf);
            fold_float_eq((const unsigned int *)&node->val, fp_buf, &res);
        } else if ((t & TY_KIND_MASK) == TY_FLOATING &&
                   (t & TY_SIZE_MASK) == TY_SIZE_DOUBLE) {
            convert_int_to_double(&value, fp_buf);
            fold_double_eq((const unsigned int *)&node->val, fp_buf, &res);
        } else if ((t & TY_KIND_MASK) == TY_FLOATING &&
                   (t & TY_SIZE_MASK) == TY_SIZE_LDOUBLE) {
            convert_int_to_ldouble(&value, fp_buf);
            fold_long_double_eq((const unsigned int *)&node->val, fp_buf, &res);
        }
    }
    return res;
}

int SHC_CDECL cast_type_rank(int distinguish_float, int type)
{
    int res;
    char t;

    res = 0;
    t = (char)type;
    if ((t & TY_KIND_MASK) == TY_FLOATING &&
        (t & TY_SIZE_MASK) == TY_SIZE_DOUBLE) {
        res = 6;
    } else if ((t & TY_KIND_MASK) == TY_FLOATING &&
               (t & TY_SIZE_MASK) == TY_SIZE_LDOUBLE) {
        res = 7;
    } else if ((t & TY_KIND_MASK) == TY_FLOATING &&
               (t & TY_SIZE_MASK) == TY_SIZE_FLOAT) {
        res = distinguish_float != 0 ? 5 : 4;
    } else if ((t & TY_BASE_MASK) == TY_INT || (t & TY_BASE_MASK) == TY_LONG ||
               (t & TY_BASE_MASK) == TY_POINTER) {
        res = 4;
    } else if ((t & TY_BASE_MASK) == TY_SHORT) {
        res = 3;
    } else if ((t & TY_BASE_MASK) == TY_CHAR) {
        res = 2;
    } else if ((t & TY_BASE_MASK) == TY_VOID) {
        res = 1;
    }
    return res;
}

int SHC_CDECL tree_has_float(il_node *node)
{
    int res;
    il_node *child;

    res = 0;
    for (child = node->child; child != 0; child = child->next) {
        res = tree_has_float(child);
        if (res == 1) {
            return res;
        }
    }
    if ((node->type & TY_KIND_MASK) == TY_FLOATING) {
        res = 1;
    }
    return res;
}

il_node *SHC_CDECL merge_or_of_bit_tests(il_node *node)
{
    il_node *res;
    il_node *lhs;
    il_node *rhs;
    il_node *lvar;
    il_node *rvar;
    char op;
    // VC6 builds R04's to R13's originals only with op_i a char: from an int,
    // it has 722 bytes, not 703. VC4.1 builds R10's to R03's only with op_i an
    // int: from a char, 454 of R26's 676 bytes differ.
#if SHC_VC6
    char op_i;
#else
    int op_i;
#endif
    il_node *c1;
    il_node *c2;
    il_node *or_const;
    il_node *var_copy;
    il_node *bit_nd;

    res = node;
    lhs = node->child;
    rhs = lhs->next;
    if (lhs->child != 0 && rhs->child != 0 && lhs->child->op == IL_ID &&
        (lhs->child->type & TY_VOLATILE) == 0 && rhs->child->op == IL_ID &&
        (rhs->child->type & TY_VOLATILE) == 0 &&
        lhs->child->symx == rhs->child->symx) {
        op = common_bitop_pair(lhs, rhs);
        op_i = op;
        if (op_i != 0 && lhs->child->next->op == IL_CONST &&
            rhs->child->next->op == IL_CONST) {
            c1 = copy_tree(COPY_SUBTREE, lhs->child->next);
            c2 = copy_tree(COPY_SUBTREE, rhs->child->next);
            or_const = make_node(IL_B_OR, (char)node->child->type, c1, c2, 0);
            var_copy = copy_tree(COPY_SUBTREE, node->child->child);
            if (op == IL_B_OR) {
                replace_and_free_node(node->child, var_copy);
                replace_and_free_node(node->child->next, or_const);
                node->child->next = fold_constants(or_const);
            } else {
                bit_nd = make_node(op_i, (char)node->child->type, var_copy,
                                   or_const, 0);
                bit_nd->child->next = fold_constants(or_const);
                res = make_node(IL_NOT, (char)node->type, bit_nd, 0, 0);
                res = make_node(IL_NOT, (char)node->type, res, 0, 0);
                replace_and_free_node(node, res);
            }
        }
    } else if (lhs->child != 0 && rhs->child != 0) {
        lvar = lhs->child;
        rvar = rhs->child;
        if (lhs->op == IL_NOT && lvar->op == IL_NOT) {
            lhs = lvar->child;
            lvar = lhs->child;
        }
        if (rhs->op == IL_NOT && rvar->op == IL_NOT) {
            rhs = rvar->child;
            rvar = rhs->child;
        }
        op = common_bitop_pair(lhs, rhs);
        op_i = op;
        if (op_i != 0 && op == IL_B_AND && lvar != 0 && rvar != 0 &&
            lvar->op == IL_ID && (lvar->type & TY_VOLATILE) == 0 &&
            rvar->op == IL_ID && (rvar->type & TY_VOLATILE) == 0 &&
            lvar->symx == rvar->symx && lhs->child->next->op == IL_CONST &&
            rhs->child->next->op == IL_CONST) {
            c1 = copy_tree(COPY_SUBTREE, lhs->child->next);
            c2 = copy_tree(COPY_SUBTREE, rhs->child->next);
            or_const =
                make_node(IL_B_OR, (char)node->child->next->type, c1, c2, 0);
            var_copy = copy_tree(COPY_SUBTREE, lvar);
            bit_nd = make_node(op_i, (char)node->child->next->type, var_copy,
                               or_const, 0);
            bit_nd->child->next = fold_constants(or_const);
            res = make_node(IL_NOT, (char)node->type, bit_nd, 0, 0);
            res = make_node(IL_NOT, (char)node->type, res, 0, 0);
            replace_and_free_node(node, res);
        }
    }
    return res;
}

il_node *SHC_CDECL simplify_equality(il_node *node)
{
    il_node *res;
    short filn;
    unsigned short line;
    short listno;
    int eq_val;
    il_node *inner;
    il_node *c1;
    il_node *c2;

    res = node;
    filn = node->filn;
    line = node->line;
    listno = node->listno;
    eq_val = (node->op == IL_EQ) ? 1 : 0;
    if (node->child->op == IL_CONST) {
        swap_operands(node);
    }
    if ((c1 = node->child)->op == IL_ID && (c1->type & TY_VOLATILE) == 0 &&
        (c2 = c1->next)->op == IL_ID && (c2->type & TY_VOLATILE) == 0 &&
        c1->symx == c2->symx) {
        res = new_const_node(node->type & TY_UNQUALIFIED_MASK, eq_val);
        res->filn = filn;
        res->line = line;
        res->listno = listno;
        replace_and_free_node(node, res);
    } else if (node->child->next->op == IL_CONST) {
        if (const_out_of_range(node->child->next) != 0) {
            node->child->next->val = (node->op == IL_EQ) ? 0 : 1;
            node->child->next->type = TY_INT;
            node->op = IL_COMMA;
        } else if (is_const_value(node->child->next, 0,
                                  (char)node->child->next->type) != 0) {
            res = copy_tree(COPY_SUBTREE, node->child);
            if (is_condition_operand(node) != 0 && res->op == IL_CAST &&
                res->child->op == IL_B_QUALIFY &&
                (node->op == IL_NE ||
                 (node->op == IL_EQ &&
                  (res->child->type & TY_UNSIGNED) != 0))) {
                inner = res->child;
                node->type = inner->type;
                inner->parent = 0;
                res->child = 0;
                free_node(res);
                res = inner;
            }
            res = make_node(IL_NOT, (char)node->type, res, 0, 0);
            if (node->op == IL_NE) {
                res = make_node(IL_NOT, (char)node->type, res, 0, 0);
            }
            res->filn = filn;
            res->line = line;
            res->listno = listno;
            replace_and_free_node(node, res);
        }
    }
    return res;
}

int SHC_CDECL const_out_of_range(il_node *node)
{
    int status;
    unsigned char type;
    char signed_type;
    unsigned int discarded_bits;

    status = FOLD_OK;
    type = node->type;
    if ((type & TY_BASE_MASK) == TY_CHAR) {
        signed_type = TY_CHAR;
        discarded_bits = 0xffffff00U;
    } else if ((type & TY_BASE_MASK) == TY_SHORT) {
        signed_type = TY_SHORT;
        discarded_bits = 0xffff0000U;
    } else {
        return FOLD_OK;
    }
    if ((type & TY_KIND_MASK) == TY_INTEGER && (type & TY_UNSIGNED) != 0) {
        if (((unsigned int)node->val & discarded_bits) != 0) {
            status = FOLD_OVERFLOW;
        }
    } else if (type_limit(0, signed_type) < node->val) {
        status = FOLD_OVERFLOW;
    } else if (type_limit(1, signed_type) > node->val) {
        status = FOLD_UNDERFLOW;
    }
    return status;
}

il_node *SHC_CDECL simplify_cast(il_node *node)
{
    il_node *parent;
    il_node *result;
    il_node *child;

    result = node;
    parent = node->parent;
    child = node->child;
    node->type &= (unsigned char)~TY_VOLATILE;
    // VC6 builds R04's to R13's originals only with node's type on the left:
    // from the other order, it compares DL with CL, not CL with DL. VC4.1
    // takes either.
    if (node->type == child->type) {
        replace_node(node, child);
        free_node(node);
        result = child;
    } else if (((node->type & TY_BASE_MASK) == TY_INT ||
                (node->type & TY_BASE_MASK) == TY_LONG) &&
               ((child->type & TY_BASE_MASK) == TY_INT ||
                (child->type & TY_BASE_MASK) == TY_LONG) &&
               IS_UNSIGNED_INTEGER(node->type) ==
                   IS_UNSIGNED_INTEGER(child->type)) {
        if (child->op != IL_ID) {
            child->type = node->type;
        }
        replace_node(node, child);
        free_node(node);
        result = child;
    } else if (tree_has_float(node) == 0 && parent->op == IL_CAST &&
               inner_cast_rank_ok((char)parent->type, (char)node->type,
                                  (char)child->type) != 0 &&
               inner_cast_kind_ok((char)parent->type, (char)node->type,
                                  (char)child->type) != 0) {
        replace_node(node, child);
        free_node(node);
        result = child;
    }
    return result;
}

int SHC_CDECL inner_cast_rank_ok(char outer_ty, char mid_ty, char inner_ty)
{
    // VC4.1 needs these orders of the locals, which differ by release: from
    // R32's order in all six, --fit settles neither R26 nor R03. R32's
    // original also compares r_outer with a copy of r_mid in an unsigned
    // mid_rank: without it, 1 of 213 bytes differs.
#if SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5101
    int res;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    unsigned int mid_rank;
#endif
    int r_outer;
    int r_mid;
    int r_inner;
#elif SHC_RELEASE >= 5103
    int r_mid;
    int r_outer;
    int r_inner;
    int res;
#else
#if SHC_RELEASE == 5010 || SHC_RELEASE == 5028
    int r_outer;
#endif
    int r_mid;
    int r_inner;
#if SHC_RELEASE == 5026
    int r_outer;
#endif
    int res;
#endif

    res = 0;
    r_outer = cast_type_rank(0, outer_ty);
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    mid_rank = r_mid = cast_type_rank(0, mid_ty);
#else
    r_mid = cast_type_rank(0, mid_ty);
#endif
    r_inner = cast_type_rank(0, inner_ty);
    // VC6 builds R04's to R13's originals only with r_mid on the left of the
    // first two tests and these operand orders after. From VC4.1's orders it
    // compares EBP with ESI, not ESI with EBP, and 8 of 190 bytes differ.
    // VC4.1 builds R28's, R32's, R01's and R03's only from its own: from
    // VC6's, 1 or 2 of 213 bytes differ.
#if SHC_VC6
    if ((r_mid >= r_inner || r_mid >= r_outer) &&
        (r_outer != r_mid ||
         cast_type_rank(1, outer_ty) == cast_type_rank(1, mid_ty)) &&
        (r_mid != r_inner ||
         cast_type_rank(1, mid_ty) == cast_type_rank(1, inner_ty)) &&
        (r_inner != r_outer ||
         cast_type_rank(1, inner_ty) == cast_type_rank(1, outer_ty))) {
#else
    if ((r_inner <= r_mid || r_outer <= r_mid) &&
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
        ((unsigned int)r_outer != mid_rank ||
         cast_type_rank(1, mid_ty) == cast_type_rank(1, outer_ty)) &&
#else
        (r_outer != r_mid ||
         cast_type_rank(1, mid_ty) == cast_type_rank(1, outer_ty)) &&
#endif
        (r_inner != r_mid ||
         cast_type_rank(1, inner_ty) == cast_type_rank(1, mid_ty)) &&
        (r_outer != r_inner ||
         cast_type_rank(1, inner_ty) == cast_type_rank(1, outer_ty))) {
#endif
        res = 1;
    }
    return res;
}

int SHC_CDECL inner_cast_kind_ok(char outer_ty, char mid_ty, char inner_ty)
{
    int k_outer;
    int k_mid;
    int r_mid;
    int r_inner;
    int res;

    k_outer = cast_type_rank(1, outer_ty);
    k_mid = cast_type_rank(1, mid_ty);
    r_mid = cast_type_rank(0, mid_ty);
    r_inner = cast_type_rank(0, inner_ty);
    res = 0;
    // VC6 builds R04's to R13's originals only with k_outer and r_mid on the
    // left below: from the other orders, 5 of 179 bytes differ. VC4.1 takes
    // either.
    if ((inner_ty & TY_KIND_MASK) == TY_FLOATING ||
        (inner_ty & TY_BASE_MASK) == TY_VOID) {
        res = 1;
    }
    if (((inner_ty & TY_KIND_MASK) == TY_INTEGER &&
         (inner_ty & TY_UNSIGNED) != 0) ||
        (inner_ty & TY_BASE_MASK) == TY_POINTER) {
        if (((mid_ty & TY_KIND_MASK) != TY_INTEGER) ||
            (((mid_ty & TY_KIND_MASK) == TY_INTEGER) &&
             (mid_ty & TY_UNSIGNED) != 0) ||
            k_outer <= k_mid || r_mid != r_inner) {
            res = 1;
        }
    } else if ((inner_ty & TY_KIND_MASK) == TY_INTEGER) {
        if (!((((mid_ty & TY_KIND_MASK) == TY_INTEGER &&
                (mid_ty & TY_UNSIGNED) != 0) ||
               (mid_ty & TY_BASE_MASK) == TY_POINTER) &&
              k_outer > k_mid)) {
            res = 1;
        }
    }
    return res;
}
