// record_call_registers, which tells SHCPEP what a call leaves in use. Only R03
// and later have it.
#include "shcgen_call.h"
#include "shcgen_frame.h"
#include "shcgen_memory.h"
#include "shcgen_reg_choice.h"
#include "shcgen_tree.h"

// Of a call's busy registers, the ones reg_mask takes: R8 to R15 and FR12 to
// FR15. A callee preserves them when the request's extra_reg is 8.
#define CALL_BUSY_MASK 0xf000ff00U
// A mask of both banks's GPRs.
#define CALL_GPR_MASK 0xffff

void SHC_CDECL record_call_registers(shcgen_node *node, shcgen_node *callee)
{
    shcgen_call_record *record;
    // VC4.1 builds R03's original only with the flags and the mask in a struct.
    // With two locals, 9 of the function's 1099 bytes differ. No count of names
    // above the function makes it match. VC6 builds the later originals from
    // either.
    struct {
        unsigned int flags;
        unsigned int mask;
    } state;
#if SHC_RELEASE < 5104
    shcgen_node *args;
    short gpr;
    short fpr;
    int i;

    args = SHCGEN_SECOND_CHILD(node);
    gpr = 0;
    fpr = 0;
#endif
    state.flags = 0;
    g_current_aux_record->call_count++;
    record = (shcgen_call_record *)alloc_zeroed(sizeof(shcgen_call_record));
    if (g_last_call_record == 0) {
        g_current_aux_record->calls = record;
    } else {
        g_last_call_record->next = record;
    }
    g_last_call_record = record;
    record->next = 0;

    if ((SHCGEN_RESULT_EA(callee->desc)->type & SHC_EA_MODE_MASK) ==
            SHCGEN_EA_DIRECT_MEMORY ||
        (SHCGEN_RESULT_EA(callee->desc)->type & SHC_EA_MODE_MASK) ==
            SHC_EA_IMMEDIATE) {
        if (SHCGEN_SINGLE_CALL_LABEL(callee->desc)) {
            state.mask = SHCGEN_BOTH_BANKS(node->desc->busy_regs,
                                           node->desc->fbusy_regs) &
                         CALL_BUSY_MASK;
#if SHC_RELEASE < 5104
            // R03 adds each argument's target_regs and ftarget_regs to the
            // mask. The loop stops before E_ARG, the last child of the ARG
            // list.
            for (i = 1; i < count_operands(args); ++i) {
                gpr |= nth_operand(args, i)->desc->target_regs;
                fpr |= nth_operand(args, i)->desc->ftarget_regs;
            }
            state.mask |= SHCGEN_BOTH_BANKS(gpr, fpr);
#endif
            if (g_request->optimize != 0) {
                // With optimization on, the mask loses the REG table's
                // registers in g_lreg_gpr_mask and g_lreg_fpr_mask. The mask
                // then gains the registers of the logical registers live at
                // g_stmt_serial.
                //
                // VC6 builds R04 to R13's original only with the first arm:
                // 832 bytes, not 874, with the second. VC4.1 builds R03's only
                // with the second: 1092 bytes, not 1099, with the first.
#if SHC_VC6
                state.mask &=
                    ~SHCGEN_BOTH_BANKS(g_lreg_gpr_mask, g_lreg_fpr_mask);
#else
                state.mask &= (unsigned int)(int)(short)~g_lreg_gpr_mask &
                              ~((unsigned int)(int)g_lreg_fpr_mask << 16);
#endif
                state.mask |= live_lreg_mask(g_stmt_serial);
            }
            if (g_request->cpu == SHCGEN_CPU_SH4) {
                state.flags = SHCGEN_CALL_RECORD_SH4;
            }
            if (SHCGEN_FPU_LEVEL() == 0) {
                state.mask &= CALL_GPR_MASK;
            }
            g_last_call_record->flags = state.flags;
            g_last_call_record->reg_mask = state.mask;
            // The label comes from callee->desc->value, even where the
            // tests above read mem_ea or dest.
            g_last_call_record->label = callee->desc->value.labels != 0
                                            ? callee->desc->value.labels->lab0
                                            : 0;
        } else {
            g_last_call_record->flags = (unsigned int)-1;
            g_last_call_record->reg_mask = (unsigned int)-1;
            g_last_call_record->label = 0;
        }
    } else if (((SHCGEN_RESULT_EA(callee->desc)->type & SHC_EA_MODE_MASK) ==
                    SHC_EA_INDIRECT ||
                ((SHCGEN_RESULT_EA(callee->desc)->type & SHC_EA_MODE_MASK) ==
                     SHC_EA_DISP &&
                 SHCGEN_RESULT_EA(callee->desc)->disp == 0 &&
                 SHCGEN_RESULT_EA(callee->desc)->labels == 0)) &&
               SHCGEN_RESULT_EA(callee->desc)->base != SHCGEN_FRAME_BASE) {
        g_last_call_record->flags = (unsigned int)-1;
        g_last_call_record->reg_mask = (unsigned int)-1;
        g_last_call_record->label = 0;
    }
}
