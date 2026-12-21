// Constant propagation and common expressions within each block.
#include "shcmdl_cse.h"
#include "shcmdl_driver.h"
#include "shcmdl_opt.h"
#include "shcmdl_regalloc.h"

void SHC_CDECL optimize_all_block_expressions(void)
{
#if SHC_RELEASE >= 5104
    // From R04 on, optimize_block_expressions walks the blocks itself and
    // never reads its argument, which the original passes uninitialized.
    bblock *block SHCMDL_NATIVE_INIT(0);

    optimize_block_expressions(block);
#else
    bblock *block;

    for (block = g_f_chain->f_next; block != 0; block = block->f_next) {
        optimize_block_expressions(block);
    }
#endif
}

void SHC_CDECL optimize_block_expressions(bblock *block)
{
    node_list *stmt;

    build_dag_chains(DAG_WITH_DEF_USE);
    compute_dataflow(DATAFLOW_REACHING_DEFS);
#if SHC_RELEASE >= 5104
    for (block = g_f_chain->f_next; block != 0; block = block->f_next) {
        for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
            stmt->node = optimize_expression_tree(stmt->node, stmt, block);
            forward_member_constant_store(stmt);
            if ((g_debug_flags & SHCMDL_DEBUG_CONST_PROP) != 0) {
                dump_tree(stmt->node, 0, "ttt");
            }
        }
    }
#else
    for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
        stmt->node = optimize_expression_tree(stmt->node, stmt, block);
        forward_member_constant_store(stmt);
        if ((g_debug_flags & SHCMDL_DEBUG_CONST_PROP) != 0) {
            dump_tree(stmt->node, 0, "ttt");
        }
    }
#endif
    free_du_tables();
}

il_node *SHC_CDECL optimize_expression_tree(il_node *node, node_list *stmt,
                                            bblock *block)
{
    il_node *child;

    for (child = node->child; child != 0; child = child->next) {
        child = optimize_expression_tree(child, stmt, block);
    }
    node = propagate_constants(node);
    return common_expression_to_temp(node, stmt, block);
}

il_node *SHC_CDECL overwrite_with_constant(il_node *node, il_node *cnode)
{
    node->op = cnode->op;
    node->type = cnode->type;
    node->val = cnode->val;
    node->val2 = cnode->val2;
    node->val3.word = cnode->val3.word;
    if (node->child != 0) {
        free_tree(node->child);
    }
    return node;
}

void SHC_CDECL forward_member_constant_store(node_list *stmt)
{
    il_node *node;
    il_node *cur;
    il_node *next_stmt;
    il_node *child;

    node = stmt->node;
    if (node->op != IL_ASSIGN || node->child->op != IL_QUALIFY ||
        node->child->next->op != IL_CONST) {
        return;
    }
    if (has_side_effect_or_indirection(node->child) == 1) {
        return;
    }
    if ((node->child->type & TY_KIND_MASK) == TY_FLOATING) {
        return;
    }
    for (cur = node->child; cur != 0; cur = cur->child) {
        if (cur->op != IL_ID && cur->op != IL_QUALIFY) {
            return;
        }
    }
    if (stmt->next == 0) {
        return;
    }
    next_stmt = stmt->next->node;
    for (child = next_stmt->child; child != 0; child = child->next) {
        if (has_side_effect_or_indirection(child) == 1) {
            return;
        }
    }
    if (IS_INC_DEC(next_stmt->op)) {
        return;
    }
    if (next_stmt->op >= IL_A_ADD && next_stmt->op <= IL_ASSIGN) {
        replace_subtrees_with_constant(next_stmt->child->next, node->child,
                                       node->child->next);
    } else if (((next_stmt->op >= IL_CAST && next_stmt->op <= IL_QUALIFY) &&
                next_stmt->op != IL_AMPER && next_stmt->op != IL_ASTER) ||
               (next_stmt->op >= IL_ADD && next_stmt->op <= IL_COND)) {
        replace_subtrees_with_constant(next_stmt, node->child,
                                       node->child->next);
    }
}

il_node *SHC_CDECL propagate_constants(il_node *node)
{
    il_node *child;
    il_node *cnode;
    il_node *orig_node;
    il_node *cast_node;
    il_node *tmp_copy;
    il_node *folded;
    char split_assign;
    char all_const;
    char op;

    split_assign = 0;
    switch (node->op) {
    case IL_ADD:
    case IL_MUL:
    case IL_B_AND:
    case IL_B_XOR:
    case IL_B_OR:
    case IL_EQ:
    case IL_NE:
    case IL_LT:
    case IL_LE:
    case IL_GT:
    case IL_GE:
    case IL_ARG:
        for (child = node->child; child != 0; child = child->next) {
            cnode = find_constant_value(child);
            if (cnode != 0 &&
                is_immediate_operand(node, operand_index(child), cnode->val)) {
                child = overwrite_with_constant(child, cnode);
            }
        }
        break;
    case IL_SUB:
    case IL_SL:
    case IL_SR:
    case IL_A_ADD:
    case IL_A_SUB:
    case IL_A_MUL:
    case IL_A_SL:
    case IL_A_SR:
    case IL_A_AND:
    case IL_A_XOR:
    case IL_A_OR:
    case IL_ASSIGN:
        child = node->child->next;
        cnode = find_constant_value(child);
        if (cnode != 0 && is_immediate_operand(node, 2, cnode->val)) {
            overwrite_with_constant(child, cnode);
        }
        break;
    case IL_DIV:
    case IL_MOD:
    case IL_A_DIV:
    case IL_A_MOD:
        child = node->child->next;
        cnode = find_constant_value(child);
        if (cnode != 0 && is_immediate_operand(node, 2, cnode->val)) {
            overwrite_with_constant(child, cnode);
        }
        break;
    case IL_ID:
        op = node->parent->op;
        if ((op == IL_IF && operand_index(node) == 1) || op == IL_RETURN ||
            ((op == IL_WHILE || op == IL_DO) && operand_index(node) == 2) ||
            (op == IL_FOR && operand_index(node) == 4)) {
            cnode = find_constant_value(node);
            if (cnode != 0) {
                overwrite_with_constant(node, cnode);
            }
        }
        break;
    default:
        break;
    }
    // x op= k, with x's value c known, becomes x = c op k, which folds
    // below.
    op = node->op;
    if (op >= IL_A_ADD && op <= IL_A_OR &&
        (node->child->next->op == IL_CONST ||
         (cnode != 0 && cnode->op == IL_CONST))) {
        cnode = find_constant_value(node->child);
        if (cnode != 0) {
            // VC6 builds R04's to R13's originals only with the right operand
            // read through node at each use and node's type on the left
            // below: from a copy in child and the other order, 541 of 921
            // bytes differ. VC4.1 takes either.
            if (node->child->next->op == IL_ID) {
                overwrite_with_constant(node->child->next,
                                        find_constant_value(node->child->next));
            }
            tmp_copy = copy_tree(COPY_NODE, node);
            tmp_copy->op -= COMPOUND_OP_OFFSET;
            child = node->child->next;
            insert_parent(child, tmp_copy);
            tmp_copy = copy_tree(COPY_NODE, node->child);
            cnode = overwrite_with_constant(tmp_copy, cnode);
            cnode->cmnexp = cnode;
            node->op = IL_ASSIGN;
            insert_before(child, cnode);
            if (node->type != node->child->type) {
                cast_node = new_node(IL_CAST, (char)node->type);
                insert_parent(cnode, cast_node);
                cnode = propagate_constants(cast_node);
                cnode->cmnexp = cnode;
            }
            if (node->child->type != child->type) {
                cast_node = new_node(IL_CAST, (char)child->type);
                insert_parent(cnode, cast_node);
                propagate_constants(cast_node);
                node->child->next->type = child->type;
                node->child->next = propagate_constants(node->child->next);
                insert_parent(node->child->next,
                              new_node(IL_CAST, (char)node->type));
            }
            orig_node = node;
            node = node->child->next;
            split_assign = 1;
            op = node->op;
        }
    }

    if ((op >= IL_CAST && op <= IL_CMPL) || (op >= IL_ADD && op <= IL_B_OR) ||
        (op >= IL_EQ && op <= IL_OR)) {
        all_const = 1;
        for (child = node->child; child != 0; child = child->next) {
            if (find_constant_value(child) == 0 && child->op != IL_CONST) {
                all_const = 0;
                break;
            }
        }
        if (all_const) {
            for (child = node->child; child != 0; child = child->next) {
                if (child->op != IL_CONST) {
                    child = overwrite_with_constant(child,
                                                    find_constant_value(child));
                }
            }
            tmp_copy = copy_tree(COPY_SUBTREE, node);
            folded = fold_constants(tmp_copy);
            if (tmp_copy != folded) {
                unlink_from_common_expression_chains(node);
            }
            free_tree(folded);
            node = fold_constants(node);
        }
    }

    if (split_assign) {
        node = orig_node;
    }
    return node;
}

int SHC_CDECL node_type_rank(il_node *node)
{
    int rank;

    rank = NO_RANK;
    switch ((char)node->type) {
    case TY_CHAR:
    case TY_UCHAR:
        rank = CHAR_RANK;
        break;
    case TY_SHORT:
    case TY_USHORT:
        rank = SHORT_RANK;
        break;
    case TY_INT:
    case TY_UINT:
    case TY_LONG:
    case TY_ULONG:
    case TY_POINTER:
        rank = WORD_RANK;
        break;
    case TY_FLOAT:
        rank = FLOAT_RANK;
        break;
    case TY_DOUBLE:
        rank = DOUBLE_RANK;
        break;
    case TY_LDOUBLE:
        rank = LDOUBLE_RANK;
        break;
    default:
        break;
    }
    return rank;
}

void SHC_CDECL replace_subtrees_with_constant(il_node *tree, il_node *target,
                                              il_node *cnode)
{
    il_node *child;
    int idx;

    for (child = tree->child, idx = 1; child != 0;
         child = nth_operand(idx, tree)) {
        replace_subtrees_with_constant(child, target, cnode);
        idx++;
    }
    // VC6 builds R04's to R13's originals only with tree's op on the left:
    // from the other order, 4 of 128 bytes differ. VC4.1 builds R10's only so
    // too: from the other order, 2 of its 131 bytes differ. It builds R26's to
    // R03's from either.
    if (tree->op == target->op && !trees_differ(tree, target)) {
        unlink_from_common_expression_chains(tree->child);
        free_tree(tree->child);
        tree->op = IL_CONST;
        tree->val = cnode->val;
        tree->val2 = cnode->val2;
        tree->val3.word = cnode->val3.word;
        tree->child = 0;
    }
}

int SHC_CDECL has_side_effect_or_indirection(il_node *node)
{
    il_node *child;

    if (node == 0) {
        return 0;
    }
    for (child = node->child; child != 0; child = child->next) {
        if (has_side_effect_or_indirection(child) == 1) {
            return 1;
        }
    }
    if ((node->op != IL_QUALIFY &&
         ((node->op >= IL_CALL && node->op <= IL_POD) ||
          (node->op >= IL_A_ADD && node->op <= IL_ASSIGN))) ||
        (node->type & TY_VOLATILE) != 0 || node->op == IL_AMPER ||
        node->op == IL_ASTER) {
        return 1;
    }
    return 0;
}
