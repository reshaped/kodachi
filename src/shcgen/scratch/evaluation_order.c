#include "shcgen_cache.h"
#include "shcgen_expr.h"
#include "shcgen_reg_choice.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

short SHC_CDECL try_evaluate_right_operand_first(shcgen_node *node,
                                                 shcgen_node *left,
                                                 shcgen_node *right)
{
    short swapped;
#if !SHC_VC6 && !(SHC_VC4 && (SHC_RELEASE == 5028 || SHC_RELEASE == 5101))
    unsigned short shared;
#endif

    swapped = 0;
    if ((node->desc->eval_flags & SHCGEN_HAS_SIDE_EFFECTS) == 0 &&
        node->op != SHCGEN_IL_ARG) {
        // An operand may not read from the cache a register the other operand
        // writes. reused_regs holds the reads. temp_regs and cached_regs hold
        // the writes. The first two tests take GPRs and the last two FPRs. The
        // fourth test compares left's freused_regs with right's freused_regs,
        // where the second compares left's reused_regs with right's
        // cached_regs.
        if ((right->desc->reused_regs &
             (left->desc->temp_regs | left->desc->cached_regs)) == 0 &&
            (left->desc->reused_regs &
             (right->desc->cached_regs | right->desc->temp_regs)) == 0 &&
            (right->desc->freused_regs &
             (left->desc->ftemp_regs | left->desc->fcached_regs)) == 0 &&
            (left->desc->freused_regs &
             (right->desc->ftemp_regs | right->desc->freused_regs)) == 0) {
            // The second test above leaves right's temp_regs and left's
            // reused_regs disjoint. This test therefore passes, and its else
            // arm, which marks left's reused registers cached, never runs.
            // VC6 builds R04 and later, and VC4.1 R28 and R01, only with the
            // overlap taken twice. VC4.1 builds the other releases only with
            // it kept in shared.
#if SHC_VC6 || (SHC_VC4 && (SHC_RELEASE == 5028 || SHC_RELEASE == 5101))
            if ((right->desc->temp_regs & left->desc->reused_regs) == 0 ||
                (right->desc->reused_regs &
                 (right->desc->temp_regs & left->desc->reused_regs)) != 0) {
#else
            shared = (unsigned short)(right->desc->temp_regs &
                                      left->desc->reused_regs);
            if (shared == 0 || (right->desc->reused_regs & shared) != 0) {
#endif
                // left's code, now second, writes its temporaries, so they
                // must not hold right's result.
                if (((int)(short)left->desc->temp_regs &
                     ea_register_mask(SHCGEN_RESULT_EA(right->desc))) == 0
#if SHC_RELEASE != 5010
                    // Where SH-4 code tracks FPSCR.PR per instruction, node
                    // and both operands must agree on it, and
                    // SHCGEN_FPSCR_PR_UNKNOWN blocks it.
                    && (!SHCGEN_TRACK_PR(g_request) ||
                        (node->desc->fpscr_pr == SHCGEN_FPSCR_PR_SINGLE &&
                         left->desc->fpscr_pr == SHCGEN_FPSCR_PR_SINGLE &&
                         right->desc->fpscr_pr == SHCGEN_FPSCR_PR_SINGLE) ||
                        (node->desc->fpscr_pr == SHCGEN_FPSCR_PR_DOUBLE &&
                         left->desc->fpscr_pr == SHCGEN_FPSCR_PR_DOUBLE &&
                         right->desc->fpscr_pr == SHCGEN_FPSCR_PR_DOUBLE))
#endif
                ) {
                    node->desc->eval_flags |= SHCGEN_RIGHT_FIRST;
#if defined(SHC_SF3)
                    if (SHCGEN_RIGHT_FIRST_DEFER()) {
                        SHCGEN_RIGHT_FIRST_PEND(left->desc->temp_regs &
                                                right->desc->cached_regs);
                    } else {
                        invalidate_register_contents(SHCGEN_GPRS_IN_BOTH(
                            left->desc->temp_regs & right->desc->cached_regs));
                    }
#else
                    invalidate_register_contents(SHCGEN_GPRS_IN_BOTH(
                        left->desc->temp_regs & right->desc->cached_regs));
#endif
                    swapped = 1;
                }
            } else {
                left->desc->cached_regs |= left->desc->reused_regs;
            }
        }
    }
    return swapped;
}
