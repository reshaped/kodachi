// Number the program points, link each block's uses to its definitions, and
// collect the webs, the memory objects and the calls.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"

// The il_node.flag bit that marks an IL_FUNC whose body makes a call.
#define FUNC_HAS_CALL 0x0400
// True for an assignment, plain or compound, and for ++ and -- before or after
// their operand.
#define WRITES_FIRST_OPERAND(op) (IS_ASSIGNMENT(op) || IS_INC_DEC(op))

// True for the types that can make a web or a memory object: integers,
// pointers and floats, and from R26 a double on the SH-4.
#if SHC_RELEASE == 5010
#define REGISTER_TYPE(t)                                                       \
    (((t) & TY_KIND_MASK) == TY_INTEGER ||                                     \
     ((t) & TY_BASE_MASK) == TY_POINTER || ((t) & TY_BASE_MASK) == TY_FLOAT)
#else
#define REGISTER_TYPE(t)                                                       \
    (((t) & TY_KIND_MASK) == TY_INTEGER ||                                     \
     ((t) & TY_BASE_MASK) == TY_POINTER ||                                     \
     (g_cmn_info->cpu == SHCMDL_CPU_SH4 &&                                     \
      ((t) & TY_BASE_MASK) == TY_DOUBLE) ||                                    \
     ((t) & TY_BASE_MASK) == TY_FLOAT)
#endif

void SHC_CDECL scan_tree_for_regalloc(bblock *blk, il_node *node,
                                      int follow_next)
{
    unsigned int live_uses[LIVE_USE_WORDS];
    il_node *ref;

    while (node != 0) {
        scan_tree_for_regalloc(blk, node->child, 1);
        node->pp = (unsigned short)g_next_pp;
        g_next_pp++;
        // An IL_ID whose leaf is conditionally assigned, volatile or
        // address-taken makes no web, and neither does a volatile temporary.
        // Each goes to record_register_variable_use instead.
        if (node->op == IL_ID &&
            ((g_leaf_table[node->nleaf].flag &
              (LF_CNDASS | LF_IMPVOL | LF_EXPVOL)) != 0 ||
             (node->symx < 0 && (node->type & TY_VOLATILE) != 0))) {
            record_register_variable_use(node, blk);
        } else {
            // Each call but one to a builtin joins g_call_list. So does a call
            // to a MAC builtin, _builtin_strcmp, _builtin_trapa_svc or
            // _builtin_trapa, and in R10 and from R31 to a vector builtin.
            if (node->op == IL_CALL) {
                g_func_node->flag |= FUNC_HAS_CALL;
                if (node->child->op != IL_ID || node->child->symx < 0 ||
                    !is_builtin_name(g_symtab[node->child->symx].name) ||
                    is_mac_builtin_name(g_symtab[node->child->symx].name) ||
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
                    is_vector_builtin_name(g_symtab[node->child->symx].name) ||
#endif
                    strcmp(g_symtab[node->child->symx].name,
                           "_builtin_strcmp") == 0 ||
                    strcmp(g_symtab[node->child->symx].name,
                           "_builtin_trapa_svc") == 0 ||
                    strcmp(g_symtab[node->child->symx].name,
                           "_builtin_trapa") == 0) {
                    blk->flag |= BB_HAS_REGALLOC_CALL;
                    if (g_call_list == 0) {
                        g_call_list_tail = g_call_list =
                            regalloc_alloc(sizeof(node_cell));
                    } else {
                        g_call_list_tail->next =
                            regalloc_alloc(sizeof(node_cell));
                        g_call_list_tail = g_call_list_tail->next;
                    }
                    g_call_list_tail->node = node;
                }
            }
            // A use marked IL_LAST_LOCAL_USE gains IL_LAST_USE when no use of
            // its leaf is live out of the block.
            if ((node->flag & IL_LAST_LOCAL_USE) != 0 &&
                (node->flag & IL_LAST_USE) == 0) {
                if (g_leaf_table[node->nleaf].uses != 0 &&
                    g_regalloc_block->live_out != 0) {
                    clear_bytes((char *)live_uses, sizeof(live_uses));
                    bitset_and(live_uses, g_leaf_table[node->nleaf].uses->words,
                               g_regalloc_block->live_out->words,
                               LIVE_USE_WORDS);
                    if (!any_bit_set(live_uses, LIVE_USE_WORDS)) {
                        node->flag |= IL_LAST_USE;
                    }
                } else {
                    node->flag |= IL_LAST_USE;
                }
            }
            // A web that mark_web_allocatable refuses stays unmarked, so each
            // later use of it asks again. A record without links is a use no
            // definition reaches, or a definition no use reads.
            if (node->duptr != 0) {
                if (node->duptr->kind == DU_USE &&
                    (node->flag & IL_WEB_MARKED) == 0) {
                    if (mark_web_allocatable(node)) {
                        if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
                            dump_web_chain(node->duptr, TRACE_MKWEB_AFTER_WEB);
                        }
                        join_related_webs(node);
                        new_register_candidate(node->duptr, LREG_WEB);
                    }
                } else if ((node->flag & IL_WEB_MARKED) == 0 &&
                           node->duptr->links == 0) {
                    if (node->op == IL_ID && REGISTER_TYPE(node->type)) {
                        if (node->symx < 0 ||
                            g_symtab[node->symx].sclass == SYM_AUTO ||
                            g_symtab[node->symx].sclass == SYM_REGISTER) {
                            if ((g_leaf_table[node->nleaf].flag & LF_NODEF) ==
                                0) {
                                if (node->symx < 0) {
#if SHC_RELEASE >= 5101
                                    // A temporary that no definition
                                    // reaches ends the program. From R01, an
                                    // aggregate's temporary becomes the
                                    // constant 0 instead. From R03, one that
                                    // an assignment or update writes goes on
                                    // as a variable does. With message_all 1,
                                    // it then reads g_symtab at its negative
                                    // symx.
                                    short aggregate_temp =
                                        node->flag2 & IL_AGGREGATE_TEMP;
                                    if (aggregate_temp != 0) {
#if SHC_RELEASE >= 5103
                                        if (!(WRITES_FIRST_OPERAND(
                                                  node->parent->op) &&
                                              operand_index(node) == 1)) {
#endif
                                            for (ref = node; ref != 0;
                                                 ref = ref->refchn) {
                                                ref->op = IL_CONST;
                                                ref->symx = 0;
                                                ref->val = 0;
                                                ref->nleaf = 0;
                                                ref->duptr = 0;
                                                ref->flag &=
                                                    ~(IL_LAST_LOCAL_USE |
                                                      IL_LAST_USE);
                                            }
                                            goto collect;
#if SHC_RELEASE >= 5103
                                        }
#endif
                                    } else
#endif
                                    {
                                        fatal_error(SHCMDL_MSG_UNDEFINED_TEMP);
                                    }
                                }
                                if ((signed char)g_cmn_info->message_all == 1 &&
                                    g_symtab[node->symx].name != 0) {
                                    report_message(SHCMDL_MSG_UNINITIALIZED,
                                                   node,
                                                   g_symtab[node->symx].name);
                                }
                                g_leaf_table[node->nleaf].flag |= LF_NODEF;
                            }
                            for (ref = node; ref != 0; ref = ref->refchn) {
                                ref->lreg = LREG_NO_DEF;
                            }
                        }
                    } else {
                        record_register_variable_use(
                            node->op == IL_ID ? node : node->child, blk);
                    }
                }
            }
#if SHC_RELEASE >= 5101
        collect:
#endif
            collect_register_candidate(node);
        }
        if (SHCMDL_HAS_FLOAT_REGISTERS(g_cmn_info) &&
            (node->type & TY_BASE_MASK) == TY_FLOAT &&
            (node->fr0set & FR0_FACTOR) == 0) {
            mark_fr0_fmac_uses(node);
        }
        if (!follow_next) {
            break;
        }
        node = node->next;
    }
}

int SHC_CDECL is_builtin_name(char *name)
{
    int i;

    for (i = 0; g_builtin_names[i] != 0; i++) {
        if (strcmp(g_builtin_names[i], name) == 0) {
            return 1;
        }
    }
    return 0;
}

int SHC_CDECL mark_web_allocatable(il_node *node)
{
    il_node *id;
    il_node *ref;
    // VC4.1 gives R10's locals the original's registers only in this order,
    // and the other releases' only in the other. 12 bytes differ either way.
    // VC6 builds either.
#if SHC_VC4 && SHC_RELEASE == 5010
    dutbl *tail;
    node_list *link;
#else
    node_list *link;
    dutbl *tail;
#endif

    id = (node->duptr->kind == DU_DEFINITION) ? node->child : node;
    if ((g_leaf_table[id->nleaf].flag & (LF_CNDASS | LF_IMPVOL | LF_EXPVOL)) !=
        0) {
        return 0;
    }
    if (!REGISTER_TYPE(id->type)) {
        return 0;
    }
    node->flag |= IL_WEB_MARKED;
    for (ref = node->refchn; ref != 0; ref = ref->refchn) {
        ref->flag |= IL_WEB_MARKED;
    }
    tail = node->duptr;
    for (link = tail->links; link != 0; link = link->next) {
        if ((link->node->flag & IL_WEB_MARKED) == 0) {
            link->node->flag |= IL_WEB_MARKED;
            tail->next = link->node->duptr;
            mark_web_allocatable(link->node);
            while (tail->next != 0) {
                tail = tail->next;
            }
        }
    }
    return 1;
}

int SHC_CDECL subtree_has_gbr_symbol(il_node *node)
{
    il_node *child;

    for (child = node->child; child != 0; child = child->next) {
        if (subtree_has_gbr_symbol(child)) {
            return 1;
        }
    }
    if (node->op == IL_ID && node->symx > 0 &&
        (g_symtab[node->symx].attr & SYM_GBR_MASK) != 0) {
        return 1;
    }
    return 0;
}

int SHC_CDECL count_enclosing_loops(il_node *node)
{
    int count;
    il_node *parent;

    count = 0;
    for (parent = node->parent; parent->op != IL_FUNC;
         parent = parent->parent) {
        if (parent->op == IL_FOR || parent->op == IL_WHILE ||
            parent->op == IL_DO) {
            count++;
        }
    }
    return count;
}

void *SHC_CDECL regalloc_alloc(int size)
{
    void *ptr;

    ptr = pool_alloc(size);
    if (ptr == 0) {
        abort_function_optimization();
    }
    return ptr;
}

void SHC_CDECL link_def_use_webs(void)
{
    bblock *blk;
    node_list *stmt;

    for (blk = g_f_chain; blk != 0; blk = blk->f_next) {
        for (stmt = blk->ilnode; stmt != 0; stmt = stmt->next) {
            link_def_use_webs_in_tree(stmt->node);
        }
    }
}

void SHC_CDECL link_def_use_webs_in_tree(il_node *node)
{
    il_node *child;
    node_list *link;

    for (child = node->child; child != 0; child = child->next) {
        link_def_use_webs_in_tree(child);
    }
    if (node->op == IL_ID && !TY_IS_ARRAY(node->type)) {
        if (node->cmnexp != node && node->duptr != 0) {
            switch (node->cmnexp->op) {
            case IL_PRI:
            case IL_PRD:
            case IL_POI:
            case IL_POD:
            case IL_A_ADD:
            case IL_A_SUB:
            case IL_A_MUL:
            case IL_A_DIV:
            case IL_A_MOD:
            case IL_A_SL:
            case IL_A_SR:
            case IL_A_AND:
            case IL_A_XOR:
            case IL_A_OR:
            case IL_ASSIGN:
                while (node->refchn != 0) {
                    node = node->refchn;
                }
                link = regalloc_alloc(sizeof(node_list));
                link->next = node->duptr->links;
                node->duptr->links = link;
                node->duptr->links->node = node->cmnexp;
                node->duptr->kind = DU_USE;
                link = regalloc_alloc(sizeof(node_list));
                link->next = node->cmnexp->duptr->links;
                node->cmnexp->duptr->links = link;
                node->cmnexp->duptr->links->node = node;
                node->cmnexp->duptr->kind = DU_DEFINITION;
                break;
            default:
                break;
            }
        }
    } else if (WRITES_FIRST_OPERAND(node->op)) {
        if (node->duptr != 0) {
            node->duptr->kind = DU_DEFINITION;
        }
    }
}

void SHC_CDECL number_expps(il_node *node)
{
    il_node *child;
    int skip;

    for (child = node->child; child != 0; child = child->next) {
        if (child->op >= IL_CAST) {
            skip = 0;
            switch (child->op) {
            case IL_NULL:
                switch (node->op) {
                case IL_FOR:
                    if (operand_index(child) != 2) {
                        skip = 1;
                    }
                    break;
                case IL_RETURN:
                    skip = 1;
                    break;
                }
                break;
            }
            if (skip == 0) {
                child->expp = (unsigned short)g_next_expp;
                g_next_expp++;
            }
        } else {
            number_expps(child);
        }
    }
}

void SHC_CDECL prepare_register_allocation(void)
{
    bblock *blk;
    node_list *stmt;

    g_next_pp = 1;
    for (blk = g_f_chain; blk != 0; blk = blk->f_next) {
        g_regalloc_block = blk;
        stmt = blk->ilnode;
        if (stmt == 0) {
            blk->startpp = (unsigned short)g_next_pp;
            blk->endpp = (unsigned short)g_next_pp;
            g_next_pp++;
        } else {
            blk->startpp = (unsigned short)g_next_pp;
            for (; stmt != 0; stmt = stmt->next) {
                stmt->node->flag |= IL_STATEMENT_ROOT;
                scan_tree_for_regalloc(blk, stmt->node, 0);
            }
            blk->endpp = (unsigned short)(g_next_pp - 1);
        }
    }
}

void SHC_CDECL record_register_variable_use(il_node *node, bblock *blk)
{
    unsigned char type;
    int slot;
    int in_register;
    int bucket;
    const_data *object;
    const_data *tail SHCMDL_NATIVE_INIT(0);
    const_use *use;

    slot = parameter_register_index(node);
    type = node->type;
    // From R31 the originals test the SH-2 before the SH-3, the reverse of
    // SHCMDL_SINGLE_FLOAT_BANK's order.
#if SHC_RELEASE >= 5031
    if ((type & TY_BASE_MASK) != TY_DOUBLE &&
        ((g_cmn_info->cpu == SHCMDL_CPU_SH2 &&
          (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0) ||
         (g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
          (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0))) {
#else
    if ((type & TY_BASE_MASK) != TY_DOUBLE &&
        SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
#endif
        if ((type & TY_BASE_MASK) == TY_FLOAT) {
            in_register = slot < g_float_arg_reg_limit;
        } else {
            in_register = slot < SHCMDL_GPR_ARG_LIMIT;
        }
#if SHC_RELEASE >= 5026
    } else if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
        if ((type & TY_KIND_MASK) == TY_FLOATING) {
            in_register = slot < g_float_arg_reg_limit;
        } else {
            in_register = slot < SHCMDL_GPR_ARG_LIMIT;
        }
#endif
    } else if ((type & TY_KIND_MASK) == TY_INTEGER ||
               (type & TY_BASE_MASK) == TY_POINTER ||
               (type & TY_BASE_MASK) == TY_FLOAT) {
        in_register = slot < SHCMDL_GPR_ARG_LIMIT;
    } else {
        in_register = 0;
    }

    if (node->symx >= 0 && g_symtab[node->symx].sclass != SYM_AUTO &&
        g_symtab[node->symx].sclass != SYM_REGISTER) {
        if (in_register == 0 ||
            (g_symtab[node->symx].sclass != SYM_PARAM &&
             g_symtab[node->symx].sclass != SYM_REG_PARAM)) {
            return;
        }
        if ((g_leaf_table[node->nleaf].flag & (LF_IMPVOL | LF_EXPVOL)) != 0) {
            return;
        }
    }
    // VC6 builds the originals of R04 and later only with the type tested
    // from its local. From node->type the function has 405 bytes for 402.
    // VC4.1 and VC4.0 need node->type: from the local, as many as 13 of the
    // function's bytes differ.
#if SHC_VC6
    if (!REGISTER_TYPE(type)) {
#else
    if (!REGISTER_TYPE(node->type)) {
#endif
        return;
    }
    bucket = node->nleaf % MEMORY_BUCKETS;
    for (object = g_mem_object_lists[bucket]; object != 0;
         object = object->hash_next) {
        tail = object;
        if (object->value == node->nleaf) {
            use = regalloc_alloc(sizeof(const_use));
            use->node = node;
            use->block = blk;
            use->next = object->uses;
            object->uses = use;
            break;
        }
    }
    if (object == 0) {
        object = regalloc_alloc(sizeof(const_data));
        object->next = g_const_data_list;
        g_const_data_list = object;
        if (g_mem_object_lists[bucket] == 0) {
            g_mem_object_lists[bucket] = object;
        } else {
            tail->hash_next = object;
        }
        use = regalloc_alloc(sizeof(const_use));
        use->node = node;
        use->block = blk;
        object->uses = use;
        object->value = node->nleaf;
    }
}
