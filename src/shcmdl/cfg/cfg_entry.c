// Building a function's graph, linking its reachable blocks in order, and
// copying a loop's body for the unroller.
#include "shcmdl/trace.h"
#include "shcmdl_cfg.h"
#include "shcmdl_crt.h"
#include "shcmdl_dataflow.h"
#include "shcmdl_driver.h"

void SHC_CDECL copy_loop_body_blocks(loop_rec *loop, int extra_copies)
{
    // VC4.1 builds R10's original only with original_tail declared first and
    // body last. In the other order the two swap ESI and EDI.
#if SHC_VC4 && SHC_RELEASE == 5010
    const node_list *original_tail;
    il_node *block_end, *copy;
    bblock *body_block;
    il_node *body;
#else
    il_node *body;
    il_node *block_end, *copy;
    bblock *body_block;
    const node_list *original_tail;
#endif
    const node_list *item;

    if (loop->node->op == IL_DO) {
        body = loop->node->child;
        body_block = loop->start;
    } else if (loop->node->op == IL_FOR) {
        body = FOR_BODY(loop->node);
        body_block = loop->exit;
    } else {
        body = loop->node->child;
        body_block = loop->exit;
    }
    if (body_block->ilnode == 0) {
        return;
    }

    // Each round appends to the list it reads, so original_tail marks the
    // last original statement.
    original_tail = body_block->ilnode;
    while (original_tail->next != 0) {
        original_tail = original_tail->next;
    }
    if (body->op != IL_BLOCK) {
        wrap_in_block_pair(body);
        body = body->parent;
    }
    block_end = last_operand(body);
    while (--extra_copies >= 0) {
        for (item = body_block->ilnode; item != original_tail;
             item = item->next) {
            if (item->node->op != IL_EMPTY) {
                copy = copy_tree(COPY_SUBTREE, item->node);
                insert_before(block_end, copy);
                append_list_item(&body_block->ilnode, copy);
            }
        }
        if (item->node->op != IL_EMPTY) {
            copy = copy_tree(COPY_SUBTREE, item->node);
            insert_before(block_end, copy);
            append_list_item(&body_block->ilnode, copy);
        }
    }
    if ((g_debug_flags & SHCMDL_DEBUG_CFG_TRACE) != 0) {
        dump_tree(loop->node, 0, TRACE_AFTER_CP_LPBLK);
        stock_printf("B%d:\n", (int)body_block->number);
        stock_printf(TRACE_TCOUNT, (int)body_block->tcount);
        stock_printf(TRACE_ILNODE);
        dump_ilnode_list(body_block->ilnode);
        stock_printf("\n");
    }
}

void SHC_CDECL link_blocks_reverse_postorder(bblock *block)
{
    const block_list *successor;

    if ((block->flag & BB_RPO_VISITED) != 0) {
        return;
    }
    block->flag = BB_RPO_VISITED;
    for (successor = block->suclst; successor != 0;
         successor = successor->next) {
        link_blocks_reverse_postorder(successor->block);
    }
    block->f_next = g_f_chain;
    if (g_f_chain != 0) {
        g_f_chain->b_next = block;
    } else {
        g_b_chain = block;
    }
    g_f_chain = block;
}

void SHC_CDECL build_control_flow_graph(il_node *body)
{
    // VC4.1 builds R10's original only with label declared ahead of slot. In
    // the other order label and slot swap EBX and EDI.
#if SHC_VC6
    int bucket;
    label_rec *label;
#elif SHC_VC4 && SHC_RELEASE == 5010
    label_rec *label;
    label_rec **slot;
#else
    label_rec **slot;
    label_rec *label;
#endif
    label_rec *next;

    g_switch_has_default = 0;
    // VC6 emits these stores in the order written.
    g_has_goto = 0;
#if CFG_TRACK_PENDING_LABEL
    g_cfg_pending_label = 0;
#endif
    g_block_count = 0;
    g_loop_count = 0;
    g_last_loop_number = 0;
    g_cfg_last_stmt = 0;
    g_b_chain = 0;
    g_f_chain = 0;
    g_cfg_cur_block = 0;
    g_cfg_next_block = 0;
    g_bn_chain = 0;
    g_loop_tree = 0;
    g_cfg_last_loop = 0;
    g_cfg_cur_loop = 0;
    g_return_preds = 0;
    g_cfg_break_jumps = 0;
    g_cfg_continue_jumps = 0;
    g_cfg_pending_jumps = 0;
    g_switch_block = 0;

    // The entry block starts empty, ahead of the body's first statement.
    g_cfg_next_block = new_bblock();
    g_bn_chain = g_cfg_next_block;
    cfg_start_block(CFG_FALL_THROUGH);
    cfg_add_statement(body);
    g_cfg_next_block->ilnode = 0;
    if (g_cfg_last_stmt != 0) {
        g_cfg_pending_jumps =
            new_list_cell(g_cfg_pending_jumps, g_cfg_cur_block);
        g_cfg_last_stmt = 0;
    }
    add_edges_from_list_and_free(g_cfg_pending_jumps, g_cfg_next_block);
    add_edges_from_list_and_free(g_return_preds, g_cfg_next_block);
    g_exit_block = g_cfg_next_block;

    // VC6 builds R04 to R13 only from the index: from the pointer it ends the
    // loop with jb, not jl. VC4.1 builds R10 and R03 only from the pointer,
    // and R26, R28, R32 and R01 from either.
#if SHC_VC6
    for (bucket = 0; bucket < CFG_LABEL_BUCKETS; bucket++) {
        label_rec **slot = &g_label_hash[bucket];
#else
    for (slot = g_label_hash; slot < &g_label_hash[CFG_LABEL_BUCKETS]; slot++) {
#endif
        for (label = *slot; label != 0; label = next) {
            next = label->next;
            add_edges_from_list_and_free(label->pending, label->target);
            pool_free(label, sizeof(*label));
        }
        *slot = 0;
    }
    g_return_preds = 0;
    g_cfg_break_jumps = 0;
    g_cfg_continue_jumps = 0;
    g_cfg_pending_jumps = 0;

    // Pruning uses the backward links to reject unreachable loop heads.
    // Only the surviving loops receive numbers.
    link_blocks_reverse_postorder(g_bn_chain);
    compute_dominators();
    g_loop_tree = prune_loops(g_loop_tree);
    number_loops(g_loop_tree, 0);
    if ((g_debug_flags & SHCMDL_DEBUG_CFG) != 0) {
        dump_tree(body, 0, TRACE_MK_CFG_AFTER);
        dump_cfg_blocks();
        stock_printf(TRACE_LOOP_TBL);
        dump_loop_table(g_loop_tree);
    }
}
