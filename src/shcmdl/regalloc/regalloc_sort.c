// Sort the registers and the lists that rank them, number the expressions
// each register lives through, and give each block registers of its own.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"

// R10, and R01 and later, define this function here, and R26 to R32 after
// set_expression_life, as a do loop. From this copy alone VC4.1 has 3 of
// R26's 83 bytes wrong, and allocate_block_registers and
// sort_lregs_by_profit move.
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5101
void SHC_CDECL sort_block_statics_by_refcnt(bblock *block)
{
    node_list *cur;
    node_list *scan;
    node_list *prev;
    int swapped;

    for (;;) {
        // VC6 builds R04 and later only from the first order of these
        // statements, and VC4.1 R10, R01 and R03 only from the second. Nine
        // bytes differ either way.
#if SHC_VC6
        cur = block->statics;
        scan = block->statics;
        swapped = 0;
        prev = 0;
        while (scan != 0) {
            if (cur->node->refcnt < scan->node->refcnt) {
                swapped = 1;
                if (cur == block->statics) {
#else
        swapped = 0;
        prev = 0;
        scan = block->statics;
        cur = scan;
        while (scan != 0) {
            if (scan->node->refcnt > cur->node->refcnt) {
                swapped = 1;
                if (block->statics == cur) {
#endif
                    block->statics = scan;
                } else {
                    prev->next = scan;
                }
                cur->next = scan->next;
                scan->next = cur;
            }
            prev = cur;
            cur = scan;
            scan = scan->next;
        }
        if (swapped != 1) {
            break;
        }
    }
}
#endif

void SHC_CDECL remove_unused_parameter_assignments(void)
{
    node_list **stmt_link;
    node_list *stmt;
    node_list *next_stmt;
    il_node *nd;
    il_node **node_link;

    stmt_link = &g_f_chain->ilnode;
    if (*stmt_link == 0) {
        return;
    }
    node_link = &g_func_node->child->child;
    for (stmt = *stmt_link; stmt != 0; stmt = next_stmt) {
        next_stmt = stmt->next;
        nd = stmt->node;
        if ((nd->flag & IL_PARAM_SELF_ASSIGN) != 0 && nd->child->lreg == 0) {
            *stmt_link = next_stmt;
            pool_free(stmt, sizeof(*stmt));
            *node_link = nd->next;
            free_tree(nd->child);
            free_node(nd);
        } else {
            stmt_link = &stmt->next;
            node_link = &nd->next;
        }
    }
}

void SHC_CDECL sort_mem_freq_list(void)
{
    mem_freq *p;
    mem_freq *prev;
    mem_freq *cur;
    mem_freq *scan;
    int swapped;

    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        printf(TRACE_FREQSORT_START);
        for (p = g_mem_freq_list; p != 0; p = p->next) {
            printf(" %3d", p->frequency);
        }
        printf("\n");
    }
    do {
        // VC6 builds the originals of R04 and later only from the first order
        // of these statements: from the second, 9 of the function's 223 bytes
        // differ. VC4.1 needs the second:
        // from the first, 12 of 216 differ.
#if SHC_VC6
        cur = g_mem_freq_list;
        scan = g_mem_freq_list;
        swapped = 0;
        prev = 0;
#else
        swapped = 0;
        prev = 0;
        cur = g_mem_freq_list;
        scan = cur;
#endif
        while (scan != 0) {
            if (cur->frequency < scan->frequency) {
                swapped = 1;
                if (cur == g_mem_freq_list) {
                    g_mem_freq_list = scan;
                } else {
                    prev->next = scan;
                }
                cur->next = scan->next;
                scan->next = cur;
            }
            prev = cur;
            cur = scan;
            scan = scan->next;
        }
    } while (swapped == 1);
    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        printf(TRACE_FREQSORT_END);
        for (p = g_mem_freq_list; p != 0; p = p->next) {
            printf(" %3d", p->frequency);
        }
        printf("\n");
    }
}

void SHC_CDECL set_expression_life(void)
{
    int i;
    lreg *reg;
    exp_range *range;
    exp_range *next_range;
    exp_range *previous;
    exp_range *discard_head;
    life_link *link;
    bblock *block;
    node_list *stmt;
    il_node *expr;
    int point;
    unsigned short endpoint;

    discard_head = 0;
    for (i = 1; i <= SHCMDL_LREG_LIMIT; i++) {
        if (g_lreg_table[i] == 0) {
            break;
        }
        reg = g_lreg_table[i];
        // Each register arrives without exp_area. The native build skips
        // one that has it, and starts range at null where its compiler cannot
        // see that the first link sets it.
#if !defined(_MSC_VER)
        if (reg->exp_area != 0) {
            continue;
        }
        range = 0;
#endif
        if (reg->set == LREG_EXPRESSION &&
            reg->chain.data->contents == CONST_BLOCK_TEMP) {
            range = regalloc_alloc(sizeof(exp_range));
            reg->exp_area = range;
            stmt = reg->chain.data->uses->block->ilnode;
            range->st = stmt->node->expp;
            stmt = reg->chain.data->uses->block->ilnode;
            while (stmt->next != 0) {
                stmt = stmt->next;
            }
            range->en = stmt->node->expp;
        } else if (reg->set != LREG_INACTIVE && reg->life != 0 &&
                   reg->pregno != 0) {
            for (link = reg->life; link != 0; link = link->next) {
                if (reg->exp_area == 0) {
                    range = regalloc_alloc(sizeof(exp_range));
                    reg->exp_area = range;
                } else {
                    next_range = regalloc_alloc(sizeof(exp_range));
                    range->next = next_range;
                    range = next_range;
                }
                range->st = link->range->st;
                range->en = link->range->en;
            }
            sort_and_merge_ranges(reg->exp_area, 0);
            if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
                dump_lreg(-1, reg, TRACE_SETEXLIFE_1);
            }
            block = g_f_chain;
            previous = 0;
            for (range = reg->exp_area; range != 0; range = range->next) {
                point = range->st;
                for (endpoint = 0; endpoint < 2; endpoint++) {
                    while (block != 0) {
                        if (block->startpp <= point) {
                            if (block->endpp >= point) {
                                for (stmt = block->ilnode; stmt != 0;
                                     stmt = stmt->next) {
                                    if (stmt->node->pp >= point ||
                                        stmt->next == 0) {
                                        if (stmt->node->expp == 0 &&
                                            stmt->node->op != IL_NULL) {
                                            for (expr = stmt->node;
                                                 expr != 0 && expr->expp == 0;
                                                 expr = expr->parent) {
                                            }
                                            if (expr == 0) {
                                                expr = stmt->node;
                                            }
                                        } else {
                                            expr = stmt->node;
                                        }
                                        if (endpoint == 0) {
                                            range->st = expr->expp;
                                            point = range->en;
                                        } else {
                                            range->en = expr->expp;
                                        }
                                        break;
                                    }
                                }
                                if (block->ilnode == 0 && endpoint == 1) {
                                    if (previous != 0) {
                                        previous->next = range->next;
                                        pool_free(range, sizeof(*range));
                                        range = previous;
                                    } else {
                                        discard_head = range;
                                    }
                                }
                                break;
                            }
                            block = block->f_next;
                        } else {
                            block = block->b_next;
                        }
                    }
                }
                previous = range;
            }
            if (discard_head != 0) {
                reg->exp_area = discard_head->next;
                pool_free(discard_head, sizeof(*discard_head));
                discard_head = 0;
            }
            if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
                dump_lreg(-1, reg, TRACE_SETEXLIFE_2);
            }
            sort_and_merge_ranges(reg->exp_area, 1);
            if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
                dump_lreg(-1, reg, TRACE_SETEXLIFE_3);
            }
        }
    }
}

#if SHC_RELEASE >= 5026 && SHC_RELEASE <= 5032
void SHC_CDECL sort_block_statics_by_refcnt(bblock *block)
{
    node_list *cur;
    node_list *scan;
    node_list *prev;
    int swapped;

    do {
        swapped = 0;
        prev = 0;
        scan = block->statics;
        cur = scan;
        while (scan != 0) {
            if (scan->node->refcnt > cur->node->refcnt) {
                swapped = 1;
                if (block->statics == cur) {
                    block->statics = scan;
                } else {
                    prev->next = scan;
                }
                cur->next = scan->next;
                scan->next = cur;
            }
            prev = cur;
            cur = scan;
            scan = scan->next;
        }
    } while (swapped == 1);
}
#endif

void SHC_CDECL sort_lregs_by_profit(void)
{
    lreg *lr;
    int i;

    for (i = 1, lr = g_lreg_list; lr != 0; ++i, lr = lr->next) {
        g_lreg_table[i] = lr;
    }
    g_lreg_count = i - 1;
    sort_lregs(1, 2, g_lreg_count);
}

// VC4.1 builds R32's and R03's allocate_block_registers, and VC4.0 R01's,
// only with this test written three times. It folds them into one test either
// way. Written once, symx is sign-extended into ECX where the originals index
// g_symtab from EAX, and the function has 1564 bytes for 1563.
#if SHC_VC4 && SHC_RELEASE >= 5032
#define BLOCK_HAS_SYMBOL(id) ((id) >= 0 && (id) >= 0 && (id) >= 0)
#else
#define BLOCK_HAS_SYMBOL(id) ((id) >= 0)
#endif

void SHC_CDECL allocate_block_registers(void)
{
#if SHC_RELEASE >= 5031
    char leaf_type;
#endif
#if SHC_RELEASE >= 5032
    unsigned char register_pragmas;
    unsigned char noregalloc;
    bblock *blk;
    int pass;
    dutbl *du;
    node_list *cand_cell;
    int lregno;
    unsigned int used_mask;
    unsigned int reg_mask;
    int nleaf;
#if !SHC_VC6
    short has_call;
#endif
    il_node *assignment;
    il_node *leaf;
    int reg;
    char first_type;
    il_node *cmn;
    const_data *cd;
    const_use *cu;
    il_node *first_nd;
    il_node *ref;
    il_node *tmp_id;
    unsigned char type_hi;
    lreg *lr;
    il_node *wrap;
#else
    unsigned char register_pragmas;
    unsigned char noregalloc;
    bblock *blk;
    int pass;
    int reg;
    node_list *cand_cell;
    int lregno;
    unsigned int used_mask;
    unsigned int reg_mask;
#if SHC_RELEASE == 5028
    dutbl *du;
#endif
    int nleaf;
    short has_call;
    il_node *assignment;
    il_node *leaf;
#if SHC_RELEASE != 5028
    dutbl *du;
#endif
    lreg *lr;
    il_node *cmn;
    const_data *cd;
    const_use *cu;
    il_node *first_nd;
#if SHC_RELEASE == 5010
    il_node *ref;
#endif
    il_node *tmp_id;
    unsigned char type_hi;
    char first_type;
    il_node *wrap;
#if SHC_RELEASE != 5010
    il_node *ref;
#endif
#endif

    noregalloc =
        (unsigned char)(g_symtab[g_func_node->symx].attr & ATTR_NOREGALLOC);
    register_pragmas = (unsigned char)(g_symtab[g_func_node->symx].attr &
                                       ATTR_REGISTER_PRAGMAS);
    lregno = g_next_lregno;
    for (blk = g_f_chain; blk != 0; blk = blk->f_next) {
        sort_block_statics_by_refcnt(blk);
        // Pass 0 deals integer registers, and pass 1 floating ones where the
        // target has them.
        for (pass = 0; pass < 2; pass++) {
            if (pass == 1 && !SHCMDL_HAS_FLOAT_REGISTERS(g_cmn_info)) {
                break;
            }
            used_mask = (pass == 0) ? blk->usepreg : blk->usefreg;
            cand_cell = blk->statics;
            for (reg = 1;
                 reg <= ((pass == 0) ? g_int_reg_count : g_float_reg_count);
                 reg++) {
                // With #pragma regsave alone, only argument slots qualify.
                if (reg >= (pass == 0 ? SHCMDL_GPR_ARG_LIMIT
                                      : g_float_arg_reg_limit) &&
                    register_pragmas == ATTR_REGSAVE) {
                    break;
                }
                reg_mask = 1U << reg;
                if ((used_mask & reg_mask) != 0) {
                    continue;
                }
                // A block with a call skips the argument registers, and under
                // #pragma noregalloc gets none at all.
#if SHC_VC6
                if ((blk->flag & BB_HAS_REGALLOC_CALL) != 0 &&
                    (pass == 1 ? reg <= g_float_arg_regs
                               : reg <= SHCMDL_GPR_ARG_REGS)) {
                    continue;
                }
                if ((blk->flag & BB_HAS_REGALLOC_CALL) != 0 &&
                    (pass == 1 ? reg > g_float_arg_regs
                               : reg > SHCMDL_GPR_ARG_REGS) &&
#else
                has_call = (short)(blk->flag & BB_HAS_REGALLOC_CALL);
                if (has_call != 0 && (pass == 1 ? g_float_arg_regs >= reg
                                                : reg <= SHCMDL_GPR_ARG_REGS)) {
                    continue;
                }
                if (has_call != 0 &&
                    (pass == 1 ? g_float_arg_regs < reg
                               : reg > SHCMDL_GPR_ARG_REGS) &&
#endif
                    noregalloc != 0) {
                    break;
                }
                if (cand_cell == 0) {
                    break;
                }
                for (; cand_cell != 0; cand_cell = cand_cell->next) {
                    leaf = cand_cell->node;
                    lr = 0;
                    du = leaf->duptr;
                    if (du != 0 && du->links != 0) {
                        if (du->kind == DU_USE) {
                            lr = du->links->node->val3.reg;
                        } else {
                            lr = leaf->val3.reg;
                        }
                        if (lr->set == LREG_INACTIVE && lr->bind != 0 &&
                            lr->bind != lr) {
                            while (lr->bind != lr) {
                                lr = lr->bind;
                            }
                        }
                    }
                    if (leaf->op != IL_ID && leaf->op != IL_CONST) {
                        leaf = leaf->child;
                        if (leaf->op == IL_ASTER) {
                            leaf = leaf->child;
                        }
                    }
                    if (leaf->lreg != 0) {
                        if (lr == 0 || lr->set != LREG_WEB || lr->pregno >= 0) {
                            continue;
                        }
                    }
                    cmn = cand_cell->node->cmnexp;
                    // R32 first requires a double to start on an odd
                    // allocator slot, which maps to an even FR register.
#if SHC_RELEASE >= 5032
                    if (cmn == 0) {
                        continue;
                    }
                    // The originals of R04 and later read leaf->type here and
                    // again after the refcnt test. VC6 does so only through
                    // this volatile read and the load below: without them the
                    // function has 1552 bytes for 1584.
#if SHC_VC6
                    if (((((const volatile il_node *)leaf)->type &
                          TY_BASE_MASK) == TY_DOUBLE &&
                         reg % 2 == 0) ||
                        cmn->refcnt < MIN_BLOCK_REFCNT) {
#else
                    leaf_type = leaf->type;
                    if (((leaf_type & TY_BASE_MASK) == TY_DOUBLE &&
                         reg % 2 == 0) ||
                        cmn->refcnt < MIN_BLOCK_REFCNT) {
#endif
#else
                    if (cmn == 0 || cmn->refcnt < MIN_BLOCK_REFCNT) {
#endif
                        continue;
                    }
#if SHC_RELEASE >= 5031
#if SHC_RELEASE == 5031 || SHC_VC6
                    leaf_type = leaf->type;
#endif
#define BLOCK_LEAF_TYPE leaf_type
#else
#define BLOCK_LEAF_TYPE leaf->type
#endif
                    if (TY_IS_ARRAY(BLOCK_LEAF_TYPE) && cmn->op == IL_ASSIGN &&
                        cmn->child == leaf && cmn->refchn != 0 &&
                        cmn->refchn->lreg != 0) {
                        continue;
                    }
                    if (leaf->op == IL_ID &&
                        (BLOCK_LEAF_TYPE & TY_BASE_MASK) == TY_FUNCTION &&
                        leaf->symx >= 0 &&
                        g_symtab[leaf->symx].sclass != SYM_EXTERN) {
                        continue;
                    }
                    if (leaf->op == IL_ID && (g_leaf_table[leaf->nleaf].flag &
                                              LF_NO_BLOCK_REGISTER) != 0) {
                        continue;
                    }
                    if (leaf->op != IL_ID) {
                        continue;
                    }
#undef BLOCK_LEAF_TYPE
#if SHC_RELEASE >= 5031
                    if ((g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0) {
                        if (pass == 0 &&
                            (leaf_type & TY_KIND_MASK) != TY_INTEGER &&
                            (leaf_type & TY_BASE_MASK) != TY_POINTER) {
                            continue;
                        }
                        if ((leaf_type & TY_BASE_MASK) == TY_DOUBLE &&
                            g_cmn_info->cpu == SHCMDL_CPU_SH4 && pass == 1 &&
                            (used_mask & (1U << (reg + 1))) != 0) {
                            continue;
                        }
                        if (pass == 1) {
                            if ((leaf_type & TY_BASE_MASK) != TY_FLOAT &&
                                ((g_cmn_info->cpu == SHCMDL_CPU_SH2 &&
                                  (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) !=
                                      0) ||
                                 (g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
                                  (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) !=
                                      0))) {
                                continue;
                            }
#if SHC_VC6
                            if ((leaf_type & TY_KIND_MASK) != TY_FLOATING) {
                                if (g_cmn_info->cpu != SHCMDL_CPU_SH4) {
                                    goto check_references;
                                }
#else
                            if ((leaf_type & TY_KIND_MASK) != TY_FLOATING &&
                                g_cmn_info->cpu == SHCMDL_CPU_SH4) {
#endif
                                continue;
                            }
                        }
                    } else {
                        if ((leaf_type & TY_KIND_MASK) != TY_INTEGER &&
                            (leaf_type & TY_BASE_MASK) != TY_POINTER &&
                            (leaf_type & TY_BASE_MASK) != TY_FLOAT) {
                            continue;
                        }
                    }
#elif SHC_RELEASE == 5010
                    if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
                        if (pass == 0 &&
                            (leaf->type & TY_KIND_MASK) != TY_INTEGER &&
                            (leaf->type & TY_BASE_MASK) != TY_POINTER) {
                            continue;
                        }
                        if (pass == 1 &&
                            (leaf->type & TY_BASE_MASK) != TY_FLOAT) {
                            continue;
                        }
                    } else {
                        if ((leaf->type & TY_KIND_MASK) != TY_INTEGER &&
                            (leaf->type & TY_BASE_MASK) != TY_POINTER &&
                            (leaf->type & TY_BASE_MASK) != TY_FLOAT) {
                            continue;
                        }
                    }
#else
                    if (!((g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
                           g_cmn_info->fpu_flags == SHCMDL_FPU_SH3E) ||
                          g_cmn_info->cpu == SHCMDL_CPU_SH4)) {
                        if ((leaf->type & TY_KIND_MASK) != TY_INTEGER &&
                            (leaf->type & TY_BASE_MASK) != TY_POINTER &&
                            (leaf->type & TY_BASE_MASK) != TY_FLOAT) {
                            continue;
                        }
                    } else {
                        if (pass == 0 &&
                            (leaf->type & TY_KIND_MASK) != TY_INTEGER &&
                            (leaf->type & TY_BASE_MASK) != TY_POINTER) {
                            continue;
                        }
                        if ((leaf->type & TY_BASE_MASK) == TY_DOUBLE &&
                            g_cmn_info->cpu == SHCMDL_CPU_SH4 && pass == 1 &&
                            (used_mask & (1U << (reg + 1))) != 0) {
                            continue;
                        }
                        if (pass == 1) {
                            if ((leaf->type & TY_BASE_MASK) != TY_FLOAT &&
                                g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
                                g_cmn_info->fpu_flags == SHCMDL_FPU_SH3E) {
                                continue;
                            }
                            if ((leaf->type & TY_KIND_MASK) != TY_FLOATING &&
                                g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                                continue;
                            }
                        }
                    }
#endif
#if SHC_VC6
                check_references:
#endif
                    // The temporary is loaded at the first reference, so every
                    // reference must run whenever the block does.
                    for (ref = cmn->cmnexp; ref != 0; ref = ref->refchn) {
                        if (ref->op == IL_NULL ||
                            in_conditional_operator(ref) != 0) {
                            break;
                        }
                    }
                    if (ref != 0) {
                        continue;
                    }
                    cd = (const_data *)regalloc_alloc(sizeof(const_data));
                    cd->next = g_const_data_list;
                    g_const_data_list = cd;
                    cu = (const_use *)regalloc_alloc(sizeof(const_use));
                    cd->uses = cu;
                    cu->block = blk;
                    cd->uses->node = cand_cell->node;
                    lr = new_register_candidate(cd, LREG_EXPRESSION);
                    g_lreg_count++;
                    g_lreg_table[g_lreg_count] = lr;
                    first_nd = cand_cell->node;
                    if (first_nd->op != IL_ID && first_nd->op != IL_CONST) {
                        while (first_nd->refchn != 0) {
                            first_nd = first_nd->refchn;
                        }
                    }
                    lr->pregno = (short)reg;
                    lr->lregno = (short)lregno;
                    // R31 combines the bank and pass tests. Nesting them
                    // moves VC4's load of blk ahead of the branch.
#if SHC_RELEASE == 5031
                    if (SHCMDL_HAS_FLOAT_REGISTERS(g_cmn_info) && pass != 0) {
#else
                    if (SHCMDL_HAS_FLOAT_REGISTERS(g_cmn_info)) {
                        if (pass == 0) {
                            blk->usepreg |= reg_mask;
                        } else {
#endif
                            blk->usefreg |= reg_mask;
#if SHC_RELEASE >= 5026
                            if (g_cmn_info->cpu == SHCMDL_CPU_SH4 &&
                                (first_nd->type & TY_BASE_MASK) == TY_DOUBLE) {
                                // R26 through R31 leave reg + 1 out of
                                // used_mask, so the next candidate in this
                                // pass can take it.
#if SHC_VC6
                                blk->usefreg |= 1U << (reg + 1);
                                used_mask |= 1U << (reg + 1);
#elif SHC_RELEASE >= 5032
                                reg_mask = 1U << (reg + 1);
                                blk->usefreg |= reg_mask;
                                used_mask |= reg_mask;
#else
                                blk->usefreg |= 1U << (reg + 1);
#endif
                            }
#endif
#if SHC_RELEASE != 5031
                        }
#endif
                    } else {
                        blk->usepreg |= reg_mask;
                    }
                    if (first_nd->op == IL_CONST) {
                        lr->chain.data->contents = CONST_LITERAL;
                    } else {
                        lr->chain.data->contents = CONST_BLOCK_TEMP;
                    }
                    nleaf = new_temporary_leaf();
                    tmp_id = alloc_node();
                    assignment = alloc_node();
                    // Arrays and functions become pointers. Under
                    // TY_ALIGNED_KIND_MASK a function reads as TY_POINTER, so
                    // its test takes TY_BASE_MASK.
                    type_hi = (first_nd->type & TY_ALIGNED_KIND_MASK);
                    first_type = (char)first_nd->type;
                    assignment->type =
                        (type_hi == TY_ARRAY || type_hi == TY_ARRAY_ALIGN4 ||
                         (first_type & TY_BASE_MASK) == TY_FUNCTION)
                            ? TY_POINTER
#if SHC_VC6
                            : first_type;
#else
                            : first_nd->type;
#endif
                    assignment->op = IL_ASSIGN;
                    tmp_id->type = assignment->type;
                    tmp_id->nleaf = (short)nleaf;
                    tmp_id->symx = g_temp_symx;
                    tmp_id->op = IL_ID;
                    tmp_id->lreg = (short)lregno;
                    lr->priori = lregno;
                    insert_parent(first_nd, assignment);
                    insert_operands(assignment, tmp_id, 1);
                    if (first_nd->op == IL_CONST) {
                        assignment->type = TY_INT;
                        tmp_id->type = TY_INT;
                        wrap = alloc_node();
                        wrap->op = IL_CAST;
                        wrap->type = first_nd->type;
                        first_nd->type = TY_INT;
                        insert_parent(assignment, wrap);
                    }
                    if (first_nd->op == IL_ID &&
                        (first_nd->type & TY_BASE_MASK) == TY_FUNCTION &&
                        BLOCK_HAS_SYMBOL(first_nd->symx) &&
                        g_symtab[first_nd->symx].sclass == SYM_EXTERN &&
                        assignment->parent->op == IL_CALL) {
                        wrap = alloc_node();
                        wrap->type = first_nd->type;
                        wrap->op = IL_ASTER;
                        assignment->type = TY_POINTER;
                        tmp_id->type = TY_POINTER;
                        insert_parent(assignment, wrap);
                    }
                    for (ref = first_nd->cmnexp; ref != 0; ref = ref->refchn) {
                        if ((ref->op == IL_ID || ref->op == IL_CONST) &&
                            ref != first_nd) {
                            // Leave the destination of a write in place.
                            if (operand_index(ref) == 1 &&
                                (IS_ASSIGNMENT(ref->parent->op) ||
                                 IS_INC_DEC(ref->parent->op))) {
                                continue;
                            }
                            replace_with_register_temp(ref, nleaf, lr);
                        }
                    }
                    // R10 and R26 read cand_cell again here, after the
                    // calls above. VC4.1 does so only through this
                    // volatile read: without it R10's function has 1494 bytes
                    // for 1493 and R26's 1562 for 1571.
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5026)
                    lregno++;
                    (*(node_list *volatile *)&cand_cell)->node = assignment;
#else
                    cand_cell->node = assignment;
                    lregno++;
#endif
                    break;
                }
                if (cand_cell == 0) {
                    break;
                }
            }
        }
    }
}

#undef BLOCK_HAS_SYMBOL
