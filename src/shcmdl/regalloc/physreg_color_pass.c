// Color the general registers, sort the registers by profit, and count an
// argument's slot.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"
#if defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

void SHC_CDECL assign_physical_registers(void)
{
    // VC4.1 gives R10's locals the original's registers only in this order,
    // and the other releases' only in the other. R10's has 26 of its 1128
    // bytes wrong in the other order, and theirs 4 in this one. VC6 builds
    // either.
#if SHC_VC4 && SHC_RELEASE == 5010
    char register_pragmas;
    char noregalloc;
    int assigned;
    int slot;
    int spill;
    il_node *id;
    lreg_cell *clash;
    lreg *other;
    int i;
#else
    char register_pragmas;
    char noregalloc;
    il_node *id;
    int slot;
    int i;
    int spill;
    int assigned;
    lreg_cell *clash;
    lreg *other;
#endif

    noregalloc = (char)(g_symtab[g_func_node->symx].attr & ATTR_NOREGALLOC);
    register_pragmas =
        (char)(g_symtab[g_func_node->symx].attr & ATTR_REGISTER_PRAGMAS);
    for (slot = 1; slot <= g_int_reg_count; ++slot) {
        // Under #pragma regsave alone, values take only the argument slots.
        if (slot >= SHCMDL_GPR_ARG_LIMIT && register_pragmas == ATTR_REGSAVE) {
            slot = g_int_reg_count + 1;
            break;
        }
        for (i = 1; i <= g_lreg_count; ++i) {
            if (g_lreg_table[i]->set == LREG_INACTIVE) {
                continue;
            }
            // A float web or literal waits for assign_float_registers where
            // floats have a bank of their own. From R26 every floating one
            // waits on the SH-4.
            if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
                if (g_lreg_table[i]->set == LREG_WEB &&
                    (g_lreg_table[i]->chain.web->node->type & TY_BASE_MASK) ==
                        TY_FLOAT) {
                    continue;
                }
                if (g_lreg_table[i]->set == LREG_EXPRESSION &&
                    g_lreg_table[i]->chain.data->contents == CONST_LITERAL &&
                    (g_lreg_table[i]->chain.data->uses->node->type &
                     TY_BASE_MASK) == TY_FLOAT) {
                    continue;
                }
            }
#if SHC_RELEASE >= 5026
            if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                if (g_lreg_table[i]->set == LREG_WEB &&
                    (g_lreg_table[i]->chain.web->node->type & TY_KIND_MASK) ==
                        TY_FLOATING) {
                    continue;
                }
                if (g_lreg_table[i]->set == LREG_EXPRESSION &&
                    g_lreg_table[i]->chain.data->contents == CONST_LITERAL &&
                    (g_lreg_table[i]->chain.data->uses->node->type &
                     TY_KIND_MASK) == TY_FLOATING) {
                    continue;
                }
            }
#endif
            if (g_lreg_table[i]->pregno != 0) {
                continue;
            }
            // A call can overwrite R4 to R7. A web that dies as an argument
            // to the call can still use its argument slot.
            if (slot < SHCMDL_GPR_ARG_LIMIT) {
                if (lreg_conflicts_with_call(g_lreg_table[i]) != 0) {
                    continue;
                }
                if (g_lreg_table[i]->bind != 0) {
                    continue;
                }
            }
            // A parameter's web takes no argument slot past the one it
            // arrives in.
            if (slot < SHCMDL_GPR_ARG_LIMIT &&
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
            // A saved register needs MIN_SAVED_GPR_PRIORITY, measured before
            // clash costs. Under #pragma noregalloc no value that spans a
            // call takes one.
#if defined(SHC_SF3)
            if (slot >= SHCMDL_GPR_ARG_LIMIT &&
                g_lreg_table[i]->priori < shcmdl_saved_prio()) {
                continue;
            }
#else
            if (slot >= SHCMDL_GPR_ARG_LIMIT &&
                g_lreg_table[i]->priori < MIN_SAVED_GPR_PRIORITY) {
                continue;
            }
#endif
            if (slot >= SHCMDL_GPR_ARG_LIMIT && noregalloc != 0 &&
                lreg_spans_call(g_lreg_table[i]) != 0) {
                continue;
            }
            for (clash = g_lreg_table[i]->clashed; clash != 0;
                 clash = clash->next) {
                other = clash->lreg;
                if (other->pregno == slot) {
#if SHC_RELEASE == 5010
                    if (SHCMDL_HAS_FLOAT_REGISTERS(g_cmn_info)) {
                        if (other->set == LREG_WEB &&
                            (other->chain.web->node->type & TY_BASE_MASK) !=
                                TY_FLOAT) {
                            break;
                        }
                        if (other->set == LREG_EXPRESSION &&
                            (other->chain.data->contents != CONST_LITERAL ||
                             (other->chain.data->uses->node->type &
                              TY_BASE_MASK) != TY_FLOAT)) {
                            break;
                        }
#else
                    if (SHCMDL_HAS_FLOAT_REGISTERS(g_cmn_info)) {
                        if (other->set == LREG_WEB &&
                            (other->chain.web->node->type & TY_KIND_MASK) !=
                                TY_FLOATING) {
                            break;
                        }
                        if (other->set == LREG_EXPRESSION &&
                            (other->chain.data->contents != CONST_LITERAL ||
                             (other->chain.data->uses->node->type &
                              TY_KIND_MASK) != TY_FLOATING)) {
                            break;
                        }
#endif
                    } else {
                        break;
                    }
                }
            }
            if (clash != 0) {
                continue;
            }
            if (slot < SHCMDL_GPR_ARG_LIMIT &&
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
    // Both exits from the slot loop leave slot past g_int_reg_count. Each
    // round shares one memory number among webs that do not clash. The first
    // empty round leaves spill at the next free number.
    spill = -1;
    if (slot > g_int_reg_count) {
        do {
            assigned = 0;
            for (i = 1; i <= g_lreg_count; ++i) {
                if (g_lreg_table[i]->set == LREG_INACTIVE) {
                    continue;
                }
                if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
                    if (g_lreg_table[i]->set == LREG_WEB &&
                        (g_lreg_table[i]->chain.web->node->type &
                         TY_BASE_MASK) == TY_FLOAT) {
                        continue;
                    }
                    if (g_lreg_table[i]->set == LREG_EXPRESSION &&
                        g_lreg_table[i]->chain.data->contents ==
                            CONST_LITERAL &&
                        (g_lreg_table[i]->chain.data->uses->node->type &
                         TY_BASE_MASK) == TY_FLOAT) {
                        continue;
                    }
                }
#if SHC_RELEASE >= 5026
                if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                    if (g_lreg_table[i]->set == LREG_WEB &&
                        (g_lreg_table[i]->chain.web->node->type &
                         TY_KIND_MASK) == TY_FLOATING) {
                        continue;
                    }
                    if (g_lreg_table[i]->set == LREG_EXPRESSION &&
                        g_lreg_table[i]->chain.data->contents ==
                            CONST_LITERAL &&
                        (g_lreg_table[i]->chain.data->uses->node->type &
                         TY_KIND_MASK) == TY_FLOATING) {
                        continue;
                    }
                }
#endif
                if (g_lreg_table[i]->pregno != 0) {
                    continue;
                }
                for (clash = g_lreg_table[i]->clashed; clash != 0;
                     clash = clash->next) {
                    if (clash->lreg->pregno == spill) {
                        break;
                    }
                }
                if (clash != 0) {
                    continue;
                }
                if (g_lreg_table[i]->set == LREG_WEB) {
                    id = g_lreg_table[i]->chain.web->node;
                    if (id->op != IL_ID) {
                        id = id->child;
                    }
                    if (id->symx < 0 || g_symtab[id->symx].sclass == SYM_AUTO ||
                        g_symtab[id->symx].sclass == SYM_REGISTER) {
                        assigned = 1;
                        g_lreg_table[i]->pregno = (short)spill;
                    } else if (g_symtab[id->symx].sclass == SYM_PARAM ||
                               g_symtab[id->symx].sclass == SYM_REG_PARAM) {
                        int incoming_slot;

                        incoming_slot = parameter_register_index(id);
                        if (incoming_slot < (SHCMDL_SOFT_FLOAT_GPR_ARG(id->type)
                                                 ? SHCMDL_GPR_ARG_LIMIT
                                                 : 0)) {
                            assigned = 1;
                            g_lreg_table[i]->pregno = (short)spill;
                        }
                    }
                }
            }
            if (assigned == 1) {
                spill--;
            }
        } while (assigned == 1);
    }
    if (SHCMDL_HAS_FLOAT_REGISTERS(g_cmn_info)) {
        spill = assign_float_registers(spill, noregalloc, register_pragmas);
    }
    add_memory_lregs(spill);
    write_lreg_numbers();
}

// VC4.1 builds R26's and R28's originals only from the second spelling below:
// from the first, 15 of R26's 285 bytes differ and R28's has 291 bytes for
// 292. R28's also needs the table walked by pointer and the trace counted in
// saved_right: from R26's spelling, it has 286 bytes for 292. In the first
// spelling, R03's needs value read before scan, and R10's, R32's and R01's the
// reverse: 21 of the function's 291 bytes differ either way. VC6 needs the
// trace's bound on the right: from the other order, 2 of 308 bytes differ.
void SHC_CDECL sort_lregs(int pivot_idx, int left, int right)
{
#if !(SHC_VC4 && (SHC_RELEASE == 5026 || SHC_RELEASE == 5028))
#if SHC_RELEASE == 5101
    int i;
#endif
    int saved_right;
#if !SHC_VC6
    lreg *swap;
    lreg **pivot;
    lreg **pivot_slot;
    lreg **left_slot;
    lreg **scan;
#endif
    int saved_left;
    lreg *tmp;
#if !SHC_VC6
    lreg **right_slot;
#endif
#if SHC_RELEASE != 5101
    int i;
#endif
    int pivot_profit;
#if !SHC_VC6
    lreg *value;
#endif

    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        printf(TRACE_LREGSORT, pivot_idx, left, right);
        for (i = 1; i <= g_lreg_count; i++) {
            printf(" %3d", g_lreg_table[i]->profit);
        }
        printf("\n");
    }
    if (left > right) {
        return;
    }
    // The scans move both bounds, so the recursive calls take the range from
    // these copies.
    saved_left = left;
    saved_right = right;
    // VC6 builds the originals of R04 and later only from this loop: from
    // the other, 180 of the function's 308 bytes differ. VC4.1 needs the
    // other: from this one, the function has 292 bytes for 291.
#if SHC_VC6
    while (left <= right) {
        pivot_profit = g_lreg_table[pivot_idx]->profit;
        while (pivot_profit < g_lreg_table[left]->profit) {
            if (left >= right) {
                goto swap_pivot;
            }
            left++;
        }
        while (pivot_profit >= g_lreg_table[right]->profit) {
            if (left >= right) {
                left--;
                goto swap_pivot;
            }
            right--;
        }
        tmp = g_lreg_table[left];
        g_lreg_table[left] = g_lreg_table[right];
        g_lreg_table[right] = tmp;
    }
    goto recurse;

swap_pivot:
    tmp = g_lreg_table[left];
    g_lreg_table[left] = g_lreg_table[pivot_idx];
    g_lreg_table[pivot_idx] = tmp;
#else
    pivot = &g_lreg_table[pivot_idx];
    for (;;) {
#if SHC_VC4 && SHC_RELEASE == 5103
        value = g_lreg_table[pivot_idx];
        scan = &g_lreg_table[left];
#else
        scan = &g_lreg_table[left];
        value = g_lreg_table[pivot_idx];
#endif
        pivot_profit = value->profit;
        while ((*scan)->profit > pivot_profit) {
            if (right <= left) {
                pivot_slot = &g_lreg_table[left];
                swap = *pivot_slot;
                *pivot_slot = value;
                *pivot = swap;
                goto recurse;
            }
            scan++;
            left++;
        }
        while (g_lreg_table[right]->profit <= pivot_profit) {
            if (right <= left) {
                left--;
                goto swap_pivot;
            }
            right--;
        }
        left_slot = &g_lreg_table[left];
        right_slot = &g_lreg_table[right];
        tmp = *left_slot;
        *left_slot = *right_slot;
        *right_slot = tmp;
        if (left > right) {
            break;
        }
    }
    goto recurse;

swap_pivot:
    pivot_slot = &g_lreg_table[left];
    swap = *pivot_slot;
    *pivot_slot = value;
    *pivot = swap;
#endif

recurse:
    sort_lregs(pivot_idx, saved_left, left);
    sort_lregs(right, right + 1, saved_right);
#else
#if SHC_RELEASE == 5028
    int saved_right;
    lreg *swap;
    lreg **pivot;
    lreg **pivot_slot;
    lreg **left_slot;
    lreg **scan;
    int saved_left;
    lreg *tmp;
    lreg **right_slot;
    int pivot_profit;
    lreg *value;
#else
    int saved_left;
    int saved_right;
    int pivot_profit;
    int i;
    lreg *value;
    lreg **pivot;
    lreg *tmp;
#endif

    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        printf(TRACE_LREGSORT, pivot_idx, left, right);
#if SHC_RELEASE == 5028
        // R28 counts its debug trace in saved_right, which the sort sets only
        // after the trace.
        for (saved_right = 1; saved_right <= g_lreg_count; saved_right++) {
            printf(" %3d", g_lreg_table[saved_right]->profit);
        }
#else
        for (i = 1; i <= g_lreg_count; i++) {
            printf(" %3d", g_lreg_table[i]->profit);
        }
#endif
        printf("\n");
    }
    if (left > right) {
        return;
    }
    saved_left = left;
    saved_right = right;
    pivot = &g_lreg_table[pivot_idx];
    for (;;) {
#if SHC_RELEASE == 5028
        scan = &g_lreg_table[left];
        value = g_lreg_table[pivot_idx];
        pivot_profit = value->profit;
        while ((*scan)->profit > pivot_profit) {
            if (right <= left) {
                pivot_slot = &g_lreg_table[left];
                swap = *pivot_slot;
                *pivot_slot = value;
                *pivot = swap;
                goto recurse;
            }
            scan++;
#else
        value = *pivot;
        pivot_profit = value->profit;
        while (g_lreg_table[left]->profit > pivot_profit) {
            if (right <= left) {
                goto swap_pivot;
            }
#endif
            left++;
        }
        while (g_lreg_table[right]->profit <= pivot_profit) {
            if (right <= left) {
                left--;
                goto swap_pivot;
            }
            right--;
        }
#if SHC_RELEASE == 5028
        left_slot = &g_lreg_table[left];
        right_slot = &g_lreg_table[right];
        tmp = *left_slot;
        *left_slot = *right_slot;
        *right_slot = tmp;
#else
        tmp = g_lreg_table[left];
        g_lreg_table[left] = g_lreg_table[right];
        g_lreg_table[right] = tmp;
#endif
        if (left > right) {
            break;
        }
    }
    goto recurse;

swap_pivot:
    tmp = g_lreg_table[left];
    g_lreg_table[left] = value;
    *pivot = tmp;

recurse:
    sort_lregs(pivot_idx, saved_left, left);
    sort_lregs(right, right + 1, saved_right);
#endif
}

int SHC_CDECL argument_register_index(il_node *node)
{
    // VC4.1 gives R10's locals the original's registers only in this order,
    // and the other releases' only in the other. One byte differs either
    // way. VC6 builds either.
#if SHC_VC4 && SHC_RELEASE == 5010
    il_node *last;
    int first_position;
    il_node *callee;
    il_node *operand;
    int slot;
    int position;
#else
    il_node *last;
    il_node *operand;
    il_node *callee;
    int slot;
    int position;
    int first_position;
#endif

#if SHC_RELEASE >= 5026
    if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
        return argument_register_index_sh4(node);
    }
#endif
    last = last_operand(node->parent);
    position = operand_index(last) - 1;
    first_position = position;
    operand = nth_operand(position, last->parent);
    for (slot = 0; position >= 1;
         operand = nth_operand(--position, operand->parent)) {
        if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
            if ((node->type & TY_KIND_MASK) == TY_INTEGER ||
                (node->type & TY_BASE_MASK) == TY_POINTER) {
                if ((operand->type & TY_KIND_MASK) == TY_INTEGER ||
                    (operand->type & TY_BASE_MASK) == TY_POINTER) {
                    slot++;
                }
            } else if ((node->type & TY_BASE_MASK) == TY_FLOAT) {
                if ((operand->type & TY_BASE_MASK) == TY_FLOAT) {
                    slot++;
                }
            } else {
                slot++;
            }
        } else {
            if ((node->type & TY_KIND_MASK) == TY_INTEGER ||
                (node->type & TY_BASE_MASK) == TY_POINTER ||
                (node->type & TY_BASE_MASK) == TY_FLOAT) {
                if ((operand->type & TY_KIND_MASK) == TY_INTEGER ||
                    (operand->type & TY_BASE_MASK) == TY_POINTER ||
                    (operand->type & TY_BASE_MASK) == TY_FLOAT) {
                    slot++;
                }
            } else {
                slot++;
            }
        }
        if (node == operand) {
            callee = node->parent->parent->child;
            if (callee->op == IL_ID && callee->symx >= 0 &&
                strcmp(g_symtab[callee->symx].name, "_builtin_trapa_svc") ==
                    0) {
                if (first_position == position ||
                    first_position - 1 == position) {
                    slot = 0;
                } else {
                    slot -= 2;
                }
            }
            return slot;
        }
    }
    // Where node is no operand of its list, the original falls off the end.
    // The native build returns the slot.
#if !defined(_MSC_VER)
    return slot;
#endif
}
