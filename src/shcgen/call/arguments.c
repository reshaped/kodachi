#include "shcgen_cache.h"
#include "shcgen_call.h"
#include "shcgen_expr.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_move.h"
#include "shcgen_tree.h"

// Take arg's target register out of mask, if mask holds it. VC6 builds R04 and
// later only with the cast to short in the true arm. Without the cast,
// prepare_argument_list_node has 741 bytes, not 736.
#define RELEASE_TARGET(arg, mask)                                              \
    (mask) ^= (((mask) & (arg)->desc->target_regs) != 0                        \
                   ? (short)(arg)->desc->target_regs                           \
                   : 0)

void SHC_CDECL prepare_argument_list_node(shcgen_node *args)
{
    shcgen_node *call;
    shcgen_node *callee;
    shcgen_node *arg;
    shcgen_node *prev;
    shcgen_node_desc *desc;
    int pushed_bytes;
    int return_size;
    int value_bytes;
    unsigned short callee_regs;
    unsigned short saved_var_gpr_mask;
    unsigned short target_mask;

    call = args->parent;
    callee = call->child;
    pushed_bytes = 0;
    // A struct result with no value or dest gets a stack slot, which
    // emit_call_node reserves before the arguments. So does a double returned
    // through memory with no dest. return_size counts the slot of a struct
    // that is discarded or pushed, and of a double that is discarded. A
    // struct's slot of more than SHCGEN_MAX_SP_IMMEDIATE bytes is reserved
    // through template_move_regs[0], which spares the callee's registers.
    return_size = 0;
    value_bytes = node_value_size(call);
    if ((call->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT &&
        (call->desc->value.type & SHC_EA_MODE_MASK) == 0 &&
        (call->desc->dest.type & SHC_EA_MODE_MASK) == 0) {
        if (call->desc->usage == SHCGEN_USE_DISCARD ||
            (call->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
            if ((value_bytes & 3) != 0) {
                value_bytes = (value_bytes & ~3) + 4;
            }
            return_size = value_bytes;
        }
        if (return_size > SHCGEN_MAX_SP_IMMEDIATE) {
            // VC4.1 builds the releases up to R03 only with the register in a
            // local. Without it, R26's function has 733 bytes, not 744.
            short reg;
            desc = callee->desc;
            reg = choose_general_register(
                ea_register_mask(SHCGEN_RESULT_EA(desc)), 0, 0);
            call->desc->template_move_regs[0] = (signed char)reg;
        }
    } else if (SHCGEN_INDIRECT_DOUBLE(call) &&
               (call->desc->dest.type & SHC_EA_MODE_MASK) == 0 &&
               call->desc->usage == SHCGEN_USE_DISCARD) {
        return_size = value_bytes;
    }
    // Of R0..R3, each argument's busy registers hold just the callee's, until
    // one argument's temporaries take one of those.
    assign_argument_registers(args, 0);
    callee_regs = (unsigned short)(ea_register_mask(&callee->desc->value) &
                                   SHCGEN_SCRATCH_GPR_MASK);
    prev = args;
    for (arg = args->child; arg->op != SHCGEN_IL_E_ARG;
         prev = arg, arg = arg->next) {
        SHCGEN_BEGIN_OPERAND(arg->desc, prev->desc);
        SHCGEN_SIGNED_REG_MASK(arg->desc->busy_regs) =
            (short)((SHCGEN_SIGNED_REG_MASK(arg->desc->busy_regs) &
                     ~SHCGEN_SCRATCH_GPR_MASK) |
                    callee_regs);
        saved_var_gpr_mask = g_var_gpr_mask;
        desc = arg->desc;
        target_mask = desc->target_regs;
        // The argument may compute straight into its target unless need_regs
        // holds the target. The target then leaves busy_regs, and
        // g_var_gpr_mask until dispatch returns. need_regs holds the registers
        // of the variables named in this argument and in those evaluated after
        // it. It holds R4..R7 too where any of those holds an ordinary call, a
        // MAC builtin or trapa_svc.
        if (target_mask != 0 && (desc->need_regs & target_mask) == 0) {
            // desc is arg->desc, but both compilers build the originals only
            // with arg->desc read again. Through desc, 11 of VC4.1's 744 bytes
            // differ in R26. With VC6, 7 of 736 bytes differ.
            desc->pref_regs = target_mask;
            RELEASE_TARGET(arg, arg->desc->busy_regs);
            RELEASE_TARGET(arg, g_var_gpr_mask);
        }
        prepare_node(arg);
        // Where the list holds a call, an argument with a target drops its
        // cached values in both banks, since the call can overwrite those
        // registers.
        if ((arg->desc->target_regs != 0 || arg->desc->ftarget_regs != 0) &&
            (arg->desc->cached_regs != 0 || arg->desc->fcached_regs != 0) &&
            (args->desc->selection_flags & SHCGEN_HAS_NESTED_CALL) != 0) {
            invalidate_register_contents(SHCGEN_BOTH_BANKS(
                arg->desc->cached_regs, arg->desc->fcached_regs));
        }
        g_var_gpr_mask = saved_var_gpr_mask;
        if ((arg->desc->temp_regs & callee_regs) != 0) {
            callee_regs = 0;
        }
        if ((arg->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
            value_bytes = node_value_size(arg);
            if ((value_bytes & 3) != 0) {
                value_bytes = (value_bytes & ~3) + 4;
            }
            pushed_bytes += value_bytes;
        }
    }
    // pushed_bytes counts only the stack arguments. A value pushed here to
    // keep it is popped into its register before the call.
    save_register_arguments_clobbered_by_later_ones(args, 0);
    if (resolve_operand_register_conflicts(call, callee, args) != 0) {
        if (SHCGEN_EA_MODE_OR_NONE(callee->desc->mem_ea) != 0) {
            callee->desc->mem_ea->type |= SHCGEN_EA_ADDRESS;
        }
    }
    // Only a discarded result's slot is released after the call.
    if (call->desc->usage != SHCGEN_USE_DISCARD) {
        return_size = 0;
    }
#if SHC_RELEASE != 5010
    // Under SHCGEN_TRACK_PR a call is made with FPSCR.PR clear, and the callee
    // leaves it unknown.
    if (SHCGEN_TRACK_PR(g_request)) {
        if (g_fpscr_pr != SHCGEN_FPSCR_PR_SINGLE) {
            args->desc->mode_flags |= SHCGEN_SET_FPSCR_PR;
        }
        g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;
    }
#endif
    choose_call_registers(call, pushed_bytes, return_size);
}

// VC4.1 builds the releases up to R03 only with the count in a local of its
// own, and VC6 the later ones only with it in pushed_bytes throughout.
#if SHC_VC4
#define BYTES bytes
#else
#define BYTES pushed_bytes
#endif

void SHC_CDECL choose_call_registers(shcgen_node *call, int pushed_bytes,
                                     int return_size)
{
    shcgen_node *arg;
#if SHC_VC4
    int bytes;
#endif
    shcgen_node *arg_list;
    shcgen_node_desc *desc;
    shcgen_ea *callee_ea;
    short result_regs;
    int value_bytes;
    unsigned char ea_kind;
    // VC4.1 builds the originals only with each register chosen here held in
    // scratch before its store. With the stores made straight from
    // choose_general_register, the function has 535 bytes, not 547, in R26.
    // VC6 builds either.
    signed char scratch;

    result_regs = 0;
    arg_list = SHCGEN_SECOND_CHILD(call);
#if SHC_VC4
    bytes = pushed_bytes;
#endif
    // The recount takes every push flag, even that of a value kept for its
    // register, which emit_call_node pops before it releases the stack.
    // Counting one can only spend a scratch register.
    if (BYTES == -1) {
        BYTES = 0;
        for (arg = arg_list->child; arg->op != SHCGEN_IL_E_ARG;
             arg = arg->next) {
            if ((arg->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
                value_bytes = node_value_size(arg);
                if ((value_bytes & 3) != 0) {
                    value_bytes = (value_bytes & ~3) + 4;
                }
                BYTES += value_bytes;
            }
        }
    }
    desc = call->child->desc;
    callee_ea = SHCGEN_RESULT_EA(desc);
    if ((call->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
        SHCGEN_INDIRECT_DOUBLE(call)) {
        // template_move_regs[1] forms the result's pointer. A slot on top of
        // the stack, with no operand and no argument bytes above it, needs
        // none. There emit_call_node pushes R15 itself. template_move_regs[1]
        // reuses template_move_regs[0] if the callee's address doesn't use
        // that register. Otherwise template_move_regs[1] takes one that
        // spares the callee and the result.
        return_size += SHCGEN_RESULT_POINTER_BYTES;
        if ((call->desc->dest.type & SHC_EA_MODE_MASK) != 0 ||
            (call->desc->value.type & SHC_EA_MODE_MASK) != 0 || BYTES != 0) {
            if (call->desc->template_move_regs[0] != -1 &&
                (SHCGEN_REG_BIT(call->desc->template_move_regs[0]) &
                 ~ea_register_mask(callee_ea)) != 0) {
                call->desc->template_move_regs[1] =
                    call->desc->template_move_regs[0];
            } else {
                if ((call->desc->value.type & SHC_EA_MODE_MASK) != 0 &&
                    (call->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT) {
                    result_regs = (short)ea_register_mask(&call->desc->value);
                } else if ((call->desc->dest.type & SHC_EA_MODE_MASK) != 0) {
                    result_regs = (short)ea_register_mask(&call->desc->dest);
                }
                scratch = (signed char)choose_general_register(
                    ea_register_mask(callee_ea) | result_regs, 0, 0);
                call->desc->template_move_regs[1] = scratch;
            }
        }
    }
    ea_kind = (unsigned char)(callee_ea->type & SHC_EA_MODE_MASK);
    if (ea_kind != SHC_EA_INDIRECT &&
        (ea_kind != SHC_EA_DISP || callee_ea->disp != 0 ||
         callee_ea->labels != 0) &&
        arg_list->desc->template_regs[0] == -1) {
        scratch = (signed char)choose_general_register(SHCGEN_R0_MASK, 0, 0);
        arg_list->desc->template_regs[0] = scratch;
    }
#if SHC_RELEASE != 5010
    if ((arg_list->desc->mode_flags & SHCGEN_SET_FPSCR_PR) != 0) {
#if SHC_RELEASE >= 5103
        // From R03 on, the FPRSET's temporaries spare the callee's registers
        // and each other. Either may be template_regs[0] or R0.
        scratch = (signed char)choose_general_register(
            ea_register_mask(callee_ea), 0, 0);
        arg_list->desc->template_regs[2] = scratch;
        scratch = (signed char)choose_general_register(
            ea_register_mask(callee_ea) |
                SHCGEN_REG_BIT(arg_list->desc->template_regs[2]),
            0, 0);
#else
        // Before R03 they spare template_regs[0], R0 and each other, and in
        // R31 to R01 the callee's registers too.
        scratch = (signed char)choose_general_register(
#if SHC_RELEASE >= 5031
            ea_register_mask(callee_ea) |
#endif
                SHCGEN_REG_BIT(arg_list->desc->template_regs[0]) |
                SHCGEN_R0_MASK,
            0, 0);
        arg_list->desc->template_regs[2] = scratch;
        scratch = (signed char)choose_general_register(
#if SHC_RELEASE >= 5031
            ea_register_mask(callee_ea) |
#endif
                SHCGEN_REG_BIT(arg_list->desc->template_regs[0]) |
                SHCGEN_REG_BIT(arg_list->desc->template_regs[2]) |
                SHCGEN_R0_MASK,
            0, 0);
#endif
        arg_list->desc->template_regs[3] = scratch;
    }
#endif
    // A release past SHCGEN_MAX_SP_IMMEDIATE bytes reuses template_regs[0] for
    // template_regs[1]. Where template_regs[0] is -1, template_regs[1] takes a
    // register other than R0, which can hold the return value.
    if (return_size + BYTES > SHCGEN_MAX_SP_IMMEDIATE) {
        // The store of a new register goes through arg_list, as the originals
        // have it. Through desc, VC4.1's function has 543 bytes, not 547, in
        // R26. VC6's function has 560, not 561.
        desc = arg_list->desc;
        if (desc->template_regs[1] == -1) {
            if (desc->template_regs[0] != -1) {
                desc->template_regs[1] = desc->template_regs[0];
            } else {
                scratch =
                    (signed char)choose_general_register(SHCGEN_R0_MASK, 0, 0);
                arg_list->desc->template_regs[1] = scratch;
            }
        }
    }
}

// The first pair of argument FRs.
#define FR4_FR5_MASK (3 << SHCGEN_FIRST_ARG_FR)

void SHC_CDECL assign_argument_registers(shcgen_node *args, int skip)
{
    int operand_count;
    int stack_cutoff;
    shcgen_node *arg;
    unsigned short available_bit;
    unsigned short fpr_bit;
    unsigned short gpr_bit;
    unsigned short free_gprs;
    short free_fprs;
    short gprs_left;
    short fprs_left;
    // pair_mask is the pair, from FR4 and FR5 to FR14 and FR15. pair_step only
    // counts the six steps.
    unsigned short pair_mask;
    signed char pair_step;
#if !SHC_VC6
    signed char found_pair;
    shcgen_node_desc *arg_desc;
#endif
    shcgen_node *call;

    operand_count = count_operands(args);
    call = args->parent;
    if (call->call_param_count != 0 &&
        (call->val3 & SHCGEN_CALL_LIMIT_ARGS) != 0) {
        stack_cutoff = operand_count - call->call_param_count;
    } else {
        stack_cutoff = 0;
    }
    free_gprs = SHCGEN_ARG_GPR_MASK;
    gpr_bit = 1;
    gprs_left = SHCGEN_ARG_GPR_COUNT;
    free_fprs = (short)SHCGEN_ARG_FPR_MASK(g_request->extra_reg);
    fprs_left = (short)g_request->extra_reg;
    fpr_bit = 1;

    // skip changes from a count of skipped arguments to a 1-based list
    // position. operand_count counts E_ARG. The loop runs from the first
    // unskipped argument in C order down to the list's first child. The
    // prototype limit puts arguments at positions at or below stack_cutoff on
    // the stack.
    //
    // VC4.1 builds the originals only with skip reused. With a separate loop
    // variable, 32 of the function's 595 bytes differ in R26. No count of names
    // above the function makes it match. VC6 builds either.
    for (skip = operand_count - skip - 1; skip > 0; skip--) {
        arg = nth_operand(args, skip);
        if (arg == 0) {
            return;
        }
        if (skip > stack_cutoff) {
            // A hardware float takes no R. With no FR left, or in a call of
            // trapa_svc, the float goes on the stack.
            if (SHCGEN_LOAD_STORE_FLOAT(arg->type) &&
                args->desc->builtin != SHCGEN_BUILTIN_TRAPA_SVC &&
                fprs_left != 0) {
                // Nothing reads available_bit back. VC4.1 builds the releases
                // up to R03 only with the store. Without it, the function has
                // 600 bytes, not 595, in R26. VC6 builds the later ones either
                // way.
                while ((available_bit =
                            (unsigned short)(fpr_bit & free_fprs)) == 0) {
                    fpr_bit <<= 1;
                }
                arg->desc->ftarget_regs = fpr_bit;
                free_fprs ^= fpr_bit;
                fprs_left--;
                g_used_fpr_mask |= fpr_bit;
            } else if (((((arg->type & SHCGEN_TY_KIND_MASK) ==
                              SHCGEN_TY_INTEGER ||
                          (arg->type & SHCGEN_TY_BASE_MASK) ==
                              SHCGEN_TY_FLOAT ||
                          (arg->type & SHCGEN_TY_BASE_MASK) ==
                              SHCGEN_TY_POINTER) &&
                         !SHCGEN_LOAD_STORE_FLOAT(arg->type)) ||
                        (arg->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY ||
                        (arg->type & SHCGEN_TY_BASE_MASK) ==
                            SHCGEN_TY_FUNCTION) &&
                       gprs_left != 0) {
                while ((free_gprs & gpr_bit) == 0) {
                    gpr_bit <<= 1;
                }
                arg->desc->target_regs = gpr_bit;
                free_gprs ^= gpr_bit;
                gprs_left--;
                g_used_gpr_mask |= gpr_bit;
            } else {
#if SHC_VC6
                // VC6 builds R04 and later only with the pair taken inside the
                // search. VC4.1 builds the earlier releases only with the pair
                // taken through arg_desc after the search. Using arg->desc
                // instead changes 32 of R10's 480 bytes. No count of names
                // above the function makes it match.
                if (SHCGEN_LOAD_STORE_DOUBLE(arg->type) && fprs_left > 1) {
                    for (pair_step = SHC_REG_DR0, pair_mask = FR4_FR5_MASK;
                         pair_step <= SHC_REG_DR0 + 10; pair_step += 2) {
                        if ((SHCGEN_AVAILABLE_REGS(free_fprs) &
                             (int)(short)pair_mask) == 0) {
                            arg->desc->ftarget_regs = pair_mask;
                            free_fprs ^= pair_mask;
                            fprs_left -= 2;
                            g_used_fpr_mask |= pair_mask;
                            goto next_arg;
                        }
                        pair_mask <<= 2;
                    }
                }
                arg->desc->eval_flags |= SHCGEN_PUSH_RESULT;
#else
                found_pair = 0;
                SHCGEN_HOST_INIT(pair_mask, FR4_FR5_MASK);
                if (SHCGEN_LOAD_STORE_DOUBLE(arg->type) && fprs_left > 1) {
                    pair_mask = FR4_FR5_MASK;
                    for (pair_step = SHC_REG_DR0; pair_step <= SHC_REG_DR0 + 10;
                         pair_step += 2) {
                        if (((unsigned short)(~free_fprs) & pair_mask) == 0) {
                            found_pair = 1;
                            break;
                        }
                        pair_mask <<= 2;
                    }
                }
                arg_desc = arg->desc;
                if (found_pair == 1) {
                    free_fprs ^= pair_mask;
                    fprs_left -= 2;
                    arg_desc->ftarget_regs = pair_mask;
                    g_used_fpr_mask |= pair_mask;
                } else {
                    arg_desc->eval_flags |= SHCGEN_PUSH_RESULT;
                }
#endif
            }
        } else {
            arg->desc->eval_flags |= SHCGEN_PUSH_RESULT;
        }
#if SHC_VC6
    next_arg:
#endif
        arg->desc->need_regs |= arg->next->desc->need_regs;
    }
}
