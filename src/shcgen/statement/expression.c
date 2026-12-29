// One expression statement, from its tree to its instructions.
#include "shcgen_cache.h"
#include "shcgen_emit.h"
#include "shcgen_expr.h"
#include "shcgen_r0.h"
#include "shcgen_reg_file.h"
#include "shcgen_statement.h"
#include "shcgen_tree.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

void SHC_CDECL generate_statement_expression(shcgen_node *stmt,
                                             short true_label,
                                             short false_label)
{
    int used_gprs_before;
    int used_fprs_before;
    int count;
    int i;

    g_msg_filn = stmt->filn;
    g_msg_line = stmt->line;
    g_msg_listno = stmt->listno;
    g_sptravel = 0;
    g_stmt_serial++;
    // Until the statement ends, the bits of R0..R3 and FR0..FR3 in the two used
    // masks show its uses alone, for the free ranges below. Through a short
    // lvalue, VC4.1 and VC6 AND just the low byte, as the originals do.
    used_gprs_before = (short)g_used_gpr_mask;
    *(short *)&g_used_gpr_mask &= ~SHCGEN_SCRATCH_GPR_MASK;
    used_fprs_before = (short)g_used_fpr_mask;
    *(short *)&g_used_fpr_mask &= ~SHCGEN_SCRATCH_FPR_MASK;
    reset_r0_candidate();
    init_node_descriptors(stmt);
#if defined(SHC_SATURN) || defined(SHC_SF3)
    if (shcgen_r0var_statement(
            g_r0_candidate != 0 ? (int)g_r0_candidate->count : -1,
            g_r0_candidate != 0 ? (int)g_r0_candidate->symx : 0)) {
        g_r0_candidate = 0;
    }
#endif
    // g_r0_candidate is the variable this statement names most often as a or b
    // in *(a + b), count times. It stays the R0 candidate only if it has a
    // register, and the statement's indexed dereferences number fewer than
    // 3 * count - 1.
    if (g_r0_candidate != 0) {
        count = g_r0_candidate->count;
        if (count * 2 - 1 <= g_deref_total - count ||
            find_lreg_register(g_r0_candidate->lreg) < 0) {
            g_r0_candidate = 0;
        }
    }
    if (stmt->desc->usage == SHCGEN_USE_CONDITION) {
        stmt->desc->true_label = true_label;
        stmt->desc->false_label = false_label;
    }
    stmt->desc->busy_regs = g_var_gpr_mask;
    stmt->desc->fbusy_regs = g_var_fpr_mask;
    stmt->desc->frame_top = g_frame_end;
    g_stmt_pushed_operand = 0;
    for (i = 0; i < SHCGEN_CACHE_SLOTS; i++) {
        g_gpr_contents[i].flags &= (unsigned char)~SHCGEN_CACHE_IN_USE;
        g_fpr_contents[i].flags &= (unsigned char)~SHCGEN_CACHE_IN_USE;
    }
    g_content_hit = 0;
    g_stmt_invalidate_mask = 0;
    prepare_node(stmt);
    g_function_temp_regs |= stmt->desc->temp_regs;
    if (g_request->optimize != 0 && g_no_reg_ranges == 0) {
        if (g_r0_candidate != 0) {
            record_r0_candidate_use_serial();
        }
        update_free_ranges_after_statement((short)g_used_gpr_mask,
                                           g_gpr_contents);
        if (SHCGEN_FPU_LEVEL() != 0) {
            update_free_ranges_after_statement((short)g_used_fpr_mask,
                                               g_fpr_contents);
        }
    }
    // A kept candidate may take R0, so the cache forgets R0.
    if (g_r0_candidate != 0) {
        invalidate_register_contents(SHCGEN_R0_MASK);
    }
    // statement_reuses_register reads the mask from R11 on.
#if SHC_RELEASE >= 5111
    g_stmt_reused_regs = (short)stmt->desc->reused_regs;
#endif
    emit_node_code(stmt);
#if SHC_RELEASE >= 5111
    g_stmt_reused_regs = 0;
#endif
    invalidate_register_contents((short)g_stmt_invalidate_mask);
    free_node_descriptor_tree(stmt);
    g_used_gpr_mask |= used_gprs_before;
    g_used_fpr_mask |= used_fprs_before;
}
