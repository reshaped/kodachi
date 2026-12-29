// A conditional delay slot runs on both paths. A second entry to a
// block would miss the instruction moved out of it.
#include "shcpep_branches.h"
#include "shcpep_crt.h"
#include "shcpep_delay.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

#if SHC_RELEASE == 5010
#define EXPANDS(rec)                                                           \
    ((g_driver_info->extra_assembler & SHCPEP_EXPAND_FLOAT_OPS) &&             \
     ((rec)->op == SHC_OP_FADD || (rec)->op == SHC_OP_FSUB ||                  \
      (rec)->op == SHC_OP_FMUL || (rec)->op == SHC_OP_FDIV))
#define R10_STOP(rec) (SHCPEP_R10_BARRIER(rec) || EXPANDS(rec))
#else
#define R10_STOP(rec) 0
#endif

// Failure ends the whole search without printing the closing trace.
#define REQUIRE_CLEAR_PATH(arm)                                                \
    do {                                                                       \
        cur = &(arm)->recs[0];                                                 \
        while (cur != 0) {                                                     \
            if (cur->op == SHC_OP_CASEJMP || cur->op == SHC_OP_CALL ||         \
                cur->op == SHC_OP_JSR || cur->op == SHC_OP_BSR ||              \
                cur->op == SHC_OP_BSRF || R10_STOP(cur)) {                     \
                return;                                                        \
            }                                                                  \
            disjoint = 0;                                                      \
            if (!compute_record_register_masks(cur)) {                         \
                disjoint = delay_slot_masks_disjoint();                        \
            }                                                                  \
            if (disjoint != 1) {                                               \
                return;                                                        \
            }                                                                  \
            cur = find_next_psd_record(arm, cur);                              \
        }                                                                      \
    } while (0)

void SHC_CDECL fill_cond_branch_slot_from_target(shcpep_node *block,
                                                 shcpep_psd *branch)
{
    shcpep_node *taken;
    shcpep_node *fall;
    shcpep_node *target;
    shcpep_node *join;
    shcpep_psd *last;
    shcpep_psd *candidate;
    shcpep_psd *cur;
    short label;
    short join_label;
    char disjoint;

    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_fmt_cond_slot_start);
    }
    CLEAR_REGISTER_MASK(g_branch_use_mask);
    CLEAR_REGISTER_MASK(g_branch_def_mask);
    if (branch == 0 ||
        (branch->op != SHC_OP_JUMPT && branch->op != SHC_OP_JUMPF) ||
        branch->u1.ea1 == 0 || branch->u1.ea1->labels == 0 ||
        branch->u1.ea1->labels->lab0 == 0) {
        goto done;
    }

    // The branch reads T in SR and changes PC. With no scratch
    // register the signed conversion of tmp gives -1 and adds no bit.
    ADD_FIXED_REGISTER(g_branch_use_mask, SHC_REG_SR);
    ADD_FIXED_REGISTER(g_branch_use_mask, SHC_REG_PC);
    ADD_FIXED_REGISTER(g_branch_def_mask, SHC_REG_PC);
    ADD_REGISTER(g_branch_use_mask, (signed char)branch->tmp);
    ADD_REGISTER(g_branch_def_mask, (signed char)branch->tmp);

    label = branch->u1.ea1->labels->lab0;
    fall = find_next_nonempty_block(block);
    if (fall == 0 || fall->labno != 0) {
        goto done;
    }
    target = find_next_nonempty_block(fall);
    if (target == 0 || target->labno != label) {
        goto done;
    }
    g_current_symbol = find_label_symbol(label);
    if (g_current_symbol != 0 && g_current_symbol->ref_count != 1) {
        return;
    }

    // A jump over the taken arm puts the first common instruction
    // one block beyond the branch's target.
    taken = 0;
    // With the assignment inside the test, VC4.1 in R10, R26, R32 and R01
    // compares the label with the register just cleared for taken. As a
    // statement of its own, the assignment gives a TEST of the label instead.
    // R28, R03 and VC6 build either.
    if ((join_label = fall->target_labno) != 0) {
        join = find_next_nonempty_block(target);
        if (join == 0 || join->labno != join_label ||
            target->target_labno != 0) {
            return;
        }
        last = find_block_final_record(fall);
        g_current_symbol = find_label_symbol(join_label);
        if ((last->op == SHC_OP_JUMP || last->op == SHC_OP_JUMPT) &&
            g_current_symbol != 0 && g_current_symbol->ref_count == 1) {
            taken = target;
            target = join;
            label = join_label;
        } else if (SHCPEP_ENDS_NODE(last->op)) {
            return;
        }
    }
    g_current_symbol = find_label_symbol(label);
    if (g_current_symbol == 0 || g_current_symbol->ref_count != 1 ||
        g_current_symbol->def_record == 0) {
        goto done;
    }
    candidate =
        find_slot_candidate_after_label(target, g_current_symbol->def_record);
    if (candidate == 0) {
        goto done;
    }
    disjoint = 0;
    if (!compute_record_register_masks(candidate)) {
        disjoint = delay_slot_masks_disjoint();
    }
#if defined(SHC_SATURN) || defined(SHC_SF3)
    if (shcpep_slot_no_stack() != 0 && shcpep_slot_is_frame_access(candidate)) {
        disjoint = 0;
    }
#endif
    if (disjoint == 1) {
        // The branch is clear. Keep the candidate in the branch masks
        // while each record it would cross takes the common pair.
        COPY_REGISTER_MASK(g_branch_use_mask, g_common_use_mask);
        COPY_REGISTER_MASK(g_branch_def_mask, g_common_def_mask);
        REQUIRE_CLEAR_PATH(fall);
        if (taken != 0) {
            REQUIRE_CLEAR_PATH(taken);
        }

        move_record_into_branch_slot(candidate, block, branch);
        // branch now addresses the moved instruction.
        adjust_label_sptravel_for_moved_record(branch, target, taken);
    }
done:
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_fmt_cond_slot_end);
    }
}
