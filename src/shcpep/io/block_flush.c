// Early output leaves the nodes to the allocator. The final pass
// takes ownership of the remaining blocks.
#include "shcpep_branches.h"
#include "shcpep_debug.h"
#include "shcpep_driver.h"
#include "shcpep_input.h"
#include "shcpep_literals.h"
#include "shcpep_output.h"
#include "shcpep_reorder.h"
#include "shcpep_state.h"

// None of these records falls through to the pool.
#define POOL_CAN_FOLLOW(op)                                                    \
    ((op) == SHC_OP_BRA || (op) == SHC_OP_JMP || (op) == SHC_OP_RTS ||         \
     (op) == SHC_OP_RTE || (op) == SHC_OP_RETURN || (op) == SHC_OP_EXIT ||     \
     (op) == SHC_OP_JUMP || (op) == SHC_OP_BRAF || (op) == SHC_OP_CASEJMP)

void SHC_CDECL flush_block_to_output(shcpep_node *block)
{
    shcpep_psd *rec;
    shcpep_psd line;
    int slot;
    int sp_before;
    short pool_bytes;
    unsigned char pool_follows;
    unsigned char op;
    int marker;

    pool_follows = 0;
    g_flushed_flag = 1;
    g_location_counter = g_cur_section->sizes[0];
    while (block != 0) {
        // Clean mode counts nesting without saving pointers. Clearing
        // the cursor repeats the scan of the first block at each node.
        if (g_switch_clean_cursor == 0) {
            g_in_switch_clean = 1;
            delete_switch_markers_from_cursor();
            g_in_switch_clean = 0;
            g_switch_clean_cursor = 0;
        }
        rec = block->recs;
        for (slot = 0; slot < SHCPEP_NODE_CAPACITY; slot++, rec++) {
            if (rec->op == SHC_OP_DUMMY) {
                continue;
            }
            if (rec->op == SHC_OP_ADD && rec->u1.ea1->labels == 0 &&
                SHC_EA_MODE(rec->u1.ea1) == SHC_EA_IMMEDIATE &&
                rec->u1.ea1->disp == 0) {
                continue;
            }
            if (rec->op == SHC_OP_SWBGN || rec->op == SHC_OP_SWEND) {
                for (marker = 0; marker < g_switch_marker_count; marker++) {
                    if (g_switch_markers[marker].start == rec) {
                        g_switch_markers[marker].start = 0;
                        break;
                    }
                    if (g_switch_markers[marker].end == rec) {
                        g_switch_markers[marker].end = 0;
                        break;
                    }
                }
            }
#include "emit_record.inc"
            op = rec->op;
            if (SHCPEP_ENDS_NODE(op)) {
                break;
            }
        }
        block = block->next;
    }
    g_cur_section->sizes[0] = g_location_counter;
}

void SHC_CDECL emit_backend_record_streams(void)
{
    shcpep_node *block;
    shcpep_node *node;
    shcpep_psd *rec;
    shcpep_psd line;
    int slot;
    int sp_before;
    short pool_bytes;
    unsigned char pool_follows;
    unsigned char op;

    if ((g_stage_flags & SHCPEP_TRACE_NODES) != 0) {
        dump_node_list_debug(g_current_node_list);
    }
    g_location_counter = g_cur_section->sizes[0];
    block = g_current_node_list;
    pool_follows = 0;
    while (block != 0) {
        for (node = block; node != 0; node = node->next) {
            rec = node->recs;
            for (slot = 0; slot < SHCPEP_NODE_CAPACITY; slot++, rec++) {
                op = rec->op;
                if (op == SHC_OP_DUMMY) {
                    continue;
                }
                if (op == SHC_OP_ADD &&
                    SHC_EA_MODE(rec->u1.ea1) == SHC_EA_IMMEDIATE &&
                    rec->u1.ea1->labels == 0 && rec->u1.ea1->disp == 0) {
                    continue;
                }
#include "emit_record.inc"
                op = rec->op;
                if (SHCPEP_ENDS_NODE(op)) {
                    break;
                }
            }
        }
        node = block;
        block = block->next_block;
        free_node_list(node);
    }
    g_cur_section->sizes[0] = g_location_counter;
}
