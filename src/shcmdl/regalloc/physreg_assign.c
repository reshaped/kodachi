// Add the memory registers and sort them, and settle which values can keep an
// argument register.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"
#if defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

void SHC_CDECL add_memory_lregs(int mem_id)
{
    int i;
    const_data *cd;
    lreg *lr;

    for (i = 0; i < MEMORY_BUCKETS; i++) {
        for (cd = g_mem_object_lists[i]; cd != 0; cd = cd->hash_next) {
            lr = new_register_candidate(cd, LREG_MEMORY);
            g_lreg_count++;
            g_lreg_table[g_lreg_count] = lr;
            lr->pregno = (short)mem_id;
            mem_id--;
        }
        g_mem_object_lists[i] = 0;
    }
}

int SHC_CDECL lreg_ref_in_statement(il_node *skip_node, int stmt_pp, lreg *lr)
{
    // VC4.1 gives R03's locals the original's registers only in the second
    // order, and the other releases' only in this one. 10 of the function's
    // 117 bytes differ either way. VC6 builds either.
#if SHC_VC4 && SHC_RELEASE < 5103
    il_node *nd;
    il_node *scan;
    const dutbl *du;
#else
    il_node *scan;
    il_node *nd;
    const dutbl *du;
#endif

    for (du = lr->chain.web; du != 0; du = du->next) {
        for (nd = du->node; nd != 0; nd = nd->refchn) {
            for (scan = nd->cmnexp; scan != 0; scan = scan->refchn) {
                if (scan != skip_node && statement_pp(scan) == stmt_pp) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

void SHC_CDECL sort_lregs_by_mreg(void)
{
    int i;
    // VC4.1 gives R28's i and j the original's registers only with two more
    // int locals declared between tmp and j. first and last hold the bounds
    // so that neither is unused. Without them 9 of the function's 303 bytes
    // differ.
#if SHC_VC4 && SHC_RELEASE == 5028
    lreg *tmp;
    int first;
    int last;
    int j;
#else
    int j;
    lreg *tmp;
#endif

    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        printf(TRACE_MREGSORT_START);
        for (i = 1; i <= g_lreg_count; i++) {
            if (g_lreg_table[i]->pregno < 0) {
                printf(" %3d", (int)g_lreg_table[i]->pregno);
            }
        }
        printf("\n");
    }
    while (g_mem_lreg_count != 0) {
        for (i = 1; i < g_lreg_count; i++) {
            if (g_lreg_table[i]->pregno < 0) {
#if SHC_VC4 && SHC_RELEASE == 5028
                first = i + 1;
                last = g_lreg_count;
                for (j = first; j <= last; j++) {
#else
                for (j = i + 1; j <= g_lreg_count; j++) {
#endif
                    if (g_lreg_table[j]->pregno < 0 &&
                        g_lreg_table[i]->pregno > g_lreg_table[j]->pregno) {
                        tmp = g_lreg_table[i];
                        g_lreg_table[i] = g_lreg_table[j];
                        g_lreg_table[j] = tmp;
                    }
                }
            }
        }
        g_mem_lreg_count--;
    }
    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        printf(TRACE_MREGSORT_END);
        for (i = 1; i <= g_lreg_count; i++) {
            if (g_lreg_table[i]->pregno < 0) {
                printf(" %3d", (int)g_lreg_table[i]->pregno);
            }
        }
        printf("\n");
    }
}

#define ARG_FITS(slot, floating)                                               \
    ((floating) ? ((slot) < g_float_arg_reg_limit)                             \
                : ((slot) < SHCMDL_GPR_ARG_LIMIT))

int SHC_CDECL lreg_conflicts_with_call(lreg *lr)
{
    lreg *web;
    node_cell *call;
    const life_link *interval;
    il_node *callee;
    // VC4.1, and VC4.0 for R28, give the originals' registers only in these
    // orders. Before R01 the function declares arg and ref here, and statement
    // after out_slot. VC4.0 builds R28's original only with in_slot before
    // statement. R01 and R03 declare statement here, and ref after out_slot.
    // Another order makes as many as 13 of the function's bytes differ. VC6
    // builds any.
#if SHC_VC4 && SHC_RELEASE < 5101
    il_node *arg;
    il_node *ref;
#else
    il_node *arg;
    int statement;
#endif
    const dutbl *du;
    int has_conflict;
    int found_in_call;
    int seen_call;
    int first_slot SHCMDL_NATIVE_INIT(0);
    int out_slot;
#if SHC_VC4 && SHC_RELEASE == 5028
    int in_slot;
    int statement;
#elif SHC_VC4 && SHC_RELEASE < 5101
    int statement;
    int in_slot;
#else
    il_node *ref;
    int in_slot;
#endif
#if defined(SHC_SF3)
    il_node *arg_node;
#endif

    // Each test sets has_conflict and the walk goes on, as in the originals.
    // A call rules lr out only after its last argument.
    seen_call = 0;
    has_conflict = 0;
    for (call = g_call_list; call != 0; call = call->next) {
        for (interval = lr->life; interval != 0; interval = interval->next) {
            if (call->node->pp >= interval->range->st &&
                call->node->pp <= interval->range->en) {
                callee = call->node->child;
                if (callee->op == IL_ID && callee->symx >= 0) {
                    if (is_mac_builtin_name(g_symtab[callee->symx].name) != 0 ||
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
                        is_vector_builtin_name(
                            g_symtab[call->node->child->symx].name) != 0 ||
#endif
                        strcmp(g_symtab[call->node->child->symx].name,
                               "_builtin_trapa") == 0) {
                        return 1;
                    }
                }
                found_in_call = 0;
#if defined(SHC_SF3)
                for (arg = call->node->child->next->child; arg->op != IL_E_ARG;
                     arg = arg_node->next) {
                    arg_node = arg;
                    arg = shcmdl_arg_as_variable(arg);
#else
                for (arg = call->node->child->next->child; arg->op != IL_E_ARG;
                     arg = arg->next) {
#define arg_node arg
#endif
                    // web equals lr here. The originals keep it apart: reading
                    // lr instead, VC4.1 has 930 bytes for R26's 938 and VC6
                    // 970 for 966.
                    if (arg->op == IL_ID && arg->cmnexp != 0 &&
                        arg->cmnexp->duptr != 0 &&
                        (web = arg->cmnexp->duptr->lreg) == lr) {
                        found_in_call = 1;
                        if (arg->symx > 0 &&
                            (g_symtab[arg->symx].sclass == SYM_PARAM ||
                             g_symtab[arg->symx].sclass == SYM_REG_PARAM)) {
                            out_slot = argument_register_index(arg_node);
                            in_slot = parameter_register_index(arg);
                            // VC4.1 builds R10's and R26's compare, and VC4.0
                            // R28's, only with in_slot first, and VC6 builds
                            // R04 and later only with out_slot first. One byte
                            // differs either way. R32, R01 and R03 build from
                            // either. Where the slots differ, out_slot and
                            // in_slot become flags: whether each slot is an
                            // argument register of its bank.
#if SHC_VC6
                            if (out_slot != in_slot) {
#else
                            if (in_slot != out_slot) {
#endif
#if SHC_RELEASE == 5010
                                if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
#else
                                if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                                    out_slot = ARG_FITS(
                                        out_slot, (arg->type & TY_KIND_MASK) ==
                                                      TY_FLOATING);
                                    in_slot = ARG_FITS(
                                        in_slot, (arg->type & TY_KIND_MASK) ==
                                                     TY_FLOATING);
                                } else if (SHCMDL_SINGLE_FLOAT_BANK(
                                               g_cmn_info)) {
#endif
                                    out_slot = ARG_FITS(
                                        out_slot,
                                        (arg->type & TY_BASE_MASK) == TY_FLOAT);
                                    in_slot = ARG_FITS(
                                        in_slot,
                                        (arg->type & TY_BASE_MASK) == TY_FLOAT);
                                    out_slot =
                                        (arg->type & TY_BASE_MASK) == TY_DOUBLE
                                            ? 0
                                            : out_slot;
                                    in_slot =
                                        (arg->type & TY_BASE_MASK) == TY_DOUBLE
                                            ? 0
                                            : in_slot;
                                } else {
                                    out_slot =
                                        SHCMDL_SOFT_FLOAT_GPR_ARG(arg->type)
                                            ? (out_slot < SHCMDL_GPR_ARG_LIMIT)
                                            : 0;
                                    in_slot =
                                        SHCMDL_SOFT_FLOAT_GPR_ARG(arg->type)
                                            ? (in_slot < SHCMDL_GPR_ARG_LIMIT)
                                            : 0;
                                }
                                if (out_slot || in_slot) {
                                    for (du = lr->chain.web; du != 0;
                                         du = du->all_next) {
                                        if (du->block->number == 1) {
                                            has_conflict = 1;
                                        }
                                    }
                                }
                            }
                            statement = statement_pp(arg);
                            for (ref = arg->cmnexp; ref != 0;
                                 ref = ref->refchn) {
                                if (ref != arg &&
                                    statement_pp(ref) == statement) {
                                    has_conflict = 1;
                                }
                            }
                        } else {
                            if (seen_call != 0) {
                                if (argument_register_index(arg_node) !=
                                    first_slot) {
                                    has_conflict = 1;
                                }
                            } else {
                                first_slot = argument_register_index(arg_node);
                            }
                        }
                        if ((arg->flag & IL_LAST_USE) == 0) {
                            has_conflict = 1;
                        }
                        if (web->set == LREG_WEB &&
                            lreg_ref_in_statement(arg, statement_pp(arg),
                                                  web) != 0) {
                            has_conflict = 1;
                        }
                    }
                }
#if !defined(SHC_SF3)
#undef arg_node
#endif
                if (has_conflict != 0 || found_in_call == 0) {
                    return 1;
                }
                seen_call = 1;
            }
        }
    }
    return 0;
}

#undef ARG_FITS

int SHC_CDECL parameter_register_index(il_node *node)
{
    short params[SHCMDL_PARAM_ORDER_SIZE];
    int func_symx;
    int position;
    char parameter_type;
    int slot;

#if SHC_RELEASE >= 5026
    if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
        return parameter_register_index_sh4(node);
    }
#endif
    func_symx = g_func_node->symx;
    position = g_symtab[func_symx].info->function.nparams - 1;
    order_params_stack_then_register(func_symx, params);
    slot = 0;
    for (; position >= 0; position--) {
        if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
            if ((node->type & TY_KIND_MASK) == TY_INTEGER ||
                (node->type & TY_BASE_MASK) == TY_POINTER) {
                if ((g_symtab[params[position]].type & TY_KIND_MASK) ==
                        TY_INTEGER ||
                    (g_symtab[params[position]].type & TY_BASE_MASK) ==
                        TY_POINTER) {
                    slot++;
                }
            } else if ((node->type & TY_BASE_MASK) == TY_FLOAT) {
                if ((g_symtab[params[position]].type & TY_KIND_MASK) ==
                        TY_FLOATING &&
                    (g_symtab[params[position]].type & TY_SIZE_MASK) ==
                        TY_SIZE_FLOAT) {
                    slot++;
                }
            } else {
                slot++;
            }
        } else {
            if (SHCMDL_SOFT_FLOAT_GPR_ARG(node->type)) {
                parameter_type = (char)g_symtab[params[position]].type;
                if ((parameter_type & TY_KIND_MASK) == TY_INTEGER ||
                    (parameter_type & TY_BASE_MASK) == TY_POINTER ||
                    ((parameter_type & TY_KIND_MASK) == TY_FLOATING &&
                     (parameter_type & TY_SIZE_MASK) == TY_SIZE_FLOAT)) {
                    slot++;
                }
            } else {
                slot++;
            }
        }
        if (node->symx == params[position]) {
            break;
        }
    }
    return slot;
}

#if SHC_RELEASE == 5010
#define IN_FPR_BANK(type) (((type) & TY_BASE_MASK) == TY_FLOAT)
#else
#define IN_FPR_BANK(type) (((type) & TY_KIND_MASK) == TY_FLOATING)
#endif

void SHC_CDECL resolve_argument_register_clashes(void)
{
    int i;
    lreg_cell *clash;
    lreg *other;
    int slot;
    il_node *other_node SHCMDL_NATIVE_INIT(0);
    il_node *current_node SHCMDL_NATIVE_INIT(0);
#if SHC_RELEASE >= 5026
    lreg *current;
#endif
    int in_register;

    for (i = 1; i <= SHCMDL_LREG_LIMIT; i++) {
        if (g_lreg_table[i] == 0) {
            break;
        }
        if (g_lreg_table[i]->pregno == 0) {
            continue;
        }
        for (clash = g_lreg_table[i]->clashed; clash != 0;
             clash = clash->next) {
            other = clash->lreg;
            if (other->set == LREG_WEB) {
                other_node = other->chain.web->node;
            } else if (other->set == LREG_EXPRESSION) {
                other_node = other->chain.data->uses->node;
            }
            if (other_node->op != IL_CONST && other_node->op != IL_ID) {
                other_node = other_node->child;
            }
            if (other_node->symx > 0 &&
                (g_symtab[other_node->symx].sclass == SYM_PARAM ||
                 g_symtab[other_node->symx].sclass == SYM_REG_PARAM)) {
                slot = parameter_register_index(other_node);
#if SHC_RELEASE == 5010
                if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
                    in_register =
                        ((other_node->type & TY_BASE_MASK) == TY_FLOAT)
                            ? (slot < g_float_arg_reg_limit)
                            : (slot < SHCMDL_GPR_ARG_LIMIT);
#else
                current_node = lreg_node(g_lreg_table[i]);
                if (current_node->op != IL_CONST && current_node->op != IL_ID) {
                    current_node = current_node->child;
                }
                if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                    if ((current_node->type & TY_KIND_MASK) == TY_FLOATING &&
                        (other_node->type & TY_KIND_MASK) == TY_INTEGER) {
                        continue;
                    }
                    if ((current_node->type & TY_KIND_MASK) == TY_INTEGER &&
                        (other_node->type & TY_KIND_MASK) == TY_FLOATING) {
                        continue;
                    }
                    in_register =
                        ((other_node->type & TY_KIND_MASK) == TY_FLOATING)
                            ? (slot < g_float_arg_reg_limit)
                            : (slot < SHCMDL_GPR_ARG_LIMIT);
                    if ((other_node->type & TY_KIND_MASK) != TY_FLOATING &&
                        (other_node->type & TY_KIND_MASK) != TY_INTEGER &&
                        (other_node->type & TY_BASE_MASK) != TY_POINTER) {
                        in_register = 0;
                    }
                } else if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
                    if ((current_node->type & TY_KIND_MASK) == TY_FLOATING &&
                        (other_node->type & TY_KIND_MASK) == TY_INTEGER) {
                        continue;
                    }
                    if ((current_node->type & TY_KIND_MASK) == TY_INTEGER &&
                        (other_node->type & TY_KIND_MASK) == TY_FLOATING) {
                        continue;
                    }
                    in_register =
                        ((other_node->type & TY_BASE_MASK) == TY_FLOAT)
                            ? (slot < g_float_arg_reg_limit)
                            : (slot < SHCMDL_GPR_ARG_LIMIT);
#endif
                    if ((other_node->type & TY_KIND_MASK) != TY_INTEGER &&
                        (other_node->type & TY_BASE_MASK) != TY_POINTER &&
                        (other_node->type & TY_BASE_MASK) != TY_FLOAT) {
                        in_register = 0;
                    }
                } else {
                    in_register = SHCMDL_SOFT_FLOAT_GPR_ARG(other_node->type)
                                      ? (slot < SHCMDL_GPR_ARG_LIMIT)
                                      : 0;
                }
                if (in_register && lreg_conflicts_with_call(clash->lreg) == 0) {
                    g_lreg_table[i]->pregno = 0;
                }
            } else {
#if SHC_RELEASE == 5010
                if (g_lreg_table[i]->pregno == other->pregno) {
                    if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
                        if (g_lreg_table[i]->set == LREG_WEB) {
                            current_node = g_lreg_table[i]->chain.web->node;
                        } else if (g_lreg_table[i]->set == LREG_EXPRESSION) {
                            current_node =
                                g_lreg_table[i]->chain.data->uses->node;
                        }
#else
                current = g_lreg_table[i];
                if (other->pregno == current->pregno) {
                    if (SHCMDL_HAS_FLOAT_REGISTERS(g_cmn_info)) {
                        if (current->set == LREG_WEB) {
                            current_node = current->chain.web->node;
                        } else if (current->set == LREG_EXPRESSION) {
                            current_node = current->chain.data->uses->node;
                        }
#endif
                        if ((other->set == LREG_WEB &&
                             IN_FPR_BANK(other->chain.web->node->type)) ||
                            (other->set == LREG_EXPRESSION &&
                             IN_FPR_BANK(
                                 other->chain.data->uses->node->type))) {
                            if (!IN_FPR_BANK(current_node->type)) {
                                continue;
                            }
                        } else {
                            if (IN_FPR_BANK(current_node->type)) {
                                continue;
                            }
                        }
                    }
                    other->pregno = 0;
#if SHC_RELEASE >= 5026
                } else if (g_cmn_info->cpu == SHCMDL_CPU_SH4 &&
                           other->pregno != 0) {
                    current_node = lreg_node(current);
                    if (current_node->op != IL_CONST &&
                        current_node->op != IL_ID) {
                        current_node = current_node->child;
                    }
                    if ((current_node->type & TY_BASE_MASK) == TY_DOUBLE &&
                        (other_node->type & TY_BASE_MASK) == TY_FLOAT &&
                        g_lreg_table[i]->pregno == clash->lreg->pregno - 1) {
                        clash->lreg->pregno = 0;
                    }
                    if ((current_node->type & TY_BASE_MASK) == TY_FLOAT &&
                        (other_node->type & TY_BASE_MASK) == TY_DOUBLE &&
                        g_lreg_table[i]->pregno == clash->lreg->pregno + 1) {
                        clash->lreg->pregno = 0;
                    }
#endif
                }
            }
        }
    }
}

#undef IN_FPR_BANK
