// Fill a branch's slot from the same block or from a common successor.
#include "shc_release.h"

#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
// In the R32 recipe VC4.1 needs the branch masks first. Otherwise
// it loads g_common_use_mask into ECX instead of g_branch_def_mask
// for both words of the second intersection.
#include "shcpep_delay.h"
#endif
#include "shcpep_alloc.h"
#include "shcpep_copy.h"
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_delay.h"
#include "shcpep_delay_masks.h"
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_state.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

#define SLOT_BRANCH(op)                                                        \
    (((op) >= SHC_OP_EXIT && (op) <= SHC_OP_JUMPF) || (op) == SHC_OP_RTE ||    \
     ((op) >= SHC_OP_BRA && (op) <= SHC_OP_RTS) || (op) == SHC_OP_BSRF ||      \
     (op) == SHC_OP_BRAF)
#define CONDITIONAL(op) ((op) == SHC_OP_JUMPT || (op) == SHC_OP_JUMPF)

#define BRANCH_BOTH(r)                                                         \
    {                                                                          \
        ADD_FIXED_REGISTER(g_branch_def_mask, r);                              \
        ADD_FIXED_REGISTER(g_branch_use_mask, r);                              \
    }
#define BRANCH_TEMP(rec)                                                       \
    {                                                                          \
        ADD_REGISTER(g_branch_def_mask, (signed char)(rec)->tmp);              \
        ADD_REGISTER(g_branch_use_mask, (signed char)(rec)->tmp);              \
    }

void SHC_CDECL fill_branch_delay_slots(shcpep_node *head)
{
    shcpep_node *block;
    shcpep_node *node;
    shcpep_psd *rec;
    shcpep_psd *candidate;
    int pos;
    short return_mode;
    char skip_target;

    // VC6 in R04 to R13 walks a copy of head. Walking head itself changes
    // 1250 or 1252 of the function's 1382 bytes.
    block = head;
    skip_target = 0;
#if !defined(_MSC_VER)
    // Only RETURN reads this after classification. GCC cannot
    // infer that on every route through the switch.
    return_mode = 0;
#endif
    while (block != 0) {
        node = block;
        while (node != 0) {
            rec = node->recs;
            for (pos = 1; pos < SHCPEP_NODE_CAPACITY + 1; rec++, pos++) {
                if (!SLOT_BRANCH(rec->op)) {
                    continue;
                }
                if (CONDITIONAL(rec->op) &&
                    g_driver_info->cpu == SHCPEP_CPU_SH1) {
                    break;
                }
                if (rec->op == SHC_OP_EXIT || rec->op == SHC_OP_RETURN) {
                    return_mode = classify_branch_rewrite_mode(rec);
                    if (return_mode == 0) {
                        break;
                    }
                }
                candidate = find_previous_slot_candidate(
                    block, find_previous_psd_record(block, rec));
                // The target search also needs this first candidate.
                // A jump that opens the block never tries its target.
                if (candidate == 0) {
                    continue;
                }
                if (g_stage_flags & SHCPEP_TRACE_DELAY) {
                    dump_node_list_debug(node);
                }
                CLEAR_REGISTER_MASK(g_branch_use_mask);
                CLEAR_REGISTER_MASK(g_branch_def_mask);
                // VC4.1 in R10 to R03 and VC6 in R04 to R13 retest the
                // candidate after clearing both masks.
                if (candidate != 0) {
                    // A PC-relative load would address a different literal.
                    BRANCH_BOTH(SHC_REG_PC);
                    switch (rec->op) {
                    case SHC_OP_CALL:
                        BRANCH_TEMP(rec);
                        BRANCH_BOTH(SHC_REG_PR);
                        break;
                    case SHC_OP_JSR:
                        ADD_REGISTER(g_branch_use_mask, rec->u1.ea1->base);
                        // Fall through.
                    case SHC_OP_BSR:
                    case SHC_OP_RTS:
                        BRANCH_BOTH(SHC_REG_PR);
                        break;
                    case SHC_OP_JMP:
                        ADD_REGISTER(g_branch_use_mask, rec->u1.ea1->base);
                        break;
                    case SHC_OP_EXIT:
                        add_epilogue_register_masks();
                        break;
                    case SHC_OP_RETURN:
                        if (return_mode < 2) {
                            add_epilogue_register_masks();
                        } else {
                            BRANCH_BOTH(SHC_REG_R1);
                        }
                        break;
                    case SHC_OP_JUMPT:
                    case SHC_OP_JUMPF:
                        // The instruction producing T must precede the jump.
                        // A slot filler must also clear that instruction.
                        if (accumulate_compare_test_record_masks(candidate)) {
                            candidate = find_previous_slot_candidate(
                                block,
                                find_previous_psd_record(block, candidate));
                            if (candidate == 0) {
                                fill_cond_branch_slot_from_target(block, rec);
                                pos++;
                                rec++;
                                continue;
                            }
                        }
                        ADD_FIXED_REGISTER(g_branch_use_mask, SHC_REG_SR);
                        // Fall through.
                    case SHC_OP_JUMP:
                        BRANCH_TEMP(rec);
                        break;
                    case SHC_OP_RTE:
                        BRANCH_BOTH(SHC_REG_SR);
                        break;
                    case SHC_OP_BSRF:
                    case SHC_OP_BRAF:
                        ADD_REGISTER(g_branch_use_mask, rec->u1.ea1->base);
                        break;
                    }
                    skip_target = select_delay_slot_record(block, candidate);
                }
                if (!skip_target && CONDITIONAL(rec->op)) {
                    fill_cond_branch_slot_from_target(block, rec);
                    // A branch displaced from the last slot now occupies
                    // a node of its own.
                    if (!CONDITIONAL(rec->op) && pos == SHCPEP_NODE_CAPACITY) {
                        node = node->next;
                    }
                    break;
                }
                if (g_stage_flags & SHCPEP_TRACE_DELAY) {
                    dump_node_list_debug(node);
                }
                if (SHCPEP_ENDS_NODE(rec->op)) {
                    break;
                }
            }
            node = node->next;
        }
        block = block->next_block;
    }
}

void SHC_CDECL add_epilogue_register_masks(void)
{
    const shcpep_func_aux *aux;

    aux = &g_func_aux_table[g_cur_func_idx];
    // With no saves besides PR, even a large frame can give mode
    // 1. Omitting PR here then admits a filler that overwrites it
    // after the epilogue restores it.
    if (aux->exit_sp_adjust + aux->frame_size >= SHCPEP_ADD_IMMEDIATE_LIMIT) {
        BRANCH_BOTH(SHC_REG_R1);
        BRANCH_BOTH(SHC_REG_SP);
        BRANCH_BOTH(SHCPEP_REG_MEMORY);
    } else {
        if (aux->exit_sp_adjust + aux->frame_size != 0) {
            BRANCH_BOTH(SHC_REG_SP);
            BRANCH_BOTH(SHCPEP_REG_MEMORY);
        }
        if (!(aux->flags & SHCPEP_OMIT_PR_SAVE)) {
            BRANCH_BOTH(SHC_REG_SP);
            BRANCH_BOTH(SHC_REG_PR);
        }
    }
    if (aux->mac_mask & SHCPEP_SAVE_MACL) {
        BRANCH_BOTH(SHC_REG_SP);
        BRANCH_BOTH(SHC_REG_MACL);
    }
    if (aux->sys_mask & SHCPEP_SAVE_FPUL) {
        BRANCH_BOTH(SHC_REG_SP);
        BRANCH_BOTH(SHC_REG_FPUL);
    }
    if (aux->sys_mask & SHCPEP_SAVE_FPSCR) {
        BRANCH_BOTH(SHC_REG_SP);
        BRANCH_BOTH(SHC_REG_FPSCR);
    }
}

short SHC_CDECL classify_branch_rewrite_mode(shcpep_psd *rec)
{
    short count;
#if SHC_VC6
    short flags;
#endif
    const shcpep_func_aux *aux;

    count = count_function_saved_registers();
    switch (rec->op) {
    case SHC_OP_RETURN:
        if (count > 1) {
            return count;
        }
        // Fall through.
    case SHC_OP_EXIT:
        aux = &g_func_aux_table[g_cur_func_idx];
#if SHC_VC6
        // VC6 in R04 to R13 tests the two fields separately. A single mask
        // removes the copy to ESI and one branch.
        flags = aux->flags;
        if (!(flags & SHCPEP_AUX_TRAPA_EXIT) && !(flags & SHCPEP_AUX_SP_KIND)) {
            if (count == 0 && (!(flags & SHCPEP_OMIT_PR_SAVE) ||
                               aux->exit_sp_adjust + aux->frame_size == 0)) {
                count = 1;
                break;
            }
        }
        count = 0;
        break;
#else
        // The originals return 0 from both tests. In R10 to R03, the
        // combined test makes VC4.1's function four bytes shorter.
        if (!(aux->flags & (SHCPEP_AUX_TRAPA_EXIT | SHCPEP_AUX_SP_KIND))) {
            if (count == 0 && (!(aux->flags & SHCPEP_OMIT_PR_SAVE) ||
                               aux->exit_sp_adjust + aux->frame_size == 0)) {
                return 1;
            }
            return 0;
        }
        return 0;
#endif
    }
    return count;
}

char SHC_CDECL select_delay_slot_record(shcpep_node *block,
                                        shcpep_psd *candidate)
{
    char disjoint;
    shcpep_psd *branch;

    disjoint = 0;
    while (candidate != 0) {
        if (is_register_scan_barrier(candidate)) {
            break;
        }
#if SHC_RELEASE == 5010
        if ((g_driver_info->extra_assembler & SHCPEP_EXPAND_FLOAT_OPS) &&
            (candidate->op == SHC_OP_FADD || candidate->op == SHC_OP_FSUB ||
             candidate->op == SHC_OP_FMUL || candidate->op == SHC_OP_FDIV)) {
            break;
        }
#endif
        CLEAR_REGISTER_MASK(g_common_use_mask);
        CLEAR_REGISTER_MASK(g_common_def_mask);
        switch (candidate->op) {
        case SHC_OP_TRAPA:
            USE_FIXED(SHC_REG_PC);
            break;
        case SHC_OP_FMAC:
            USE_FIXED(SHC_REG_FR0);
#if SHC_RELEASE >= 5026
            USE_FIXED(SHC_REG_FPSCR);
#endif
            break;
        case SHC_OP_MOV_LOC:
            MACRO_FIXED(candidate, SHC_REG_R0);
            MACRO_TEMP(candidate);
            // Fall through.
        case SHC_OP_MOVA_LC:
            MACRO_FIXED(candidate, SHC_REG_SP);
            break;
        case SHC_OP_MOVA_PC:
        case SHC_OP_MOVI:
            MACRO_FIXED(candidate, SHC_REG_PC);
            break;
        case SHC_OP_FMOV_IMM:
            if (candidate->tmp == SHC_REG_R0) {
                USE_FIXED(SHC_REG_R0);
                USE_FIXED(SHCPEP_REG_MEMORY);
            } else {
                USE_FIXED(SHC_REG_FPUL);
            }
            break;
        case SHC_OP_MOVA_FC:
            if (macro_record_references_register(candidate, SHC_REG_PC)) {
                USE_FIXED(SHC_REG_PC);
            }
            MACRO_TEMP(candidate);
            break;
#if SHC_RELEASE >= 5026
        case SHC_OP_FPRSET:
            if (macro_record_references_register(candidate,
                                                 candidate->u1.ea1->base)) {
#if SHC_RELEASE >= 5031
                DEF_REGISTER(candidate->u1.ea1->base);
#endif
                USE_REGISTER(candidate->u1.ea1->base);
            }
#if SHC_RELEASE >= 5031
            if (macro_record_references_register(candidate,
                                                 candidate->u2.ea2->base)) {
                WRITE_REGISTER(candidate->u2.ea2->base);
            }
#endif
            if (macro_record_changes_register(candidate, SHC_REG_FPSCR)) {
                DEF_FIXED(SHC_REG_FPSCR);
            }
#if SHC_RELEASE >= 5031
            USE_FIXED(SHC_REG_FV0);
            USE_FIXED(SHC_REG_FV4);
            USE_FIXED(SHC_REG_FV8);
            USE_FIXED(SHC_REG_FV12);
            DEF_FIXED(SHC_REG_FV0);
            DEF_FIXED(SHC_REG_FV4);
            DEF_FIXED(SHC_REG_FV8);
            DEF_FIXED(SHC_REG_FV12);
#endif
            break;
        case SHC_OP_EXTLD:
#if SHC_RELEASE >= 5111
            // EXTLD and EXTST cannot fill a slot. From R11, earlier
            // candidates also have to clear their operands.
            if (macro_record_references_register(candidate,
                                                 candidate->u1.ea1->base)) {
                WRITE_REGISTER(candidate->u1.ea1->base);
            }
            if (macro_record_changes_register(candidate,
                                              candidate->u2.ea2->base)) {
                DEF_REGISTER(candidate->u2.ea2->base);
            }
            if (IS_MEMORY_MODE(SHC_EA_MODE(candidate->u1.ea1))) {
                USE_FIXED(SHCPEP_REG_MEMORY);
            }
            if (macro_record_references_register(candidate, SHC_REG_FPSCR)) {
                USE_FIXED(SHC_REG_FPSCR);
            }
            if (macro_record_changes_register(candidate, SHC_REG_FPSCR)) {
                DEF_FIXED(SHC_REG_FPSCR);
            }
            break;
#endif
        case SHC_OP_EXTST:
#if SHC_RELEASE >= 5111
            if (macro_record_references_register(candidate,
                                                 candidate->u1.ea1->base)) {
                USE_REGISTER(candidate->u1.ea1->base);
            }
            if (macro_record_references_register(candidate,
                                                 candidate->u2.ea2->base)) {
                USE_REGISTER(candidate->u2.ea2->base);
            }
            if (IS_MEMORY_MODE(SHC_EA_MODE(candidate->u2.ea2))) {
                DEF_FIXED(SHCPEP_REG_MEMORY);
            }
#endif
            if (macro_record_references_register(candidate, SHC_REG_FPSCR)) {
                USE_FIXED(SHC_REG_FPSCR);
            }
            if (macro_record_changes_register(candidate, SHC_REG_FPSCR)) {
                DEF_FIXED(SHC_REG_FPSCR);
            }
            break;
        case SHC_OP_FMOV:
        case SHC_OP_FLDI0:
        case SHC_OP_FLDI1:
        case SHC_OP_FCNVDS:
        case SHC_OP_FCNVSD:
        case SHC_OP_FADD:
        case SHC_OP_FSUB:
        case SHC_OP_FMUL:
        case SHC_OP_FDIV:
        case SHC_OP_FCMP_EQ:
        case SHC_OP_FCMP_GT:
        case SHC_OP_FNEG:
        case SHC_OP_FABS:
        case SHC_OP_FSQRT:
        case SHC_OP_FIPR:
        case SHC_OP_FTRV:
        case SHC_OP_FLOAT:
        case SHC_OP_FTRC:
        case SHC_OP_FSCA:
        case SHC_OP_FSRRA:
            USE_FIXED(SHC_REG_FPSCR);
            break;
#endif
        }
#if SHC_RELEASE >= 5026
        if (candidate->op != SHC_OP_FPRSET && candidate->op != SHC_OP_EXTLD &&
            candidate->op != SHC_OP_EXTST)
#endif
        {
            if (candidate->u1.ea1) {
                accumulate_operand_register_masks(candidate, 1);
                if (candidate->op != SHC_OP_FMOV_IMM &&
                    record_has_memory_source(candidate)) {
                    USE_FIXED(SHCPEP_REG_MEMORY);
                }
                if (candidate->op == SHC_OP_TAS) {
                    DEF_FIXED(SHCPEP_REG_MEMORY);
                }
            }
            if (candidate->u2.ea2) {
                accumulate_operand_register_masks(candidate, 2);
                if (candidate->op == SHC_OP_TST &&
                    SHC_EA_MODE(candidate->u2.ea2) == SHC_EA_GBR_INDEXED) {
                    USE_FIXED(SHCPEP_REG_MEMORY);
                } else if (SHC_EA_MODE(candidate->u2.ea2) != SHC_EA_POSTINC &&
                           IS_MEMORY_MODE(SHC_EA_MODE(candidate->u2.ea2))) {
                    WRITE_FIXED(SHCPEP_REG_MEMORY);
                }
            }
        }
        accumulate_special_register_masks(candidate);
        disjoint = delay_slot_masks_disjoint();
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (disjoint == 1 && shcpep_slot_no_stack() != 0 &&
            shcpep_slot_is_frame_access(candidate)) {
            if (shcpep_slot_no_stack() == 2) {
                return 0;
            }
            disjoint = 0;
        }
#endif
        if (disjoint == 1 && candidate->op != SHC_OP_PREF
#if SHC_RELEASE >= 5026
            && candidate->op != SHC_OP_EXTLD && candidate->op != SHC_OP_EXTST
#endif
        ) {
            if (
#if SHC_RELEASE == 5010
                g_driver_info->cpu == SHCPEP_CPU_SH4 &&
#endif
                (g_driver_info->extra_assembler & SHCPEP_NOP_AFTER_R0_COPY)) {
                // SHCASM inserts the NOP only outside a slot. A copy
                // into R0 ahead of a conditional jump ends the search.
                if ((candidate->op == SHC_OP_MOV &&
                     SHC_EA_MODE(candidate->u1.ea1) == SHC_EA_REG &&
                     SHC_EA_MODE(candidate->u2.ea2) == SHC_EA_REG &&
                     candidate->u2.ea2->base == SHC_REG_R0) ||
                    (candidate->op == SHC_OP_MOVA_LC &&
                     SHC_EA_MODE(candidate->u2.ea2) == SHC_EA_REG &&
                     candidate->u2.ea2->base == SHC_REG_R0)) {
                    branch = find_next_psd_record(block, candidate);
                    while (branch != 0) {
                        if (CONDITIONAL(branch->op)) {
                            break;
                        }
                        branch = find_next_psd_record(block, branch);
                    }
                    if (branch != 0) {
                        break;
                    }
                }
            }
            candidate->flg |= SHCPEP_IN_DELAY_SLOT;
            branch = find_next_psd_record(block, candidate);
            while (branch != 0) {
                if (SLOT_BRANCH(branch->op)) {
                    if (CONDITIONAL(branch->op)) {
                        branch->misc |= SHCPEP_HAS_DELAY_SLOT;
                    }
                    break;
                }
                branch = find_next_psd_record(block, branch);
            }
            break;
        }

        // The next candidate must cross the whole expansion.
        if (candidate->op == SHC_OP_MOV_LOC ||
            candidate->op == SHC_OP_MOVA_LC) {
            USE_FIXED(SHC_REG_PC);
        } else if (candidate->op == SHC_OP_FMOV_IMM) {
            USE_FIXED(SHC_REG_PC);
            WRITE_REGISTER((signed char)candidate->tmp);
            if (candidate->tmp != SHC_REG_R0) {
                USE_FIXED(SHCPEP_REG_MEMORY);
                DEF_FIXED(SHC_REG_FPUL);
            }
        }
        g_branch_def_mask[0] |= g_common_def_mask[0];
        g_branch_def_mask[1] |= g_common_def_mask[1];
        g_branch_use_mask[0] |= g_common_use_mask[0];
        g_branch_use_mask[1] |= g_common_use_mask[1];
        candidate = find_previous_slot_candidate(
            block, find_previous_psd_record(block, candidate));
    }
    return disjoint;
}

short SHC_CDECL count_function_saved_registers(void)
{
    short saved;
    signed char bit;
    const shcpep_func_aux *aux;

    saved = 0;
    aux = &g_func_aux_table[g_cur_func_idx];
    // The originals load each mask with MOVSX. Without the casts, both
    // compilers clear a register and move the mask into it. That makes
    // the function 8 bytes longer under VC4.1 and 5 under VC6.
    for (bit = 0; bit < 16; bit++) {
        if ((short)aux->gpr_mask & (1 << bit)) {
            saved++;
        }
    }
    for (bit = 0; bit < 2; bit++) {
        if ((signed char)aux->mac_mask & (1 << bit)) {
            saved++;
        }
    }
    for (bit = 0; bit < 16; bit++) {
        if ((short)aux->fpr_mask & (1 << bit)) {
            saved++;
        }
    }
    for (bit = 0; bit < 2; bit++) {
        if ((signed char)aux->sys_mask & (1 << bit)) {
            saved++;
        }
    }
    return saved;
}

char SHC_CDECL delay_slot_masks_disjoint(void)
{
    char clear;

    clear = 0;
    if (!REG_MASK_INTERSECT(g_common_def_mask, g_branch_use_mask) &&
        !REG_MASK_INTERSECT(g_common_use_mask, g_branch_def_mask)) {
        clear = 1;
    }
    return clear;
}

char SHC_CDECL accumulate_compare_test_record_masks(shcpep_psd *rec)
{
    char matched;

    matched = 0;
    if ((rec->op >= SHC_OP_CMP_EQ && rec->op <= SHC_OP_CMP_STR) ||
        rec->op == SHC_OP_TST || rec->op == SHC_OP_DT ||
        rec->op == SHC_OP_FCMP_EQ || rec->op == SHC_OP_FCMP_GT ||
        rec->op == SHC_OP_FTST_NAN) {
        matched = 1;
        ADD_FIXED_REGISTER(g_branch_use_mask, SHC_REG_SR);
        ADD_FIXED_REGISTER(g_branch_def_mask, SHC_REG_SR);
        switch (rec->op) {
        case SHC_OP_TST:
            if (SHC_EA_MODE(rec->u2.ea2) == SHC_EA_GBR_INDEXED) {
                ADD_FIXED_REGISTER(g_branch_use_mask, SHC_REG_GBR);
                ADD_REGISTER(g_branch_use_mask, rec->u2.ea2->index);
                ADD_FIXED_REGISTER(g_branch_use_mask, SHCPEP_REG_MEMORY);
            }
            // Fall through.
        case SHC_OP_CMP_EQ:
        case SHC_OP_CMP_HS:
        case SHC_OP_CMP_GE:
        case SHC_OP_CMP_HI:
        case SHC_OP_CMP_GT:
        case SHC_OP_CMP_STR:
        case SHC_OP_FCMP_EQ:
        case SHC_OP_FCMP_GT:
            if (rec->u2.ea2 && SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG) {
                ADD_REGISTER(g_branch_use_mask, rec->u2.ea2->base);
            }
            // Fall through.
        case SHC_OP_CMP_PZ:
        case SHC_OP_CMP_PL:
        case SHC_OP_FTST_NAN:
            if (rec->u1.ea1 && SHC_EA_MODE(rec->u1.ea1) == SHC_EA_REG) {
                ADD_REGISTER(g_branch_use_mask, rec->u1.ea1->base);
            }
            break;
        case SHC_OP_DT:
            if (rec->u1.ea1 && SHC_EA_MODE(rec->u1.ea1) == SHC_EA_REG) {
                ADD_REGISTER(g_branch_use_mask, rec->u1.ea1->base);
                ADD_REGISTER(g_branch_def_mask, rec->u1.ea1->base);
            }
            break;
        }
    }
    return matched;
}

void SHC_CDECL move_record_into_branch_slot(shcpep_psd *source,
                                            shcpep_node *block,
                                            shcpep_psd *branch)
{
    shcpep_psd *rec;
    shcpep_psd *next;
    int pos;

    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_fmt_mvcode_start);
    }
    if (source != 0 && block != 0 && branch != 0) {
        while (block->next != 0) {
            block = block->next;
        }
        rec = block->recs;
        for (pos = 0; pos < SHCPEP_NODE_CAPACITY; pos++, rec++) {
            // VC4.1 in R10 to R03 tests EAX for zero here even though rec
            // points into the node.
            if (rec == 0 || rec == branch) {
                break;
            }
        }
        if (pos < SHCPEP_LAST_SLOT) {
            next = branch + 1;
        } else {
            block->next = alloc_zeroed_flushing_blocks(sizeof(*block));
            next = block->next->recs;
        }
        if (next->op == SHC_OP_DUMMY) {
            copy_psd_record(branch, next);
            copy_psd_record(source, branch);
            delete_psd_record(source);
            branch->flg |= SHCPEP_IN_DELAY_SLOT;
            next->misc |= SHCPEP_HAS_DELAY_SLOT;
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_fmt_mvcode_end);
    }
}

void SHC_CDECL adjust_label_sptravel_for_moved_record(shcpep_psd *moved,
                                                      shcpep_node *target,
                                                      shcpep_node *extra)
{
    int bytes;
    shcpep_psd *label;

    bytes = 0;
    if (moved == 0) {
        return;
    }
    switch (moved->op) {
    case SHC_OP_PROGRAM:
    case SHC_OP_ASM:
    case SHC_OP_CASEJMP:
    case SHC_OP_CTBL:
    case SHC_OP_CENT:
    case SHC_OP_LINE:
    case SHC_OP_MOV_LOC:
    case SHC_OP_MOVA_LC:
        break;
    case SHC_OP_ADD:
        if (SHC_EA_MODE(moved->u2.ea2) == SHC_EA_REG &&
            moved->u2.ea2->base == SHC_REG_SP &&
            SHC_EA_MODE(moved->u1.ea1) == SHC_EA_IMMEDIATE) {
            bytes = -moved->u1.ea1->disp;
        }
        break;
    default:
        if (moved->u1.ea1 && SHC_EA_MODE(moved->u1.ea1) == SHC_EA_POSTINC &&
            moved->u1.ea1->base == SHC_REG_SP) {
            bytes = -psd_operand_size_bytes(moved);
        }
        if (moved->u2.ea2) {
            if (SHC_EA_MODE(moved->u2.ea2) == SHC_EA_PREDEC &&
                moved->u2.ea2->base == SHC_REG_SP) {
                bytes += psd_operand_size_bytes(moved);
            }
            if (SHC_EA_MODE(moved->u2.ea2) == SHC_EA_POSTINC &&
                moved->u2.ea2->base == SHC_REG_SP) {
                bytes -= psd_operand_size_bytes(moved);
            }
        }
        break;
    }
    if (bytes != 0 && target != 0) {
        label = target->recs;
        if (label->op >= SHC_OP_LABEL && label->op <= SHC_OP_DLABEL) {
            label->sp_travel += bytes;
        }
        if (extra && target != extra) {
            label = extra->recs;
            if (label->op >= SHC_OP_LABEL && label->op <= SHC_OP_DLABEL) {
                label->sp_travel += bytes;
            }
        }
    }
}
