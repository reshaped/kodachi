// Narrowing an array index's multiply, and splitting off its constant.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"
#include "shcmdl_opt.h"

il_node *SHC_CDECL optimize_array_index(il_node *root)
{
    il_node *node = root;
    il_node *base;
    // VC4.1 builds R10's and R01's originals only with the locals of the
    // multiply in the orders below: in the other releases' order, 38 of R10's
    // 754 bytes differ and 5 of R01's.
#if SHC_VC4 && SHC_RELEASE == 5010
    il_node *operand;
    unsigned char *operand_type;
#else
    il_node *product;
#endif
    il_node *index;
    il_node *cast;
    // The original passes offset uninitialized when has_offset is 0, and
    // select_index_type_for_range then doesn't read it.
    int stride, array_size, hi, lo, has_offset, offset SHCMDL_NATIVE_INIT(0);
    signed char index_type;
#if SHC_VC4 && SHC_RELEASE == 5010
    short cast_type;
    il_node *product;
#elif SHC_VC4 && SHC_RELEASE == 5101
    unsigned char *operand_type;
    short cast_type;
    il_node *operand;
#elif !SHC_VC6
    short cast_type;
    il_node *operand;
    unsigned char *operand_type;
#endif

    if (node->op == IL_ADD && ((node->type & TY_BASE_MASK) == TY_POINTER ||
                               (TY_IS_ARRAY(node->type) && node->val > 0))) {
        base = node->child;
        if (!TY_IS_ARRAY(base->type) &&
            (base->type & TY_BASE_MASK) != TY_POINTER) {
            goto done;
        }
        product = node->child->next;
        if (product->op != IL_MUL) {
            goto done;
        }
        // VC6 builds R04's to R13's originals only with stride read first:
        // from VC4.1's order, 353 of 727 bytes differ. VC4.1 builds R10's to
        // R03's only with it read through index: from VC6's order, 632 of
        // R01's 754 bytes differ, and the others have one byte more.
#if SHC_VC6
        stride = product->child->next->val;
        index = product->child;
#else
        index = product->child;
        stride = index->next->val;
#endif
        if (TY_IS_ARRAY(base->type)) {
            array_size = hi = node->val;
        } else {
            // A pointer's extent is unknown.
            array_size = hi = 0x7fffffff;
        }
        lo = 0;
        has_offset = 0;
        if (index->op == IL_CAST) {
            index = index->child;
        }
        if (index->op == IL_ADD) {
            if (index->child->op == IL_CONST) {
                swap_operands(index);
            }
            if (index->child->next->op == IL_CONST &&
                is_const_value(index->child->next, 0,
                               (signed char)index->child->next->type) == 0) {
                has_offset = 1;
                offset = index->child->next->val;
                lo = (int)((unsigned int)stride * offset);
                hi = (int)((unsigned int)hi - lo);
                lo = (int)(0U - lo);
            }
        }
        index_type = select_index_type_for_range(hi, lo, offset, stride,
                                                 array_size, has_offset);
        if (index_type != -1) {
            if (has_offset == 1) {
                // The two nodes trade operators and constants: (j + k) *
                // stride becomes j * stride + k * stride. product names the
                // multiply from here on.
                product->op = IL_ADD;
                index->op = IL_MUL;
                product->child->next->val =
                    (int)((unsigned int)stride * offset);
                index->child->next->val = stride;
                product = index;
            }
            // A multiply by a power of two is left for a shift. From R04 on
            // the multiply narrows only for the SH-1.
            if (
#if SHC_RELEASE >= 5104
                g_cmn_info->cpu == SHCMDL_CPU_SH1 &&
#endif
                index_type != TY_ULONG && power_of_two_index(stride, 1) == 0) {
                product->type = index_type;
                product->child->next->type = index_type;
                convert_constant((short)index_type, TY_ULONG,
                                 &product->child->next->val,
                                 &product->child->next->val);
                // VC6 builds R04's to R13's originals only with the operand
                // reached through product: from VC4.1's locals, the function
                // has 742 bytes, not 727. VC4.1 builds R10's to R03's only
                // with cast_type and operand: from VC6's spelling, each has 9
                // or 10 bytes fewer. It builds R10's, R32's and R01's only
                // with the operand's type reached through operand_type:
                // without it, R10's and R01's have 753 bytes, not 754, and 8
                // of R32's 753 differ.
#if SHC_VC6
                if (index_type !=
                    (product->child->type & TY_UNQUALIFIED_MASK)) {
                    if (product->child->op != IL_CAST) {
                        insert_parent(product->child,
                                      new_node(IL_CAST, index_type));
                    } else {
                        product->child->type = index_type;
                    }
                }
#else
                cast_type = (short)index_type;
                operand = product->child;
                operand_type = &operand->type;
                if ((short)(*operand_type & TY_UNQUALIFIED_MASK) != cast_type) {
                    if (product->child->op != IL_CAST) {
                        il_node *input_cast = new_node(IL_CAST, cast_type);
                        insert_parent(product->child, input_cast);
                    } else {
                        *operand_type = index_type;
                    }
                }
#endif
                if (product->parent->op != IL_CAST) {
                    insert_parent(product, new_node(IL_CAST, TY_ULONG));
                }
            } else if (has_offset == 1 && product->parent->op == IL_CAST) {
                // The cast (T) of j + k now wraps j * stride. Casts of both
                // operands to T replace it, so the multiply runs in T.
                product->type = product->parent->type & TY_UNQUALIFIED_MASK;
                cast = new_node(IL_CAST,
                                product->parent->type & TY_UNQUALIFIED_MASK);
                insert_parent(product->child, cast);
                cast = new_node(IL_CAST,
                                product->parent->type & TY_UNQUALIFIED_MASK);
                insert_parent(product->child->next, cast);
                cast = product->parent;
                replace_node(cast, product);
                free_node(cast);
            }
        }
        if ((g_debug_flags & SHCMDL_DEBUG_PRODUCTS) == 0) {
            goto done;
        }
        dump_tree(node, 1, TRACE_OPT_ARRAY_CHANGE);
        // VC6 builds R04's to R13's originals only with the dereference test
        // in an else: from the return, 107 of 727 bytes differ. VC4.1 builds
        // R10's and R01's only from the return: from the else, R10's has 753
        // bytes, not 754, and 8 of R01's 754 differ. It builds R26's, R32's
        // and R03's from either.
#if SHC_VC6
    } else if (node->op == IL_ASTER &&
#else
        return node;
    }
    if (node->op == IL_ASTER &&
#endif
               TY_IS_ARRAY(node->type)) {
        // VC4.1 builds R01's original only with an index of its own here:
        // without it, the function has 753 bytes, not 754.
#if SHC_VC4 && SHC_RELEASE == 5101
        il_node *index;
#endif
#if !SHC_VC6
        il_node **left;
        il_node **next;
#endif

        // On this path product holds the sum, index holds base and cast
        // holds the constant k.
        product = node->child;
        // VC6 builds R04's to R13's originals only with the sum's operands
        // reached through index: from left and next, 58 of 727 bytes differ.
        // VC4.1 builds R10's to R03's only from left and next: from VC6's
        // spelling, each has 752 bytes, not 753 or 754.
#if SHC_VC6
        if (product->op == IL_ADD && product->child->next->op == IL_CONST) {
            index = node->child->child;
            cast = index->next;
            node->child = index;
            index->parent = node;
            index->next = 0;
            product->child = 0;
#else
        if (product->op != IL_ADD) {
            goto done;
        }
        left = &product->child;
        index = *left;
        next = &index->next;
        cast = *next;
        if (cast->op == IL_CONST) {
            node->child = index;
            index->parent = node;
            *next = 0;
            *left = 0;
#endif
            product->parent = 0;
            insert_parent(node, product);
            node->next = cast;
            cast->parent = product;
            node = product;
        }
    }
    // Each goto above comes here, as in the originals. With a return at each,
    // VC4.1 makes 33 bytes more and VC6 21.
done:
    return node;
}
