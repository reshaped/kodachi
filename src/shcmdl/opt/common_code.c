// Tail merging under -size: the driver, and the labels and gotos it puts in
// the tree.
#include "shcmdl/trace.h"
#include "shcmdl_dataflow.h"
#include "shcmdl_driver.h"
#include "shcmdl_inline.h"
#include "shcmdl_tailmerge.h"

void SHC_CDECL merge_common_code(void)
{
    group_blocks_by_successor();
    find_common_tails();
    find_identical_predecessor_blocks();
    merge_identical_blocks();
    merge_common_tails();
    free_merge_tables();
    if (g_debug_flags == SHCMDL_DEBUG_DUMP_TREES) {
        dump_tree(g_func_node, 0, TRACE_AFTER_MERGE_TREE);
    }
}

void SHC_CDECL group_blocks_by_successor(void)
{
    bblock *block;
    const block_list *edge;

    for (block = g_f_chain->f_next; block != 0; block = block->f_next) {
        if (block->ilnode != 0 && block->suclst != 0) {
            edge = block->suclst;
            if (edge->next == 0) {
                add_block_to_successor_group(block, edge->block);
            } else {
                for (; edge != 0; edge = edge->next) {
                    if (edge->block->number == g_exit_block->number) {
                        add_block_to_successor_group(block, g_exit_block);
                        break;
                    }
                }
            }
        }
    }
}

void SHC_CDECL find_common_tails(void)
{
    int bucket_index;
    const succ_group *group;
    const succ_group *left;
    const succ_group *right;
    il_node *last_left;
    il_node *last_right;

    g_merge_id = 0;
    for (bucket_index = 0; bucket_index < MERGE_BUCKETS; bucket_index++) {
        for (group = g_successor_groups[bucket_index]; group != 0;
             group = group->hash_next) {
            for (left = group; left != 0; left = left->same_next) {
                last_left = last_statement_of_list(left->block->ilnode);
                // A for loop's third operand is its step.
                if (last_left->parent->op == IL_FOR &&
                    operand_index(last_left) == 3) {
                    continue;
                }
                for (right = left->same_next; right != 0;
                     right = right->same_next) {
                    last_right = last_statement_of_list(right->block->ilnode);
                    if (last_right->parent->op == IL_FOR &&
                        operand_index(last_right) == 3) {
                        continue;
                    }
                    g_merge_match_depth = 0;
                    if (last_left != 0 && last_right != 0) {
                        match_statement_tails(last_left, last_right,
                                              left->block, right->block);
                    }
                }
            }
        }
    }
}

void SHC_CDECL match_statement_tails(il_node *s1, il_node *s2, bblock *b1,
                                     bblock *b2)
{
    int diff;
    int idx1;
    int idx2;

    for (;;) {
        diff = trees_differ(s1, s2);
        if (s1->parent->op == IL_SWITCH || s2->parent->op == IL_SWITCH) {
            diff = 1;
        }
        if (diff != 0) {
            if (g_merge_match_depth != 0) {
                record_common_tail(s1->next, s2->next, b1, b2, 0);
            }
            return;
        }
        g_merge_match_depth++;
        idx1 = operand_index(s1);
        idx2 = operand_index(s2);
        if (s1 == b1->ilnode->node || s2 == b2->ilnode->node) {
            if (s1 == b1->ilnode->node && s2 == b2->ilnode->node) {
                record_common_tail(s1, s2, b1, b2, 1);
            } else {
                record_common_tail(s1, s2, b1, b2, 0);
            }
            return;
        }
        if (idx1 == 1 || idx2 == 1) {
            if (parent_is_control_statement(s1) != 0 ||
                parent_is_control_statement(s2) != 0) {
                idx1 = operand_index(s1->parent);
                idx2 = operand_index(s2->parent);
                s1 = s1->parent;
                s2 = s2->parent;
            }
            if (idx1 == 1 || idx2 == 1) {
                if (idx1 == idx2) {
                    record_common_tail(s1, s2, b1, b2, 1);
                } else {
                    record_common_tail(s1, s2, b1, b2, 0);
                }
                return;
            }
        }
        s1 = nth_operand(idx1 - 1, s1->parent);
        s2 = nth_operand(idx2 - 1, s2->parent);
    }
}

void SHC_CDECL merge_identical_blocks(void)
{
    int i;
    const ident_block_rec *group;
    const ident_block_rec *pair;
    il_node *target;
    il_node *source;
    short symbol;
    il_node *label;
    il_node *jump;

    for (i = 0; i < MERGE_BUCKETS; i++) {
        for (group = g_identical_block_buckets[i]; group != 0;
             group = group->hash_next) {
            for (pair = group; pair != 0; pair = pair->same_next) {
                if (pair->block_a->number > pair->block_b->number) {
                    target = pair->block_a->ilnode->node;
                    source = pair->block_b->ilnode->node;
                } else {
                    target = pair->block_b->ilnode->node;
                    source = pair->block_a->ilnode->node;
                }
                symbol = new_symbol(0, SYM_LABEL);
                label = new_glabel_stmt(symbol);
                jump = make_goto_entry_label();
                jump->symx = symbol;
                if (is_not_control_condition(target) != 0) {
                    if (target->parent->op != IL_BLOCK) {
                        wrap_in_block_pair(target);
                    }
                    insert_before(target, label);
                    if (source->parent->op != IL_BLOCK) {
                        wrap_in_block_pair(source);
                    }
                    insert_before(source, jump);
                } else {
                    if (is_not_control_condition(target->parent) != 0) {
                        if (target->parent->parent->op != IL_BLOCK) {
                            wrap_in_block_pair(target->parent);
                        }
                        if (source->parent->parent->op != IL_BLOCK) {
                            wrap_in_block_pair(source->parent);
                        }
                    }
                    insert_before(target->parent, label);
                    insert_before(source->parent, jump);
                }
                g_code_merged = 1;
            }
        }
    }
}

void SHC_CDECL merge_common_tails(void)
{
    int i;
    const common_tail_rec *head;
    const common_tail_rec *partner;
    short symbol;
    il_node *stmt;
    il_node *transfer;

    for (i = 0; i < MERGE_BUCKETS; i++) {
        for (head = g_common_tail_buckets[i]; head != 0;
             head = head->hash_next) {
            symbol = new_symbol(0, SYM_LABEL);
            stmt = head->stmt;
            if ((head->role & COMMON_TAIL_KEEPS) != 0) {
                transfer = new_glabel_stmt(symbol);
                if (is_not_control_condition(stmt) != 0) {
                    if (stmt->parent->op != IL_BLOCK) {
                        wrap_in_block_pair(stmt);
                    }
                    insert_before(stmt, transfer);
                } else {
                    if (is_not_control_condition(stmt->parent) != 0 &&
                        stmt->parent->parent->op != IL_BLOCK) {
                        wrap_in_block_pair(stmt->parent);
                    }
                    insert_before(stmt->parent, transfer);
                }
            }
            for (partner = head->pair; partner != 0; partner = partner->pair) {
                stmt = partner->stmt;
                if ((partner->role & COMMON_TAIL_KEEPS) != 0) {
                    transfer = new_glabel_stmt(symbol);
                    if (is_not_control_condition(stmt) != 0) {
                        if (stmt->parent->op != IL_BLOCK) {
                            wrap_in_block_pair(stmt);
                        }
                        insert_before(stmt, transfer);
                    } else {
                        if (is_not_control_condition(stmt->parent) != 0 &&
                            stmt->parent->parent->op != IL_BLOCK) {
                            wrap_in_block_pair(stmt->parent);
                        }
                        insert_before(stmt->parent, transfer);
                    }
                } else if ((partner->role & COMMON_TAIL_JUMPS) != 0) {
                    transfer = make_goto_entry_label();
                    transfer->symx = symbol;
                    if (is_not_control_condition(stmt) != 0) {
                        if (stmt->parent->op != IL_BLOCK) {
                            wrap_in_block_pair(stmt);
                        }
                        insert_before(stmt, transfer);
                    } else {
                        if (is_not_control_condition(stmt->parent) != 0 &&
                            stmt->parent->parent->op != IL_BLOCK) {
                            wrap_in_block_pair(stmt->parent);
                        }
                        insert_before(stmt->parent, transfer);
                    }
                }
                g_code_merged = 1;
            }
        }
    }
}

void SHC_CDECL free_merge_tables_and_abort(void)
{
    free_merge_tables();
    abort_function_optimization();
}
