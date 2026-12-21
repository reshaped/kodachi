// Order the registers, mark the factors that FMAC wants in FR0, and keep
// arguments, parameters and immediate constants where they arrive.
#include "shcmdl_driver.h"

// The terms count_shift_add_terms can write: one for each bit of a word.
#define SHIFT_ADD_TERMS 32

void SHC_CDECL build_register_allocation_order(void)
{
    // VC4.1 gives R32's and R28's locals the originals' registers only in
    // this order, and the other releases' only in the other: 15 of the
    // function's 157 bytes differ, or 8. R32's original counts the skipped
    // floating registers in a local of their own. VC6 builds either.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    int float_skipped;
    int first_nonarg_fpr;
    int order_slot;
    int reg;
    int skipped;
#else
    int reg;
    int skipped;
    int order_slot;
    int first_nonarg_fpr;
#define float_skipped skipped
#endif
    unsigned int *excluded;

    skipped = 0;
    reg = SHCMDL_REG_R14;
    order_slot = SHCMDL_GPR_ARG_REGS;
    excluded = &g_cmn_info->global_reg_mask;
    do {
        if ((*excluded & (1U << reg)) != 0U) {
            skipped++;
            g_gpr_alloc_order[g_int_reg_count - skipped] = 0;
        } else {
            g_gpr_alloc_order[order_slot++] = (unsigned char)reg;
        }
        reg--;
    } while (reg >= SHCMDL_REG_R8);

    // The originals of R32 and R28 load g_float_arg_regs twice, once on each
    // side of the g_int_reg_count update. VC4.1 does so only through this
    // volatile read: without it the second load becomes LEA EDI,[EBP+0x14]
    // and the function has 151 bytes for 157. VC6 builds R04 and later only
    // from the second order of these statements, and VC4.1 the others only
    // from the third: 4 bytes differ, or as many as 41.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    float_skipped = 0;
    order_slot = *(const volatile int *)&g_float_arg_regs;
    reg = SHCMDL_REG_FR15;
    g_int_reg_count -= skipped;
    first_nonarg_fpr = g_float_arg_regs + SHCMDL_REG_FR4;
#elif SHC_VC6
    reg = SHCMDL_REG_FR15;
    g_int_reg_count -= skipped;
    first_nonarg_fpr = g_float_arg_regs + SHCMDL_REG_FR4;
    order_slot = g_float_arg_regs;
    skipped = 0;
#else
    first_nonarg_fpr = g_float_arg_regs + SHCMDL_REG_FR4;
    order_slot = g_float_arg_regs;
    reg = SHCMDL_REG_FR15;
    g_int_reg_count -= skipped;
    skipped = 0;
#endif
    while (first_nonarg_fpr <= reg) {
        if ((*excluded & (1U << reg)) != 0U) {
            float_skipped++;
            g_fpr_alloc_order[g_float_reg_count - float_skipped] = 0;
        } else {
            g_fpr_alloc_order[order_slot++] = (unsigned char)reg;
        }
        reg--;
    }
    g_float_reg_count -= float_skipped;
}
#if !(SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032))
#undef float_skipped
#endif

int SHC_CDECL argument_register_index_sh4(il_node *node)
{
    unsigned char used_slots;
    il_node *operand;
    int position;
    int slot;
    unsigned char type;
#if SHC_RELEASE >= 5104
    il_node *callee;
    int first_position;
#endif

    used_slots = 0;
    operand = last_operand(node->parent);
    position = operand_index(operand) - 1;
#if SHC_RELEASE >= 5104
    first_position = position;
#endif
    operand = nth_operand(position, operand->parent);
    slot = 0;
    while (position >= 1) {
        type = node->type;
        if ((type & TY_KIND_MASK) == TY_INTEGER ||
            (type & TY_BASE_MASK) == TY_POINTER) {
            if ((operand->type & TY_KIND_MASK) == TY_INTEGER ||
                (operand->type & TY_BASE_MASK) == TY_POINTER) {
                slot++;
            }
        } else if ((type & TY_KIND_MASK) == TY_FLOATING) {
            if ((operand->type & TY_KIND_MASK) == TY_FLOATING) {
                for (slot = 0; slot < SH4_FLOAT_ARG_SLOTS; slot++) {
                    if (((unsigned int)used_slots & (1U << slot)) == 0 &&
                        ((slot % 2) == 0 ||
                         (operand->type & TY_BASE_MASK) != TY_DOUBLE)) {
                        if ((operand->type & TY_BASE_MASK) == TY_DOUBLE) {
                            used_slots |= (unsigned char)(1 << (slot + 1));
                        }
                        used_slots |= (unsigned char)(1 << slot);
                        break;
                    }
                }
                slot++;
            }
        } else {
            slot++;
        }
#if SHC_RELEASE >= 5104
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
#else
        if (operand == node) {
#endif
            return slot;
        }
        position--;
        operand = nth_operand(position, operand->parent);
    }
    // Where node is no operand of its list, the original falls off the end.
    // The native build returns the slot.
#if !defined(_MSC_VER)
    return slot;
#endif
}

// FMAC FR0,FRm,FRn needs just one of the product's two factors in FR0.
#define FACTORS_UNMARKED(product)                                              \
    (((product)->child->fr0set & FR0_FACTOR) == 0 &&                           \
     ((product)->child->next->fr0set & FR0_FACTOR) == 0)

// True when product is sum's first operand, which left holds. VC4.1 builds
// R32's, R01's and R03's compare only from sum->child: from left, 2 of the
// function's 414 bytes differ.
#if SHC_VC4 && SHC_RELEASE >= 5031
#define FMAC_LEFT_IS_PRODUCT(sum, left, product) ((sum)->child == (product))
#else
#define FMAC_LEFT_IS_PRODUCT(sum, left, product) ((left) == (product))
#endif

void SHC_CDECL mark_fr0_fmac_uses(il_node *root_nd)
{
    char skip_comma_on_count;
    char skip_comma_on_mark;
    int eligible_uses;
    il_node *use;
    il_node *product;
    il_node *sum;
    il_node *other_addend;
    il_node *use_parent;

    eligible_uses = 0;
    skip_comma_on_count = 0;
    skip_comma_on_mark = 0;
    if (root_nd->cmnexp == 0 || root_nd != root_nd->cmnexp) {
        return;
    }
    // In (x = v, x) the assignment heads the chain and the comma is the
    // factor. Each walk climbs past the comma for the head alone.
    if (root_nd->op == IL_ASSIGN && root_nd->parent->op == IL_COMMA &&
        root_nd->child->op == IL_ID &&
        root_nd->parent->child->next->op == IL_ID &&
        root_nd->child->symx != 0 &&
        root_nd->child->symx == root_nd->parent->child->next->symx) {
        skip_comma_on_count = 1;
        skip_comma_on_mark = 1;
    }

    for (use = root_nd; use != 0; use = use->refchn) {
        product = use->parent;
        if (product == 0) {
            continue;
        }
        // Through this volatile read VC6 tests sum as the originals of R04 and
        // later do, and loads product->parent anew for the comma. Without it
        // the function has 384 bytes for 385.
#if SHC_VC6
        sum = ((const volatile il_node *)product)->parent;
#else
        sum = product->parent;
#endif
        if (sum == 0) {
            continue;
        }
        if (skip_comma_on_count != 0) {
            skip_comma_on_count = 0;
            product = product->parent;
            sum = product->parent;
        }
        if (product->op == IL_MUL &&
            (product->type & TY_BASE_MASK) == TY_FLOAT &&
            (sum->type & TY_BASE_MASK) == TY_FLOAT &&
            FACTORS_UNMARKED(product)) {
            switch (sum->op) {
            case IL_ADD:
                other_addend = sum->child;
                if (FMAC_LEFT_IS_PRODUCT(sum, other_addend, product)) {
                    other_addend = other_addend->next;
                }
                if (other_addend->op != IL_MUL ||
                    FACTORS_UNMARKED(other_addend)) {
                    eligible_uses++;
                }
                break;
            case IL_A_ADD:
                eligible_uses++;
                break;
            }
        }
    }

    if (eligible_uses < 2) {
        return;
    }
    // The factors are tested again as they are marked, so that x * x + y marks
    // only its first factor.
    for (use = root_nd; use != 0; use = use->refchn) {
        use_parent = use->parent;
        product = use_parent;
        sum = use_parent->parent;
        if (skip_comma_on_mark != 0) {
            skip_comma_on_mark = 0;
            // VC6 builds the originals of R04 to R13 only with use->parent
            // read again here. From use_parent, 18 of 385 bytes differ.
            product = use->parent->parent;
            sum = product->parent;
        }
        if (product->op == IL_MUL &&
            (product->type & TY_BASE_MASK) == TY_FLOAT &&
            (sum->type & TY_BASE_MASK) == TY_FLOAT &&
            FACTORS_UNMARKED(product)) {
            switch (sum->op) {
            case IL_ADD:
                other_addend = sum->child;
                if (FMAC_LEFT_IS_PRODUCT(sum, other_addend, product)) {
                    other_addend = other_addend->next;
                }
                // The two arms that mark stay apart. Merged, VC4.1 has 404
                // bytes for 414 and VC6 384 for 385.
                if (other_addend->op == IL_MUL) {
                    if (FACTORS_UNMARKED(other_addend)) {
                        if (use_parent->op == IL_COMMA) {
                            use_parent->fr0set |= FR0_FACTOR;
                        } else {
                            use->fr0set |= FR0_FACTOR;
                        }
                    }
                } else {
                    if (use_parent->op == IL_COMMA) {
                        use_parent->fr0set |= FR0_FACTOR;
                    } else {
                        use->fr0set |= FR0_FACTOR;
                    }
                }
                break;
            case IL_A_ADD:
                // For (x = v, x), += marks the assignment and + marks the
                // comma.
                use->fr0set |= FR0_FACTOR;
                break;
            }
        }
    }
}

#undef FACTORS_UNMARKED
#undef FMAC_LEFT_IS_PRODUCT

void SHC_CDECL report_message(int errcode, il_node *node, char *text)
{
    int level;
    char *file;
    int line;

    level = errcode / 1000 + 1;
    if (g_max_error_level < level) {
        g_max_error_level = level;
    }
    if (node != 0) {
        file = source_file_name(node->filn);
        line = node->line;
    } else {
        file = g_cmn_info->src_file;
        line = 0;
    }
    report_cmn_message(file, line, errcode, text);
}

void SHC_CDECL assign_argument_registers(void)
{
    node_cell *call;
    const il_node *call_target;
    il_node *call_arg;
    int arg_slot;
    int past_last_slot;
#if SHC_RELEASE == 5010
    short cpu;
#endif
    lreg *lr;
    dutbl *du;

    // coalesce_copy_webs can have moved records into another web, so each
    // record's lreg is set afresh.
    for (lr = g_lreg_list; lr != 0; lr = lr->next) {
        if (lr->set == LREG_WEB) {
            for (du = lr->chain.web; du != 0; du = du->next) {
                du->lreg = lr;
            }
        }
    }

    for (call = g_call_list; call != 0; call = call->next) {
        call_target = call->node->child;
        if (call_target->op == IL_ID && call_target->symx >= 0) {
            if (is_mac_builtin_name(g_symtab[call_target->symx].name) != 0) {
                continue;
            }
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
            if (is_vector_builtin_name(
                    g_symtab[call->node->child->symx].name) != 0) {
                continue;
            }
#endif
            if (strcmp(g_symtab[call->node->child->symx].name,
                       "_builtin_trapa") == 0) {
                continue;
            }
        }
        for (call_arg = call->node->child->next->child;
             call_arg->op != IL_E_ARG; call_arg = call_arg->next) {
            if (call_arg->op != IL_ID || call_arg->cmnexp == 0 ||
                call_arg->cmnexp->duptr == 0 ||
                (call_arg->flag & IL_LAST_USE) == 0) {
                continue;
            }
            lr = call_arg->cmnexp->duptr->lreg;
            if (lr == 0) {
                continue;
            }
            if (lr->set == LREG_WEB &&
                lreg_ref_in_statement(call_arg, statement_pp(call_arg), lr) !=
                    0) {
                continue;
            }
            // lr is not null here, but the originals test it again. Without
            // the test, VC4.0 and VC4.1 make 8 bytes fewer.
            if (lr == 0 || lreg_conflicts_with_call(lr) != 0 || lr->bind != 0) {
                continue;
            }
            arg_slot = argument_register_index(call_arg);
#if SHC_RELEASE == 5010
            if ((call_arg->type & TY_BASE_MASK) == TY_DOUBLE) {
                continue;
            }
            // R10's original holds g_cmn_info->cpu in a local for both tests:
            // read from g_cmn_info, the function has 598 bytes for 604.
            cpu = g_cmn_info->cpu;
            if (((cpu == SHCMDL_CPU_SH3 &&
                  g_cmn_info->fpu_flags == SHCMDL_FPU_SH3E)
                     ? 1
                     : (cpu == SHCMDL_CPU_SH4 ? 2 : 0)) == 0 &&
                arg_slot > SHCMDL_GPR_ARG_REGS) {
                continue;
            }
            if (((cpu == SHCMDL_CPU_SH3 &&
                  g_cmn_info->fpu_flags == SHCMDL_FPU_SH3E)
                     ? 1
                     : (cpu == SHCMDL_CPU_SH4 ? 2 : 0)) != 0 &&
                (call_arg->type & TY_BASE_MASK) == TY_FLOAT) {
                past_last_slot = (arg_slot > g_float_arg_regs) ? 1 : 0;
            } else {
                past_last_slot = (arg_slot > SHCMDL_GPR_ARG_REGS) ? 1 : 0;
            }
            if (past_last_slot != 0) {
                continue;
            }
#else
            if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                if ((call_arg->type & TY_KIND_MASK) == TY_FLOATING) {
                    past_last_slot = (arg_slot > g_float_arg_regs) ? 1 : 0;
                } else {
                    past_last_slot = (arg_slot > SHCMDL_GPR_ARG_REGS) ? 1 : 0;
                }
                if (past_last_slot != 0) {
                    continue;
                }
            }
            if (g_cmn_info->cpu != SHCMDL_CPU_SH4 &&
                (call_arg->type & TY_BASE_MASK) == TY_DOUBLE) {
                continue;
            }
#if SHC_RELEASE >= 5031
            if (g_cmn_info->cpu != SHCMDL_CPU_SH4 &&
                (call_arg->type & TY_BASE_MASK) != TY_DOUBLE &&
                !((g_cmn_info->cpu == SHCMDL_CPU_SH2 &&
                   (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0) ||
                  (g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
                   (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0)) &&
                arg_slot > SHCMDL_GPR_ARG_REGS) {
#else
            if (g_cmn_info->cpu != SHCMDL_CPU_SH4 &&
                (call_arg->type & TY_BASE_MASK) != TY_DOUBLE &&
                !SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info) &&
                arg_slot > SHCMDL_GPR_ARG_REGS) {
#endif
                continue;
            }
#if SHC_RELEASE >= 5031
            if (((g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
                  (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0) ||
                 (g_cmn_info->cpu == SHCMDL_CPU_SH2 &&
                  (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0)) &&
                (call_arg->type & TY_BASE_MASK) != TY_DOUBLE) {
#else
            if (g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
                g_cmn_info->fpu_flags == SHCMDL_FPU_SH3E &&
                (call_arg->type & TY_BASE_MASK) != TY_DOUBLE) {
#endif
                if ((call_arg->type & TY_BASE_MASK) == TY_FLOAT) {
                    past_last_slot = (arg_slot > g_float_arg_regs) ? 1 : 0;
                } else {
                    past_last_slot = (arg_slot > SHCMDL_GPR_ARG_REGS) ? 1 : 0;
                }
                if (past_last_slot != 0) {
                    continue;
                }
            }
#endif
            // resolve_argument_register_clashes can clear pregno, and the mark
            // stays. A marked web then takes no argument slot in the later
            // passes, and a marked expression no slot at all.
            if (lr->set == LREG_WEB) {
                lr->chain.web->node->flag |= (short)IL_ARGUMENT_REGISTER;
            } else if (lr->set == LREG_EXPRESSION) {
                lr->chain.data->uses->node->flag |= (short)IL_ARGUMENT_REGISTER;
            }
            lr->pregno = (short)arg_slot;
        }
    }
    resolve_argument_register_clashes();
}

int SHC_CDECL is_immediate_operand(il_node *parent, int op_pos, int value)
{
    // VC4.1 builds R10's to R03's originals only with the parameter copied:
    // read directly, the function has 1349 bytes for 1353, and 1413 for R10's
    // 1417. VC6 builds from either.
    int val = value;
    int i;
    int nterms;
    int immediate;
    signed char terms[SHIFT_ADD_TERMS];
#if SHC_VC6
    il_node *source;
#endif

    if ((parent->type & TY_KIND_MASK) == TY_FLOATING ||
        (nth_operand(op_pos, parent)->type & TY_KIND_MASK) == TY_FLOATING) {
        if (!((parent->op >= IL_ASSIGN && parent->op <= IL_OR) ||
              (parent->op >= IL_CAST && parent->op <= IL_CMPL))) {
            return 0;
        }
    }
    immediate = 0;
    // R04 and later list the cases in another order. VC6 places the case
    // bodies as those originals do only in that order, and VC4.1 only in the
    // earlier one. Moved, VC6 has as few as 896 bytes for 1017, and VC4.1
    // 981 for 1353.
    switch (parent->op) {
#if SHC_VC6
    case IL_ASSIGN:
        if (parent->child->op == IL_B_QUALIFY) {
            return 1;
        }
        break;

    case IL_ARG:
        if (val >= -128 && val <= 127 &&
            argument_register_index(nth_operand(op_pos, parent)) <
                SHCMDL_GPR_ARG_LIMIT) {
            immediate = 1;
        }
        break;
#endif

    case IL_ADD:
    case IL_A_ADD:
    case IL_EQ:
    case IL_NE:
        if (val >= -128 && val <= 127) {
            immediate = 1;
        }
        break;

#if SHC_VC6
    case IL_LT:
    case IL_LE:
    case IL_GT:
    case IL_GE:
        if ((parent->type & TY_UNSIGNED) == 0 && val == 0) {
            immediate = 1;
        }
        break;
#endif

    // SuperH subtracts an immediate as ADD #-val. So -128 stays out: its
    // negation does not fit the signed 8-bit field.
    case IL_SUB:
    case IL_A_SUB:
        if (val >= -127 && val <= 127 && op_pos == 2) {
            immediate = 1;
        }
        break;

#if SHC_VC6
#include "immediate_division_cases.inc"
#endif

    case IL_MUL:
    case IL_A_MUL:
        // A char or short widened to a larger integer can take a 16-bit
        // multiply. The constant must be the right operand and fit 16 bits,
        // signed or unsigned as its type is. VC6 builds the originals of R04
        // and later only with the cast's operand held in source: from the
        // expression, 143 of the function's 1017 bytes differ. VC4.1 needs the
        // expression: with source, the function has 1349 bytes for 1353.
        if (((val >= -32768 && val <= 32767 &&
              (parent->child->next->type & TY_UNSIGNED) == 0 && op_pos == 2) ||
             (val >= 0 && val <= 65535 &&
              (parent->child->next->type & TY_UNSIGNED) != 0 && op_pos == 2)) &&
            parent->child->op == IL_CAST &&
            (parent->child->type & TY_KIND_MASK) == TY_INTEGER &&
            (parent->child->type & TY_BASE_MASK) != TY_CHAR &&
            (parent->child->type & TY_BASE_MASK) != TY_SHORT &&
#if SHC_VC6
            (((source = parent->child->child)->type & TY_BASE_MASK) ==
                 TY_CHAR ||
             (source->type & TY_BASE_MASK) == TY_SHORT)) {
#else
            ((parent->child->child->type & TY_BASE_MASK) == TY_CHAR ||
             (parent->child->child->type & TY_BASE_MASK) == TY_SHORT)) {
#endif
            immediate = 1;
            break;
        }
        if ((parent->type & TY_BASE_MASK) == TY_CHAR ||
            (parent->type & TY_BASE_MASK) == TY_SHORT) {
            immediate = 1;
            break;
        }
        if (g_cmn_info->cpu == SHCMDL_CPU_SH1 && g_cmn_info->speed != 0) {
            switch (val) {
            case 50:
            case 100:
                immediate = 1;
                goto done;
            }
        }
        immediate = count_shift_add_terms(
            terms, val, ((char)parent->type & TY_UNSIGNED) == 0);
        if (immediate == 1 || immediate == 2) {
            if (immediate == 2) {
                immediate = 1;
                // Two terms stay inline unless both are shifted and one is
                // subtracted. 7x = 8x - x stays inline, and 14x = 16x - 2x
                // does not.
                if (terms[0] == 0) {
                    for (i = 0; i < SHIFT_ADD_TERMS; i++) {
                        if (terms[i] == -1) {
                            immediate = 0;
                            break;
                        }
                    }
                }
            } else {
                immediate = 1;
            }
        } else {
            immediate = 0;
        }
        break;

#if !SHC_VC6
#include "immediate_division_cases.inc"
#include "immediate_shift_cases.inc"
#endif

    // The AND cases and the XOR and OR cases have identical bodies and must
    // stay apart. Merged, VC4.1 has 140 bytes less than the original and VC6
    // 41.
    case IL_B_AND:
    case IL_A_AND:
        if ((parent->type & TY_BASE_MASK) == TY_SHORT && val >= 0 &&
            val <= 255) {
            immediate = 1;
            break;
        }
        if ((parent->type & TY_UNSIGNED) != 0) {
            if ((parent->type & TY_BASE_MASK) == TY_CHAR && val >= 0 &&
                val <= 255) {
                immediate = 1;
            }
        } else {
            if ((parent->type & TY_BASE_MASK) == TY_CHAR && val >= -128 &&
                val <= 127) {
                immediate = 1;
            }
        }
        break;

    case IL_B_XOR:
    case IL_B_OR:
    case IL_A_XOR:
    case IL_A_OR:
        if ((parent->type & TY_BASE_MASK) == TY_SHORT && val >= 0 &&
            val <= 255) {
            immediate = 1;
            break;
        }
        if ((parent->type & TY_UNSIGNED) != 0) {
            if ((parent->type & TY_BASE_MASK) == TY_CHAR && val >= 0 &&
                val <= 255) {
                immediate = 1;
            }
        } else {
            if ((parent->type & TY_BASE_MASK) == TY_CHAR && val >= -128 &&
                val <= 127) {
                immediate = 1;
            }
        }
        break;

#if SHC_VC6
#include "immediate_shift_cases.inc"
#else
    case IL_ASSIGN:
        if (parent->child->op == IL_B_QUALIFY) {
            return 1;
        }
        // R10 keeps a constant stored to an auto local in the store. Later
        // releases, and R10 for a register local, let it share a register
        // with the constant's other uses.
#if SHC_RELEASE == 5010
        if (parent->child->op == IL_ID && parent->child->symx > 0 &&
            g_symtab[parent->child->symx].sclass == SYM_AUTO) {
            return 1;
        }
#endif
        break;

    case IL_LT:
    case IL_LE:
    case IL_GT:
    case IL_GE:
        if ((parent->type & TY_UNSIGNED) == 0 && val == 0) {
            immediate = 1;
        }
        break;

    case IL_ARG:
        if (val >= -128 && val <= 127 &&
            argument_register_index(nth_operand(op_pos, parent)) <
                SHCMDL_GPR_ARG_LIMIT) {
            immediate = 1;
        }
        break;
#endif
    }
done:
    return immediate;
}

void SHC_CDECL assign_parameter_registers(void)
{
    lreg *param_lreg;
    const il_node *other_node SHCMDL_NATIVE_INIT(0);
#if SHC_RELEASE >= 5031
    const lreg_cell *gpr_clash;
#endif
    const lreg_cell *clash;
    int param_slot;
    int lreg_idx;
    const dutbl *web_head;
    il_node *param_node;
#if SHC_RELEASE == 5010
    unsigned char param_type;
#endif

    for (lreg_idx = 1; lreg_idx <= g_lreg_count; ++lreg_idx) {
        param_lreg = g_lreg_table[lreg_idx];
        if (param_lreg->pregno != 0 || param_lreg->set != LREG_WEB) {
            continue;
        }
        web_head = param_lreg->chain.web;
        param_node = web_head->node;
        if (web_head->kind == DU_DEFINITION) {
            param_node = param_node->duptr->links->node;
        }
        if (param_node->symx <= 0 ||
            (g_symtab[param_node->symx].sclass != SYM_PARAM &&
             g_symtab[param_node->symx].sclass != SYM_REG_PARAM)) {
            continue;
        }
        if (lreg_conflicts_with_call(param_lreg) != 0) {
            continue;
        }
        param_slot = parameter_register_index(param_node);
#if SHC_RELEASE == 5010
        if (SHCMDL_HAS_FLOAT_REGISTERS(g_cmn_info)) {
            param_type = param_node->type;
            if (((param_type & TY_BASE_MASK) != TY_DOUBLE &&
                 (param_type & TY_BASE_MASK) == TY_FLOAT)
                    ? g_float_arg_regs >= param_slot
                    : param_slot <= SHCMDL_GPR_ARG_REGS) {
                for (clash = g_lreg_table[lreg_idx]->clashed; clash != 0;
                     clash = clash->next) {
                    if (clash->lreg->pregno == param_slot) {
                        if (clash->lreg->set == LREG_WEB) {
                            other_node = clash->lreg->chain.web->node;
                        } else if (clash->lreg->set == LREG_EXPRESSION) {
                            other_node = clash->lreg->chain.data->uses->node;
                        }
                        if ((param_type & TY_BASE_MASK) == TY_FLOAT) {
                            if ((other_node->type & TY_BASE_MASK) == TY_FLOAT) {
                                break;
                            }
                        } else {
                            if ((other_node->type & TY_BASE_MASK) != TY_FLOAT) {
                                break;
                            }
                        }
                    }
                }
                if (clash == 0) {
                    g_lreg_table[lreg_idx]->pregno = (short)param_slot;
                }
            }
        } else {
            param_type = param_node->type;
            if (SHCMDL_SOFT_FLOAT_GPR_ARG(param_type) &&
                param_slot <= SHCMDL_GPR_ARG_REGS) {
                for (clash = g_lreg_table[lreg_idx]->clashed; clash != 0;
                     clash = clash->next) {
                    if (clash->lreg->pregno == param_slot) {
                        break;
                    }
                }
                if (clash == 0) {
                    g_lreg_table[lreg_idx]->pregno = (short)param_slot;
                }
            }
        }
#else
#if SHC_RELEASE >= 5031
        if ((g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0) {
#else
        if (!(SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info) ||
              g_cmn_info->cpu == SHCMDL_CPU_SH4)) {
            if (SHCMDL_SOFT_FLOAT_GPR_ARG(param_node->type) &&
                param_slot <= SHCMDL_GPR_ARG_REGS) {
                for (clash = g_lreg_table[lreg_idx]->clashed; clash != 0;
                     clash = clash->next) {
                    if (clash->lreg->pregno == param_slot) {
                        break;
                    }
                }
                if (clash == 0) {
                    g_lreg_table[lreg_idx]->pregno = (short)param_slot;
                }
            }
        } else {
#endif
            if ((g_cmn_info->cpu == SHCMDL_CPU_SH4 &&
                 ((param_node->type & TY_KIND_MASK) == TY_FLOATING
                      ? param_slot <= g_float_arg_regs
                      : param_slot <= SHCMDL_GPR_ARG_REGS)) ||
#if SHC_RELEASE >= 5031
                (((g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
                   (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0) ||
                  (g_cmn_info->cpu == SHCMDL_CPU_SH2 &&
                   (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0)) &&
                 (param_node->type & TY_BASE_MASK) != TY_DOUBLE &&
#else
                (g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
                 g_cmn_info->fpu_flags == SHCMDL_FPU_SH3E &&
                 (param_node->type & TY_BASE_MASK) != TY_DOUBLE &&
#endif
                 ((param_node->type & TY_BASE_MASK) == TY_FLOAT
                      ? param_slot <= g_float_arg_regs
                      : param_slot <= SHCMDL_GPR_ARG_REGS))) {
                for (clash = g_lreg_table[lreg_idx]->clashed; clash != 0;
                     clash = clash->next) {
                    if (clash->lreg->set == LREG_WEB) {
                        other_node = clash->lreg->chain.web->node;
                    } else if (clash->lreg->set == LREG_EXPRESSION) {
                        other_node = clash->lreg->chain.data->uses->node;
                    }
                    if (clash->lreg->pregno == param_slot) {
                        if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
                            if ((param_node->type & TY_KIND_MASK) ==
                                TY_FLOATING) {
                                if ((other_node->type & TY_KIND_MASK) ==
                                    TY_FLOATING) {
                                    break;
                                }
                            } else {
                                if ((other_node->type & TY_KIND_MASK) !=
                                    TY_FLOATING) {
                                    break;
                                }
                            }
                        } else {
                            if ((param_node->type & TY_BASE_MASK) == TY_FLOAT) {
                                if ((other_node->type & TY_BASE_MASK) ==
                                    TY_FLOAT) {
                                    break;
                                }
                            } else {
                                if ((other_node->type & TY_BASE_MASK) !=
                                    TY_FLOAT) {
                                    break;
                                }
                            }
                        }
                    } else if (clash->lreg->pregno != 0) {
                        if ((param_node->type & TY_BASE_MASK) == TY_DOUBLE &&
                            (other_node->type & TY_BASE_MASK) == TY_FLOAT &&
                            clash->lreg->pregno == param_slot + 1) {
                            break;
                        }
                        if ((param_node->type & TY_BASE_MASK) == TY_FLOAT &&
                            (other_node->type & TY_BASE_MASK) == TY_DOUBLE &&
                            clash->lreg->pregno == param_slot - 1) {
                            break;
                        }
                    }
                }
                if (clash == 0) {
                    g_lreg_table[lreg_idx]->pregno = (short)param_slot;
                }
            }
#if SHC_RELEASE >= 5031
        } else {
            if (SHCMDL_SOFT_FLOAT_GPR_ARG(param_node->type) &&
                param_slot <= SHCMDL_GPR_ARG_REGS) {
                for (gpr_clash = g_lreg_table[lreg_idx]->clashed;
                     gpr_clash != 0; gpr_clash = gpr_clash->next) {
                    if (gpr_clash->lreg->pregno == param_slot) {
                        break;
                    }
                }
                if (gpr_clash == 0) {
                    g_lreg_table[lreg_idx]->pregno = (short)param_slot;
                }
            }
#endif
        }
#endif
    }
}
