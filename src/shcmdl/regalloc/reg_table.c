// Define each parameter at the function's entry, write the .reg table, number
// the memory registers by frequency, and make life links to shared ranges.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"

void SHC_CDECL insert_parameter_self_assignments(void)
{
    il_node *body;
    func_info *fi;
    int nparams;
    short *params;
    int i;
    il_node *lhs;
    node_list *cell;
    il_node *rhs;
    il_node *assign;

    body = g_func_node->child;
    fi = &g_symtab[g_func_node->symx].info->function;
    nparams = fi->nparams;
    params = fi->params;
    for (i = 0; i < nparams; i++) {
        if ((g_symtab[params[i]].type & TY_KIND_MASK) == TY_INTEGER ||
            (g_symtab[params[i]].type & TY_BASE_MASK) == TY_POINTER ||
            (g_symtab[params[i]].type & TY_KIND_MASK) == TY_FLOATING) {
            cell = (node_list *)regalloc_alloc(sizeof(node_list));
            assign = alloc_node();
            rhs = alloc_node();
            lhs = alloc_node();
            cell->node = assign;
            insert_operands(assign, rhs, 1);
            insert_operands(assign, lhs, 1);
            cell->next = g_f_chain->ilnode;
            g_f_chain->ilnode = cell;
            insert_operands(body, assign, 1);
            assign->op = IL_ASSIGN;
            assign->type = g_symtab[params[i]].type;
            assign->flag |= IL_PARAM_SELF_ASSIGN;
            lhs->op = IL_ID;
            lhs->type = g_symtab[params[i]].type;
            lhs->symx = params[i];
            lhs->nleaf = g_symtab[params[i]].ms_leaf;
            rhs->op = IL_ID;
            rhs->type = g_symtab[params[i]].type;
            rhs->symx = params[i];
            rhs->nleaf = g_symtab[params[i]].ms_leaf;
        }
    }
}

void SHC_CDECL write_register_allocation_table(void)
{
    short numbers[2];
    unsigned char output_type;
    int i;
    lreg *reg;
    il_node *node;
    char is_address;

    set_expression_life();
    write_reg_header(g_func_node->symx, 1, 1);
    if ((g_debug_flags & SHCMDL_DEBUG_REG_DUMP) != 0) {
        printf(TRACE_REGISTER_ALLOCATION_TABLE);
        printf(TRACE_REG_RULE);
        printf(TRACE_LREGNO_PREGNO_TYPE);
        printf(TRACE_REG_RULE);
    }
    for (i = 1; i <= g_lreg_count; i++) {
        reg = g_lreg_table[i];
        if (reg->set == LREG_INACTIVE || reg->pregno == 0) {
            continue;
        }
        numbers[0] = reg->lregno;
        if (reg->set == LREG_WEB) {
            node = reg->chain.web->node;
        } else {
            node = reg->chain.data->uses->node;
        }
        if (reg->pregno > 0) {
            is_address = 0;
            if (reg->set == LREG_EXPRESSION &&
                (reg->chain.data->contents == CONST_AGGREGATE_OR_FUNCTION ||
                 reg->chain.data->contents == CONST_STATIC_ADDRESS)) {
                is_address = 1;
            }
#if SHC_RELEASE == 5010
            if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info) &&
                (node->type & TY_BASE_MASK) == TY_FLOAT && is_address == 0) {
#else
            if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                if ((node->type & TY_BASE_MASK) == TY_DOUBLE &&
                    is_address == 0) {
                    numbers[1] = g_preg_map_double[reg->pregno - 1];
                } else if ((node->type & TY_BASE_MASK) == TY_FLOAT &&
                           is_address == 0) {
                    numbers[1] = g_preg_map_float[reg->pregno - 1];
                } else {
                    numbers[1] = g_preg_map_general[reg->pregno - 1];
                }
            } else if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info) &&
                       (node->type & TY_BASE_MASK) == TY_FLOAT &&
                       is_address == 0) {
#endif
                numbers[1] = g_preg_map_float[reg->pregno - 1];
            } else {
                numbers[1] = g_preg_map_general[reg->pregno - 1];
            }
        } else {
            is_address = 0;
            numbers[1] = reg->pregno;
        }
        output_type = node->type;
        if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info) &&
            (node->type & TY_BASE_MASK) == TY_FLOAT && is_address != 0) {
            output_type = TY_POINTER;
        }
#if SHC_RELEASE >= 5026
        if (g_cmn_info->cpu == SHCMDL_CPU_SH4 &&
            (node->type & TY_KIND_MASK) == TY_FLOATING && is_address != 0) {
            output_type = TY_POINTER;
        }
#endif
        if (write_cmn_bytes(g_reg_file, numbers, sizeof(numbers)) == -1) {
            fatal_error(SHC_MSG_WRITE_FAILED);
        }
        if (write_cmn_bytes(g_reg_file, &output_type, sizeof(output_type)) ==
            -1) {
            fatal_error(SHC_MSG_WRITE_FAILED);
        }
        write_lreg_symbols(g_lreg_table[i]);
        write_lreg_expression_ranges(g_lreg_table[i]);
        if ((g_debug_flags & SHCMDL_DEBUG_REG_DUMP) != 0) {
            // The original's third column is numbers[2], a short past the
            // array. The native build prints output_type there.
#if !defined(_MSC_VER)
            printf(TRACE_REG_ROW, (int)numbers[0], (int)numbers[1],
                   (int)output_type);
#else
            printf(TRACE_REG_ROW, (int)numbers[0], (int)numbers[1],
                   (int)numbers[2]);
#endif
            printf(TRACE_REG_RULE);
        }
    }
    write_reg_trailer(g_func_node->symx);
}

void SHC_CDECL dump_logical_register_list(char *title)
{
    int i;
    lreg *lr;

    printf(TRACE_LOGICAL_REGISTER_LIST, title);
    if (g_lreg_table[1] == 0 && g_lreg_list != 0) {
        for (lr = g_lreg_list; lr != 0; lr = lr->next) {
            printf("+----");
            printf(TRACE_LREG_RULE);
            dump_lreg(0, lr, 0);
        }
    } else {
        for (i = 1; i <= g_lreg_count; i++) {
            lr = g_lreg_table[i];
            printf("+----");
            printf(TRACE_LREG_RULE);
            dump_lreg(i, lr, 0);
        }
    }
    printf("+----");
    printf(TRACE_LREG_RULE);
}

void SHC_CDECL renumber_memory_locations(void)
{
    mem_freq *head;
    mem_freq *other;
    mem_freq *member;
    int number;
    short original;

    for (head = g_mem_freq_list; head->next != 0; head = head->next) {
        if (head->same_next == 0 && head->same_prev == 0) {
            original = head->original_number;
            for (other = head->next; other != 0; other = other->next) {
                if (original == other->original_number) {
                    head->frequency += other->frequency;
                    if (head->same_next != 0) {
                        head->same_next->same_prev = other;
                        other->same_next = head->same_next;
                    }
                    head->same_next = other;
                    other->same_prev = head;
                }
            }
        }
    }
    sort_mem_freq_list();
    number = -1;
    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        printf(TRACE_REFLECT_START);
        for (head = g_mem_freq_list; head != 0; head = head->next) {
            if (head->reg->pregno < 0) {
                printf(" %3d", (int)head->reg->pregno);
            }
        }
        printf("\n");
    }
    for (head = g_mem_freq_list; head != 0; head = head->next) {
        if (head->same_prev == 0) {
            head->new_number = number;
            head->reg->pregno = (short)number;
            for (member = head->same_next; member != 0;
                 member = member->same_next) {
                member->new_number = number;
                member->reg->pregno = (short)number;
            }
        }
        number--;
    }
    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        printf(TRACE_REFLECT_END);
        for (head = g_mem_freq_list; head != 0; head = head->next) {
            if (head->reg->pregno < 0) {
                printf(" %3d", (int)head->reg->pregno);
            }
        }
        printf("\n");
    }
    sort_lregs_by_mreg();
}

life_link *SHC_CDECL make_life_area_entry(unsigned short start_pp,
                                          unsigned short end_pp)
{
    life_link *cell;
    lifetbl *entry;
    lreg_cell *lcell;

    cell = regalloc_alloc(sizeof(life_link));
    for (entry = g_lifehash_buckets[start_pp]; entry != 0;
         entry = entry->next) {
        if (entry->st == start_pp && entry->en == end_pp) {
            cell->range = entry;
            break;
        }
    }
    if (entry == 0) {
        entry = (lifetbl *)regalloc_alloc(sizeof(lifetbl));
        entry->next = g_lifehash_buckets[start_pp];
        g_lifehash_buckets[start_pp] = entry;
        entry->st = start_pp;
        entry->en = end_pp;
        cell->range = entry;
    }
    lcell = (lreg_cell *)regalloc_alloc(sizeof(lreg_cell));
    lcell->next = cell->range->lregs;
    cell->range->lregs = lcell;
    lcell->lreg = g_current_lreg;
    return cell;
}
