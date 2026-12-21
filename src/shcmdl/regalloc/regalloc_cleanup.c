// Free the register allocator's tables at the end of a function.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"

void SHC_CDECL free_register_allocation_tables(void)
{
    int i;
    // VC4.1 gives R01's locals the original's registers only with
    // old_member declared before interval. Declared after member, the
    // function has 636 bytes for 639. VC6 builds either.
#if SHC_VC4 && SHC_RELEASE == 5101
    lreg_cell *old_member;
    lifetbl *interval;
    lifetbl *old_interval;
    lreg_cell *member;
#else
    lifetbl *interval;
    lifetbl *old_interval;
    lreg_cell *member;
    lreg_cell *old_member;
#endif
    lreg *reg;
    lreg *old_reg;
    life_link *link;
    life_link *old_link;
    exp_range *range;
    exp_range *old_range;
    const_use *use;
    const_use *old_use;
    const_data *candidate;
    // VC4.1 gives R28's and R32's locals the originals' registers only in
    // this order. In the other, 10 of the function's 636 bytes differ. VC6
    // builds either.
#if SHC_VC4 && (SHC_RELEASE == 5028 || SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    node_list *reference;
    bblock *old_block;
    bblock *block;
#else
    bblock *block;
    bblock *old_block;
    node_list *reference;
#endif
    node_list *old_reference;
    node_cell *call;
    mem_freq *frequency;
    il_node *node;

    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        printf(TRACE_LIFEHASH);
    }
    // The ranges go before g_lreg_list, since the SHCMDL_DEBUG_REGALLOC trace
    // reads the register of each range's members.
    for (i = 0; i < g_next_pp; i++) {
        interval = g_lifehash_buckets[i];
        while (interval != 0) {
            old_interval = interval;
            if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
                printf(TRACE_LIFETBL, (int)interval->st, (int)interval->en);
            }
            interval = interval->next;
            member = old_interval->lregs;
            while (member != 0) {
                old_member = member;
                if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
                    reg = member->lreg;
                    if (reg->set == LREG_WEB || reg->set == LREG_INACTIVE) {
                        node = reg->chain.web->node;
                        if (node->op != IL_ID) {
                            node = node->child;
                        }
                    } else {
                        node = reg->chain.data->uses->node;
                    }
                    printf(TRACE_USED_LREG, (unsigned int)(unsigned long)reg,
                           (int)node->lreg);
                }
                member = member->next;
                pool_free(old_member, sizeof(*old_member));
            }
            pool_free(old_interval, sizeof(*old_interval));
        }
        g_lifehash_buckets[i] = 0;
    }

    reg = g_lreg_list;
    g_lreg_list = 0;
    i = 1;
    while (reg != 0) {
        old_reg = reg;
        reg = reg->next;
        link = old_reg->life;
        while (link != 0) {
            old_link = link;
            link = link->next;
            pool_free(old_link, sizeof(*old_link));
        }
        member = old_reg->clashed;
        while (member != 0) {
            old_member = member;
            member = member->next;
            pool_free(old_member, sizeof(*old_member));
        }
        range = old_reg->exp_area;
        while (range != 0) {
            old_range = range;
            range = range->next;
            pool_free(old_range, sizeof(*old_range));
        }
        pool_free(old_reg, sizeof(*old_reg));
        g_lreg_table[i++] = 0;
    }

    while (g_const_data_list != 0) {
        use = g_const_data_list->uses;
        while (use != 0) {
            old_use = use;
            use = use->next;
            pool_free(old_use, sizeof(*old_use));
        }
        candidate = g_const_data_list;
        g_const_data_list = candidate->next;
        pool_free(candidate, sizeof(*candidate));
    }

    block = g_f_chain;
    while (block != 0) {
        old_block = block;
        block = block->f_next;
        reference = old_block->statics;
        old_block->statics = 0;
        while (reference != 0) {
            old_reference = reference;
            reference = reference->next;
            pool_free(old_reference, sizeof(*old_reference));
        }
    }

    while (g_call_list != 0) {
        call = g_call_list;
        g_call_list = call->next;
        pool_free(call, sizeof(*call));
    }

    while (g_mem_freq_list != 0) {
        frequency = g_mem_freq_list;
        g_mem_freq_list = frequency->next;
        pool_free(frequency, sizeof(*frequency));
    }
}
