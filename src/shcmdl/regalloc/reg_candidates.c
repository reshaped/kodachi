// Join the webs that two-operand arithmetic connects, and make register
// candidates of the constants and addresses each block uses.
#include "shcmdl_driver.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

// IL_ADD to IL_B_OR: the arithmetic, shift and bitwise operators.
#define IS_ARITHMETIC(op) (((op) & IL_GROUP_MASK) == (IL_ADD & IL_GROUP_MASK))
#define SKIP_CAST(node) ((node)->op == IL_CAST ? (node)->child : (node))

void SHC_CDECL join_related_webs(il_node *web_node)
{
    // VC4.1 gives R10's and R01's locals the originals' registers only in the
    // first order, R26's only in the second, and R03's only in the third. In
    // another order, as many as 44 of the function's 527 bytes differ. VC6
    // builds any.
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5101)
    il_node *lhs;
    dutbl *related;
    il_node *rhs, *cand_node, *binary, *web_ref;
    dutbl *tail, *web_du;
#elif SHC_VC4 && SHC_RELEASE == 5026
    dutbl *web_du, *tail, *related;
    il_node *web_ref, *binary, *cand_node, *rhs, *lhs;
#else
    dutbl *web_du, *tail;
    il_node *lhs, *web_ref, *binary, *cand_node, *rhs;
    dutbl *related;
#endif
    unsigned char op;

    tail = web_node->duptr;
    // The walk includes the records appended to the tail below.
    for (web_du = tail; web_du != 0; web_du = web_du->next) {
        for (web_ref = web_du->node; web_ref != 0; web_ref = web_ref->refchn) {
            op = web_ref->op;
            if (op == IL_ID) {
                if ((IS_ASSIGNMENT(web_ref->parent->op) ||
                     IS_INC_DEC(web_ref->parent->op)) &&
                    operand_index(web_ref) == 1 &&
                    (web_ref->parent->flag & IL_WEB_MARKED) == 0) {
                    mark_web_allocatable(web_ref->parent);
                    join_related_webs(web_ref->parent);
                    related = web_ref->parent->duptr;
                    goto append;
                }

                // A use of x joins the web that x = x op y or x = y op x
                // defines. One cast may wrap the use, and one the result.
                related = 0;
                binary = web_ref->parent;
                if (binary->op == IL_CAST) {
                    binary = binary->parent;
                }
                if (IS_ARITHMETIC(binary->op)) {
                    cand_node = binary->parent;
                    if (cand_node->op == IL_CAST) {
                        cand_node = cand_node->parent;
                    }
                    if (cand_node->op == IL_ASSIGN &&
                        cand_node->child->op == IL_ID &&
                        cand_node->child->nleaf == web_ref->nleaf &&
                        (cand_node->flag & IL_WEB_MARKED) == 0) {
                        mark_web_allocatable(cand_node);
                        join_related_webs(cand_node);
                        related = cand_node->duptr;
                    }
                }
                if (related == 0) {
                    continue;
                }
                goto append;
            }

            // Compound assignments, ++ and -- also read their target.
            if ((IS_ASSIGNMENT(op) && op != IL_ASSIGN) || IS_INC_DEC(op)) {
                if (web_ref->child->op == IL_ID &&
                    (web_ref->child->flag & IL_WEB_MARKED) == 0) {
                    mark_web_allocatable(web_ref->child->cmnexp);
                    join_related_webs(web_ref->child->cmnexp);
                    related = web_ref->child->cmnexp->duptr;
                    goto append;
                }
            }
            // No definition reaches lhs,
            // so its own record joins the chain.
            lhs = web_ref->child;
            if (lhs->lreg == LREG_NO_DEF) {
                related = lhs->duptr;
                goto append;
            }

            // For x = a op b, join the web of an unmarked x among a and b. Try
            // a first.
            related = 0;
            if (web_ref->op == IL_ASSIGN) {
                rhs = lhs->next;
                cand_node = SKIP_CAST(rhs);
                if (IS_ARITHMETIC(cand_node->op)) {
                    cand_node = SKIP_CAST(cand_node->child);
                    if (cand_node->op == IL_ID &&
                        cand_node->nleaf == lhs->nleaf &&
                        (cand_node->flag & IL_WEB_MARKED) == 0) {
                        mark_web_allocatable(cand_node->cmnexp);
                        join_related_webs(cand_node->cmnexp);
                        related = cand_node->cmnexp->duptr;
                    } else {
                        cand_node = SKIP_CAST(rhs)->child->next;
                        cand_node = SKIP_CAST(cand_node);
                        if (cand_node->op == IL_ID &&
                            cand_node->nleaf == lhs->nleaf &&
                            (cand_node->flag & IL_WEB_MARKED) == 0) {
                            mark_web_allocatable(cand_node->cmnexp);
                            join_related_webs(cand_node->cmnexp);
                            related = cand_node->cmnexp->duptr;
                        }
                    }
                }
            }
            if (related != 0) {
            append:
                while (tail->next != 0) {
                    tail = tail->next;
                }
                tail->next = related;
            }
        }
    }
}

void SHC_CDECL weigh_common_expression_candidates(void)
{
    // VC4.1 gives R10's locals the original's registers only in the first
    // order, R26's and R32's only in the second, and R03's only in the third.
    // In another order, as many as 55 of the function's bytes differ. VC6
    // builds any.
#if SHC_VC4 && SHC_RELEASE == 5010
    il_node *representative;
    lreg *candidate;
    il_node *ref;
    loop_rec *loop;
    int references;
    int weight;
    const_data *expression;
    const_use *use;
    int total_weight;
    int bucket;
    node_list *cell;
    bblock *block;
#elif SHC_VC4 && SHC_RELEASE < 5101
    il_node *representative;
    lreg *candidate;
    il_node *ref;
    loop_rec *loop;
    int references;
    int weight;
    int total_weight;
    const_use *use;
    const_data *expression;
    int bucket;
    bblock *block;
    node_list *cell;
#else
    const_use *use;
    lreg *candidate;
    il_node *ref;
    loop_rec *loop;
    int references;
    int weight;
    int total_weight;
    il_node *representative;
    const_data *expression;
    int bucket;
    bblock *block;
    node_list *cell;
#endif

    for (block = g_f_chain; block != 0; block = block->f_next) {
        for (cell = block->statics; cell != 0; cell = cell->next) {
            hash_common_expression_candidate(block, cell->node);
        }
    }
    for (bucket = 0; bucket < CMNEXP_BUCKETS; bucket++) {
        for (expression = g_cmnexp_hash[bucket]; expression != 0;
             expression = expression->hash_next) {
            total_weight = 0;
            for (use = expression->uses; use != 0; use = use->next) {
                loop = use->block->lptbl;
                if (loop != 0) {
                    weight = 2;
                    while (loop->fath != 0) {
                        weight++;
                        loop = loop->fath;
                    }
                    if (use->node->op == IL_CONST) {
                        weight++;
                    }
                    weight++;
                } else {
                    weight = count_enclosing_loops(use->node);
                    if (weight != 0) {
                        weight++;
                        if (use->node->op == IL_CONST) {
                            weight++;
                        }
                        weight++;
                    } else {
                        weight = 1;
                    }
                }
                ref = use->node;
                if (ref->cmnexp == 0) {
                    references = 1;
                } else {
                    // A literal needs no register as an immediate operand, a
                    // shift count or a bit field's new value. Those references
                    // do not count.
                    references = 0;
                    for (; ref != 0; ref = ref->refchn) {
                        if (ref->op == IL_CONST) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
                            if (shcmdl_argconst_fit(1, ref->parent,
                                                    operand_index(ref),
                                                    ref->val, use) != 0) {
                                continue;
                            }
#else
                            if (is_immediate_operand(ref->parent,
                                                     operand_index(ref),
                                                     ref->val) != 0) {
                                continue;
                            }
#endif
                            if (IS_SHIFT_COUNT(ref)) {
                                continue;
                            }
                        }
                        if (IS_BIT_FIELD_VALUE(ref)) {
                            continue;
                        }
                        references++;
                    }
                }
                total_weight += weight * references;
            }
            if (total_weight >= MIN_EXPRESSION_WEIGHT) {
                candidate = new_register_candidate(expression, LREG_EXPRESSION);
#if SHC_RELEASE >= 5026
                // An SH-4 double takes a register pair. Its priori is half the
                // weight that passed MIN_EXPRESSION_WEIGHT.
                if (g_cmn_info->cpu == SHCMDL_CPU_SH4 &&
                    (candidate->chain.data->uses->node->type & TY_BASE_MASK) ==
                        TY_DOUBLE) {
                    total_weight /= 2;
                }
#endif
                candidate->priori = total_weight;
                // hash_common_expression_candidate keeps only extern
                // functions, so this test never passes.
                representative = candidate->chain.data->uses->node;
                if ((representative->type & TY_BASE_MASK) == TY_FUNCTION &&
                    representative->symx != 0 &&
                    g_symtab[representative->symx].sclass == SYM_GLOBAL) {
                    candidate->priori = total_weight + 1;
                }
            }
        }
        g_cmnexp_hash[bucket] = 0;
    }
}

void SHC_CDECL collect_register_candidate(il_node *node)
{
    il_node *target;
#if SHC_VC4
    short symx;
#endif
    node_list *cell;

    target = node;
    if (node->cmnexp == 0 || node->cmnexp != node) {
        return;
    }
    if (IS_ASSIGNMENT(node->op) || IS_INC_DEC(node->op)) {
        target = node->child;
    }
    if (target->op == IL_ID) {
        if (target->symx > 0 && g_symtab[target->symx].reg_hint != -1) {
            return;
        }
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5103
        if (target->parent->parent->op == IL_CALL &&
            target->parent->parent->child->op == IL_ID &&
            strcmp(g_symtab[target->parent->parent->child->symx].name,
                   "_builtin_strcpy") == 0) {
            return;
        }
#endif
        if (TY_IS_ARRAY(target->type) && target->parent->op == IL_ASSIGN &&
            operand_index(target) == 2 && TY_IS_ARRAY(target->parent->type) &&
            target->symx >= 0 &&
            g_symtab[target->symx].sclass == SYM_BLOCK_STATIC) {
            return;
        }
        if (TY_IS_STRUCT(target->type) && target->parent->op == IL_ASSIGN &&
            operand_index(target) == 2 && TY_IS_STRUCT(target->parent->type) &&
            target->symx >= 0 &&
            g_symtab[target->symx].sclass == SYM_BLOCK_STATIC) {
            return;
        }
        // VC4.1 builds the originals of R26 to R01 only with target->symx
        // copied to symx here. From target, 10 of the function's bytes
        // differ. VC6 needs target: from the copy, the function has 885 bytes
        // for 861.
#if SHC_VC4
        if ((symx = target->symx) >= 0 && g_symtab[symx].sclass >= SYM_GLOBAL &&
            g_symtab[symx].sclass <= SYM_BLOCK_STATIC) {
#else
        if (target->symx >= 0 && g_symtab[target->symx].sclass >= SYM_GLOBAL &&
            g_symtab[target->symx].sclass <= SYM_BLOCK_STATIC) {
#endif
            if ((g_leaf_table[target->nleaf].flag & LF_EXPVOL) != 0) {
                return;
            }
#if SHC_RELEASE == 5010
            if ((target->type & TY_BASE_MASK) == TY_DOUBLE) {
#else
            if (g_cmn_info->cpu != SHCMDL_CPU_SH4 &&
                (target->type & TY_BASE_MASK) == TY_DOUBLE) {
#endif
                return;
            }
            // VC6 builds the originals of R04 and later only with the GBR
            // bits tested apart and a jump to the collection. From one test,
            // the function has 862 bytes for 861. VC4.1 needs one test:
            // apart, R32's and R01's have 767 bytes for 765.
#if SHC_VC6
            if (target->symx > 0) {
                if ((g_symtab[target->symx].attr & SYM_GBR_MASK) == 0) {
                    goto collect;
                }
                return;
            }
#else
            if (target->symx > 0 &&
                (g_symtab[target->symx].attr & SYM_GBR_MASK) != 0) {
                return;
            }
#endif
        } else {
            if ((target->type & TY_KIND_MASK) != TY_INTEGER &&
                (target->type & TY_BASE_MASK) != TY_POINTER &&
                (target->type & TY_BASE_MASK) != TY_FLOAT &&
#if SHC_RELEASE >= 5026
                !(g_cmn_info->cpu == SHCMDL_CPU_SH4 &&
                  (target->type & TY_BASE_MASK) == TY_DOUBLE) &&
#endif
                !TY_IS_STRUCT(target->type) &&
                (target->type & TY_BASE_MASK) != TY_FUNCTION &&
                !TY_IS_ARRAY(target->type)) {
                return;
            }
            if ((g_leaf_table[target->nleaf].flag &
                 (LF_CNDASS | LF_IMPVOL | LF_EXPVOL)) != 0) {
                return;
            }
        }
    } else if (target->op == IL_CONST) {
        if ((target->type & TY_KIND_MASK) != TY_INTEGER &&
            (target->type & TY_BASE_MASK) != TY_POINTER &&
#if SHC_RELEASE >= 5026
            !(g_cmn_info->cpu == SHCMDL_CPU_SH4 &&
              (target->type & TY_KIND_MASK) == TY_FLOATING) &&
#endif
#if SHC_RELEASE >= 5031
            !(g_cmn_info->cpu == SHCMDL_CPU_SH2 &&
              (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0 &&
              (target->type & TY_BASE_MASK) == TY_FLOAT) &&
            !(g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
              (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0 &&
#else
            !(SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info) &&
#endif
              (target->type & TY_BASE_MASK) == TY_FLOAT)) {
            return;
        }
        if ((target->flag & IL_STATEMENT_ROOT) != 0) {
            return;
        }
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (shcmdl_argconst_fit(4, target->parent, operand_index(target),
                                target->val, 0) != 0) {
            return;
        }
#else
        if (is_immediate_operand(target->parent, operand_index(target),
                                 target->val) != 0) {
            return;
        }
#endif
        if (target->parent->parent->op == IL_CALL &&
            target->parent->parent->child->op == IL_ID &&
            target->parent->parent->child->symx >= 0 &&
            is_builtin_name(
                g_symtab[target->parent->parent->child->symx].name) != 0) {
            return;
        }
        // The nearest array-typed IL_ADD above the constant decides. The
        // constant is refused if that sum's tree names a symbol under #pragma
        // gbr_base or gbr_base1.
        while ((target->flag & IL_STATEMENT_ROOT) == 0) {
            if (target->op == IL_ADD && TY_IS_ARRAY(target->type)) {
                if (subtree_has_gbr_symbol(target) != 0) {
                    return;
                }
                break;
            }
            target = target->parent;
        }
    } else {
        return;
    }

#if SHC_VC6
collect:
#endif
    cell = regalloc_alloc(sizeof(node_list));
    cell->node = node;
    cell->next = g_regalloc_block->statics;
    g_regalloc_block->statics = cell;
}

lreg *SHC_CDECL new_register_candidate(void *chain, int set)
{
    dutbl *du;

    if (g_candidate_list_tail == 0) {
        g_lreg_list = g_candidate_list_tail = regalloc_alloc(sizeof(lreg));
    } else {
        g_candidate_list_tail->next = regalloc_alloc(sizeof(lreg));
        g_candidate_list_tail = g_candidate_list_tail->next;
    }
    g_candidate_list_tail->set = (short)set;
    if (set == LREG_WEB) {
        g_candidate_list_tail->chain.web = chain;
        if (chain != 0) {
            du = chain;
            do {
                if (du->kind == DU_DEFINITION) {
                    du->node->val3.reg = g_candidate_list_tail;
                }
                du = du->next;
            } while (du != 0);
        }
    } else {
        g_candidate_list_tail->chain.data = chain;
    }
    return g_candidate_list_tail;
}

void SHC_CDECL hash_common_expression_candidate(bblock *blk, il_node *cand_expr)
{
    il_node *expr_target;
    int key;
#if SHC_RELEASE >= 5031
    // Only SH-4 doubles compare this word, but every new candidate copies it.
    // The originals leave it unset for an address key, and copy what the
    // stack held.
    int low_word SHCMDL_NATIVE_INIT(0);
#endif
    int kind;
    int hash_idx;
    const_data *cd;
    const_data *prev SHCMDL_NATIVE_INIT(0);
    const_use *expr_use;
    char prior_type;
    char expr_type;

#if defined(SHC_SF3)
    if (shcmdl_cast_address_leaf(cand_expr)) {
        return;
    }
#endif
    if (IS_ASSIGNMENT(cand_expr->op) || IS_INC_DEC(cand_expr->op)) {
        expr_target = cand_expr->child;
    } else {
        expr_target = cand_expr;
    }
    if (expr_target->op == IL_ID) {
        if (expr_target->symx < 0) {
            return;
        }
        if (expr_target->parent->op == IL_CALL &&
            is_builtin_name(g_symtab[expr_target->symx].name) != 0) {
            return;
        }
        if (expr_target->parent->op == IL_CALL &&
            (g_symtab[expr_target->symx].function_flags & SYM_INLINE_ASM) !=
                0) {
            return;
        }
        if (((expr_target->type & TY_BASE_MASK) == TY_FUNCTION &&
             g_symtab[expr_target->symx].sclass == SYM_EXTERN) ||
            TY_IS_ARRAY(expr_target->type) || TY_IS_STRUCT(expr_target->type)) {
            kind = CONST_AGGREGATE_OR_FUNCTION;
        } else {
            if ((expr_target->type & TY_BASE_MASK) == TY_FUNCTION) {
                return;
            }
            if (g_symtab[expr_target->symx].sclass < SYM_GLOBAL ||
                g_symtab[expr_target->symx].sclass > SYM_BLOCK_STATIC) {
                return;
            }
            kind = CONST_STATIC_ADDRESS;
        }
        key = expr_target->nleaf;
    } else {
        key = expr_target->val;
#if SHC_RELEASE >= 5031
        low_word = expr_target->val2;
#endif
        kind = CONST_LITERAL;
    }

    hash_idx = key & (CMNEXP_BUCKETS - 1);
    for (cd = g_cmnexp_hash[hash_idx]; cd != 0; cd = cd->hash_next) {
        prev = cd;
        if (cd->value == key && cd->contents == kind) {
            if (kind == CONST_LITERAL && SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
                expr_type = expr_target->type;
                if ((expr_type & TY_BASE_MASK) == TY_FLOAT) {
                    prior_type = cd->uses->node->type;
                    if ((prior_type & TY_KIND_MASK) == TY_INTEGER ||
                        (prior_type & TY_BASE_MASK) == TY_POINTER) {
                        continue;
                    }
                }
                if ((expr_type & TY_KIND_MASK) == TY_INTEGER ||
                    (expr_type & TY_BASE_MASK) == TY_POINTER) {
                    if ((cd->uses->node->type & TY_BASE_MASK) == TY_FLOAT) {
                        continue;
                    }
                }
            }
#if SHC_RELEASE >= 5026
            if (kind == CONST_LITERAL && g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                expr_type = expr_target->type;
                if ((expr_type & TY_KIND_MASK) == TY_FLOATING) {
                    prior_type = cd->uses->node->type;
                    if ((prior_type & TY_KIND_MASK) == TY_INTEGER ||
                        (prior_type & TY_BASE_MASK) == TY_POINTER) {
                        continue;
                    }
                }
                if ((expr_type & TY_KIND_MASK) == TY_INTEGER ||
                    (expr_type & TY_BASE_MASK) == TY_POINTER) {
                    if ((cd->uses->node->type & TY_KIND_MASK) == TY_FLOATING) {
                        continue;
                    }
                }
                // VC4.1 builds R32's to R03's originals only with the type
                // read again: without it, each has 776 bytes for 770.
                expr_type = expr_target->type;
                if ((expr_type & TY_BASE_MASK) == TY_FLOAT &&
                    (cd->uses->node->type & TY_BASE_MASK) == TY_DOUBLE) {
                    continue;
                }
                if ((expr_type & TY_BASE_MASK) == TY_DOUBLE &&
                    (cd->uses->node->type & TY_BASE_MASK) == TY_FLOAT) {
                    continue;
                }
            }
#endif
#if SHC_RELEASE >= 5031
            if (kind == CONST_LITERAL && g_cmn_info->cpu == SHCMDL_CPU_SH4 &&
                (expr_target->type & TY_BASE_MASK) == TY_DOUBLE &&
                cd->low_word != low_word) {
                continue;
            }
#endif
            expr_use = regalloc_alloc(sizeof(const_use));
            expr_use->block = blk;
            expr_use->node = cand_expr;
            expr_use->next = cd->uses;
            cd->uses = expr_use;
            break;
        }
    }
    if (cd == 0) {
        cd = regalloc_alloc(sizeof(const_data));
        cd->next = g_const_data_list;
        g_const_data_list = cd;
        if (g_cmnexp_hash[hash_idx] == 0) {
            g_cmnexp_hash[hash_idx] = cd;
        } else {
            prev->hash_next = cd;
        }
        expr_use = regalloc_alloc(sizeof(const_use));
        expr_use->block = blk;
        expr_use->node = cand_expr;
        cd->uses = expr_use;
        cd->value = key;
#if SHC_RELEASE >= 5031
        cd->low_word = low_word;
#endif
        cd->contents = (short)kind;
    }
}
