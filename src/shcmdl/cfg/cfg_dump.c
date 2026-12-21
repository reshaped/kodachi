// Pruning the loop tree, and the debug dumps of the blocks and loops.
#include "shcmdl/trace.h"
#include "shcmdl_cfg.h"
#include "shcmdl_crt.h"

loop_rec *SHC_CDECL prune_loops(loop_rec *loop)
{
    loop_rec *head;
    loop_rec *next;
    bblock *block;

    head = loop;
    while (loop != 0) {
        if (loop->start->b_next != 0 &&
            (loop->flag & (LOOP_HAS_LABEL | LOOP_HAS_CASE_LABEL)) == 0) {
            loop->child = prune_loops(loop->child);
            next = loop->next;
        } else {
            if (loop->front != 0) {
                loop->front->next = loop->next;
            } else {
                head = loop->next;
            }
            if (loop->next != 0) {
                loop->next->front = loop->front;
            }
            // free_loop_tree frees the siblings after a loop too, so next
            // is cut first.
            next = loop->next;
            loop->next = 0;

            // In creation order, start to exit is the whole loop, inner
            // loops and unreachable blocks included.
            for (block = loop->start; block != loop->exit;
                 block = block->bn_next) {
                block->lptbl = 0;
            }
            block->lptbl = 0;
            free_loop_tree(loop);
        }
        loop = next;
    }
    return head;
}

void SHC_CDECL dump_ilnode_list(node_list *stmt)
{
    while (stmt != 0) {
        printf("%s,", g_op_names_upper[(unsigned char)stmt->node->op]);
        stmt = stmt->next;
    }
}

void SHC_CDECL dump_block_list(const block_list *edge)
{
    while (edge != 0) {
        printf("B%d,", edge->block->number);
        edge = edge->next;
    }
}

void SHC_CDECL dump_loop_table(loop_rec *loop)
{
    int bit;

    while (loop != 0) {
        printf("LP%d:\n", loop->lpnumber);
        printf(TRACE_BRC_NO, loop->brc);
        printf(TRACE_TYPE,
               (loop->flag & LOOP_TEST_AT_ENTRY) != 0 ? "ENTER" : "EXIT");
        if (loop->start != 0) {
            printf(TRACE_START_B, loop->start->number);
        }
        if (loop->exit != 0) {
            printf(TRACE_EXIT_B, loop->exit->number);
        }
        if (loop->pre != 0) {
            printf(TRACE_PRE_B, loop->pre->number);
        }
        if (loop->child != 0) {
            printf(TRACE_CHILD_LP, loop->child->lpnumber);
        }
        if (loop->fath != 0) {
            printf(TRACE_FATH_LP, loop->fath->lpnumber);
        }
        if (loop->next != 0) {
            printf(TRACE_NEXT_LP, loop->next->lpnumber);
        }
        if (loop->front != 0) {
            printf(TRACE_FRONT_LP, loop->front->lpnumber);
        }
        if (loop->lstep != 0) {
            printf(TRACE_LSTEP, loop->lstep);
        }
        if (loop->repet != 0) {
            printf(TRACE_REPET, loop->repet);
        }
        printf(TRACE_NESTCNT, loop->nestcnt);
        printf(TRACE_FLAG);
        // VC6 builds R04 to R13 only from a count down from bit 31, and VC4.1
        // builds R10 to R03 only from a count up that shifts by 31 - bit. From
        // the other loop either compiler's function grows a byte or two.
#if SHC_VC6
        for (bit = SHCMDL_WORD_BITS - 1; bit > -1; bit--) {
            printf("%1d", (loop->flag & (1U << bit)) != 0);
#else
        for (bit = 0; bit < SHCMDL_WORD_BITS; bit++) {
            printf("%1d",
                   (loop->flag & (1U << (SHCMDL_WORD_BITS - 1 - bit))) != 0);
#endif
        }
        printf("\n");
        dump_loop_table(loop->child);
        loop = loop->next;
    }
}

void SHC_CDECL dump_cfg_blocks(void)
{
    const bblock *block;
    int number;
    int index;
    int bit;
    unsigned int mask;

    for (block = g_bn_chain; block != 0; block = block->bn_next) {
        printf("B%d:\n", block->number);
        printf(TRACE_TCOUNT, block->tcount);
        printf(TRACE_ILNODE);
        dump_ilnode_list(block->ilnode);
        printf(TRACE_PRELST);
        dump_block_list(block->prelst);
        printf(TRACE_SUCLST);
        dump_block_list(block->suclst);
        printf(TRACE_DOMLST);
        for (number = 1; number <= CFG_BLOCK_LIMIT; number++) {
            index = number - 1;
            mask = 1U << (index % SHCMDL_WORD_BITS);
            if ((block->domlst[index / SHCMDL_WORD_BITS] & mask) != 0) {
                printf("B%d,", number);
            }
        }
        if (block->lptbl != 0) {
            printf(TRACE_LPNUMBER_LP, block->lptbl->lpnumber);
        } else {
            printf(TRACE_LPNUMBER);
        }
        // The flag prints as 32 digits, high bit first. block->flag is a
        // short, so bit 15 repeats in the 16 digits above it. Each compiler
        // needs its loop of dump_loop_table's two.
        printf(TRACE_FLAG);
#if SHC_VC6
        for (bit = SHCMDL_WORD_BITS - 1; bit > -1; bit--) {
            printf("%1d", ((unsigned int)block->flag & (1U << bit)) != 0);
#else
        for (bit = 0; bit < SHCMDL_WORD_BITS; bit++) {
            printf("%1d", ((unsigned int)block->flag &
                           (1U << (SHCMDL_WORD_BITS - 1 - bit))) != 0);
#endif
        }
        printf("\n");
    }

    // Both chains hold only the blocks reachable from the entry: g_f_chain
    // in reverse postorder and g_b_chain in postorder.
    printf(TRACE_F_CHAIN);
    for (block = g_f_chain; block != 0; block = block->f_next) {
        printf("B%d, ", block->number);
    }
    printf("\n");
    printf(TRACE_B_CHAIN);
    for (block = g_b_chain; block != 0; block = block->b_next) {
        printf("B%d, ", block->number);
    }
    printf("\n");
}
