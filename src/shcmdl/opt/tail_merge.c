// The block and statement comparisons of tail merging, and the tables it and
// induction-variable reduction free.
#include "shcmdl_driver.h"
#include "shcmdl_loop.h"
#include "shcmdl_tailmerge.h"

void SHC_CDECL add_block_to_successor_group(bblock *block, const bblock *succ)
{
    succ_group *grp_entry;
    succ_group *grp_head;
    succ_group *grp_prev;
    int grp_bucket;

    grp_entry = (succ_group *)pool_alloc(sizeof(*grp_entry));
    if (grp_entry == 0) {
        free_merge_tables_and_abort();
    }
    grp_bucket = succ->number % MERGE_BUCKETS;
    grp_entry->block = block;
    grp_entry->succ_num = succ->number;
    grp_prev = g_successor_groups[grp_bucket];
    if (grp_prev != 0) {
        if (grp_prev->succ_num == succ->number) {
            grp_entry->same_next = grp_prev;
            grp_entry->hash_next = g_successor_groups[grp_bucket]->hash_next;
            g_successor_groups[grp_bucket]->hash_next = 0;
            g_successor_groups[grp_bucket] = grp_entry;
        } else {
            // VC6 builds R04's to R13's originals only with the head read
            // again: from grp_head = grp_prev, 108 of 207 bytes differ.
            grp_head = grp_prev = g_successor_groups[grp_bucket];
            while (grp_head != 0) {
                if (grp_head->succ_num == succ->number) {
                    grp_entry->same_next = grp_head;
                    grp_entry->hash_next = grp_head->hash_next;
                    grp_prev->hash_next = grp_entry;
                    grp_head->hash_next = 0;
                    break;
                }
                grp_prev = grp_head;
                grp_head = grp_head->hash_next;
            }
            if (grp_head == 0) {
                grp_entry->hash_next = g_successor_groups[grp_bucket];
                g_successor_groups[grp_bucket] = grp_entry;
            }
        }
    } else {
        grp_entry->hash_next = grp_prev;
        g_successor_groups[grp_bucket] = grp_entry;
    }
}

int SHC_CDECL compare_blocks(bblock *blk_a, bblock *blk_b)
{
    il_node *last_a;
    il_node *last_b;
    int cmp_res;

    if (blk_a == blk_b) {
        return MATCH_WHOLE;
    }
    last_a = last_statement_of_list(blk_a->ilnode);
    last_b = last_statement_of_list(blk_b->ilnode);
    if (last_a == 0 || last_b == 0) {
        return MATCH_NONE;
    }
    g_merge_match_depth = 0;
    cmp_res = compare_statements_backward(last_a, last_b, blk_a, blk_b);
    if (cmp_res == MATCH_WHOLE) {
        g_merge_pair_count++;
        blk_a->flag |= BB_TAIL_MATCH;
        blk_b->flag |= BB_TAIL_MATCH;
        if (blk_a->number >= blk_b->number) {
            link_merged_block(blk_a, blk_b);
        } else {
            link_merged_block(blk_b, blk_a);
        }
    }
    return cmp_res;
}

void SHC_CDECL free_induction_tables(void)
{
    int i;
    iv_use *use;
    iv_use *next_use;
    node_list *cell;
    node_list *next_cell;

    for (i = 1; i < IV_TABLE_SIZE; i++) {
        use = g_iv_table[i].uses;
        while (use != 0) {
            next_use = use->next;
            cell = use->factors;
            while (cell != 0) {
                next_cell = cell->next;
                pool_free(cell, sizeof(*cell));
                cell = next_cell;
            }
            use->expr = 0;
            use->base_node = 0;
            use->incr_expr = 0;
            use->sign_adj = 0;
#if SHC_RELEASE >= 5103
            use->reject_test = 0;
#endif
            use->copy_expr = 0;
            use->copy_base = 0;
            pool_free(use, sizeof(*use));
            g_iv_table[i].uses = 0;
            use = next_use;
        }
        free_tree(g_iv_table[i].step_node);
        g_iv_table[i].step_node = 0;
        g_iv_table[i].update_stmt = 0;
        g_iv_table[i].block = 0;
    }
    for (cell = g_iv_copy_list; cell != 0; cell = next_cell) {
        free_tree(cell->node);
        next_cell = cell->next;
        pool_free(cell, sizeof(*cell));
    }
    g_iv_copy_list = 0;
}

il_node *SHC_CDECL last_statement_of_list(const node_list *list)
{
    il_node *stmt;
    const node_list *walk;

    if (list == 0) {
        stmt = 0;
    } else {
        walk = list;
        while (walk->next != 0) {
            walk = walk->next;
        }
        stmt = walk->node;
        if (stmt->next != 0 && stmt->next->op == IL_GOTO) {
            stmt = stmt->next;
        } else if (stmt->parent->op == IL_GLABEL ||
                   stmt->parent->op == IL_CLABEL ||
                   stmt->parent->op == IL_DLABEL) {
            stmt = stmt->parent;
        }
    }
    return stmt;
}

int SHC_CDECL compare_statements_backward(il_node *stmt_a, il_node *stmt_b,
                                          bblock *cblk_a, bblock *cblk_b)
{
    int match;
    // VC4.1 builds R10's and R03's originals only with idx2 declared first:
    // from idx1 first, 5 of 347 bytes differ.
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5101
    int idx2;
    int idx1;
#else
    int idx1;
    int idx2;
#endif

    if (stmt_a == 0 || stmt_b == 0) {
        return stmt_a != stmt_b ? MATCH_NONE : MATCH_WHOLE;
    }
    match = trees_differ(stmt_a, stmt_b);
    if (stmt_a->parent->op == IL_SWITCH || stmt_b->parent->op == IL_SWITCH) {
        match = MATCH_NONE;
    }
    if (match != MATCH_WHOLE) {
        if (g_merge_match_depth != 0) {
            match = MATCH_TAIL;
        }
        return match;
    }
    g_merge_match_depth++;
    idx1 = operand_index(stmt_a);
    idx2 = operand_index(stmt_b);
    if (stmt_a == cblk_a->ilnode->node || stmt_b == cblk_b->ilnode->node) {
        if (stmt_a == cblk_a->ilnode->node && stmt_b == cblk_b->ilnode->node) {
            return MATCH_WHOLE;
        }
        return MATCH_TAIL;
    }
    if (idx1 == 1 || idx2 == 1) {
        if (parent_is_control_statement(stmt_a) != 0 ||
            parent_is_control_statement(stmt_b) != 0) {
            idx1 = operand_index(stmt_a->parent);
            idx2 = operand_index(stmt_b->parent);
            stmt_a = stmt_a->parent;
            stmt_b = stmt_b->parent;
        }
        if (idx1 == 1 || idx2 == 1) {
            // VC6 builds R04's to R13's originals only with match set here:
            // from a return of each, 45 of 337 bytes differ.
            if (idx1 != idx2) {
                match = MATCH_TAIL;
            } else {
                match = MATCH_WHOLE;
            }
            return match;
        }
    }
    stmt_a = nth_operand(idx1 - 1, stmt_a->parent);
    stmt_b = nth_operand(idx2 - 1, stmt_b->parent);
    match = compare_statements_backward(stmt_a, stmt_b, cblk_a, cblk_b);
    return match;
}

void SHC_CDECL record_common_tail(il_node *tail_s1, il_node *tail_s2,
                                  bblock *tail_b1, bblock *tail_b2,
                                  char link_flag)
{
    common_tail_rec *r1;
    common_tail_rec *r2;
    // VC4.1 builds R10's code, which R28 to R03 take too, only with num1
    // declared first: from num2 first, 4 of 329 bytes differ.
#if SHC_RELEASE == 5010
    short num1;
    short num2;
#else
    short num2;
    short num1;
#endif
    short key;
    int tail_bucket;

    if (g_merge_whole_blocks == 0) {
        if ((tail_b1->suclst != 0 && tail_b1->suclst->next != 0) ||
            (tail_b2->suclst != 0 && tail_b2->suclst->next != 0)) {
            return;
        }
    }
    num1 = tail_b1->number;
    num2 = tail_b2->number;
    if (link_flag != 0) {
        if (num1 >= num2) {
            link_merged_block(tail_b1, tail_b2);
        } else {
            link_merged_block(tail_b2, tail_b1);
        }
    }
    r1 = (common_tail_rec *)pool_alloc(sizeof(common_tail_rec));
    if (r1 == 0) {
        free_merge_tables_and_abort();
    }
    r2 = (common_tail_rec *)pool_alloc(sizeof(common_tail_rec));
    if (r2 == 0) {
        free_merge_tables_and_abort();
    }
    r1->role |= COMMON_TAIL_KEEPS;
    r2->role |= COMMON_TAIL_JUMPS;
    g_merge_id++;
    r1->merge_id = g_merge_id;
    r2->merge_id = g_merge_id;
    if (tail_s1->parent->op == IL_RETURN) {
        tail_s1 = tail_s1->parent;
    }
    if (tail_s2->parent->op == IL_RETURN) {
        tail_s2 = tail_s2->parent;
    }
    if (num1 >= num2) {
        key = num1;
        r1->block = tail_b1;
        r1->block_num = tail_b1->number;
        r1->stmt = tail_s1;
        r2->block = tail_b2;
        r2->block_num = tail_b2->number;
        r2->stmt = tail_s2;
    } else {
        key = num2;
        r1->block = tail_b2;
        r1->block_num = tail_b2->number;
        r1->stmt = tail_s2;
        r2->block = tail_b1;
        r2->block_num = tail_b1->number;
        r2->stmt = tail_s1;
    }
    tail_bucket = key % MERGE_BUCKETS;
    r1->hash_next = g_common_tail_buckets[tail_bucket];
    r1->pair = r2;
    g_common_tail_buckets[tail_bucket] = r1;
}

void SHC_CDECL link_merged_block(bblock *head, bblock *add)
{
    bblock *next;
    bblock *lmb_prev;

    lmb_prev = head;
    next = head->merge_next;
    while (next != 0) {
        if (next->number < add->number) {
            add->merge_next = next;
            lmb_prev->merge_next = add;
            break;
        }
        if (next->number == add->number) {
            break;
        }
        lmb_prev = next;
        next = next->merge_next;
    }
    if (next == 0) {
        lmb_prev->merge_next = add;
    }
}

void SHC_CDECL find_identical_predecessor_blocks(void)
{
    // VC4.1 builds R03's original only with peer declared first: from peer
    // last, 25 of 132 bytes differ.
#if SHC_RELEASE >= 5101
    bblock *peer;
    const block_list *exit_pred;
    const bblock *chain;
    bblock *anchor;
#else
    const block_list *exit_pred;
    const bblock *chain;
    bblock *anchor;
    bblock *peer;
#endif
    const block_list *peer_cell;
    short peer_number;

    g_merge_whole_blocks = 1;
    g_merge_pair_count = 0;
    for (exit_pred = g_exit_block->prelst; exit_pred != 0;
         exit_pred = exit_pred->next) {
        anchor = exit_pred->block;
        chain = exit_pred->block;
        for (; chain != 0 && chain->merge_next != 0;
             chain = chain->merge_next) {
            peer_number = chain->merge_next->number;
            for (peer_cell = g_exit_block->prelst; peer_cell != 0;
                 peer_cell = peer_cell->next) {
                if (peer_number == peer_cell->block->number) {
                    peer = peer_cell->block;
                    if (anchor->prelst != 0 && peer->prelst != 0 &&
                        anchor->prelst->block != peer->prelst->block) {
                        match_predecessor_lists(anchor->prelst, peer->prelst,
                                                anchor, peer);
                    }
                    break;
                }
            }
        }
    }
}

int SHC_CDECL parent_is_control_statement(il_node *node)
{
    int step_up;

    step_up = 0;
    switch (node->parent->op) {
    case IL_SWITCH:
    case IL_IF:
    case IL_RETURN:
    case IL_GLABEL:
    case IL_CLABEL:
    case IL_DLABEL:
        step_up = 1;
        break;
    }
    return step_up;
}

void SHC_CDECL free_merge_tables(void)
{
#if SHC_VC4 && SHC_RELEASE == 5010
    succ_group *next_group;
    succ_group *same_successor;
    common_tail_rec *partner;
    ident_block_rec *next_pair_group;
    succ_group **group_slot;
    common_tail_rec *tail;
    succ_group *member;
    common_tail_rec **tail_slot;
    ident_block_rec *same_first_block;
    common_tail_rec *next_tail_group;
    ident_block_rec *pair;
    int bucket;
#else
    common_tail_rec *tail;
#if SHC_RELEASE < 5101
    common_tail_rec *next_tail_group;
#endif
    common_tail_rec *partner;
    succ_group *member;
    succ_group *next_group;
    succ_group *same_successor;
    ident_block_rec *pair;
    ident_block_rec *next_pair_group;
    ident_block_rec *same_first_block;
    int bucket;
#if SHC_RELEASE >= 5101
    common_tail_rec *next_tail_group;
#endif
#endif

    g_merge_whole_blocks = 0;
    // VC4.1 builds R10's original only with the first two tables walked by
    // pointer: from the index, 19 of 194 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5010
    for (tail_slot = g_common_tail_buckets;
         tail_slot < g_common_tail_buckets + MERGE_BUCKETS; ++tail_slot) {
        for (tail = *tail_slot; tail != 0; tail = next_tail_group) {
#else
    for (bucket = 0; bucket < MERGE_BUCKETS; bucket++) {
        for (tail = g_common_tail_buckets[bucket]; tail != 0;
             tail = next_tail_group) {
#endif
            next_tail_group = tail->hash_next;
            while (tail != 0) {
                partner = tail->pair;
                pool_free(tail, sizeof(*tail));
                tail = partner;
            }
        }
#if SHC_VC4 && SHC_RELEASE == 5010
        *tail_slot = 0;
#else
        g_common_tail_buckets[bucket] = 0;
#endif
    }
#if SHC_VC4 && SHC_RELEASE == 5010
    for (group_slot = g_successor_groups;
         group_slot < g_successor_groups + MERGE_BUCKETS; ++group_slot) {
        for (member = *group_slot; member != 0; member = next_group) {
#else
    for (bucket = 0; bucket < MERGE_BUCKETS; bucket++) {
        for (member = g_successor_groups[bucket]; member != 0;
             member = next_group) {
#endif
            next_group = member->hash_next;
            while (member != 0) {
                same_successor = member->same_next;
                pool_free(member, sizeof(*member));
                member = same_successor;
            }
        }
#if SHC_VC4 && SHC_RELEASE == 5010
        *group_slot = 0;
#else
        g_successor_groups[bucket] = 0;
#endif
    }
    for (bucket = 0; bucket < MERGE_BUCKETS; bucket++) {
        for (pair = g_identical_block_buckets[bucket]; pair != 0;
             pair = next_pair_group) {
            next_pair_group = pair->hash_next;
            while (pair != 0) {
                same_first_block = pair->same_next;
                pool_free(pair, sizeof(*pair));
                pair = same_first_block;
            }
        }
        g_identical_block_buckets[bucket] = 0;
    }
}
