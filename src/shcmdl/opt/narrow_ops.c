// The narrowing helpers: index types, conditions, byte bit tests and
// compound assignments.
#include "shcmdl_opt.h"

#define IS_GBR_CHAR(id)                                                        \
    ((id)->op == IL_ID && (id)->symx > 0 &&                                    \
     (g_symtab[(id)->symx].attr & SYM_GBR_MASK) != 0 &&                        \
     ((id)->type & TY_BASE_MASK) == TY_CHAR)
#define MASK_FITS_BYTE(mask) ((mask)->val >= 0 && (mask)->val <= 0xff)

signed char SHC_CDECL select_index_type_for_range(int hi, int lo, int offset,
                                                  int stride, int array_size,
                                                  int has_offset)
{
    signed char type;
    int i;

    type = -1;
    for (i = 0; i < INDEX_TYPE_COUNT; i++) {
        if (has_offset != 0) {
            if (offset >= 0) {
                if (stride >= g_index_type_ranges[i].max_val / offset) {
                    continue;
                }
            } else {
                if (stride <= g_index_type_ranges[i].max_val / offset ||
                    (int)((unsigned int)offset * stride +
                          g_index_type_ranges[i].max_val) <= array_size) {
                    continue;
                }
            }
            type = TY_ULONG;
        }
        if (hi <= g_index_type_ranges[i].max_val &&
            g_index_type_ranges[i].min_val <= lo) {
            type = (signed char)g_index_type_ranges[i].type;
            break;
        }
    }
    return type;
}

int SHC_CDECL is_condition_operand(il_node *node)
{
    int is_condition;
    int position;

    is_condition = 0;
    position = operand_index(node);
    // VC6 lays a switch's cases out in source order, and builds R04's to
    // R13's originals only with IL_FOR first: from IL_FOR after IL_COND, 19
    // of 214 bytes differ. VC4.1 takes either.
    switch (node->parent->op) {
    case IL_FOR:
        if (position == 4) {
            is_condition = 1;
        }
        break;
    case IL_IF:
    case IL_COND:
        if (position == 1) {
            is_condition = 1;
        }
        break;
    case IL_WHILE:
    case IL_DO:
        if (position != 1) {
            is_condition = 1;
        }
        break;
    }
    return is_condition;
}

il_node *SHC_CDECL narrow_bit_test_to_char(il_node *lhs, il_node *rhs)
{
    il_node *parent;
    il_node *id;
    il_node *mask;
    unsigned char byte_type;

    parent = lhs->parent;
    if (lhs->op == IL_CONST) {
        id = rhs->child;
        if (IS_GBR_CHAR(id) && MASK_FITS_BYTE(lhs)) {
            byte_type = id->type;
            lhs->type = byte_type;
            strip_operand_casts(lhs, rhs);
            goto narrowed;
        }
        return parent;
    }
    if (rhs->op == IL_CONST) {
        id = lhs->child;
        if (IS_GBR_CHAR(id) && MASK_FITS_BYTE(rhs)) {
            byte_type = id->type;
            rhs->type = byte_type;
            strip_operand_casts(lhs, rhs);
            goto narrowed;
        }
        return parent;
    }
    if ((lhs->child->op == IL_ID && rhs->child->op == IL_CONST) ||
        (lhs->child->op == IL_CONST && rhs->child->op == IL_ID)) {
        if (IS_GBR_CHAR(lhs->child)) {
            mask = rhs->child;
            if (MASK_FITS_BYTE(mask)) {
                byte_type = lhs->child->type;
                mask->type = byte_type;
                strip_operand_casts(lhs, rhs);
                goto narrowed;
            }
        }
        // VC6 builds R04's to R13's originals only with rhs->child read at
        // each use: from a copy in id, it has 416 bytes, not 470. VC4.1 takes
        // either.
        if (IS_GBR_CHAR(rhs->child) && MASK_FITS_BYTE(lhs->child)) {
            byte_type = rhs->child->type;
            lhs->child->type = byte_type;
            strip_operand_casts(lhs, rhs);
            goto narrowed;
        }
        // The originals return here and again below. Without this return,
        // VC4.1 has 456 bytes, not 466.
        return parent;
    }
    return parent;

narrowed:
    parent->type = byte_type;
    return parent;
}

void SHC_CDECL strip_operand_casts(il_node *lhs, il_node *rhs)
{
    if (lhs->op == IL_CAST) {
        replace_node(lhs, lhs->child);
        lhs->child = 0;
        free_node(lhs);
    }
    if (rhs->op == IL_CAST) {
        replace_node(rhs, rhs->child);
        rhs->child = 0;
        free_node(rhs);
    }
}

int SHC_CDECL classify_size_conversion(signed char dst_ty, signed char mid_ty,
                                       signed char src_ty)
{
    int conversion = 0;

    if (src_ty == -1 || ((src_ty ^ dst_ty) & TY_BASE_MASK) == 0) {
        if (((dst_ty & TY_BASE_MASK) == TY_CHAR &&
             (mid_ty & TY_KIND_MASK) == TY_INTEGER) ||
            ((dst_ty & TY_BASE_MASK) == TY_SHORT &&
             ((mid_ty & TY_BASE_MASK) == TY_INT ||
              (mid_ty & TY_BASE_MASK) == TY_LONG))) {
            conversion = NARROW_SAME_WIDTH_MIXED;
        }
    } else if ((dst_ty & TY_BASE_MASK) == TY_CHAR) {
        if (((mid_ty & TY_BASE_MASK) == TY_INT ||
             (mid_ty & TY_BASE_MASK) == TY_LONG) &&
            (src_ty & TY_BASE_MASK) == TY_SHORT) {
            conversion = NARROW_SHORT_TO_CHAR_MIXED;
        }
    } else if ((dst_ty & TY_BASE_MASK) == TY_SHORT) {
        if (((mid_ty & TY_BASE_MASK) == TY_INT ||
             (mid_ty & TY_BASE_MASK) == TY_LONG) &&
            (src_ty & TY_BASE_MASK) == TY_CHAR) {
            conversion = NARROW_CHAR_TO_SHORT_MIXED;
        }
    }
    if (conversion != 0) {
        if (IS_UNSIGNED_INTEGER(dst_ty) == IS_UNSIGNED_INTEGER(mid_ty)) {
            // VC6 builds R04's to R13's originals only with one return: from
            // an early return here, it has 272 bytes, not 274. VC4.1 takes
            // either.
            if (src_ty == -1) {
                conversion = NARROW_SAME_WIDTH;
            } else if (IS_UNSIGNED_INTEGER(dst_ty) ==
                       IS_UNSIGNED_INTEGER(src_ty)) {
                conversion++;
            }
        }
    }
    return conversion;
}

void SHC_CDECL unlink_from_common_expression_chains(il_node *node)
{
    il_node *child;
    // The loop below sets new_head at least once, since cur starts at node.
    il_node *new_head SHCMDL_NATIVE_INIT(0);
    il_node *cur;
    il_node *prev;

    for (child = node->child; child != 0; child = child->next) {
        unlink_from_common_expression_chains(child);
    }
    if (node == node->cmnexp) {
        for (cur = node; cur != 0; cur = cur->refchn) {
            new_head = cur->refchn;
            if (new_head != 0 && new_head->refchn == 0) {
                new_head->cmnexp = new_head;
                // VC6 builds R04's to R13's originals only with the record
                // stored through new_head->cmnexp and node on the left of the
                // test below: from new_head->duptr, 99 of 169 bytes differ,
                // and from cur == node, 1. VC4.1 builds R10's to R03's only
                // through new_head->cmnexp too: from new_head->duptr, each has
                // 175 bytes, not 181. It takes either order of the test.
                new_head->cmnexp->duptr = node->cmnexp->duptr;
                if (new_head->cmnexp->duptr != 0) {
                    new_head->cmnexp->duptr->node = new_head;
                }
                cur->refchn = 0;
                break;
            }
        }
        cur = node->refchn;
        if (cur != new_head) {
            new_head->refchn = cur;
        }
        node->refchn = 0;
        for (; cur != 0; cur = cur->refchn) {
            cur->cmnexp = new_head;
        }
    } else if (node->cmnexp != 0) {
        for (cur = node->cmnexp; cur != 0; cur = cur->refchn) {
            if (node == cur) {
                prev->refchn = cur->refchn;
                break;
            }
            prev = cur;
        }
    }
}

void SHC_CDECL cast_operands_to_node_type(il_node *node)
{
    il_node *operand;
    il_node *cast;

    for (operand = node->child; operand != 0; operand = operand->next) {
        if (operand->op == IL_CAST) {
            operand->type = node->type & TY_UNQUALIFIED_MASK;
        } else {
            cast = new_node(IL_CAST, node->type & TY_UNQUALIFIED_MASK);
            insert_parent(operand, cast);
            operand = cast;
        }
    }
}

il_node *SHC_CDECL narrow_compound_assignment(il_node *node)
{
    unsigned char dst_ty;
    signed char rhs_ty;
    signed char inner_ty;
    signed char op;
    int conversion;
    int rhs_unsigned;
    il_node *rhs;
    il_node *cast_nd;
    int dst_unsigned;
    il_node **operand;

    dst_ty = (unsigned char)(node->type & TY_UNQUALIFIED_MASK);
    rhs_ty = (signed char)(node->child->next->type & TY_UNQUALIFIED_MASK);
    conversion =
        classify_size_conversion((signed char)dst_ty, (signed char)rhs_ty, -1);
    if (conversion < NARROW_SAME_WIDTH_MIXED ||
        conversion > NARROW_SAME_WIDTH) {
        return node;
    }
    rhs = node->child->next;
    if (node->op == IL_A_DIV || node->op == IL_A_MOD) {
        dst_unsigned = IS_UNSIGNED_INTEGER(dst_ty) ? 1 : 0;
        rhs_unsigned = IS_UNSIGNED_INTEGER(rhs_ty) ? 1 : 0;
        // VC6 builds R04 to R13 only with dst_unsigned on the left and
        // inner_ty read through cast_nd. With dst_unsigned on the right and
        // inner_ty read through *operand, 111 of 393 bytes differ. VC4.1
        // builds R10 to R03 only with rhs->op read again in three of the
        // tests below. With op, the function is 410 bytes instead of 409
        // in each of those releases.
        if (dst_unsigned != rhs_unsigned) {
            return node;
        }
        op = rhs->op;
        if (((op & IL_GROUP_MASK) == IL_CAST ||
             (op & IL_GROUP_MASK) == IL_CALL) &&
            rhs->op != IL_CALL && op <= IL_CMPL && rhs->op != IL_ASTER &&
            rhs->op != IL_AMPER) {
            cast_nd = rhs->child;
            if (cast_nd->op == IL_CAST) {
                operand = &cast_nd->child;
                if (((*operand)->type & TY_VOLATILE) == 0) {
                    inner_ty = (signed char)(cast_nd->child->type &
                                             TY_UNQUALIFIED_MASK);
                    conversion = classify_size_conversion(
                        (signed char)dst_ty, (signed char)rhs_ty, inner_ty);
                    if (conversion != NARROW_SAME_WIDTH &&
                        conversion != NARROW_CHAR_TO_SHORT) {
                        return node;
                    }
                    rhs->type = dst_ty;
                    (*operand)->type = dst_ty;
                    replace_node(cast_nd, *operand);
                    *operand = 0;
                    free_node(cast_nd);
                }
            }
        }
    } else if ((node->op >= IL_A_ADD && node->op <= IL_A_MUL) ||
               (node->op >= IL_A_AND && node->op <= IL_A_OR)) {
        // The two tests share one body, which the originals repeat. With one
        // test, VC4.1 has 383 or 390 bytes, not 409. VC6 has 368, not 393.
        if ((rhs->op >= IL_ADD && rhs->op <= IL_MUL) ||
            (rhs->op >= IL_B_AND && rhs->op <= IL_B_OR)) {
            rhs->type = dst_ty;
            cast_operands_to_node_type(rhs);
            return node;
        }
        if (rhs->op == IL_MINUS || rhs->op == IL_CMPL) {
            rhs->type = dst_ty;
            cast_operands_to_node_type(rhs);
            return node;
        }
    }
    return node;
}
