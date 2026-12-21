// The blocks of loops, switches and ifs, of jumps and labels, and the label
// records that carry a jump to a label not yet reached.
#include "shcmdl_cfg.h"
#include "shcmdl_crt.h"
#include "shcmdl_driver.h"

// Whether a jump reached with no open block comes first after a label, as
// CFG_TRACK_PENDING_LABEL decides. The label points at the reserved block.
// Such a jump starts that block, empty, and leaves from it.
#if CFG_TRACK_PENDING_LABEL
#define CFG_AFTER_LABEL(stmt)                                                  \
    ((stmt)->parent->op == IL_GLABEL || g_cfg_pending_label == 1)
#else
#define CFG_AFTER_LABEL(stmt) ((stmt)->parent->op == IL_GLABEL)
#endif

// IL_FOR_INIT_MOVED_OUT marks an IL_FOR whose initializer mk_cfg_for moved in
// front of the loop. IL_FOR_STEP_MOVED_IN marks an IL_FOR whose step it moved
// to the end of the body. Nothing in SHCMDL tests either bit.
#define IL_FOR_INIT_MOVED_OUT 0x2000
#define IL_FOR_STEP_MOVED_IN 0x0001

// Close the open block, if any, and put it on g_cfg_pending_jumps to fall
// into the code after it. With no block open there is nothing to queue: an
// empty block from cfg_start_block is pending already, and a jump has queued
// its own block.
//
// This helper and the three loop helpers below are SHC_INLINE. VC4.1 and VC6
// then build their callers with no calls to them, as the originals are.
static SHC_INLINE void queue_fallthrough(void)
{
    if (g_cfg_last_stmt != 0) {
        g_cfg_pending_jumps =
            new_list_cell(g_cfg_pending_jumps, g_cfg_cur_block);
        g_cfg_last_stmt = 0;
    }
}

il_node *SHC_CDECL make_goto_entry_label(void)
{
    il_node *jump;

    jump = alloc_node();
    jump->op = IL_GOTO;
    jump->symx = CFG_ENTRY_LABEL;
    return jump;
}

void SHC_CDECL cfg_break(il_node *stmt)
{
    if (g_cfg_last_stmt != 0) {
        g_cfg_last_stmt = 0;
        g_cfg_break_jumps = new_list_cell(g_cfg_break_jumps, g_cfg_cur_block);
    } else if (CFG_AFTER_LABEL(stmt)) {
        cfg_start_block(CFG_NO_FALL_THROUGH);
        g_cfg_break_jumps = new_list_cell(g_cfg_break_jumps, g_cfg_cur_block);
    }
    g_cfg_break_jumps =
        join_block_lists(g_cfg_break_jumps, g_cfg_pending_jumps);
    g_cfg_pending_jumps = 0;
    if (g_cfg_cur_loop != 0) {
        g_cfg_cur_loop->flag |= LOOP_HAS_BREAK;
    }
}

void SHC_CDECL cfg_continue(il_node *stmt)
{
    if (g_cfg_last_stmt != 0) {
        g_cfg_last_stmt = 0;
        g_cfg_continue_jumps =
            new_list_cell(g_cfg_continue_jumps, g_cfg_cur_block);
    } else if (CFG_AFTER_LABEL(stmt)) {
        cfg_start_block(CFG_NO_FALL_THROUGH);
        g_cfg_continue_jumps =
            new_list_cell(g_cfg_continue_jumps, g_cfg_cur_block);
    }
    g_cfg_continue_jumps =
        join_block_lists(g_cfg_continue_jumps, g_cfg_pending_jumps);
    g_cfg_pending_jumps = 0;
    g_cfg_cur_loop->flag |= LOOP_HAS_CONTINUE;
}

void SHC_CDECL cfg_goto(il_node *stmt)
{
    label_rec *rec;

    rec = find_label_record(stmt->symx);
    if (rec == 0) {
        rec = new_label_record(stmt->symx);
    }
    if (g_cfg_last_stmt != 0) {
        rec->pending = new_list_cell(rec->pending, g_cfg_cur_block);
        g_cfg_last_stmt = 0;
    } else if (CFG_AFTER_LABEL(stmt)) {
        cfg_start_block(CFG_NO_FALL_THROUGH);
        rec->pending = new_list_cell(rec->pending, g_cfg_cur_block);
    }
    rec->pending = join_block_lists(rec->pending, g_cfg_pending_jumps);
    g_cfg_pending_jumps = 0;
    if (g_cfg_cur_loop != 0) {
        g_cfg_cur_loop->flag |= LOOP_HAS_GOTO;
    }
}

void SHC_CDECL cfg_return(il_node *stmt)
{
    if (stmt->child->op != IL_NULL) {
        cfg_append_statement(stmt->child);
    }
    if (g_cfg_last_stmt != 0) {
        g_cfg_pending_jumps =
            new_list_cell(g_cfg_pending_jumps, g_cfg_cur_block);
        g_cfg_last_stmt = 0;
    } else if (CFG_AFTER_LABEL(stmt)) {
        // Only a bare return gets here, since an operand opens a block.
        // CFG_FALL_THROUGH puts the new block on g_cfg_pending_jumps,
        // which joins g_return_preds below.
        cfg_start_block(CFG_FALL_THROUGH);
    }
    g_return_preds = join_block_lists(g_return_preds, g_cfg_pending_jumps);
    g_cfg_pending_jumps = 0;
    if (g_cfg_cur_loop != 0) {
        g_cfg_cur_loop->flag |= LOOP_HAS_RETURN;
    }
}

void SHC_CDECL cfg_label(il_node *stmt)
{
    label_rec *rec;
    bblock *before_label;

    rec = find_label_record(stmt->symx);
    if (rec == 0) {
        rec = new_label_record(stmt->symx);
    }
    // When a label's statement is another label, both point at the one
    // reserved block.
    rec->target = g_cfg_next_block;
    queue_fallthrough();
    if (g_cfg_cur_loop != 0) {
        g_cfg_cur_loop->flag |= LOOP_HAS_LABEL;
    }
#if CFG_TRACK_PENDING_LABEL
    g_cfg_pending_label = 1;
#endif
    // CFG_ENTRY_LABEL, which insert_entry_label adds, has no statement. When
    // the statement makes no block, the reserved block starts here, empty,
    // and falls into what follows. Before R03, CFG_AFTER_LABEL fails for a
    // jump whose parent is an IL_BLOCK or a case label. Reached with no block
    // open, such a jump takes g_cfg_pending_jumps to its destination. If that
    // jump starts the label's statement, the reserved block gets no edge from
    // the block before the label.
    before_label = g_cfg_cur_block;
    if (stmt->symx >= 0) {
        cfg_add_statement(stmt->child);
    }
    if (before_label == g_cfg_cur_block) {
        cfg_start_block(CFG_FALL_THROUGH);
    }
}

void SHC_CDECL cfg_case_label(il_node *stmt)
{
    queue_fallthrough();
    if (g_cfg_cur_loop != 0) {
        g_cfg_cur_loop->flag |= LOOP_HAS_CASE_LABEL;
    }
    g_cfg_pending_jumps = new_list_cell(g_cfg_pending_jumps, g_switch_block);
    cfg_add_statement(stmt->child);
}

// VC6 reads only the low word of labno when the caller promotes it to int.
label_rec *SHC_CDECL find_label_record(short labno)
{
    label_rec *rec;

    rec = g_label_hash[abs(labno) % CFG_LABEL_BUCKETS];
    while (rec != 0 && rec->number != labno) {
        rec = rec->next;
    }
    return rec;
}

label_rec *SHC_CDECL new_label_record(short labno)
{
    label_rec *rec;
    label_rec *cur;
    int key;

    rec = pool_alloc(sizeof(*rec));
    if (rec == 0) {
        cfg_out_of_memory();
    }
    key = abs(labno) % CFG_LABEL_BUCKETS;
    // VC6 builds R04 to R13 only with the bucket's head read into cur before
    // the test. From the other spelling it keeps the index, not the head, in
    // EAX. VC4.1 builds R10 to R03 only with the bucket tested in place. From
    // cur it moves the empty bucket's store ahead of the chain walk.
#if SHC_VC6
    cur = g_label_hash[key];
    if (cur != 0) {
#else
    if (g_label_hash[key] != 0) {
        cur = g_label_hash[key];
#endif
        while (cur->next != 0) {
            cur = cur->next;
        }
        cur->next = rec;
    } else {
        g_label_hash[key] = rec;
    }
    rec->number = labno;
    return rec;
}

void SHC_CDECL mk_cfg_for(il_node *stmt)
{
    block_list *saved_continue;
    block_list *saved_break;
    loop_rec *saved_loop;
    bblock *continue_target;
    bblock *test_block;
    loop_rec *loop;
    loop_rec *child;
    il_node *copy;
    int position;
    il_node *empty;
    il_node *end_marker;

    saved_continue = g_cfg_continue_jumps;
    saved_break = g_cfg_break_jumps;
    saved_loop = g_cfg_cur_loop;
    g_cfg_break_jumps = 0;
    g_cfg_continue_jumps = 0;
    queue_fallthrough();
    if (stmt->parent->op != IL_BLOCK) {
        wrap_in_block_pair(stmt);
    }
    if (stmt->child->op != IL_NULL) {
        stmt->flag |= IL_FOR_INIT_MOVED_OUT;
        position = operand_index(stmt);
        copy = copy_tree(COPY_SUBTREE, stmt->child);
        insert_operands(stmt->parent, copy, position);
        empty = alloc_node();
        empty->op = IL_NULL;
        replace_operand(stmt, empty, IL_FOR_INIT);
        cfg_append_statement(copy);
        g_cfg_pending_jumps =
            new_list_cell(g_cfg_pending_jumps, g_cfg_cur_block);
    } else {
        cfg_start_block(CFG_FALL_THROUGH);
    }
    // The initializer's block, empty without one, is the preheader. That
    // block became g_cfg_cur_block before new_loop, so its lptbl is the
    // enclosing loop.
    loop = new_loop(stmt);
    loop->pre = g_cfg_cur_block;
    loop->flag |= LOOP_TEST_AT_ENTRY;
    test_block = g_cfg_next_block;
    g_cfg_last_stmt = 0;
    cfg_append_statement(FOR_TEST(stmt));
    g_cfg_pending_jumps = new_list_cell(g_cfg_pending_jumps, test_block);
    g_cfg_last_stmt = 0;
    cfg_add_statement(FOR_BODY(stmt));
    continue_target = test_block;
    if (FOR_STEP(stmt)->op != IL_NULL) {
        // Without a continue, the step moves to the end of the body. A
        // continue needs the step in a block of its own, continue_target.
        if ((loop->flag & LOOP_HAS_CONTINUE) == 0) {
            if (FOR_BODY(stmt)->op != IL_BLOCK) {
                wrap_in_block_pair(FOR_BODY(stmt));
            }
            stmt->flag |= IL_FOR_STEP_MOVED_IN;
            copy = copy_tree(COPY_SUBTREE, FOR_STEP(stmt));
            copy->filn = 0;
            copy->line = 0;
            copy->listno = 0;
            end_marker = last_operand(FOR_BODY(stmt));
            insert_before(end_marker, copy);
            empty = alloc_node();
            empty->op = IL_NULL;
            replace_operand(stmt, empty, IL_FOR_STEP);
            cfg_append_statement(copy);
        } else {
            continue_target = g_cfg_next_block;
            queue_fallthrough();
            cfg_append_statement(FOR_STEP(stmt));
        }
    }
    if (g_cfg_continue_jumps != 0) {
        add_edges_from_list_and_free(g_cfg_continue_jumps, continue_target);
    }
    queue_fallthrough();
    add_edges_from_list_and_free(g_cfg_pending_jumps, test_block);
    g_cfg_pending_jumps = new_list_cell(0, test_block);
    g_cfg_pending_jumps =
        join_block_lists(g_cfg_pending_jumps, g_cfg_break_jumps);
    g_cfg_last_stmt = 0;
    g_cfg_continue_jumps = saved_continue;
    g_cfg_break_jumps = saved_break;
    // The block after the loop belongs to the enclosing loop, so
    // g_cfg_cur_loop goes back first.
    g_cfg_cur_loop = saved_loop;
    g_cfg_last_loop = loop;
    loop->start = test_block;
    loop->exit = g_cfg_cur_block;
    cfg_start_block(CFG_FALL_THROUGH);
    for (child = loop->child; child != 0; child = child->next) {
        loop->flag |= child->flag & LOOP_CHILD_FLAGS;
    }
}

void SHC_CDECL mk_cfg_switch(il_node *stmt)
{
    bblock *saved_switch;
    block_list *saved_break;
    short saved_default;
    unsigned int saved_loop_flag SHCMDL_NATIVE_INIT(0);

    saved_break = g_cfg_break_jumps;
    saved_switch = g_switch_block;
    saved_default = g_switch_has_default;
    g_switch_has_default = 0;
    g_cfg_break_jumps = 0;
    if (g_cfg_cur_loop != 0) {
        saved_loop_flag = g_cfg_cur_loop->flag;
    }
    cfg_append_statement(stmt->child);
    g_cfg_last_stmt = 0;
    g_switch_block = g_cfg_cur_block;
    cfg_add_statement(stmt->child->next);
    queue_fallthrough();
    if (g_cfg_cur_loop != 0) {
        // A break or case label inside the switch belongs to the switch.
        // The loop's bits for the two go back to their values before it.
        g_cfg_cur_loop->flag &= ~(LOOP_HAS_BREAK | LOOP_HAS_CASE_LABEL);
        g_cfg_cur_loop->flag |= saved_loop_flag;
        g_cfg_cur_loop->flag |= LOOP_HAS_SWITCH;
    }
    // Without a default, an unmatched selector skips the entire body.
    if (g_switch_has_default == 0) {
        g_cfg_pending_jumps =
            new_list_cell(g_cfg_pending_jumps, g_switch_block);
    }
    g_cfg_pending_jumps =
        join_block_lists(g_cfg_pending_jumps, g_cfg_break_jumps);
    g_cfg_break_jumps = saved_break;
    g_switch_block = saved_switch;
    g_switch_has_default = saved_default;
}

block_list *SHC_CDECL join_block_lists(block_list *list, block_list *tail)
{
    block_list *cur;

    if (list != 0) {
        cur = list;
        while (cur->next != 0) {
            cur = cur->next;
        }
        cur->next = tail;
        return list;
    }
    return tail;
}

loop_rec *SHC_CDECL new_loop(il_node *stmt)
{
    loop_rec *loop;

    g_loop_count++;
    if (g_loop_count > CFG_LOOP_LIMIT) {
        cfg_out_of_memory();
    }
    loop = pool_alloc(sizeof(*loop));
    if (loop == 0) {
        cfg_out_of_memory();
    }
    if (g_loop_tree == 0) {
        g_loop_tree = loop;
    }
    loop->node = stmt;
    if (g_cfg_last_loop != 0) {
        g_cfg_last_loop->next = loop;
        loop->front = g_cfg_last_loop;
        loop->fath = g_cfg_cur_loop;
        g_cfg_last_loop = 0;
        g_cfg_cur_loop = loop;
        return loop;
    }
    if (g_cfg_cur_loop != 0) {
        g_cfg_cur_loop->child = loop;
        loop->fath = g_cfg_cur_loop;
    }
    g_cfg_cur_loop = loop;
    return loop;
}

void SHC_CDECL mk_cfg_if(il_node *node)
{
    bblock *condition;
    block_list *then_jumps;

    cfg_append_statement(node->child);
    condition = g_cfg_cur_block;
    g_cfg_pending_jumps = new_list_cell(g_cfg_pending_jumps, g_cfg_cur_block);
    g_cfg_last_stmt = 0;
    cfg_add_statement(node->child->next);
    queue_fallthrough();
    // The else arm starts from the condition's block alone, and the then
    // arm's exits wait in then_jumps.
    then_jumps = g_cfg_pending_jumps;
    g_cfg_pending_jumps = 0;
    g_cfg_pending_jumps = new_list_cell(0, condition);
    cfg_add_statement(node->child->next->next);
    g_cfg_pending_jumps = join_block_lists(g_cfg_pending_jumps, then_jumps);
    queue_fallthrough();
}

// Begin the loop statement stmt. Clear the break and continue lists, which
// the caller saved, and close the open block. Wrap stmt in an IL_BLOCK pair
// unless its parent is an IL_BLOCK, and start an empty preheader. Return the
// new loop record, whose pre is that preheader.
static SHC_INLINE loop_rec *begin_loop(il_node *stmt)
{
    loop_rec *loop;

    g_cfg_break_jumps = 0;
    g_cfg_continue_jumps = 0;
    queue_fallthrough();
    if (stmt->parent->op != IL_BLOCK) {
        wrap_in_block_pair(stmt);
    }

    // The preheader becomes g_cfg_cur_block before new_loop, so its lptbl
    // is the enclosing loop.
    cfg_start_block(CFG_FALL_THROUGH);
    loop = new_loop(stmt);
    loop->pre = g_cfg_cur_block;
    return loop;
}

// Open the reserved block with the condition of stmt, a while or do loop: its
// second operand. The caller must have no block open. The block ends there,
// since the condition branches two ways, and goes on g_cfg_pending_jumps.
static SHC_INLINE void append_loop_test(il_node *stmt)
{
    cfg_append_statement(stmt->child->next);
    g_cfg_pending_jumps = new_list_cell(g_cfg_pending_jumps, g_cfg_cur_block);
    g_cfg_last_stmt = 0;
}

// Close loop, whose first block is entry and whose last is g_cfg_cur_block.
// The caller has left the condition's block on g_cfg_pending_jumps, and the
// breaks join it there. All of them lead into the block after the loop. The
// enclosing loop and its break and continue lists come back before that block
// starts. Last, loop's flag takes in its inner loops' LOOP_CHILD_FLAGS.
static SHC_INLINE void finish_loop(loop_rec *loop, bblock *entry,
                                   block_list *outer_continues,
                                   block_list *outer_breaks,
                                   loop_rec *outer_loop)
{
    loop_rec *child;

    g_cfg_pending_jumps =
        join_block_lists(g_cfg_pending_jumps, g_cfg_break_jumps);
    g_cfg_continue_jumps = outer_continues;
    g_cfg_break_jumps = outer_breaks;
    g_cfg_cur_loop = outer_loop;
    g_cfg_last_loop = loop;
    loop->start = entry;
    loop->exit = g_cfg_cur_block;
    cfg_start_block(CFG_FALL_THROUGH);

    for (child = loop->child; child != 0; child = child->next) {
        loop->flag |= child->flag & LOOP_CHILD_FLAGS;
    }
}

void SHC_CDECL mk_cfg_while(il_node *stmt)
{
    block_list *outer_continues;
    block_list *outer_breaks;
    loop_rec *outer_loop;
    loop_rec *loop;
    bblock *test_block;

    outer_continues = g_cfg_continue_jumps;
    outer_breaks = g_cfg_break_jumps;
    outer_loop = g_cfg_cur_loop;

    loop = begin_loop(stmt);
    loop->flag |= LOOP_TEST_AT_ENTRY;
    test_block = g_cfg_next_block;
    append_loop_test(stmt);
    cfg_add_statement(stmt->child);
    queue_fallthrough();

    // Continues and body fall-through lead back to the condition's block.
    add_edges_from_list_and_free(g_cfg_continue_jumps, test_block);
    add_edges_from_list_and_free(g_cfg_pending_jumps, test_block);
    g_cfg_pending_jumps = new_list_cell(0, test_block);
    finish_loop(loop, test_block, outer_continues, outer_breaks, outer_loop);
}

void SHC_CDECL mk_cfg_do(il_node *stmt)
{
    block_list *outer_continues;
    block_list *outer_breaks;
    loop_rec *outer_loop;
    loop_rec *loop;
    bblock *body_entry;

    outer_continues = g_cfg_continue_jumps;
    outer_breaks = g_cfg_break_jumps;
    outer_loop = g_cfg_cur_loop;

    loop = begin_loop(stmt);
    loop->flag |= LOOP_TEST_AT_EXIT;
    body_entry = g_cfg_next_block;
    cfg_add_statement(stmt->child);
    queue_fallthrough();

    // Continues join the body's fall-through into the condition block.
    if (g_cfg_continue_jumps != 0) {
        g_cfg_pending_jumps =
            join_block_lists(g_cfg_pending_jumps, g_cfg_continue_jumps);
    }
    append_loop_test(stmt);
    add_edges_from_list_and_free(g_cfg_pending_jumps, body_entry);
    g_cfg_pending_jumps = new_list_cell(0, g_cfg_cur_block);
    finish_loop(loop, body_entry, outer_continues, outer_breaks, outer_loop);
}
