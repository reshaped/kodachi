// Loop inversion: a loop tested at entry becomes a do loop under an if.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_driver.h"
#include "shcmdl_loop.h"

void SHC_CDECL invert_loop_to_guarded_do(loop_rec *loop)
{
    bblock *st;
    il_node *cond_copy;
    bblock *after_exit;
    il_node *loop_nd;
    il_node *if_nd;
    il_node *empty_nd;
    il_node *cond;
    block_list *s1;
    block_list *s2;
#if SHC_VC4 && SHC_RELEASE >= 5026 && SHC_RELEASE < 5103
    block_list *prev;
    block_list *bl;
#else
    block_list *bl;
    block_list *prev;
#endif
    bblock *b;
    bblock *b2;
    short exit_num;
    short start_num;
#if SHC_VC6
    short index;
#endif

    if ((g_debug_flags & SHCMDL_DEBUG_LOOP_TRANSFORMS) != 0) {
        printf(TRACE_JDGDEVLOP_START_LINE);
        dump_loop_table(g_loop_tree);
        dump_loop_tree_titled(loop, TRACE_JDGDEVLOP_START);
        dump_block_table(g_f_chain, TRACE_JDGDEVLOP_START);
    }
    st = loop->start;
    s1 = st->suclst;
    s2 = s1->next;
    if (s2 == 0) {
        return;
    }
    // VC6 builds R04's to R13's originals only with loop and st on the left of
    // these tests, and with loop->pre->number and prev on the left in the loop
    // below: from the other orders, 4 and 2 of 861 bytes differ. VC4.1 takes
    // either.
    if (loop != s1->block->lptbl && loop != s2->block->lptbl) {
        return;
    }
    if (st == s1->block || st == s2->block) {
        return;
    }
    if (loop->node->op == IL_FOR) {
        cond = loop->node->child->next->next->next;
    } else {
        cond = loop->node->child->next;
    }
    if (condition_defs_prevent_inversion(loop, cond) != 0) {
        return;
    }
    loop_nd = loop->node;
    if (loop_nd->op == IL_FOR) {
        delete_operand(loop_nd, IL_FOR_STEP);
        delete_operand(loop_nd, IL_FOR_INIT);
        if (loop_nd->child->next->op == IL_NULL) {
            loop_nd->child->next->op = IL_CONST;
            loop_nd->child->next->type = TY_INT;
            loop_nd->child->next->val = 1;
            loop_nd->child->next->nodes = 1;
        }
    }
    cond_copy = copy_tree(COPY_SUBTREE, loop_nd->child->next);
    loop_nd->op = IL_DO;
    loop->flag &= ~LOOP_TEST_AT_ENTRY;
    loop->flag |= LOOP_TEST_AT_EXIT;
    loop->flag |= LOOP_DO_CONVERSION;
    if_nd = new_node(IL_IF, 0);
    insert_parent(loop_nd, if_nd);
    insert_before(loop_nd, cond_copy);
    empty_nd = new_node(IL_EMPTY, 0);
    loop_nd->next = empty_nd;
    loop_nd->parent = if_nd;
    // The original clears LOOP_TEST_AT_ENTRY a second time. Its mask clears
    // the flag's upper half too, where no LOOP_ bit lies. Without the store,
    // VC4.1 has 894 bytes, not 901, and 537 of VC6's 861 differ. With
    // ~LOOP_TEST_AT_ENTRY alone, VC4.1 has 898, and 510 of VC6's differ.
    loop->flag &= (0xffffU & ~LOOP_TEST_AT_ENTRY);
    // VC4.1 builds R10's and R32's code, which R28 takes too, only with
    // loop->start held in st: without it, 10 of 901 bytes differ. It builds
    // R26's, R01's and R03's only without: with it, 10 differ. VC6 takes
    // either.
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    st = loop->start;
    start_num = st->number;
    exit_num = loop->exit->number;
    after_exit = loop->exit->bn_next;
    loop->exit->bn_next = st;
#else
    start_num = loop->start->number;
    exit_num = loop->exit->number;
    after_exit = loop->exit->bn_next;
    loop->exit->bn_next = loop->start;
#endif
    loop->exit = loop->start;
    for (bl = loop->pre->suclst; bl->next != 0; bl = bl->next) {
    }
    bl->next = (block_list *)pool_alloc(sizeof(block_list));
    // VC6 builds R04's to R13's originals only with the successors read
    // through loop->start at each use: from s1 and s2, 44 of 861 bytes differ.
    // VC4.1 builds R10's to R03's only from s1 and s2: from VC6's spelling, 9
    // of 901 differ.
#if SHC_VC6
    if (loop->start->suclst->block->number <
        loop->start->suclst->next->block->number) {
        if (loop == loop->start->suclst->block->lptbl) {
            bl->next->block = loop->start->suclst->block;
            bl->block = loop->start->suclst->next->block;
            loop->start = loop->start->suclst->block;
        } else {
            bl->next->block = loop->start->suclst->next->block;
            bl->block = loop->start->suclst->block;
            loop->start = loop->start->suclst->next->block;
        }
    } else {
        if (loop == loop->start->suclst->next->block->lptbl) {
            bl->next->block = loop->start->suclst->next->block;
            bl->block = loop->start->suclst->block;
            loop->start = loop->start->suclst->next->block;
        } else {
            bl->next->block = loop->start->suclst->block;
            bl->block = loop->start->suclst->next->block;
            loop->start = loop->start->suclst->block;
        }
    }
#else
    s1 = loop->start->suclst;
    s2 = s1->next;
    if (s2->block->number > s1->block->number) {
        if (s1->block->lptbl == loop) {
            bl->next->block = s1->block;
            bl->block = loop->start->suclst->next->block;
            loop->start = loop->start->suclst->block;
        } else {
            bl->next->block = s2->block;
            bl->block = loop->start->suclst->block;
            loop->start = loop->start->suclst->next->block;
        }
    } else {
        if (s2->block->lptbl == loop) {
            bl->next->block = s2->block;
            bl->block = loop->start->suclst->block;
            loop->start = loop->start->suclst->next->block;
        } else {
            bl->next->block = s1->block;
            bl->block = loop->start->suclst->next->block;
            loop->start = loop->start->suclst->block;
        }
    }
#endif
    for (bl = bl->block->prelst; bl->next != 0; bl = bl->next) {
    }
    bl->next = (block_list *)pool_alloc(sizeof(block_list));
    bl->next->block = loop->pre;
    for (bl = loop->start->prelst; bl->next != 0; bl = bl->next) {
    }
    bl->next = (block_list *)pool_alloc(sizeof(block_list));
    bl->next->block = loop->pre;
    // VC4.1 and VC6 store bl and prev in the order written, and the
    // originals store bl first. With for (bl = prev; ...), 4 of VC4.1's 901
    // bytes differ and 3 of VC6's 861.
    bl = loop->exit->prelst;
    prev = bl;
    for (; bl != 0; bl = bl->next) {
        if (loop->pre->number == bl->block->number) {
            prev->next = bl->next;
            if (prev == bl) {
                loop->exit->prelst = 0;
            }
            pool_free(bl, sizeof(*bl));
            break;
        }
        prev = bl;
    }
    append_list_item(&loop->pre->ilnode, cond_copy);
    loop->pre->bn_next = loop->start;
    loop->exit->bn_next = after_exit;
    // VC6 builds R04's to R13's originals only with the block numbers counted
    // in index: counted in start_num, 52 of 861 bytes differ. VC4.1 builds
    // R10's and R32's code only in start_num: in index, 10 of 901 differ.
    // R26's, R01's and R03's build from either.
#if SHC_VC6
    index = start_num;
    loop->start->number = index++;
    loop->exit->number = exit_num;
    for (b = loop->start->bn_next; index < exit_num; b = b->bn_next) {
        b->number = index++;
    }
#else
    loop->start->number = start_num++;
    loop->exit->number = exit_num;
    for (b = loop->start->bn_next; start_num < exit_num; b = b->bn_next) {
        b->number = start_num++;
    }
#endif
    for (b2 = g_bn_chain; b2 != 0; b2 = b2->bn_next) {
        b2->flag &= ~BB_RPO_VISITED;
        b2->f_next = 0;
        b2->b_next = 0;
    }
    g_f_chain = 0;
    link_blocks_reverse_postorder(g_bn_chain);
    compute_dominators();
    if ((g_debug_flags & SHCMDL_DEBUG_LOOP_TRANSFORMS) != 0) {
        printf(TRACE_JDGDEVLOP_END);
        dump_loop_table(g_loop_tree);
        dump_loop_tree_titled(loop, TRACE_JDGDEVLOP_START);
        dump_block_table(g_f_chain, TRACE_JDGDEVLOP_START);
    }
}
