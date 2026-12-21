// Adding statements to blocks, the blocks' edges and lists, freeing the graph,
// and numbering the loops.
//
// The builder keeps one block in reserve, g_cfg_next_block. A label or a loop
// can point at the reserved block before the block holds a statement. The
// block in reserve at the end of the function
// becomes its exit, g_exit_block.
#include "shcmdl/trace.h"
#include "shcmdl_cfg.h"
#include "shcmdl_crt.h"
#include "shcmdl_driver.h"

void SHC_CDECL cfg_add_statement(il_node *stmt)
{
    il_node *child;

    // Keep the cases in this order: VC6 orders its jump table's branches
    // by it.
    switch (stmt->op) {
    case IL_IF:
        mk_cfg_if(stmt);
        break;
    case IL_WHILE:
        mk_cfg_while(stmt);
        break;
    case IL_DO:
        mk_cfg_do(stmt);
        break;
    case IL_FOR:
        mk_cfg_for(stmt);
        break;
    case IL_SWITCH:
        mk_cfg_switch(stmt);
        break;
    case IL_BREAK:
        cfg_break(stmt);
        break;
    case IL_CONTINUE:
        cfg_continue(stmt);
        break;
    case IL_GOTO:
        g_has_goto = 1;
        cfg_goto(stmt);
        break;
    case IL_RETURN:
        cfg_return(stmt);
        break;
    case IL_GLABEL:
        cfg_label(stmt);
        break;
    case IL_DLABEL:
        g_switch_has_default = 1;
        // fall through
    case IL_CLABEL:
        cfg_case_label(stmt);
        break;
    case IL_BLOCK:
        for (child = stmt->child; child != 0 && child->op != IL_E_BLOCK;
             child = child->next) {
            cfg_add_statement(child);
        }
        break;
    case IL_EMPTY:
        break;
    default:
        cfg_append_statement(stmt);
        break;
    }
}

void SHC_CDECL cfg_append_statement(il_node *stmt)
{
    node_list *cell;

    cell = pool_alloc(sizeof(*cell));
    if (cell == 0) {
        cfg_out_of_memory();
    }
    if (g_cfg_last_stmt != 0) {
        g_cfg_last_stmt->next = cell;
    } else {
        g_cfg_cur_block = g_cfg_next_block;
        g_cfg_next_block = new_bblock();
        g_cfg_cur_block->lptbl = g_cfg_cur_loop;
        g_cfg_cur_block->ilnode = cell;
        add_edges_from_list_and_free(g_cfg_pending_jumps, g_cfg_cur_block);
        g_cfg_pending_jumps = 0;
    }
    g_cfg_last_stmt = cell;
    cell->node = stmt;
    g_cfg_cur_block->tcount++;
}

void SHC_CDECL cfg_start_block(int fall_through)
{
    g_cfg_cur_block = g_cfg_next_block;
    g_cfg_next_block = new_bblock();
    g_cfg_cur_block->lptbl = g_cfg_cur_loop;
    g_cfg_cur_block->ilnode = 0;
    add_edges_from_list_and_free(g_cfg_pending_jumps, g_cfg_cur_block);
    g_cfg_pending_jumps = 0;
    if (fall_through != 0) {
        g_cfg_pending_jumps = new_list_cell(0, g_cfg_cur_block);
    }
}

void SHC_CDECL cfg_add_edge(bblock *from, bblock *to)
{
    const block_list *edge;

    for (edge = from->suclst; edge != 0; edge = edge->next) {
        if (edge->block == to) {
            return;
        }
    }
    from->suclst = new_list_cell(from->suclst, to);
    to->prelst = new_list_cell(to->prelst, from);
}

void SHC_CDECL add_edges_from_list_and_free(block_list *list, bblock *to)
{
    block_list *cell;
    // VC4.1 builds the originals of R10 to R03 only with the list walked
    // through this copy. Through list, 8 of 49 bytes differ.
    block_list *pending = list;

    while (pending != 0) {
        cfg_add_edge(pending->block, to);
        cell = pending;
        pending = pending->next;
        pool_free(cell, sizeof(*cell));
    }
}

block_list *SHC_CDECL new_list_cell(block_list *next, bblock *item)
{
    block_list *cell;

    cell = pool_alloc(sizeof(*cell));
    if (cell == 0) {
        cfg_out_of_memory();
    }
    cell->block = item;
    cell->next = next;
    return cell;
}

bblock *SHC_CDECL new_bblock(void)
{
    bblock *block;
    // VC4.1 builds R01's original only with keep_defs declared first. In the
    // other order sets and keep_defs swap EBP and EDI.
#if SHC_VC4 && SHC_RELEASE == 5101
    definition_bits *keep_defs;
    bblock_sets *sets;
#else
    bblock_sets *sets;
    definition_bits *keep_defs;
#endif
    definition_bits *gen;
    definition_bits *reach_in;
    definition_bits *reach_out;
    use_bits *keep_uses;
    use_bits *live_out;
    use_bits *use;
    use_bits *live_in;

    if (g_block_count >= CFG_BLOCK_LIMIT) {
        cfg_out_of_memory();
    }
    block = pool_alloc(sizeof(*block));
    if (block == 0) {
        cfg_out_of_memory();
    }
    sets = pool_alloc(sizeof(*sets));
    if (sets == 0) {
        cfg_out_of_memory();
    }
    keep_defs = pool_alloc(sizeof(*keep_defs));
    if (keep_defs == 0) {
        cfg_out_of_memory();
    }
    gen = pool_alloc(sizeof(*gen));
    if (gen == 0) {
        cfg_out_of_memory();
    }
    reach_in = pool_alloc(sizeof(*reach_in));
    if (reach_in == 0) {
        cfg_out_of_memory();
    }
    reach_out = pool_alloc(sizeof(*reach_out));
    if (reach_out == 0) {
        cfg_out_of_memory();
    }
    keep_uses = pool_alloc(sizeof(*keep_uses));
    if (keep_uses == 0) {
        cfg_out_of_memory();
    }
    live_out = pool_alloc(sizeof(*live_out));
    if (live_out == 0) {
        cfg_out_of_memory();
    }
    use = pool_alloc(sizeof(*use));
    if (use == 0) {
        cfg_out_of_memory();
    }
    live_in = pool_alloc(sizeof(*live_in));
    if (live_in == 0) {
        cfg_out_of_memory();
    }
    block->sets = sets;
    block->sets->keep_defs = keep_defs;
    block->sets->reach_out = reach_out;
    block->sets->gen = gen;
    block->reach_in = reach_in;
    block->sets->keep_uses = keep_uses;
    block->sets->use = use;
    block->live_out = live_out;
    block->live_in = live_in;
    if (g_cfg_cur_block != 0) {
        g_cfg_cur_block->bn_next = block;
    }
    g_block_count++;
    block->number = (short)g_block_count;
#if CFG_TRACK_PENDING_LABEL
    g_cfg_pending_label = 0;
#endif
    return block;
}

void SHC_CDECL free_bblock(bblock *block)
{
    node_list *stmt;
    node_list *cell;

    stmt = block->ilnode;
    while (stmt != 0) {
        cell = stmt;
        stmt = stmt->next;
        pool_free(cell, sizeof(*cell));
    }
    free_list_cells(block->suclst);
    free_list_cells(block->prelst);
    pool_free(block->sets->keep_defs, sizeof(definition_bits));
    pool_free(block->sets->gen, sizeof(definition_bits));
    pool_free(block->sets->keep_uses, sizeof(use_bits));
    pool_free(block->sets->reach_out, sizeof(definition_bits));
    pool_free(block->sets->use, sizeof(use_bits));
    pool_free(block->sets, sizeof(*block->sets));
    pool_free(block->reach_in, sizeof(definition_bits));
    pool_free(block->live_out, sizeof(use_bits));
    pool_free(block->live_in, sizeof(use_bits));
    pool_free(block, sizeof(*block));
}

void SHC_CDECL free_all_bblocks(void)
{
    bblock *block;
    bblock *next;

    if ((g_debug_flags & SHCMDL_DEBUG_CFG_TRACE) != 0) {
        printf(TRACE_BBND_FREE);
    }
    for (block = g_bn_chain; block != 0; block = next) {
        next = block->bn_next;
        if ((g_debug_flags & SHCMDL_DEBUG_CFG_TRACE) != 0) {
            printf(" No.%d,", block->number);
        }
        free_bblock(block);
    }
    if ((g_debug_flags & SHCMDL_DEBUG_CFG_TRACE) != 0) {
        printf("\n");
    }
    g_bn_chain = 0;
    g_f_chain = 0;
}

void SHC_CDECL wrap_in_block_pair(il_node *stmt)
{
    il_node *open;
    il_node *close;

    open = alloc_node();
    close = alloc_node();
    open->op = IL_BLOCK;
    close->op = IL_E_BLOCK;
    // A wrapper adds no source scope. Mark both ends in the .ilb file.
    // SHCGEN tests the opening byte for both BBGN and BEND. The originals OR
    // the byte at val's address. From val |= both compilers OR the whole
    // word, in every release.
    *(unsigned char *)&open->val |= IL_BLOCK_OMITS_MARKERS;
    *(unsigned char *)&close->val |= IL_BLOCK_OMITS_MARKERS;
    insert_parent(stmt, open);
    insert_after(stmt, close);
}

void SHC_CDECL free_loop_tree(loop_rec *loop)
{
    loop_rec *next;

    while (loop != 0) {
        next = loop->next;
        if (loop->child != 0) {
            free_loop_tree(loop->child);
        }
        if ((g_debug_flags & SHCMDL_DEBUG_CFG_TRACE) != 0) {
            printf(TRACE_FREE_LPTBL_LP, loop->lpnumber);
        }
        pool_free(loop, sizeof(*loop));
        loop = next;
    }
}

void SHC_CDECL append_list_item(node_list **head, il_node *item)
{
    node_list *cell;

    cell = pool_alloc(sizeof(*cell));
    if (cell == 0) {
        cfg_out_of_memory();
    }
    while (*head != 0) {
        head = &(*head)->next;
    }
    *head = cell;
    cell->node = item;
}

void SHC_CDECL push_list_item(node_list **head, il_node *item)
{
    node_list *cell;

    cell = pool_alloc(sizeof(*cell));
    if (cell == 0) {
        cfg_out_of_memory();
    }
    cell->next = *head;
    *head = cell;
    cell->node = item;
}

void SHC_CDECL cfg_out_of_memory(void)
{
    label_rec *label;
    label_rec *next;
    int bucket;

    for (bucket = 0; bucket < CFG_LABEL_BUCKETS; bucket++) {
        for (label = g_label_hash[bucket]; label != 0; label = next) {
            next = label->next;
            free_list_cells(label->pending);
            pool_free(label, sizeof(*label));
        }
        g_label_hash[bucket] = 0;
    }
    free_list_cells(g_cfg_pending_jumps);
    free_list_cells(g_cfg_continue_jumps);
    free_list_cells(g_cfg_break_jumps);
    free_list_cells(g_return_preds);
    g_return_preds = 0;
    g_cfg_break_jumps = 0;
    g_cfg_continue_jumps = 0;
    g_cfg_pending_jumps = 0;
    abort_function_optimization();
}

void SHC_CDECL free_list_cells(block_list *list)
{
    block_list *next;

    while (list != 0) {
        next = list->next;
        pool_free(list, sizeof(*list));
        list = next;
    }
}

void SHC_CDECL number_loops(loop_rec *loop, int branch_depth)
{
    loop_rec *child;
    short height;

    if (loop == 0) {
        return;
    }
    // A loop with siblings starts a chain of its own. The loops above an
    // only child on its chain take the numbers right after its own.
    if (loop->next != 0) {
        number_loops(loop->next, 0);
        number_loops(loop->child, 1);
        loop->lpnumber = ++g_last_loop_number;
        loop->brc = g_last_loop_number;
    } else {
        number_loops(loop->child, branch_depth + 1);
        loop->lpnumber = ++g_last_loop_number;
        loop->brc = (short)(branch_depth + g_last_loop_number);
    }

    height = 1;
    for (child = loop->child; child != 0; child = child->next) {
        if (height <= child->nestcnt) {
            height = (short)(child->nestcnt + 1);
        }
    }
    loop->nestcnt = height;
}
