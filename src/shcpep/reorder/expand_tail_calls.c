// Splice a private copy of the caller's epilogue after each tail call.
#include "shcpep_alloc.h"
#include "shcpep_driver.h"
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_state.h"
#include "shcpep_tail.h"

#define TERMINATOR(op)                                                         \
    ((op) == SHC_OP_RETURN || (op) == SHC_OP_EXIT || (op) == SHC_OP_JUMP)

void SHC_CDECL expand_tail_calls_into_epilogue_jumps(void)
{
    shcpep_node *block;
    shcpep_node *node;
    shcpep_node *epilogue;
    shcpep_node *tail;
    shcpep_node *scan;
    shcpep_psd *rec;
    shcpep_psd *next;
    shcpep_func_aux *aux;
    int i;
    int count;
    unsigned char direct;
#if SHC_RELEASE >= 5031
    unsigned char removed_exit;

    removed_exit = 0;
#endif
    for (block = g_current_node_list; block != 0; block = block->next_block) {
        for (node = block; node != 0; node = node->next) {
            rec = node->recs;
            for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
                if (rec == 0) {
                    break;
                }
                if ((rec->op != SHC_OP_JSR && rec->op != SHC_OP_BSR &&
                     rec->op != SHC_OP_CALL) ||
                    !(rec->misc & SHCPEP_TAIL_CALL)) {
                    continue;
                }
                aux = &g_func_aux_table[g_cur_func_idx];
                if (aux->exit_sp_adjust + aux->frame_size >=
                        SHCPEP_ADD_IMMEDIATE_LIMIT &&
                    rec->op == SHC_OP_JSR && rec->u1.ea1->base == SHC_REG_R1) {
                    goto next_block;
                }

                count = count_tail_call_epilogue_nodes();
                tail = 0;
                while (count-- != 0) {
                    epilogue = alloc_zeroed_flushing_blocks(sizeof(*epilogue));
                    epilogue->next = tail;
                    tail = epilogue;
                }
                direct = build_tail_call_epilogue_records(epilogue, rec);
                // The allocation may have emitted the original call.
                scan = g_current_node_list;
                while (scan != block) {
                    if (scan == 0) {
                        free_node_list(epilogue);
                        return;
                    }
                    scan = scan->next_block;
                }
                if (direct) {
                    block->target_labno = rec->u1.ea1->labels->lab0;
                } else {
                    block->flags |= SHCPEP_BLOCK_END_WITHOUT_TARGET;
                }

                next = find_next_psd_record(node, rec);
                if (next == 0) {
                    if (block->next_block != 0) {
                        next = block->next_block->recs;
                    }
                } else {
                    while (next != 0 && !TERMINATOR(next->op)) {
                        delete_psd_record(next);
                        next = find_next_psd_record(node, next);
                    }
                }
                // A label at the start of the following block belongs to it.
                if (next != 0 && next->op != SHC_OP_LABEL &&
                    TERMINATOR(next->op)) {
                    if (!direct) {
                        block->target_labno = 0;
                    } else {
                        block->flags = 0;
                    }
                    if (next->op == SHC_OP_RETURN || next->op == SHC_OP_JUMP) {
                        decrement_label_ref_count(next->u1.ea1->labels->lab0);
#if SHC_RELEASE >= 5031
                    } else {
                        removed_exit = 1;
#endif
                    }
                    delete_psd_record(next);
                }
                delete_psd_record(rec);

                // Preserve any nodes beyond the jump as a separate block.
                scan = node->next;
                if (scan != 0) {
                    scan->next_block = block->next_block;
                    block->next_block = scan;
                    node->next = 0;
                }
                node->next = epilogue;
#if SHC_RELEASE >= 5103
                g_func_aux_table[g_cur_func_idx].flags |=
                    SHCPEP_AUX_EXPANDED_TAIL_CALL;
#endif
            }
        }
    next_block:
        continue;
    }
    drop_pr_save_restore_if_no_calls();
#if SHC_RELEASE >= 5031
    if (removed_exit) {
        fold_single_slot_push();
        fold_single_slot_pop();
    }
#endif
}
