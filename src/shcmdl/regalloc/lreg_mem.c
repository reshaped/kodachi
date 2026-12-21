// Find a register's node, zero the statements of unreached blocks, and count
// the references that rank the memory registers.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"

il_node *SHC_CDECL lreg_node(lreg *reg)
{
    il_node *res;

    res = 0;
    if (reg->set == LREG_WEB) {
        res = reg->chain.web->node;
    } else if (reg->set == LREG_EXPRESSION) {
        res = reg->chain.data->uses->node;
    }
    return res;
}

void SHC_CDECL clear_unlinked_block_statements(void)
{
    const bblock *blk;
    const node_list *stmt;

    for (blk = g_bn_chain; blk != 0; blk = blk->bn_next) {
        if (blk->f_next == 0 && blk->b_next == 0) {
            for (stmt = blk->ilnode; stmt != 0; stmt = stmt->next) {
                replace_statement_with_zero(stmt->node);
            }
        }
    }
}

void SHC_CDECL replace_statement_with_zero(il_node *node)
{
    if (node == 0 || node->op == IL_NULL) {
        return;
    }
    if (node->child != 0) {
        if (node->op == IL_CALL && node->child->op == IL_ID &&
            node->child->symx >= 0 &&
            strcmp(g_symtab[node->child->symx].name, "_builtin_asm") == 0) {
            return;
        }
        free_tree(node->child);
        node->child = 0;
    }
    node->op = IL_CONST;
    node->type = TY_INT;
    node->val = 0;
    node->val2 = 0;
    node->val3.word = 0;
}

void SHC_CDECL add_memory_frequency_record(lreg *reg, int frequency)
{
    mem_freq *old_head;

    if (g_mem_freq_list != 0) {
        old_head = g_mem_freq_list;
        g_mem_freq_list = regalloc_alloc(sizeof(mem_freq));
        g_mem_freq_list->next = old_head;
    } else {
        g_mem_freq_list = regalloc_alloc(sizeof(mem_freq));
        g_mem_freq_list->next = 0;
    }
    g_mem_freq_list->frequency = frequency;
    g_mem_freq_list->reg = reg;
    g_mem_freq_list->new_number = 0;
    g_mem_freq_list->original_number = reg->pregno;
    g_mem_freq_list->same_next = 0;
    g_mem_freq_list->same_prev = 0;
}

void SHC_CDECL set_node_lreg_number(int lregno, const_use *use,
                                    il_node *stmt_node, il_node *target)
{
    int other_refs;

    other_refs = 1;
    if (use->block->lptbl == 0 && (use->flag & USE_LIVE_AFTER) == 0 &&
        stmt_node == use->latest) {
        while ((stmt_node->flag & IL_STATEMENT_ROOT) == 0) {
            stmt_node = stmt_node->parent;
        }
        other_refs = count_matching_leaf_nodes(stmt_node, target);
    }
    if (other_refs == 0) {
        target->lreg = (short)(-lregno);
    } else {
        target->lreg = (short)lregno;
    }
}

int SHC_CDECL memory_lreg_frequency(lreg *lr)
{
    int total;
    // VC4.1 gives these locals the originals' registers in R10 to R28 only in
    // this order, and in R32 to R03 only in the other. 18 of the function's
    // 270 bytes differ either way. VC6 builds either.
#if SHC_VC4 && SHC_RELEASE < 5031
    const dutbl *du;
    const const_use *use;
    int web_refs;
    int mult;
    int value_refs;
    const loop_rec *loop;
#else
    int web_refs;
    const const_use *use;
    const dutbl *du;
    const loop_rec *loop;
    int mult;
    int value_refs;
#endif

    total = 0;
    switch (lr->set) {
    case LREG_WEB:
        for (du = lr->chain.web; du != 0; du = du->next) {
            web_refs = 0;
            if (du->node->cmnexp == du->node) {
                web_refs = du->node->refcnt;
            }
            loop = du->block->lptbl;
            if (loop != 0) {
                mult = 2;
                while (loop->fath != 0) {
                    mult++;
                    loop = loop->fath;
                }
                web_refs = mult * web_refs;
            }
            total += web_refs;
        }
        break;
    case LREG_EXPRESSION:
    case LREG_MEMORY:
        for (use = lr->chain.data->uses; use != 0; use = use->next) {
            loop = use->block->lptbl;
            if (loop != 0) {
                mult = 2;
                while (loop->fath != 0) {
                    mult++;
                    loop = loop->fath;
                }
            } else {
                mult = 1;
            }
            if (use->node->cmnexp != 0) {
                value_refs = use->node->refcnt;
                if (value_refs == 0) {
                    value_refs = 1;
                }
            } else {
                value_refs = 1;
            }
            total += value_refs * mult;
        }
        break;
    }
    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        printf(TRACE_MEMID_FREQ);
        printf(TRACE_SETDATA_PREGNO_LREGNO, lr->set, lr->pregno, lr->lregno,
               total);
        if (lr->set == LREG_EXPRESSION) {
            printf("cont:%d\n", lr->chain.data->contents);
        }
    }
    return total;
}
