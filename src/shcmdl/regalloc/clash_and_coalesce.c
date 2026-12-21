// Build the clash lists and the profits, and merge each copy web into the
// web it copies.
#include "shcmdl_driver.h"

void SHC_CDECL sort_web_chain_by_pp(lreg *reg)
{
    dutbl *current;
    dutbl *next;
    dutbl *previous;
    dutbl *insert_after;
    short changed;
    short point;

    current = reg->chain.web;
    next = current->next;
    do {
        previous = 0;
        changed = 0;
        while (next != 0) {
            point = (short)current->node->pp;
            if (point > next->node->pp) {
                changed = 1;
                insert_after = next;
                // VC6 keeps the original's shape for this loop only as a do
                // loop with an explicit continue. From a while, the function
                // has 171 bytes for 166.
#if SHC_VC6
                do {
                    if (insert_after->next != 0 &&
                        point >= insert_after->next->node->pp) {
                        insert_after = insert_after->next;
                        continue;
                    }
                    break;
                } while (1);
#else
                while (insert_after->next != 0 &&
                       point >= insert_after->next->node->pp) {
                    insert_after = insert_after->next;
                }
#endif
                if (previous == 0) {
                    reg->chain.web = next;
                } else {
                    previous->next = next;
                }
                current->next = insert_after->next;
                insert_after->next = current;
                current = next;
            }
            previous = current;
            current = current->next;
            next = current->next;
        }
        current = reg->chain.web;
        next = current->next;
    } while (changed != 0);
}

void SHC_CDECL build_lreg_clash_lists(void)
{
    unsigned short start;
    const lifetbl *range;
    const lreg_cell *member;

    for (start = 1; start < g_next_pp; start++) {
        for (range = g_lifehash_buckets[start]; range != 0;
             range = range->next) {
            for (member = range->lregs; member != 0; member = member->next) {
                add_clashes_for_range(member, range);
            }
        }
    }
}

void SHC_CDECL add_clashes_for_range(const lreg_cell *first,
                                     const lifetbl *range)
{
    const lreg_cell *other;
    const lifetbl *overlap;
    unsigned short start;
    const bblock *block;

    for (other = first->next; other != 0; other = other->next) {
        add_lreg_clash(first, other);
    }
    for (overlap = range->next; overlap != 0; overlap = overlap->next) {
        for (other = overlap->lregs; other != 0; other = other->next) {
            add_lreg_clash(first, other);
        }
    }
    for (start = range->st + 1; start <= range->en; start++) {
        if (start == range->en && first->lreg->bind == 0) {
            block = g_f_chain;
            while (block->endpp < start) {
                block = block->f_next;
            }
            if (start != block->endpp) {
                break;
            }
        }
        for (overlap = g_lifehash_buckets[start]; overlap != 0;
             overlap = overlap->next) {
            for (other = overlap->lregs; other != 0; other = other->next) {
                add_lreg_clash(first, other);
            }
        }
    }
}

void SHC_CDECL add_lreg_clash(const lreg_cell *left, const lreg_cell *right)
{
    const lreg_cell *neighbor;
    lreg_cell *edge;

    if (left->lreg == right->lreg) {
        return;
    }
    for (neighbor = left->lreg->clashed; neighbor != 0;
         neighbor = neighbor->next) {
        if (neighbor->lreg == right->lreg) {
            return;
        }
    }
    edge = regalloc_alloc(sizeof *edge);
    edge->lreg = right->lreg;
    edge->next = left->lreg->clashed;
    left->lreg->clashed = edge;
    edge = regalloc_alloc(sizeof *edge);
    edge->lreg = left->lreg;
    edge->next = right->lreg->clashed;
    right->lreg->clashed = edge;
}

void SHC_CDECL compute_lreg_profits(void)
{
    lreg *reg;
    const lreg_cell *neighbor;
    int total;
    int degree;

    for (reg = g_lreg_list; reg != 0; reg = reg->next) {
        total = 0;
        degree = 0;
        for (neighbor = reg->clashed; neighbor != 0;
             neighbor = neighbor->next) {
            degree++;
            total += neighbor->lreg->priori;
        }
        if (degree != 0) {
            total /= degree;
        }
        reg->profit = reg->priori - total;
    }
}

int SHC_CDECL statement_pp(il_node *node)
{
    while ((node->flag & IL_STATEMENT_ROOT) == 0) {
        node = node->parent;
    }
    return node->pp;
}

void SHC_CDECL merge_bound_lreg(lreg *dst, lreg *src)
{
    // VC4.1 gives R26's locals the original's registers only in this order,
    // and R10's, R28's, R01's and R03's only in the other. The function has
    // 475 bytes for 472 either way. R32 and VC6 build either.
#if SHC_VC4 && SHC_RELEASE == 5026
    int has_root;
    life_link *life_tail;
    dutbl *web_tail;
    dutbl *previous_head;
    lreg_cell *prev_clash SHCMDL_NATIVE_INIT(0);
    lreg_cell *cell;
    lreg_cell *other_cell;
    lreg_cell *next_cell;
    lreg_cell *clash_it;
#else
    lreg_cell *cell;
    int has_root;
    life_link *life_tail;
    dutbl *web_tail;
    dutbl *previous_head;
    lreg_cell *prev_clash SHCMDL_NATIVE_INIT(0);
    lreg_cell *next_cell;
#if SHC_VC4 && SHC_RELEASE == 5028
    // VC4.1 gives R28's other_cell and clash_it the original's registers
    // only with 16 more names declared here. Without them 6 of the
    // function's 472 bytes differ.
    typedef int r28_merge_01, r28_merge_02, r28_merge_03, r28_merge_04,
        r28_merge_05, r28_merge_06, r28_merge_07, r28_merge_08, r28_merge_09,
        r28_merge_10, r28_merge_11, r28_merge_12, r28_merge_13, r28_merge_14,
        r28_merge_15, r28_merge_16;
#endif
    lreg_cell *other_cell;
    lreg_cell *clash_it;
#endif

    web_tail = src->chain.web;
    while (web_tail->next != 0) {
        web_tail = web_tail->next;
    }
    life_tail = src->life;
    while (life_tail->next != 0) {
        life_tail = life_tail->next;
    }

    // Free each cell of src's list whose lreg dst's list holds too. Freeing
    // the head leaves no previous cell to resume from,
    // so the walk restarts.
deduplicate_clashes:
    for (cell = src->clashed; cell != 0; cell = cell->next) {
        for (other_cell = dst->clashed; other_cell != 0;
             other_cell = other_cell->next) {
            if (cell->lreg == other_cell->lreg) {
                if (cell == src->clashed) {
                    src->clashed = cell->next;
                    pool_free(cell, sizeof(*cell));
                    goto deduplicate_clashes;
                }
                next_cell = cell->next;
                prev_clash->next = next_cell;
                other_cell = cell;
                cell = prev_clash;
                pool_free(other_cell, sizeof(*other_cell));
                break;
            }
        }
        prev_clash = cell;
    }
    cell = src->clashed;
    while (cell != 0 && cell->next != 0) {
        cell = cell->next;
    }

    // src's records now lead dst's record chain, and src->chain.web takes
    // the record that led that chain before. get_lreg_symx reads a web's
    // symbol at the head of its chain. At dst, it so reads the symbol of the
    // web merged last. At each merged web, it reads the symbol dst's chain
    // gave before that merge. Between them, the chains of dst and the webs
    // merged into it give each web's own symbol once.
    previous_head = dst->chain.web;
    web_tail->next = previous_head;
    dst->chain.web = src->chain.web;
    life_tail->next = dst->life;
    dst->life = src->life;
    src->chain.web = previous_head;
    if (cell != 0) {
        cell->next = dst->clashed;
        dst->clashed = src->clashed;
    }
    src->set = LREG_INACTIVE;
    src->clashed = 0;
    src->life = 0;
    dst->priori += src->priori - 2;

    // Free the cells of dst's list that name dst or src, now self-edges. A
    // cell past the head goes when it is tested as the next cell. Only the
    // head can so pass the second test,
    // which unlinks it from dst->clashed.
    cell = dst->clashed;
    while (cell != 0) {
        next_cell = cell->next;
        if (next_cell != 0 &&
            (next_cell->lreg == dst || next_cell->lreg == src)) {
            cell->next = next_cell->next;
            pool_free(next_cell, sizeof(*next_cell));
        } else if (cell->lreg == dst || cell->lreg == src) {
            other_cell = cell;
            cell = cell->next;
            dst->clashed = cell;
            pool_free(other_cell, sizeof(*other_cell));
        } else {
            cell = next_cell;
        }
    }

    // In each neighbor's list, point src's cells at dst, then free each cell
    // for dst after the first. A neighbor of both webs would otherwise list
    // dst twice.
    for (clash_it = dst->clashed; clash_it != 0; clash_it = clash_it->next) {
        for (other_cell = clash_it->lreg->clashed; other_cell != 0;
             other_cell = other_cell->next) {
            if (other_cell->lreg == src) {
                other_cell->lreg = dst;
            }
        }
        cell = clash_it->lreg->clashed;
        has_root = 0;
        while (cell != 0) {
            if (cell == clash_it->lreg->clashed && cell->lreg == dst) {
                has_root = 1;
            }
            next_cell = cell->next;
            if (next_cell != 0 && next_cell->lreg == dst) {
                if (has_root != 0) {
                    cell->next = next_cell->next;
                    pool_free(next_cell, sizeof(*next_cell));
                    continue;
                }
                has_root = 1;
            }
            cell = next_cell;
        }
    }
}

dutbl *SHC_CDECL find_single_definition(dutbl *chain)
{
    dutbl *definition SHCMDL_NATIVE_INIT(0);
    int definition_count = 0;

    while (chain != 0) {
        if (chain->kind == DU_DEFINITION) {
            definition = chain;
            definition_count++;
        }
        chain = chain->next;
    }
    if (definition_count == 1) {
        return definition;
    }
    return 0;
}

int SHC_CDECL definition_outside_life_areas(lreg *destination,
                                            dutbl *source_def)
{
    lreg *source;
    life_link *link;
    int outside;
#if SHC_VC6
    lreg *owner;
    dutbl *owner_def;
#endif

    source = source_def->node->val3.reg;
    // VC6 builds the originals of R04 and later only with source->bind and
    // its definition held in locals. From the expression, 5 of the function's
    // 126 bytes differ. VC4.1 and VC4.0 need the expression: with the locals,
    // as many as 5 of 133 differ.
#if SHC_VC6
    if (source != 0 && (owner = source->bind) != 0 && owner != source) {
        owner_def = find_single_definition(owner->chain.web);
        outside = definition_outside_life_areas(destination, owner_def);
#else
    if (source != 0 && source->bind != 0 && source != source->bind) {
        outside = definition_outside_life_areas(
            destination, find_single_definition(source->bind->chain.web));
#endif
        if (outside == 0) {
            return outside;
        }
    }
    if (destination->bakbind != 0) {
        outside =
            definition_outside_life_areas(destination->bakbind, source_def);
        if (outside == 0) {
            return outside;
        }
    }
    for (link = destination->life; link != 0; link = link->next) {
        if (source_def->node->pp >= link->range->st &&
            source_def->node->pp <= link->range->en) {
            return 0;
        }
    }
    return 1;
}
