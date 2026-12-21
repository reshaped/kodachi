#include "shcgen_addr.h"
#include "shcgen_call.h"
#include "shcgen_memory.h"
#include "shcgen_reg_choice.h"
#include "shcgen_template_plan.h"
#include "shcgen_tree.h"

// The registers a call may change, as a mask of both banks: R0..R7, FR0..FR3
// and the argument FRs.
#define VOLATILE_REGS(arg_frs)                                                 \
    (SHCGEN_CALL_GPRS | (SHCGEN_CALL_FPRS(arg_frs) << 16))

void SHC_CDECL save_register_arguments_clobbered_by_later_ones(
    shcgen_node *arg_list, int skip_last)
{
    short clobbered_fprs;
    int stack_cutoff;
    shcgen_node *arg;
    shcgen_ea *target;
    short clobbered_gprs;
    unsigned short reused_gprs;
    unsigned short filled_gprs;
    unsigned short filled_fprs;
    unsigned short reused_fprs;
    short param_count;
    int operand_count;

    // The originals keep the call in arg until the loop. They also read the
    // target masks below as shorts. As written, VC4.1 builds R26's function in
    // 584 bytes. Without arg here, it builds 587. With the masks unsigned in
    // the clobber test, it builds 599. With them unsigned for mask_to_register
    // and float_mask_to_register, it builds 593. As written, VC6 builds R04's
    // function in 590 bytes. Without arg, it builds 611. VC6 needs the int
    // casts in the VOLATILE_REGS test too. Without them, 8 bytes differ.
    arg = arg_list->parent;
    param_count = arg->call_param_count;
    operand_count = count_operands(arg_list);
    clobbered_gprs = 0;
    reused_gprs = 0;
    filled_gprs = 0;
    filled_fprs = 0;
    reused_fprs = 0;
    clobbered_fprs = 0;

    if (param_count != 0 && (arg->val3 & SHCGEN_CALL_LIMIT_ARGS) != 0) {
        stack_cutoff = operand_count - param_count;
    } else {
        stack_cutoff = 0;
    }
    // skip_last becomes the list position of the argument at hand. The loop
    // runs from the list's end to its front, against evaluation order, as
    // emit_call_node's pops do. So clobbered_gprs and clobbered_fprs hold the
    // temporaries of every argument evaluated after arg. The arguments that a
    // prototype limit puts on the stack are evaluated first and have no
    // targets. Their temporaries clobber no other argument's target, and the
    // loop stops above them. A skip_last of 1, as for trapa_svc, starts the
    // loop at the value for R0. The trap number after it is never kept, but
    // adds its temporaries and cache reads.
    //
    // VC4.1 builds the originals only with skip_last reused. With a separate
    // loop index, 12 of the function's 584 bytes differ in R26. No count of
    // names above the function makes it match. VC6 builds either.
    for (skip_last = operand_count - skip_last - 1; skip_last > stack_cutoff;
         skip_last--) {
        arg = nth_operand(arg_list, skip_last);
        if (arg == 0) {
            break;
        }
        clobbered_gprs |= arg->next->desc->temp_regs;
        reused_gprs |= arg->next->desc->reused_regs;
        clobbered_fprs |= arg->next->desc->ftemp_regs;
        reused_fprs |= arg->next->desc->freused_regs;
        // A later argument's cache reads don't make arg kept, but the register
        // a push works in spares them.
        if (((short)arg->desc->target_regs & clobbered_gprs) != 0 ||
            ((short)arg->desc->ftarget_regs & clobbered_fprs) != 0) {
            if ((arg->desc->value.type & SHC_EA_MODE_MASK) == 0 ||
                ((int)ea_register_mask(&arg->desc->value) &
                 (int)VOLATILE_REGS(g_request->extra_reg)) != 0) {
                // A value that uses a register a call may change can't wait in
                // dest. @(R0,Rn) is one, by its R0.
                arg->desc->eval_flags |= SHCGEN_PUSH_RESULT;
                plan_operand_transfer(
                    &arg->desc->value, &g_ea_push, SHCGEN_SLOT_TRANSFER, arg,
                    SHCGEN_MACRO_PUSH, (signed char)arg->type,
                    SHCGEN_BOTH_BANKS(arg_list->desc->busy_regs,
                                      arg_list->desc->fbusy_regs |
                                          reused_fprs) |
                        SHCGEN_GPRS_IN_BOTH(reused_gprs),
                    SHCGEN_BOTH_BANKS(reused_gprs, reused_fprs), arg);
            } else {
                // dest keeps the value, and SHCGEN_SKIP_DEST_MOVE stops the
                // move after evaluation. The register that emit_call_node's
                // load works in spares the targets of the arguments evaluated
                // after arg, which are filled before it.
                copy_ea_into(&arg->desc->dest, &arg->desc->value);
                arg->desc->emit_flags |= SHCGEN_SKIP_DEST_MOVE;
                target = alloc_zeroed(sizeof *target);
                if (arg->desc->ftarget_regs != 0) {
                    fill_ea(
                        target, SHC_EA_REG,
                        float_mask_to_register((short)arg->desc->ftarget_regs),
                        -1, 0, 0, 0);
                } else {
                    fill_ea(target, SHC_EA_REG,
                            mask_to_register((short)arg->desc->target_regs), -1,
                            0, 0, 0);
                }
                plan_operand_transfer(
                    &arg->desc->dest, target, SHCGEN_SLOT_ADDRESS, arg,
                    SHCGEN_MACRO_LOAD_REGISTER, (signed char)arg->type,
                    SHCGEN_BOTH_BANKS(arg_list->desc->busy_regs,
                                      arg_list->desc->fbusy_regs |
                                          filled_fprs) |
                        SHCGEN_GPRS_IN_BOTH(filled_gprs),
                    SHCGEN_BOTH_BANKS(filled_gprs, filled_fprs), arg);
                free_ea(target);
            }
        }
        filled_gprs |= arg->desc->target_regs;
        filled_fprs |= arg->desc->ftarget_regs;
    }
}
