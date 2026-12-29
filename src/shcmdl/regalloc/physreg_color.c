// Color the floating registers, load the constants that got a register, and
// write each register's number into the tree.
#include "shcmdl_driver.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

int SHC_CDECL parameter_register_index_sh4(il_node *node)
{
    short params[SHCMDL_PARAM_ORDER_SIZE];
    int position;
    int slot;
    unsigned char used_mask;

    used_mask = 0;
    position = g_symtab[g_func_node->symx].info->function.nparams - 1;
    order_params_stack_then_register(g_func_node->symx, params);
    slot = 0;
    for (; position >= 0; position--) {
        if ((node->type & TY_KIND_MASK) == TY_INTEGER ||
            (node->type & TY_BASE_MASK) == TY_POINTER) {
            if ((g_symtab[params[position]].type & TY_KIND_MASK) ==
                    TY_INTEGER ||
                (g_symtab[params[position]].type & TY_BASE_MASK) ==
                    TY_POINTER) {
                slot++;
            }
        } else if ((node->type & TY_KIND_MASK) == TY_FLOATING) {
            if ((g_symtab[params[position]].type & TY_KIND_MASK) ==
                TY_FLOATING) {
                for (slot = 0; slot < SH4_FLOAT_ARG_SLOTS; slot++) {
                    if ((used_mask & (1 << slot)) == 0 &&
                        ((slot % 2) == 0 ||
                         !((g_symtab[params[position]].type & TY_KIND_MASK) ==
                               TY_FLOATING &&
                           (g_symtab[params[position]].type & TY_SIZE_MASK) ==
                               TY_SIZE_DOUBLE))) {
                        if ((g_symtab[params[position]].type & TY_KIND_MASK) ==
                                TY_FLOATING &&
                            (g_symtab[params[position]].type & TY_SIZE_MASK) ==
                                TY_SIZE_DOUBLE) {
                            used_mask |= (unsigned char)(1 << (slot + 1));
                        }
                        used_mask |= (unsigned char)(1 << slot);
                        break;
                    }
                }
                slot++;
            }
        } else {
            slot++;
        }
        if (node->symx == params[position]) {
            break;
        }
    }
    return slot;
}

int SHC_CDECL assign_float_registers(int mem_id, char noregalloc_bit,
                                     char register_pragma_bits)
{
    lreg *lr;
#if SHC_RELEASE >= 5031
    il_node *id;
#else
    int i;
#endif
    int slot;
    int spill;
    lreg_cell *clash;
#if SHC_RELEASE >= 5031
    int i;
#else
    il_node *id;
#endif
#if SHC_RELEASE >= 5026
    il_node *other_node;
#endif
    int incoming_slot;

    for (slot = 1; slot <= g_float_reg_count; slot++) {
        // Under #pragma regsave alone, values take only the argument slots.
        if (slot >= g_float_arg_reg_limit &&
            register_pragma_bits == ATTR_REGSAVE) {
            break;
        }
        for (i = 1; i <= g_lreg_count; i++) {
            lr = g_lreg_table[i];
            if (lr->set == LREG_INACTIVE) {
                continue;
            }
#if SHC_RELEASE >= 5026
            if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
#endif
                if (lr->set == LREG_WEB &&
                    (lr->chain.web->node->type & TY_BASE_MASK) != TY_FLOAT) {
                    continue;
                }
                if (lr->set == LREG_EXPRESSION &&
                    (lr->chain.data->contents != CONST_LITERAL ||
                     (lr->chain.data->uses->node->type & TY_BASE_MASK) !=
                         TY_FLOAT)) {
                    continue;
                }
#if SHC_RELEASE >= 5026
            }
            if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                if (lr->set == LREG_WEB &&
                    (lr->chain.web->node->type & TY_KIND_MASK) != TY_FLOATING) {
                    continue;
                }
                if (lr->set == LREG_EXPRESSION &&
                    (lr->chain.data->contents != CONST_LITERAL ||
                     (lr->chain.data->uses->node->type & TY_KIND_MASK) !=
                         TY_FLOATING)) {
                    continue;
                }
            }
            if ((slot % 2) == 0) {
                if (lr->set == LREG_WEB &&
                    (lr->chain.web->node->type & TY_BASE_MASK) == TY_DOUBLE) {
                    continue;
                }
                if (lr->set == LREG_EXPRESSION &&
                    lr->chain.data->contents == CONST_LITERAL &&
                    (lr->chain.data->uses->node->type & TY_BASE_MASK) ==
                        TY_DOUBLE) {
                    continue;
                }
            }
#endif
            if (lr->pregno != 0) {
                continue;
            }
            if (slot < g_float_arg_reg_limit) {
                if (lreg_conflicts_with_call(lr) != 0) {
                    continue;
                }
                if (g_lreg_table[i]->bind != 0) {
                    continue;
                }
            }
            // A parameter's web takes no argument slot past the one it arrives
            // in.
            if (slot < g_float_arg_reg_limit &&
                g_lreg_table[i]->set == LREG_WEB) {
                id = g_lreg_table[i]->chain.web->node;
                if (id->op != IL_ID) {
                    id = id->child;
                }
                if (id->symx > 0 &&
                    (g_symtab[id->symx].sclass == SYM_PARAM ||
                     g_symtab[id->symx].sclass == SYM_REG_PARAM)) {
                    if (parameter_register_index(id) < slot) {
                        continue;
                    }
                }
            }
            if (slot >= g_float_arg_reg_limit &&
                g_lreg_table[i]->priori < MIN_SAVED_FPR_PRIORITY) {
                continue;
            }
            // Under #pragma noregalloc no value that spans a call takes a slot
            // past the argument registers.
            if (slot >= g_float_arg_reg_limit && noregalloc_bit != 0 &&
                lreg_spans_call(g_lreg_table[i]) != 0) {
                continue;
            }
            for (clash = g_lreg_table[i]->clashed; clash != 0;
                 clash = clash->next) {
#if SHC_RELEASE >= 5026
                if (g_cmn_info->cpu != SHCMDL_CPU_SH4) {
#endif
                    if (clash->lreg->pregno == slot) {
                        if (clash->lreg->set == LREG_WEB &&
                            (clash->lreg->chain.web->node->type &
                             TY_BASE_MASK) == TY_FLOAT) {
                            break;
                        }
                        if (clash->lreg->set == LREG_EXPRESSION &&
                            clash->lreg->chain.data->contents ==
                                CONST_LITERAL &&
                            (clash->lreg->chain.data->uses->node->type &
                             TY_BASE_MASK) == TY_FLOAT) {
                            break;
                        }
                    }
#if SHC_RELEASE >= 5026
                } else {
                    if (clash->lreg->set == LREG_EXPRESSION &&
                        clash->lreg->chain.data->contents != CONST_LITERAL) {
                        continue;
                    }
                    other_node = lreg_node(clash->lreg);
                    if (clash->lreg->pregno == slot) {
                        if ((other_node->type & TY_KIND_MASK) == TY_FLOATING) {
                            break;
                        }
                    } else if (clash->lreg->pregno != 0) {
                        // A double's pregno names only the first slot of its
                        // pair, so the second is checked in both directions. A
                        // float in slot 4 overlaps a double in slot 3. A float
                        // in slot 2 does not overlap it.
                        id = lreg_node(g_lreg_table[i]);
                        if ((id->type & TY_BASE_MASK) == TY_FLOAT &&
                            (other_node->type & TY_BASE_MASK) == TY_DOUBLE &&
                            clash->lreg->pregno == slot - 1) {
                            break;
                        }
                        if ((id->type & TY_BASE_MASK) == TY_DOUBLE &&
                            (other_node->type & TY_BASE_MASK) == TY_FLOAT &&
                            clash->lreg->pregno == slot + 1) {
                            break;
                        }
                    }
                }
#endif
            }
            if (clash != 0) {
                continue;
            }
            if (slot < g_float_arg_reg_limit &&
                g_lreg_table[i]->set == LREG_WEB &&
                (g_lreg_table[i]->chain.web->node->flag &
                 IL_ARGUMENT_REGISTER) != 0) {
                continue;
            }
            if (g_lreg_table[i]->set == LREG_EXPRESSION &&
                (g_lreg_table[i]->chain.data->uses->node->flag &
                 IL_ARGUMENT_REGISTER) != 0) {
                continue;
            }
            g_lreg_table[i]->pregno = (short)slot;
        }
    }
    // Only webs spill. A parameter passed on the stack already has storage,
    // so an unassigned one keeps a pregno of 0.
    spill = mem_id;
    for (i = 1; i <= g_lreg_count; i++) {
        lr = g_lreg_table[i];
        if (lr->set == LREG_INACTIVE) {
            continue;
        }
#if SHC_RELEASE >= 5026
        if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
#endif
            if (lr->set == LREG_WEB &&
                (lr->chain.web->node->type & TY_BASE_MASK) != TY_FLOAT) {
                continue;
            }
            if (lr->set == LREG_EXPRESSION &&
                (lr->chain.data->contents != CONST_LITERAL ||
                 (lr->chain.data->uses->node->type & TY_BASE_MASK) !=
                     TY_FLOAT)) {
                continue;
            }
#if SHC_RELEASE >= 5026
        }
        if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
            if (lr->set == LREG_WEB &&
                (lr->chain.web->node->type & TY_KIND_MASK) != TY_FLOATING) {
                continue;
            }
            if (lr->set == LREG_EXPRESSION &&
                (lr->chain.data->contents != CONST_LITERAL ||
                 (lr->chain.data->uses->node->type & TY_KIND_MASK) !=
                     TY_FLOATING)) {
                continue;
            }
        }
#endif
        if (lr->pregno == 0 && lr->set == LREG_WEB) {
            id = lr->chain.web->node;
            if (id->op != IL_ID) {
                id = id->child;
            }
            if (id->symx < 0 || g_symtab[id->symx].sclass == SYM_AUTO ||
                g_symtab[id->symx].sclass == SYM_REGISTER) {
                lr->pregno = (short)spill;
                spill--;
            } else if (g_symtab[id->symx].sclass == SYM_PARAM ||
                       g_symtab[id->symx].sclass == SYM_REG_PARAM) {
                incoming_slot = parameter_register_index(id);
#if SHC_RELEASE == 5010
                if (incoming_slot < ((id->type & TY_BASE_MASK) == TY_FLOAT
                                         ? g_float_arg_reg_limit
                                         : SHCMDL_GPR_ARG_LIMIT)) {
#else
                if (incoming_slot < ((id->type & TY_KIND_MASK) == TY_FLOATING
                                         ? g_float_arg_reg_limit
                                         : SHCMDL_GPR_ARG_LIMIT)) {
#endif
                    g_lreg_table[i]->pregno = (short)spill;
                    spill--;
                }
            }
        }
    }
    return spill;
}

int SHC_CDECL lreg_spans_call(lreg *reg)
{
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE >= 5031)
    lifetbl *life;
#endif
    node_cell *call;
    il_node *callee;
    life_link *link;
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE >= 5031)
    il_node *call_node;
#endif

    for (call = g_call_list; call != 0; call = call->next) {
        for (link = reg->life; link != 0; link = link->next) {
            // VC4.1 builds the originals of R10 and of R32 to R03 only with
            // the range and the node in locals: from the plain test, 2 or
            // more of the function's 176 bytes differ.
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE >= 5031)
            life = link->range;
            call_node = call->node;
            if (life->st <= call_node->pp &&
                link->range->en >= call->node->pp) {
                callee = call->node->child;
#else
            if (call->node->pp >= link->range->st &&
                call->node->pp <= link->range->en) {
                callee = call->node->child;
#endif
                // The second op test repeats the first. VC4.1 reuses its one
                // load of the opcode as the originals do only with both:
                // without it the function has 175 bytes for 176. VC6 builds
                // from either. The originals of R10 and of R31 and later read
                // the callee's symx again through the call cell.
                if (callee->op != IL_ID ||
                    (callee->op == IL_ID && callee->symx >= 0 &&
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
                     is_vector_builtin_name(g_symtab[callee->symx].name) == 0 &&
                     is_mac_builtin_name(
                         g_symtab[call->node->child->symx].name) == 0)) {
#else
                     is_mac_builtin_name(g_symtab[callee->symx].name) == 0)) {
#endif
                    return 1;
                }
            }
        }
    }
    return 0;
}

void SHC_CDECL replace_with_register_temp(il_node *node, int nleaf, lreg *lr)
{
    il_node *new_nd;
    short orig_symx;
    // VC6 builds the originals of R04 and later only with the type held in
    // this local: from node->type, 246 of the function's 480 bytes differ.
    // VC4.1 needs node->type: from the local, the function has 514 bytes for
    // 512.
#if SHC_VC6
    unsigned char type;
#endif

    if (node->op != IL_ID && node->op != IL_CONST) {
        node = node->child;
    }
    if (node->op == IL_ASTER) {
        return;
    }
    if (g_regalloc_phase <= 2 && node->op == IL_ID && node->symx >= 0 &&
        g_symtab[node->symx].sclass >= SYM_GLOBAL &&
        g_symtab[node->symx].sclass <= SYM_BLOCK_STATIC &&
        lr->set == LREG_EXPRESSION &&
        lr->chain.data->contents == CONST_STATIC_ADDRESS) {
        new_nd = copy_tree(COPY_NODE, node);
        new_nd->op = IL_ASTER;
        new_nd->nleaf = 0;
        new_nd->symx = 0;
        if (TY_IS_STRUCT(node->type) || TY_IS_ARRAY(node->type)) {
            new_nd->val = g_symtab[node->symx].size;
        }
        insert_parent(node, new_nd);
        node->nleaf = (short)nleaf;
        node->symx = g_temp_symx;
        node->type = TY_POINTER;
        return;
    }
#if SHC_VC6
    type = node->type;
    if (TY_IS_ARRAY(type) &&
#else
    if (TY_IS_ARRAY(node->type) &&
#endif
        node->cmnexp == 0) {
        return;
    }
    node->op = IL_ID;
    node->nleaf = (short)nleaf;
    node->lreg = lr->lregno;
    orig_symx = node->symx;
    node->symx = g_temp_symx;
#if SHC_VC6
    if ((type & TY_BASE_MASK) == TY_FUNCTION && node->parent->op == IL_CALL) {
#else
    if ((node->type & TY_BASE_MASK) == TY_FUNCTION &&
        node->parent->op == IL_CALL) {
#endif
        new_nd = alloc_node();
        new_nd->op = IL_ASTER;
        new_nd->type = TY_FUNCTION;
        insert_parent(node, new_nd);
    }
    if (TY_IS_STRUCT(node->type)) {
        new_nd = alloc_node();
        new_nd->op = IL_ASTER;
        new_nd->type = node->type;
        new_nd->val = g_symtab[orig_symx].size;
        insert_parent(node, new_nd);
    }
    if (TY_IS_ARRAY(node->type) || (node->type & TY_BASE_MASK) == TY_FUNCTION ||
        TY_IS_STRUCT(node->type)) {
        node->type = TY_POINTER;
    }
#if SHC_RELEASE == 5010
    if (lr->set == LREG_EXPRESSION &&
        lr->chain.data->contents == CONST_LITERAL &&
        (node->type & TY_BASE_MASK) != TY_FLOAT) {
#else
    if (lr->set == LREG_EXPRESSION &&
        lr->chain.data->contents == CONST_LITERAL &&
        (node->type & TY_KIND_MASK) != TY_FLOATING) {
#endif
        new_nd = alloc_node();
        new_nd->op = IL_CAST;
        new_nd->type = node->type;
        node->type = TY_INT;
        insert_parent(node, new_nd);
    }
}

int SHC_CDECL count_matching_leaf_nodes(il_node *node, il_node *target)
{
    int count;
    il_node *child;

    count = 0;
    if (node->op == target->op && node->nleaf == target->nleaf &&
        node != target) {
        count = 1;
    }
    for (child = node->child; child != 0; child = child->next) {
        count += count_matching_leaf_nodes(child, target);
    }
    return count;
}

void SHC_CDECL materialize_constant_lreg(int lreg_idx, int lregno)
{
    // VC4.1 gives R32's locals the original's registers only in the first
    // of these orders, and the other releases' only in the second: 98 of the
    // function's bytes differ either way. It needs R10's and R32's next four
    // in the third order, and the others' in the fourth: 27 differ either
    // way. VC6 builds any.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    il_node *rhs_nd;
    short nleaf;
    il_node *lhs_id;
    lreg *lr;
#else
    lreg *lr;
    short nleaf;
    il_node *lhs_id;
    il_node *rhs_nd;
#endif
    il_node *asgn;
    il_node *src_nd;
    il_node *amp;
#if SHC_VC4 &&                                                                 \
    (SHC_RELEASE == 5010 || SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    node_list *nl;
    il_node *stmt_nd;
    int pos;
    il_node *comma;
#else
    int pos;
    il_node *stmt_nd;
    il_node *comma;
    node_list *nl;
#endif
    const_use *use;
    il_node *ref;

    lr = g_lreg_table[lreg_idx];
    nleaf = new_temporary_leaf();
    lhs_id = alloc_node();
    rhs_nd = alloc_node();
    lhs_id->op = IL_ID;
    lhs_id->type = TY_INT;
    lhs_id->nleaf = nleaf;
    lhs_id->symx = g_temp_symx;
    lhs_id->lreg = (short)lregno;
    if (lr->chain.data->contents == CONST_STATIC_ADDRESS ||
        lr->chain.data->contents == CONST_AGGREGATE_OR_FUNCTION) {
        rhs_nd->op = IL_ID;
        src_nd = lr->chain.data->uses->node;
        if (src_nd->op != IL_ID) {
            src_nd = src_nd->child;
        }
        rhs_nd->type = src_nd->type;
        rhs_nd->nleaf = src_nd->nleaf;
        rhs_nd->symx = src_nd->symx;
        asgn = make_node(IL_ASSIGN, TY_LONG, lhs_id, rhs_nd, 0);
        if (lr->chain.data->contents == CONST_STATIC_ADDRESS) {
            amp = alloc_node();
            amp->op = IL_AMPER;
            amp->type = TY_POINTER;
            insert_parent(rhs_nd, amp);
        }
        if (lr->chain.data->contents == CONST_AGGREGATE_OR_FUNCTION &&
            TY_IS_STRUCT(rhs_nd->type)) {
            amp = alloc_node();
            amp->op = IL_AMPER;
            amp->type = TY_POINTER;
            insert_parent(rhs_nd, amp);
        }
    } else {
        rhs_nd->op = IL_CONST;
        rhs_nd->type = TY_INT;
        rhs_nd->val = lr->chain.data->value;
        asgn = make_node(IL_ASSIGN, TY_INT, lhs_id, rhs_nd, 0);
        if ((lr->chain.data->uses->node->type & TY_BASE_MASK) == TY_FLOAT) {
            asgn->type = TY_FLOAT;
            rhs_nd->type = TY_FLOAT;
            lhs_id->type = TY_FLOAT;
        }
#if SHC_RELEASE >= 5026
        if ((lr->chain.data->uses->node->type & TY_BASE_MASK) == TY_DOUBLE) {
            asgn->type = TY_DOUBLE;
            rhs_nd->type = TY_DOUBLE;
            lhs_id->type = TY_DOUBLE;
#if SHC_RELEASE >= 5031
            rhs_nd->val2 = lr->chain.data->low_word;
#endif
        }
#endif
    }
    if (lr->chain.data->dom_type == NO_DOM) {
        nl = (node_list *)regalloc_alloc(sizeof(node_list));
        nl->node = asgn;
        nl->next = g_f_chain->ilnode;
        g_f_chain->ilnode = nl;
        if (nl->next != 0) {
            pos = operand_index(nl->next->node);
            insert_operands(nl->next->node->parent, asgn, pos);
        } else {
            insert_operands(g_func_node->child, asgn, 1);
        }
    } else if (lr->chain.data->dom_node != 0) {
        stmt_nd = lr->chain.data->dom_node;
        while ((stmt_nd->flag & IL_STATEMENT_ROOT) == 0) {
            stmt_nd = stmt_nd->parent;
        }
        for (nl = lr->chain.data->dom_block->ilnode; nl->node != stmt_nd;
             nl = nl->next) {
        }
        comma = copy_tree(COPY_NODE, stmt_nd);
        comma->op = IL_COMMA;
        if (is_not_control_condition(stmt_nd) == 0 && stmt_nd->op == IL_NULL) {
            stmt_nd->op = IL_NOT;
            stmt_nd->type = TY_INT;
            comma->type = TY_INT;
            amp = new_const_node(TY_INT, 0);
            insert_operands(stmt_nd, amp, 1);
        }
        insert_parent(stmt_nd, comma);
        insert_before(stmt_nd, asgn);
        nl->node = comma;
        comma->flag |= IL_STATEMENT_ROOT;
        stmt_nd->flag &= ~IL_STATEMENT_ROOT;
    } else if (lr->chain.data->dom_block->ilnode != 0) {
        nl = lr->chain.data->dom_block->ilnode;
        stmt_nd = nl->node;
        comma = copy_tree(COPY_NODE, stmt_nd);
        comma->op = IL_COMMA;
        insert_parent(stmt_nd, comma);
        insert_before(stmt_nd, asgn);
        nl->node = comma;
        comma->flag |= IL_STATEMENT_ROOT;
        stmt_nd->flag &= ~IL_STATEMENT_ROOT;
    } else {
        nl = (node_list *)regalloc_alloc(sizeof(node_list));
        nl->node = asgn;
        nl->next = lr->chain.data->dom_block->ilnode;
        lr->chain.data->dom_block->ilnode = nl;
        // dom_block had no statements, so nl->next is null here, and the first
        // arm never runs.
        if (nl->next != 0) {
            pos = operand_index(nl->next->node);
            insert_operands(nl->next->node->parent, asgn, pos);
        } else {
            // VC4.1 builds R28's original only with the successor block in a
            // local of its own: through the edge, 8 of the function's 1028
            // bytes differ.
#if !(SHC_VC4 && SHC_RELEASE == 5028)
            block_list *succ;
            loop_rec *lp;

            succ = lr->chain.data->dom_block->suclst;
            lp = succ->block->lptbl;
            if (lp == 0) {
                stmt_nd = succ->block->ilnode->node;
#else
            bblock *succ_b;
            loop_rec *lp;

            succ_b = lr->chain.data->dom_block->suclst->block;
            lp = succ_b->lptbl;
            if (lp == 0) {
                stmt_nd = succ_b->ilnode->node;
#endif
                while (stmt_nd->op != IL_FOR && stmt_nd->op != IL_WHILE &&
                       stmt_nd->op != IL_DO) {
                    stmt_nd = stmt_nd->parent;
                }
            } else {
                stmt_nd = lp->node;
            }
            if (stmt_nd->parent->op != IL_BLOCK) {
                wrap_in_block_pair(stmt_nd);
            }
            insert_before(stmt_nd, asgn);
        }
        asgn->flag |= IL_STATEMENT_ROOT;
    }
    for (use = lr->chain.data->uses; use != 0; use = use->next) {
        for (ref = use->node; ref != 0; ref = ref->refchn) {
            if (ref->op == IL_CONST) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
                if (shcmdl_argconst_fit(2, ref->parent, operand_index(ref),
                                        ref->val, use) != 0) {
                    continue;
                }
#else
                if (is_immediate_operand(ref->parent, operand_index(ref),
                                         ref->val) != 0) {
                    continue;
                }
#endif
                if (IS_SHIFT_COUNT(ref)) {
                    continue;
                }
                if (IS_BIT_FIELD_VALUE(ref)) {
                    continue;
                }
            }
            replace_with_register_temp(ref, nleaf, lr);
        }
    }
}

void SHC_CDECL write_lreg_numbers(void)
{
    int i;
    // VC4.1 gives R03's lr ECX only with one more name declared here:
    // without it 71 of the function's 851 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5103
    typedef int r03_lreg_cnt;
#endif
    dutbl *du;
    lreg *lr;
    // VC4.1 gives R01's and R03's locals the originals' registers only with
    // next_no declared here, and the earlier releases' only with it after
    // ref. 71 of the function's 851 bytes differ either way. VC6 builds
    // either.
#if !(SHC_VC4 && SHC_RELEASE < 5101)
    int next_no;
#endif
    const_use *use;
    il_node *ref;
#if SHC_VC4 && SHC_RELEASE < 5101
    int next_no;
#endif
    il_node *scan;
    int stmt_pp;

    next_no = 1;
    for (i = 1; i <= g_lreg_count; i++) {
        lr = g_lreg_table[i];
        if (lr->set == LREG_WEB) {
            if (lr->pregno == 0) {
                continue;
            }
            // An unbound web dies at an IL_LAST_USE occurrence, which takes
            // the number negated. Another reference to its value or web in the
            // statement keeps it live.
            for (du = lr->chain.web; du != 0; du = du->next) {
                for (ref = du->node; ref != 0; ref = ref->refchn) {
                    if (ref->op != IL_ID) {
                        ref->child->lreg = (short)next_no;
                    } else if ((ref->flag & IL_LAST_USE) != 0 &&
                               g_lreg_table[i]->bind == 0) {
                        ref->lreg = (short)(-next_no);
                        stmt_pp = statement_pp(ref);
                        for (scan = ref->cmnexp; scan != 0;
                             scan = scan->refchn) {
                            if (scan != ref && statement_pp(scan) == stmt_pp) {
                                ref->lreg = (short)next_no;
                                break;
                            }
                        }
                        if (scan == 0 &&
                            lreg_ref_in_statement(ref, stmt_pp,
                                                  g_lreg_table[i]) != 0) {
                            ref->lreg = (short)next_no;
                        }
                    } else {
                        ref->lreg = (short)next_no;
                    }
                }
            }
            if (g_lreg_table[i]->pregno > 0) {
                mark_block_register_use(g_lreg_table[i]);
            }
            g_lreg_table[i]->lregno = (short)next_no;
            next_no++;
        } else if (lr->set != LREG_INACTIVE && lr->pregno != 0) {
            lr->lregno = (short)next_no;
            if (g_lreg_table[i]->pregno > 0 &&
                g_lreg_table[i]->set == LREG_EXPRESSION) {
                materialize_constant_lreg(i, next_no);
            }
            for (use = g_lreg_table[i]->chain.data->uses; use != 0;
                 use = use->next) {
                for (ref = use->node; ref != 0; ref = ref->refchn) {
                    // A constant that stays in its instruction gets no number:
                    // an immediate operand, a shift count, or a value stored
                    // to a bit field.
                    if (ref->op == IL_CONST) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
                        if (shcmdl_argconst_fit(2, ref->parent,
                                                operand_index(ref), ref->val,
                                                use) != 0) {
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
                    if (g_lreg_table[i]->chain.data->contents ==
                            CONST_STATIC_ADDRESS &&
                        ref->op != IL_ID && ref->op != IL_CONST) {
                        if (ref->child->op == IL_ASTER) {
                            if (g_lreg_table[i]->set == LREG_EXPRESSION &&
                                g_lreg_table[i]->chain.data->dom_type !=
                                    NO_DOM) {
                                set_node_lreg_number(next_no, use, ref,
                                                     ref->child->child);
                            } else {
                                ref->child->child->lreg = (short)next_no;
                            }
                        } else {
                            if (g_lreg_table[i]->set == LREG_EXPRESSION &&
                                g_lreg_table[i]->chain.data->dom_type !=
                                    NO_DOM) {
                                set_node_lreg_number(next_no, use, ref,
                                                     ref->child);
                            } else {
                                ref->child->lreg = (short)next_no;
                            }
                        }
                    } else if (ref->op == IL_ID || ref->op == IL_CONST) {
                        // In the entry block, a parameter as operand 2 gets no
                        // number. If this is the value's only use, the
                        // parent's operand 2 shares the number and the
                        // register takes the parameter's incoming slot.
                        if (ref->symx > 0 &&
                            (g_symtab[ref->symx].sclass == SYM_PARAM ||
                             g_symtab[ref->symx].sclass == SYM_REG_PARAM) &&
                            use->block->number == 1) {
                            if (operand_index(ref) == 2) {
                                continue;
                            }
                            if (g_lreg_table[i]->chain.data->uses->next == 0
#if defined(SHC_SF3)
                                && !shcmdl_param_home()
#endif
                            ) {
                                ref->parent->child->next->lreg = (short)next_no;
                                g_lreg_table[i]->pregno =
                                    (short)parameter_register_index(ref);
                            }
                        }
                        if (g_lreg_table[i]->set == LREG_EXPRESSION &&
                            g_lreg_table[i]->chain.data->dom_type != NO_DOM) {
                            set_node_lreg_number(next_no, use, ref, ref);
                        } else {
                            ref->lreg = (short)next_no;
                        }
                    }
                }
            }
            if (g_lreg_table[i]->pregno > 0) {
                mark_block_register_use(g_lreg_table[i]);
            }
            next_no++;
        }
    }
    g_next_lregno = next_no;
}

#if SHC_RELEASE == 5010
#define USES_FLOAT_REGISTER(t) (((t) & TY_BASE_MASK) == TY_FLOAT)
#else
#define USES_FLOAT_REGISTER(t) (((t) & TY_KIND_MASK) == TY_FLOATING)
#endif

void SHC_CDECL mark_block_register_use(lreg *used_lr)
{
    // VC4.1 gives R10's locals the original's registers only with blk
    // declared last, and R26's and R28's only with it first. The function has
    // 352 bytes for R10's 342, or 426 for R26's 442. VC6 builds either.
#if !(SHC_VC4 && SHC_RELEASE == 5010)
    bblock *blk;
#endif
    life_link *link;
    unsigned char ty;
#if SHC_VC4 && SHC_RELEASE == 5010
    bblock *blk;
#endif

    sort_life_areas(used_lr);
    blk = g_f_chain;
    for (link = used_lr->life; link != 0; link = link->next) {
        while (link->range->st > blk->endpp) {
            blk = blk->f_next;
        }
        if (used_lr->set == LREG_EXPRESSION) {
            if (SHCMDL_HAS_FLOAT_REGISTERS(g_cmn_info)) {
                ty = used_lr->chain.data->uses->node->type;
                if (USES_FLOAT_REGISTER(ty) &&
                    used_lr->chain.data->contents == CONST_LITERAL) {
                    blk->usefreg |= (1U << used_lr->pregno);
#if SHC_RELEASE >= 5026
                    if ((used_lr->chain.data->uses->node->type &
                         TY_BASE_MASK) == TY_DOUBLE &&
                        g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                        blk->usefreg |= (2U << used_lr->pregno);
                    }
#endif
                } else if ((ty & TY_KIND_MASK) == TY_INTEGER ||
                           (ty & TY_BASE_MASK) == TY_POINTER ||
                           used_lr->chain.data->contents != CONST_LITERAL) {
                    blk->usepreg |= (1U << used_lr->pregno);
                }
            } else {
                if ((used_lr->chain.data->uses->node->type & TY_BASE_MASK) !=
                    TY_DOUBLE) {
                    blk->usepreg |= (1U << used_lr->pregno);
                }
            }
        } else {
            if (SHCMDL_HAS_FLOAT_REGISTERS(g_cmn_info)) {
                if (USES_FLOAT_REGISTER(used_lr->chain.web->node->type)) {
                    blk->usefreg |= (1U << used_lr->pregno);
#if SHC_RELEASE >= 5026
                    if ((used_lr->chain.web->node->type & TY_BASE_MASK) ==
                            TY_DOUBLE &&
                        g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                        blk->usefreg |= (2U << used_lr->pregno);
                    }
#endif
                } else if ((used_lr->chain.web->node->type & TY_KIND_MASK) ==
                               TY_INTEGER ||
                           (used_lr->chain.web->node->type & TY_BASE_MASK) ==
                               TY_POINTER) {
                    blk->usepreg |= (1U << used_lr->pregno);
                }
            } else {
                if ((used_lr->chain.web->node->type & TY_KIND_MASK) ==
                        TY_INTEGER ||
                    (used_lr->chain.web->node->type & TY_BASE_MASK) ==
                        TY_POINTER ||
                    (used_lr->chain.web->node->type & TY_BASE_MASK) ==
                        TY_FLOAT) {
                    blk->usepreg |= (1U << used_lr->pregno);
                }
            }
        }
    }
}

#undef USES_FLOAT_REGISTER

void SHC_CDECL collect_memory_frequencies(void)
{
    int i;
    int freq;

    g_mem_freq_list = 0;
    g_mem_lreg_count = 0;
    for (i = 1; i <= g_lreg_count; i++) {
        freq = 0;
        if (g_lreg_table[i]->pregno < 0) {
            g_mem_lreg_count++;
            freq = memory_lreg_frequency(g_lreg_table[i]);
        }
        if (freq > 0) {
            add_memory_frequency_record(g_lreg_table[i], freq);
        }
    }
}
