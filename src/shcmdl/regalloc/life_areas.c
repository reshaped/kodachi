// Weigh the registers and build their life ranges, coalesce copy webs, and
// sort and merge ranges.
#include "shcmdl_driver.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

// Choose a parameter's slot test by type: fp where it takes a floating
// argument register, else gp. Without floating argument registers, only an
// integer, a pointer or a float tests gp, and any other type gives 0. From R26
// the SH-4 tests every floating type against fp.
#define TEST_SINGLE_BANK(type, fp, gp)                                         \
    (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)                                      \
         ? (((type) & TY_BASE_MASK) == TY_FLOAT ? (fp) : (gp))                 \
         : (SHCMDL_SOFT_FLOAT_GPR_ARG(type) ? (gp) : 0))

#if SHC_RELEASE == 5010
#define TEST_ARG_BANK(type, fp, gp) TEST_SINGLE_BANK(type, fp, gp)
#else
#define TEST_ARG_BANK(type, fp, gp)                                            \
    (g_cmn_info->cpu == SHCMDL_CPU_SH4                                         \
         ? (((type) & TY_KIND_MASK) == TY_FLOATING ? (fp) : (gp))              \
         : TEST_SINGLE_BANK(type, fp, gp))
#endif

#define IS_PARAMETER(node)                                                     \
    ((node)->symx > 0 && (g_symtab[(node)->symx].sclass == SYM_PARAM ||        \
                          g_symtab[(node)->symx].sclass == SYM_REG_PARAM))

void SHC_CDECL compute_lreg_priorities_and_life_areas(void)
{
    // VC4.1 gives R10's locals the original's registers only in the first
    // order, R26's only with blk declared first in the second, and the later
    // releases' only with it after multiplier. In another order R03's has 776
    // bytes for 775. VC6 builds any.
#if SHC_VC4 && SHC_RELEASE == 5010
    lreg *lr;
    bblock *blk;
    dutbl *du;
    int weight;
    short entry_without_loop;
    int multiplier;
    loop_rec *loop;
    dutbl *id_use SHCMDL_NATIVE_INIT(0);
    il_node *node;
    int priority;
#else
#if SHC_VC4 && SHC_RELEASE == 5026
    bblock *blk;
#endif
    int priority;
    int weight;
    int multiplier;
#if !(SHC_VC4 && SHC_RELEASE == 5026)
    bblock *blk;
#endif
    lreg *lr;
    dutbl *du;
    dutbl *id_use SHCMDL_NATIVE_INIT(0);
    il_node *node;
    loop_rec *loop;
    short entry_without_loop;
#endif

    for (lr = g_lreg_list; lr != 0; lr = lr->next) {
        g_current_lreg = lr;
        if (lr->set == LREG_WEB) {
            sort_web_chain_by_pp(lr);
            priority = 0;
            entry_without_loop = 0;
            for (du = lr->chain.web; du != 0; du = du->next) {
                weight = 0;
                node = du->node;
                if (node->cmnexp == node) {
                    weight = node->refcnt;
                }
                if (node->op == IL_ID) {
                    id_use = du;
                } else if (du->block->number != 1 && node->op == IL_ASSIGN) {
                    weight++;
                }
                if (du->block->number == 1) {
                    entry_without_loop = 1;
                }
                loop = du->block->lptbl;
                if (loop != 0) {
                    entry_without_loop = 0;
                    multiplier = 2;
                    while (loop->fath != 0) {
                        multiplier++;
                        loop = loop->fath;
                    }
                    weight = multiplier * weight;
                } else {
                    multiplier = count_enclosing_loops(node);
                    if (multiplier != 0) {
                        entry_without_loop = 0;
                        multiplier++;
                        weight = multiplier * weight;
                    }
                }
                priority += weight;
                du->block->flag |= WEB_MEMBER;
            }
            node = id_use->node;
            if (node->symx >= 0 &&
#if defined(SHC_SATURN)
                shcmdl_register_weight() != 0 &&
#endif
                (g_symtab[node->symx].sclass == SYM_REGISTER ||
                 g_symtab[node->symx].sclass == SYM_REG_PARAM)) {
                priority += REGISTER_KEYWORD_PRIORITY;
            }
            // A parameter passed on the stack keeps its stack slot when its
            // web has a priori under MIN_STACK_PARAMETER_PRIORITY, a record in
            // the entry block and none in a loop.
            // Its web goes LREG_INACTIVE.
            if (node->symx >= 0 &&
                (g_symtab[node->symx].sclass == SYM_PARAM ||
                 g_symtab[node->symx].sclass == SYM_REG_PARAM) &&
                entry_without_loop != 0 &&
                priority < MIN_STACK_PARAMETER_PRIORITY) {
#if SHC_RELEASE >= 5026
                if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                    if (!((node->type & TY_KIND_MASK) == TY_FLOATING
                              ? parameter_register_index(node) <=
                                    g_float_arg_regs
                              : parameter_register_index(node) <=
                                    SHCMDL_GPR_ARG_REGS)) {
                        lr->set = LREG_INACTIVE;
                        goto clear_flags;
                    }
                } else
#endif
                    // The originals test the bank on each side of the ||.
                    // VC4.1 and VC6 do so only with the test spelled twice:
                    // from one conditional VC4.1 has 718 bytes for R03's 775
                    // and VC6 624 for 690.
                    if (!((SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info) &&
                           ((node->type & TY_BASE_MASK) == TY_FLOAT
                                ? parameter_register_index(node) <=
                                      g_float_arg_regs
                                : parameter_register_index(node) <=
                                      SHCMDL_GPR_ARG_REGS)) ||
                          (!SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info) &&
                           (SHCMDL_SOFT_FLOAT_GPR_ARG(id_use->node->type)
                                ? parameter_register_index(id_use->node) <=
                                      SHCMDL_GPR_ARG_REGS
                                : 0)))) {
                        lr->set = LREG_INACTIVE;
                        goto clear_flags;
                    }
            }
#if SHC_RELEASE >= 5026
            // A double takes a register pair. The test above weighed the
            // parameter before this halving.
            if (g_cmn_info->cpu == SHCMDL_CPU_SH4 &&
                (id_use->node->type & TY_BASE_MASK) == TY_DOUBLE) {
                priority /= 2;
            }
#endif
            lr->priori = priority;
            g_at_first_web_record = 1;
            for (du = lr->chain.web; du != 0; du = du->next) {
                compute_web_node_life_area(du);
            }
        clear_flags:
            for (blk = g_f_chain; blk != 0; blk = blk->f_next) {
                blk->flag &= ~WEB_MEMBER;
                blk->flag &= ~WEB_VISITED;
            }
        } else if (lr->set == LREG_EXPRESSION) {
            compute_const_life_area(lr);
        }
    }
}

void SHC_CDECL compute_const_life_area(lreg *const_lr)
{
    // VC4.1 gives each release's locals the original's registers only in its
    // own order. In R26's, as many as 11 of the function's bytes differ. VC6
    // builds any.
#if SHC_VC4 && SHC_RELEASE >= 5103
    il_node *cand;
#elif SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    il_node *best;
#else
    const_data *data;
#endif
    bblock *blk;
#if SHC_VC4 && SHC_RELEASE == 5028
    const_use *use;
    life_link *link;
    const_use *member;
#elif SHC_VC4 && SHC_RELEASE >= 5103
    life_link *link;
    const_use *member;
    const_use *use;
#else
    life_link *link;
    const_use *use;
    const_use *member;
#endif
    block_list *pred;
    il_node *node;
#if SHC_VC4 && SHC_RELEASE >= 5103
    const_data *data;
    il_node *best;
#elif SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    const_data *data;
    il_node *cand;
#elif SHC_VC4 && SHC_RELEASE == 5010
    il_node *cand;
    il_node *best;
#else
    il_node *best;
    il_node *cand;
#endif
    unsigned short dom_start_pp;
    // VC4.1 builds R03's original only with latest_pp declared, though it
    // never uses it: without the name, the function has 721 bytes, not 722.
#if SHC_VC6 || (SHC_VC4 && SHC_RELEASE == 5103)
    unsigned short latest_pp;
#endif

    choose_const_dominator(const_lr);
    data = const_lr->chain.data;
    switch (data->dom_type) {
    case NO_DOM:
        // A load at function entry reserves the register in every block.
        for (blk = g_f_chain; blk != 0; blk = blk->f_next) {
            link = make_life_area_entry(blk->startpp, blk->endpp);
            link->next = const_lr->life;
            const_lr->life = link;
        }
        break;
    case EX_DOM:
        // A use in the dominator, or in a block on a path to another use,
        // cannot release the register.
        for (use = data->uses; use != 0; use = use->next) {
            blk = use->block;
            if (blk != const_lr->chain.data->dom_block) {
                for (pred = blk->prelst; pred != 0; pred = pred->next) {
                    mark_const_uses_on_paths(pred->block, pred, const_lr);
                }
            } else {
                use->flag |= USE_LIVE_AFTER;
            }
        }
        for (blk = const_lr->chain.data->dom_block; blk != 0;
             blk = blk->f_next) {
            blk->flag &= ~CONST_VISITED;
        }
        for (use = const_lr->chain.data->uses; use != 0; use = use->next) {
            blk = use->block;
            if (blk != const_lr->chain.data->dom_block) {
                for (pred = blk->prelst; pred != 0; pred = pred->next) {
                    extend_const_life_area_backward(pred->block, pred,
                                                    const_lr);
                }
                // Uses in one block share their latest occurrence. For a
                // literal it is the head with the highest program point, the
                // first found among equals. Otherwise it is the last use's
                // head.
                member = use;
                node = use->node;
                if (node->op == IL_CONST) {
                    best = node->refchn != 0 ? node->refchn : node;
                    if (use->next != 0) {
                        blk = use->block;
                        // VC6 builds the originals of R04 and later only from
                        // this loop and the spellings below. From the others
                        // the function has 746 bytes for 739. VC4.1 needs the
                        // others: from these, R26's has 722 bytes for 721.
#if SHC_VC6
                        while (use->next != 0) {
#else
                        do {
#endif
                            if (use->next->block != blk) {
                                break;
                            }
                            use = use->next;
                            cand = use->node->refchn != 0 ? use->node->refchn
                                                          : use->node;
#if SHC_VC6
                            latest_pp = best->pp;
                            if (latest_pp < cand->pp) {
#else
                            if (cand->pp > best->pp) {
#endif
                                best = cand;
                            }
#if SHC_VC6
                        }
#else
                        } while (use->next != 0);
#endif
                    }
                } else {
                    while (use->next != 0 && use->block == use->next->block) {
                        use = use->next;
                    }
                    node = use->node;
                    best = node->refchn != 0 ? node->refchn : node;
                }
                while (member->next != 0 &&
                       member->block == member->next->block) {
                    member->latest = best;
                    member = member->next;
                }
                member->latest = best;
                link = make_life_area_entry(use->block->startpp,
                                            statement_pp(best));
                link->next = const_lr->life;
                const_lr->life = link;
            }
        }
        for (blk = const_lr->chain.data->dom_block; blk != 0;
             blk = blk->f_next) {
            blk->flag &= ~CONST_VISITED;
        }
        // Program points run in postorder, so a load before dom_node's
        // statement needs its leftmost leaf's point. An empty dominator still
        // has a point of its own.
        data = const_lr->chain.data;
        if (data->dom_node != 0) {
            node = data->dom_node;
            while ((node->flag & IL_STATEMENT_ROOT) == 0) {
                node = node->parent;
            }
            while (node->child != 0) {
                node = node->child;
            }
            link = make_life_area_entry(node->pp, data->dom_block->endpp);
        } else {
            link = make_life_area_entry(data->dom_block->startpp,
                                        data->dom_block->endpp);
        }
        link->next = const_lr->life;
        const_lr->life = link;
        break;
    case SELF_DOM:
        node = data->dom_node;
#if SHC_VC6
        best = data->dom_node;
#else
        best = node;
#endif
        while ((best->flag & IL_STATEMENT_ROOT) == 0) {
            best = best->parent;
        }
        while (best->child != 0) {
            best = best->child;
        }
        dom_start_pp = best->pp;
        if (node->op == IL_CONST) {
            use = data->uses;
            best = use->node->refchn != 0 ? use->node->refchn : use->node;
            for (use = use->next; use != 0; use = use->next) {
                // VC4.1 builds R32's and R03's originals, and VC6 the
                // originals of R04 and later, only with the use's node held in
                // cand and its newest occurrence in node: from the other
                // spelling, R03's has 721 bytes for 722, 7 of R32's 721 differ
                // and 3 of VC6's 739. VC4.1 needs the other for R10, R26, R28
                // and R01: from this one, 3 to 8 bytes differ.
#if SHC_RELEASE >= 5031 && SHC_RELEASE != 5101
                cand = use->node;
                node = cand->refchn != 0 ? cand->refchn : cand;
                if (best->pp < node->pp) {
                    best = node;
                }
#else
                cand = use->node->refchn != 0 ? use->node->refchn : use->node;
                if (cand->pp > best->pp) {
                    best = cand;
                }
#endif
            }
        } else {
            // For an address, the last use in the list supplies the head.
            use = data->uses;
            while (use->next != 0) {
                use = use->next;
            }
            best = use->node->refchn != 0 ? use->node->refchn : use->node;
        }
        for (use = data->uses; use != 0; use = use->next) {
            use->latest = best;
        }
        link = make_life_area_entry(dom_start_pp, statement_pp(best));
        link->next = const_lr->life;
        const_lr->life = link;
        break;
    }
}

void SHC_CDECL choose_const_dominator(lreg *lr)
{
    bblock *dom;
#if SHC_VC6
    const_use *use;
    const_data *data;
    bblock *prev_blk;
#elif SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    bblock *prev_blk;
    const_use *use;
    const_use *first;
    const_data *data;
    const_use *next_use;
    bblock *cur;
#else
    const_use *next_use;
    const_use *use;
    const_use *first;
    const_data *data;
    // VC4.1 builds R01's and R03's originals only with cur declared: without
    // the name, 5 of the function's 263 bytes differ. R32's holds the use's
    // block in it: without that, 5 differ.
#if SHC_VC4 && (SHC_RELEASE == 5101 || SHC_RELEASE == 5103)
    bblock *cur;
#endif
    bblock *prev_blk;
#endif
    loop_rec *loop;
    node_list *stmt;

#if defined(SHC_SF3)
    if (shcmdl_const_entry()) {
        return;
    }
#endif
    data = lr->chain.data;
    // VC6 builds the originals of R04 and later only from these walks: from
    // the others, 220 of the function's 269 bytes differ. VC4.1 needs the
    // others: from these, the function has 273 bytes for 263.
#if SHC_VC6
    use = data->uses;
    while (use->next != 0 && use->block == use->next->block) {
        use = use->next;
    }
#else
    first = data->uses;
    use = first;
    next_use = first->next;
    if (next_use != 0) {
        while (use->next != 0 && use->block == use->next->block) {
            use = use->next;
        }
    }
#endif
    if (use->next == 0 && use->block->lptbl == 0) {
        data->dom_type = SELF_DOM;
        lr->chain.data->dom_block = lr->chain.data->uses->block;
        lr->chain.data->dom_node = lr->chain.data->uses->node;
        return;
    }
#if SHC_VC6
    dom = data->uses->block;
    use = data->uses->next;
    prev_blk = 0;
    for (; use != 0; use = use->next) {
#else
    dom = first->block;
    prev_blk = 0;
    for (use = next_use; use != 0; use = use->next) {
#endif
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
        cur = use->block;
        if (prev_blk != cur) {
            dom = find_common_dominator(dom, cur);
#else
        if (prev_blk != use->block) {
            dom = find_common_dominator(dom, use->block);
#endif
            if (dom == 0) {
                return;
            }
            prev_blk = use->block;
        }
    }
    if (dom == 0 || dom->number == 1) {
        return;
    }
    loop = dom->lptbl;
    if (loop != 0) {
        while (loop->fath != 0) {
            loop = loop->fath;
        }
        dom = loop->pre;
    }
    lr->chain.data->dom_type = EX_DOM;
    lr->chain.data->dom_block = dom;
    data = lr->chain.data;
    for (use = data->uses; use != 0; use = use->next) {
        if (use->block == dom) {
            break;
        }
    }
    if (use != 0) {
        data->dom_node = use->node;
        return;
    }
    if (dom->ilnode != 0) {
        stmt = dom->ilnode;
        while (stmt->next != 0) {
            stmt = stmt->next;
        }
        data->dom_node = stmt->node;
    } else {
        data->dom_node = 0;
    }
}

void SHC_CDECL mark_const_uses_on_paths(bblock *block, block_list *incoming,
                                        lreg *reg)
{
    const_use *use;
    bblock *pred;
    block_list *edge;

    if (block == reg->chain.data->dom_block || block->prelst == 0) {
        return;
    }
    for (use = reg->chain.data->uses; use != 0; use = use->next) {
        if (block == use->block) {
            use->flag |= USE_LIVE_AFTER;
        }
    }
    block->flag |= CONST_VISITED;
    pred = block->prelst->block;
    while (pred != reg->chain.data->dom_block) {
        if ((pred->flag & CONST_VISITED) != 0 || pred->prelst == 0) {
            for (edge = block->prelst->next; edge != 0; edge = edge->next) {
                if ((edge->block->flag & CONST_VISITED) == 0) {
                    mark_const_uses_on_paths(edge->block, edge, reg);
                }
            }
            break;
        }
        mark_const_uses_on_paths(pred, block->prelst, reg);
        if (pred->prelst == 0) {
            break;
        }
        pred = pred->prelst->block;
    }
    // Reaching the dominator leaves block's other predecessors to walk.
    // Stopping short of it, the walk goes on through the edges after
    // incoming.
    if (pred != reg->chain.data->dom_block) {
        for (edge = incoming->next; edge != 0; edge = edge->next) {
            if ((edge->block->flag & CONST_VISITED) == 0) {
                mark_const_uses_on_paths(edge->block, edge, reg);
            }
        }
    } else {
        for (edge = block->prelst->next; edge != 0; edge = edge->next) {
            if ((edge->block->flag & CONST_VISITED) == 0) {
                mark_const_uses_on_paths(edge->block, edge, reg);
            }
        }
    }
}

void SHC_CDECL extend_const_life_area_backward(bblock *block,
                                               block_list *incoming, lreg *reg)
{
    life_link *link;
    bblock *pred;
    block_list *edge;

    if (block == reg->chain.data->dom_block || block->prelst == 0) {
        return;
    }
    if ((block->flag & CONST_VISITED) == 0) {
        link = make_life_area_entry(block->startpp, block->endpp);
        link->next = reg->life;
        reg->life = link;
        block->flag |= CONST_VISITED;
    }
    pred = block->prelst->block;
    while (pred != reg->chain.data->dom_block) {
        if ((pred->flag & CONST_VISITED) != 0 || pred->prelst == 0) {
            for (edge = block->prelst->next; edge != 0; edge = edge->next) {
                if ((edge->block->flag & CONST_VISITED) == 0) {
                    extend_const_life_area_backward(edge->block, edge, reg);
                }
            }
            break;
        }
        extend_const_life_area_backward(pred, block->prelst, reg);
        if (pred->prelst == 0) {
            break;
        }
        pred = pred->prelst->block;
    }
    // Reaching the dominator leaves block's other predecessors to walk.
    // Stopping short of it, the walk goes on through the edges after
    // incoming.
    if (pred != reg->chain.data->dom_block) {
        for (edge = incoming->next; edge != 0; edge = edge->next) {
            if ((edge->block->flag & CONST_VISITED) == 0) {
                extend_const_life_area_backward(edge->block, edge, reg);
            }
        }
    } else {
        for (edge = block->prelst->next; edge != 0; edge = edge->next) {
            if ((edge->block->flag & CONST_VISITED) == 0) {
                extend_const_life_area_backward(edge->block, edge, reg);
            }
        }
    }
}

void SHC_CDECL add_block_to_life_area(bblock *block)
{
    unsigned int live_in[LIVE_USE_WORDS];
    life_link *link;
    il_node *node;
    short nleaf;
    block_list *succ;

    link = make_life_area_entry(block->startpp, block->endpp);
    block->flag |= WEB_VISITED;
    link->next = g_current_lreg->life;
    g_current_lreg->life = link;
    node = g_current_lreg->chain.web->node;
    if (node->op == IL_ID) {
        nleaf = node->nleaf;
    } else {
        nleaf = node->child->nleaf;
    }
    for (succ = block->suclst; succ != 0; succ = succ->next) {
        if ((succ->block->flag & WEB_MEMBER) == 0 &&
            (succ->block->flag & WEB_VISITED) == 0 &&
            g_leaf_table[nleaf].uses != 0 && succ->block->live_in != 0) {
            clear_bytes((char *)live_in, sizeof(live_in));
            bitset_and(live_in, g_leaf_table[nleaf].uses->words,
                       succ->block->live_in->words, LIVE_USE_WORDS);
            if (any_bit_set(live_in, LIVE_USE_WORDS) == 1) {
                add_block_to_life_area(succ->block);
            }
        }
    }
}

void SHC_CDECL coalesce_copy_webs(void)
{
    // VC4.1 gives the locals of R28, R01 and R03 the originals' registers
    // only in this order, and those of R10, R26 and R32 only in the other.
    // One byte differs either way. VC6 builds either.
#if SHC_VC4 && (SHC_RELEASE == 5028 || SHC_RELEASE >= 5101)
    lreg *owner;
    lreg *copy;
#else
    lreg *copy;
    lreg *owner;
#endif
    lreg *tail;
    dutbl *copy_def;
    dutbl *rhs_du;
    dutbl *source_def;
    il_node *lhs;
    il_node *rhs;
    int slot;

    for (copy = g_lreg_list; copy != 0; copy = copy->next) {
        if (copy->set != LREG_WEB) {
            continue;
        }
        copy_def = find_single_definition(copy->chain.web);
        if (copy_def == 0 || copy_def->node->op != IL_ASSIGN) {
            continue;
        }
        // A parameter passed on the stack cannot be the copy. One passed in
        // a register cannot be the source.
        lhs = copy_def->node->child;
        slot = parameter_register_index(lhs);
        if (TEST_ARG_BANK(lhs->type, slot >= g_float_arg_reg_limit,
                          slot >= SHCMDL_GPR_ARG_LIMIT) &&
            IS_PARAMETER(lhs)) {
            continue;
        }
        // In a = (b = value), the inner assignment supplies b's web.
        rhs = copy_def->node->child->next;
        if (rhs->op != IL_ID &&
            (rhs->op != IL_ASSIGN || rhs->child->op != IL_ID)) {
            continue;
        }
        if (rhs->cmnexp == 0 || rhs->cmnexp->duptr == 0 ||
            rhs->cmnexp->duptr->links == 0) {
            continue;
        }
        slot = parameter_register_index(rhs);
        if (TEST_ARG_BANK(rhs->type, slot < g_float_arg_reg_limit,
                          slot < SHCMDL_GPR_ARG_LIMIT) &&
            IS_PARAMETER(rhs)) {
            continue;
        }
        // The right operand is spelled from copy_def again, not read from
        // rhs. VC4.1 and VC6 then load it anew after the slot lookup, as the
        // originals do: from rhs VC4.1 has 775 bytes for R03's 792 and VC6
        // 720 for 728.
        rhs_du = copy_def->node->child->next->cmnexp->duptr;
        if (rhs_du->kind == DU_USE) {
            rhs_du = rhs_du->links->node->duptr;
        }
        source_def = find_single_definition(rhs_du->node->val3.reg->chain.web);
        if (source_def == 0 || source_def->node->op != IL_ASSIGN) {
            continue;
        }
        if (source_def->node->val3.reg->set != LREG_WEB) {
            continue;
        }
        if (definition_outside_life_areas(copy, source_def) == 0) {
            continue;
        }
        // bind points to the immediate source. A self-link marks a root.
        owner = source_def->node->val3.reg;
        copy->bind = owner;
        if (owner->bind == 0) {
            owner->bind = owner;
        }
        // A source's copies hang on its bakbind list, linked through their
        // own bakbind. Clearing copy->bakbind drops the copies of a web that
        // itself becomes a copy. They then miss the later life range tests
        // and the .reg symbols.
        copy->bakbind = 0;
        if (owner->bakbind == 0) {
            owner->bakbind = copy;
        } else {
            tail = owner->bakbind;
            while (tail->bakbind != 0) {
                tail = tail->bakbind;
            }
            tail->bakbind = copy;
        }
    }
    // Merging splices the chains and gives the root several definitions, so
    // it waits until every single-definition test is done.
    for (copy = g_lreg_list; copy != 0; copy = copy->next) {
        if (copy->set != LREG_WEB) {
            continue;
        }
        owner = copy->bind;
        if (owner == 0 || owner == copy) {
            continue;
        }
        while (owner->bind != owner) {
            owner = owner->bind;
        }
        merge_bound_lreg(owner, copy);
    }
}

int SHC_CDECL any_bit_set(const unsigned int *bits, int words)
{
    int nonempty = 0;

    while (words != 0) {
        nonempty |= (*bits != 0);
        bits++;
        words--;
    }
    return nonempty;
}

void SHC_CDECL compute_web_node_life_area(dutbl *du)
{
    // VC4.1 gives R10's and R28's locals the originals' registers only in the
    // first order. In the second, R10's function has 657 bytes for 654, and
    // 36 bytes of R28's differ. R28's original walks the head's links with a
    // local of its own: through du_link, 19 of its bytes differ. VC6 builds
    // either order.
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5028)
    int end_pp;
#if SHC_RELEASE != 5028
    const node_list *du_link;
#endif
    const block_list *successor;
    life_link *entry;
    int start_pp;
    il_node *reference;
    unsigned int blk_live_in[LIVE_USE_WORDS];
    int live_out;
    unsigned int live_through[LIVE_USE_WORDS];
    il_node *du_node;
#if SHC_RELEASE == 5028
    const node_list *du_link;
    const node_list *head_link;
#endif
    int leaf_no SHCMDL_NATIVE_INIT(0);
#else
    unsigned int blk_live_in[LIVE_USE_WORDS];
    unsigned int live_through[LIVE_USE_WORDS];
    int leaf_no SHCMDL_NATIVE_INIT(0);
    int live_out;
    int start_pp;
    int end_pp;
    il_node *reference;
    il_node *du_node;
    const node_list *du_link;
    const block_list *successor;
    life_link *entry;
#endif
#if !(SHC_VC4 && SHC_RELEASE == 5028)
#define head_link du_link
#endif

    live_out = 0;
    if (du->links == 0) {
        g_at_first_web_record = 0;
        du_node = du->node;
        start_pp = du_node->pp;
        while ((du_node->flag & IL_STATEMENT_ROOT) == 0) {
            du_node = du_node->parent;
        }
        end_pp = du_node->pp;
    } else if (du->kind == DU_DEFINITION) {
        // A definition starts at its node. It runs to the block's end if a
        // use it reaches lies in another block.
        g_at_first_web_record = 0;
        du_node = du->node;
        leaf_no = du_node->child->nleaf;
        start_pp = du->node->pp;
        for (du_link = du->links; du_link != 0; du_link = du_link->next) {
            if (du_link->node->duptr->block != du->block) {
                break;
            }
        }
        if (du_link != 0) {
            live_out = 1;
            end_pp = du->block->endpp;
        } else {
            // The occurrence after the DAG head is its newest, since
            // link_common_chain puts each new one there.
            if (du_node->cmnexp->refchn != 0) {
                end_pp = statement_pp(du_node->cmnexp->refchn);
            } else {
                end_pp = statement_pp(du_node->cmnexp);
            }
        }
    } else {
        leaf_no = du->node->nleaf;
        for (du_link = du->links; du_link != 0; du_link = du_link->next) {
            if (du_link->node->duptr->block != du->block) {
                break;
            }
        }
        // A use starts at its DAG head. A use first in its web starts at the
        // block's start instead, and so does one that a definition in another
        // block reaches.
        if (du_link == 0 && g_at_first_web_record != 1) {
            reference = du->node->cmnexp;
            start_pp = reference->pp;
            for (head_link = reference->duptr->links; head_link != 0;
                 head_link = head_link->next) {
                if (head_link->node->duptr->block != du->block) {
                    break;
                }
            }
            if (head_link != 0) {
                end_pp = du->block->endpp;
                live_out = 1;
            } else {
                if (reference->refchn != 0) {
                    end_pp = statement_pp(reference->refchn);
                } else {
                    end_pp = statement_pp(reference);
                }
            }
        } else {
            g_at_first_web_record = 0;
            start_pp = du->block->startpp;
            clear_bytes((char *)blk_live_in, sizeof(blk_live_in));
            bitset_and(blk_live_in, g_leaf_table[du->node->nleaf].uses->words,
                       du->block->live_in->words, LIVE_USE_WORDS);
            clear_bytes((char *)live_through, sizeof(live_through));
            if (du->block->live_out != 0) {
                bitset_and(live_through, blk_live_in,
                           du->block->live_out->words, LIVE_USE_WORDS);
                if (any_bit_set(live_through, LIVE_USE_WORDS) != 0) {
                    end_pp = du->block->endpp;
                    live_out = 1;
                } else {
                    du_node = du->node;
                    end_pp = statement_pp(du_node->refchn != 0 ? du_node->refchn
                                                               : du_node);
                }
            } else {
                du_node = du->node;
                // VC4.1 builds R03's original only with the newer occurrence
                // held in reference: without it, the function has 657 bytes,
                // not 654.
#if SHC_VC4 && SHC_RELEASE == 5103
                reference = du_node->refchn;
                end_pp = statement_pp(reference != 0 ? reference : du_node);
#else
                end_pp = statement_pp(du_node->refchn != 0 ? du_node->refchn
                                                           : du_node);
#endif
            }
        }
    }

    entry = make_life_area_entry(start_pp, end_pp);
    entry->next = g_current_lreg->life;
    g_current_lreg->life = entry;
    // The originals of R04 and later load live_out from its stack slot here.
    // VC6 does so only through this volatile read: without it the function
    // has 640 bytes for 655. VC4.1 needs the plain read: with this one, the
    // function has 662 bytes for 657.
#if SHC_VC6
    if (*(const volatile int *)&live_out == 1) {
#else
    if (live_out == 1) {
#endif
        // Unlike add_block_to_life_area, this loop does not test
        // WEB_VISITED. Two blocks of the web with one live successor each add
        // a range across it.
        for (successor = du->block->suclst; successor != 0;
             successor = successor->next) {
            if (successor->block->live_in != 0 &&
                g_leaf_table[leaf_no].uses != 0 &&
                (successor->block->flag & WEB_MEMBER) == 0) {
                clear_bytes((char *)blk_live_in, sizeof(blk_live_in));
                bitset_and(blk_live_in, successor->block->live_in->words,
                           g_leaf_table[leaf_no].uses->words, LIVE_USE_WORDS);
                if (any_bit_set(blk_live_in, LIVE_USE_WORDS) != 0) {
                    add_block_to_life_area(successor->block);
                }
            }
        }
    }
#undef head_link
}

void SHC_CDECL sort_life_areas(lreg *life_reg)
{
    life_link *left;
    life_link *right;
    life_link *before;
    life_link *original_first;
    life_link *before_group;
    int swapped;

    do {
        swapped = 0;
        before = 0;
        // VC6 builds the originals of R04 and later only from these
        // spellings: from the others the function has 208 bytes for 227.
        // VC4.1 needs the others: with these, one of its 206 bytes differs.
#if SHC_VC6
        left = life_reg->life;
        right = life_reg->life;
#else
        right = life_reg->life;
        left = life_reg->life;
#endif
        while (right != 0) {
            if (left->range->st > right->range->st) {
                swapped = 1;
                if (left == life_reg->life) {
                    life_reg->life = right;
                } else {
                    before->next = right;
                }
                left->next = right->next;
                right->next = left;
            }
            before = left;
            left = right;
            right = right->next;
        }
    } while (swapped == 1);

    // Each pass over a run of equal starts begins again at original_first,
    // even after a swap has moved it down. So the ends can stay unsorted:
    // ends 4, 3 and 2 become 3, 2 and 4.
    before_group = 0;
#if SHC_VC6
    left = life_reg->life;
    while (left != 0) {
        original_first = left;
        do {
            swapped = 0;
            left = original_first;
            right = original_first->next;
            if (right == 0) {
                continue;
            }
            before = before_group;
            while (right->range->st == original_first->range->st) {
#else
    original_first = life_reg->life;
    while (original_first != 0) {
        do {
            left = original_first;
            right = original_first->next;
            swapped = 0;
            if (right == 0) {
                break;
            }
            before = before_group;
            while (right != 0) {
                if (original_first->range->st != right->range->st) {
                    break;
                }
#endif
                if (left->range->en > right->range->en) {
                    swapped = 1;
                    if (left == life_reg->life) {
                        life_reg->life = right;
                    } else {
                        before->next = right;
                    }
                    left->next = right->next;
                    right->next = left;
                }
                before = left;
                left = right;
                right = right->next;
#if SHC_VC6
                if (right == 0) {
                    break;
                }
#endif
            }
        } while (swapped == 1);
        before_group = left;
#if SHC_VC6
        left = left->next;
#else
        original_first = left->next;
#endif
    }
}

void SHC_CDECL sort_and_merge_ranges(exp_range *head, int expression_numbers)
{
    int did_swap;
    int endpoint;
    exp_range *range;
    exp_range *next;

    do {
        did_swap = 0;
        range = head;
        while (range != 0) {
            if (range->st > range->en) {
                endpoint = range->st;
                range->st = range->en;
                range->en = endpoint;
            }
            // VC6 builds the originals of R04 and later only from these
            // spellings: from the others, 174 of the function's 216 bytes
            // differ. VC4.1 needs the others: with these, 6 of 220 differ.
            // next's ends may still be reversed, so its end is tested as well
            // as its start.
#if SHC_VC6
            if (range->next != 0 &&
                (range->st > range->next->st || range->st > range->next->en)) {
                endpoint = range->st;
                range->st = range->next->st;
#else
            next = range->next;
            if (next != 0 && (next->st < range->st || next->en < range->st)) {
                endpoint = range->st;
                range->st = next->st;
#endif
                range->next->st = endpoint;
                endpoint = range->en;
                range->en = range->next->en;
                range->next->en = endpoint;
                did_swap = 1;
            } else {
#if SHC_VC6
                range = range->next;
#else
                range = next;
#endif
            }
        }
    } while (did_swap != 0);

    next = head->next;
    if (head->st == 0 && expression_numbers == 1) {
        while (head->st == 0) {
            head->st = next->st;
            head->en = next->en;
            head->next = next->next;
            pool_free(next, sizeof(*next));
            next = head->next;
        }
    }
    while (next != 0) {
        if (head->en >= next->st ||
            (expression_numbers == 1 && head->en + 1 == next->st)) {
            if (head->en < next->en) {
                head->en = next->en;
            }
            head->next = next->next;
            pool_free(next, sizeof(*next));
        } else {
            head = head->next;
        }
        next = head->next;
    }
}
