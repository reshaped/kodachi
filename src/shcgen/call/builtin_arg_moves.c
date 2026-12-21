#include "shcgen_addr.h"
#include "shcgen_call.h"
#include "shcgen_frame.h"
#include "shcgen_reg_choice.h"
#include "shcgen_template_plan.h"
#include "shcgen_tree.h"

// The registers that the list holds busy and those whose cached values a later
// argument reads. VC4.1 builds R10 and R03 only with them joined in a local.
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5103)
#define BUSY_OR_REUSED busy_or_reused
#else
#define BUSY_OR_REUSED (list_busy | later_reused)
#endif

void SHC_CDECL move_builtin_arguments_clobbered_by_later_ones(shcgen_node *args)
{
    // VC4.1 gives these registers by their order. It builds each of R10 and
    // R03, R26, R28 and R01 only with an order of its own. Every other build
    // takes the last.
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5103)
    int pos;
    unsigned short initial_regs;
    unsigned short live_regs;
    unsigned short list_busy;
    int *list_low;
    shcgen_node *arg;
    int arg_low;
    unsigned short later_temp;
    unsigned short later_reused;
    unsigned short busy_or_reused;
    unsigned short source_regs;
    short new_reg;
#elif SHC_VC4 && SHC_RELEASE == 5026
    int pos;
    unsigned short initial_regs;
    int arg_low;
    int *list_low;
    shcgen_node *arg;
    unsigned short live_regs;
    unsigned short list_busy;
    unsigned short later_temp;
    unsigned short later_reused;
    unsigned short source_regs;
    short new_reg;
#elif SHC_VC4 && SHC_RELEASE == 5028
    unsigned short live_regs;
    shcgen_node *arg;
    unsigned short source_regs;
    short later_temp;
    int pos;
    int arg_low;
    unsigned short initial_regs;
    int *list_low;
    unsigned short list_busy;
    short new_reg;
    unsigned short later_reused;
#elif SHC_VC4 && SHC_RELEASE == 5101
    unsigned short live_regs;
    shcgen_node *arg;
    unsigned short source_regs;
    short later_temp;
    int pos;
    unsigned short initial_regs;
    unsigned short list_busy;
    short new_reg;
    unsigned short later_reused;
#else
    int pos;
    unsigned short initial_regs;
    shcgen_node *arg;
    unsigned short later_reused;
    unsigned short live_regs;
    short later_temp;
    unsigned short list_busy;
    unsigned short source_regs;
    short new_reg;
#endif

    // Evaluation passed busy_regs from argument to argument. Give each
    // argument the list's busy registers and the GPRs its value uses instead.
    // live_regs gathers those GPRs.
    list_busy = args->desc->busy_regs;
    live_regs = 0;
    for (arg = args->child; arg != 0 && arg->op != SHCGEN_IL_E_ARG;
         arg = arg->next) {
        initial_regs = (unsigned short)ea_register_mask(&arg->desc->value);
        live_regs |= initial_regs;
        arg->desc->busy_regs = (unsigned short)(list_busy | initial_regs);
    }

    // Walk back from the second to last argument, since nothing runs after the
    // last. Positions count from 1, and count_operands counts E_ARG too. The
    // later arguments' temporaries, later_temp, can overwrite this one's
    // value. Their cache reads, later_reused, only narrow the registers the
    // move can take.
    later_reused = 0;
    later_temp = 0;
    for (pos = count_operands(args) - 2;
         pos != 0 && (arg = nth_operand(args, pos)) != 0; pos--) {
        later_temp |= arg->next->desc->temp_regs;
        later_reused |= arg->next->desc->reused_regs;
        live_regs &= ~later_temp;
        source_regs = (unsigned short)ea_register_mask(&arg->desc->value);
        // Each compiler needs its form of
        // resolve_operand_register_conflicts's like test.
#if SHC_VC6
        if ((~((int)(short)g_var_gpr_mask | (short)SHCGEN_SP_MASK) &
             (short)source_regs & (short)later_temp) != 0) {
#else
        if (((short)(~g_var_gpr_mask & source_regs & later_temp) &
             SHCGEN_NON_SP_GPR_MASK) != 0) {
#endif
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5103)
            busy_or_reused = (unsigned short)(later_reused | list_busy);
#endif
            new_reg = choose_general_register(
                (int)(short)(BUSY_OR_REUSED | later_temp | live_regs),
                SHCGEN_SCRATCH_GPR_MASK, 0);
            if (new_reg == -1) {
                // The retry drops list_busy alone.
                new_reg = choose_general_register(
                    (int)(short)(later_reused | later_temp | live_regs),
                    SHCGEN_SCRATCH_GPR_MASK, 0);
            }
            if (new_reg == -1) {
                // With no register free, the value goes to a frame slot below
                // both frame_top and args's frame_low, which then counts
                // it. VC4.1 builds R10, R26, R28 and R03 only with the two
                // frame_lows held in locals.
                if (arg->desc->frame_top > args->desc->frame_low) {
                    arg->desc->frame_top = args->desc->frame_low;
                }
                allocate_temp_frame_slot(arg, SHCGEN_GPR_SLOT_BYTES,
                                         &arg->desc->dest);
#if SHC_VC4 && SHC_RELEASE != 5031 && SHC_RELEASE != 5032 && SHC_RELEASE != 5101
                arg_low = arg->desc->frame_low;
                list_low = &args->desc->frame_low;
                if (arg_low < *list_low) {
                    *list_low = arg_low;
                }
#else
                if (arg->desc->frame_low < args->desc->frame_low) {
                    args->desc->frame_low = arg->desc->frame_low;
                }
#endif
                arg->desc->opnd_class = SHCGEN_OPND_OTHER;
            } else {
                fill_ea(&arg->desc->dest, SHC_EA_REG, new_reg, -1, 0, 0, 0);
                arg->desc->busy_regs |= (unsigned short)(1U << new_reg);
                g_used_gpr_mask |= arg->desc->busy_regs;
                // As this argument's temporary, the register joins
                // later_temp for the arguments before it.
                arg->desc->temp_regs |= (unsigned short)(1U << new_reg);
                arg->desc->opnd_class = SHCGEN_OPND_TEMP;
            }
            // The destination avoids later_temp, but the registers the
            // transfer works in may not. The cache forgets each of those that
            // a later argument overwrites.
            plan_operand_transfer(
                &arg->desc->value, &arg->desc->dest, SHCGEN_SLOT_TRANSFER, arg,
                SHCGEN_MACRO_MOVE, (signed char)arg->type,
                SHCGEN_GPRS_IN_BOTH(live_regs | BUSY_OR_REUSED),
                SHCGEN_GPRS_IN_BOTH(later_reused | live_regs), arg);
            invalidate_slot_registers(arg, SHCGEN_SLOT_TRANSFER,
                                      (int)(short)later_temp);
            // The first loop set source_regs in busy_regs, so the XOR clears
            // them, even a bit that list_busy holds too.
            arg->desc->busy_regs ^= source_regs;
        }
    }
}
