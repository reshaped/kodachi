#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_call.h"
#include "shcgen_expr.h"
#include "shcgen_frame.h"
#include "shcgen_io.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_move.h"
#include "shcgen_template_plan.h"
#include "shcgen_tree.h"

// GPR masks, unsigned as the originals' tests take them.
#define R0_TO_R3 ((unsigned int)SHCGEN_SCRATCH_GPR_MASK)
#define R4_TO_R7 ((unsigned int)SHCGEN_ARG_GPR_MASK)
#define R0_TO_R7 ((unsigned int)SHCGEN_CALL_GPRS)

// SHCGEN_FPU_LEVEL() of an SH-4 before R31.
#define R10_FPU_SH4 2

// Whether an SH-3's fpu_flags says it has an FPU, which makes it an SH-3E.
#if SHC_RELEASE >= 5031
#define SH3_HAS_FPU ((g_request->fpu_flags & SHCGEN_FPU_PRESENT) != 0)
#else
#define SH3_HAS_FPU (g_request->fpu_flags == SHCGEN_FPU_SH3E)
#endif

#define CURRENT_FUNCTION_FLAGS                                                 \
    g_symbol_table[SHCGEN_ABS_INDEX((int)g_current_function)].sym_flags

// Whether the current function's parameters may still be in R4..R7. The
// function must need no PR save and call no _builtin_trapa_svc, whose
// arguments go in R4..R7. Optimization must be off, or the REG file must
// give the function no register ranges.
#define KEEP_PARAMETER_GPRS()                                                  \
    ((g_request->optimize == 0 || g_no_reg_ranges != 0) &&                     \
     (CURRENT_FUNCTION_FLAGS & SHCGEN_SYMFLAG_NO_PR_SAVE) != 0 &&              \
     (CURRENT_FUNCTION_FLAGS & SHCGEN_SYMFLAG_CALLS_TRAPA_SVC) == 0)

void SHC_CDECL prepare_call_node(shcgen_node *call)
{
    // VC4.1's register assignments depend on the declaration order of these
    // locals. VC4.1 builds each of R10 to R03 only with an order of its own.
    // VC6 builds R04 and later from any order. R03 also needs save_if_used
    // unsigned. With save_if_used declared int, 27 of the function's 2661 bytes
    // differ.
#if SHC_RELEASE == 5010
    shcgen_node *args;
    shcgen_node *arg;
    shcgen_node *prev;
    shcgen_node *callee;
    shcgen_node_desc *desc;
    shcgen_tmpl_header *tmpl;
    signed char builtin;
    unsigned char type_bits;
    unsigned char ea_kind;
    unsigned char type_class;
    short cached;
    int restore_mac_mask;
    unsigned short saved_var_gpr_mask;
    int save_if_used;
    int idx;
    short reg;
    shcgen_node_desc *call_desc;
    unsigned short bit;
    signed char r;
    unsigned int i;
    unsigned int j;
#elif SHC_VC4 && SHC_RELEASE == 5026
    shcgen_node *args;
    shcgen_node *arg;
    shcgen_node *prev;
    shcgen_node *callee;
    shcgen_node_desc *desc;
    shcgen_tmpl_header *tmpl;
    signed char builtin;
    shcgen_node_desc *call_desc;
    int msg_no;
    short cached;
    int restore_mac_mask;
    unsigned short saved_var_gpr_mask;
    int save_if_used;
    int idx;
    short reg;
    unsigned short bit;
    signed char r;
    unsigned int i;
    unsigned int j;
#elif SHC_VC4 && SHC_RELEASE == 5028
    shcgen_node *args;
    shcgen_node *arg;
    shcgen_node_desc *call_desc;
    shcgen_node_desc *desc;
    shcgen_node *callee;
    shcgen_node *prev;
    shcgen_tmpl_header *tmpl;
    signed char builtin;
    int msg_no;
    int restore_mac_mask;
    unsigned short saved_var_gpr_mask;
    int save_if_used;
    unsigned int j;
    short cached;
    short reg;
    unsigned short bit;
    unsigned int i;
    signed char r;
    int idx;
#elif SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    int save_if_used;
    shcgen_node *callee;
    shcgen_node *args;
    shcgen_node *arg;
    shcgen_node *prev;
    shcgen_node_desc *desc;
    shcgen_tmpl_header *tmpl;
    signed char builtin;
    shcgen_node_desc *call_desc;
    int msg_no;
    short cached;
    int restore_mac_mask;
    unsigned short saved_var_gpr_mask;
    int idx;
    short reg;
    unsigned short bit;
    signed char r;
    unsigned int i;
    unsigned int j;
#elif SHC_VC4 && SHC_RELEASE == 5101
    shcgen_node *args;
    int save_if_used;
    shcgen_node *callee;
    unsigned int j;
    shcgen_node_desc *call_desc;
    unsigned int i;
    shcgen_tmpl_header *tmpl;
    signed char builtin;
    shcgen_node *prev;
    int msg_no;
    unsigned short saved_var_gpr_mask;
    shcgen_node *arg;
    short cached;
    int idx;
    short reg;
    unsigned short bit;
    signed char r;
    int restore_mac_mask;
    shcgen_node_desc *desc;
#else
    int restore_mac_mask;
    shcgen_node *callee;
    unsigned int i;
    shcgen_node *arg;
    shcgen_node *prev;
    shcgen_node_desc *desc;
    shcgen_tmpl_header *tmpl;
    signed char builtin;
    shcgen_node_desc *call_desc;
    int msg_no;
    short cached;
    unsigned int save_if_used;
    unsigned short saved_var_gpr_mask;
    int idx;
    short reg;
    unsigned short bit;
    signed char r;
    shcgen_node *args;
    unsigned int j;
#endif

    SHCGEN_HOST_INIT(saved_var_gpr_mask, 0);
    SHCGEN_HOST_INIT(save_if_used, 0);
#if SHC_RELEASE == 5010
    callee = call->child;
#else
    msg_no = 0;
#endif
    // VC4.1 builds R10 only from callee here.
#if SHC_VC4 && SHC_RELEASE == 5010
    args = callee != 0 ? callee->next : 0;
#else
    args = SHCGEN_SECOND_CHILD(call);
#endif
    if (call->desc->builtin != 0) {
        args->desc->builtin = call->desc->builtin;
        builtin = call->desc->builtin;
        if (builtin != SHCGEN_BUILTIN_ASM) {
            restore_mac_mask = 0;
            // R10 reports a builtin the target lacks and expands it anyway.
            // From R26 on, its ID is cleared in call and args, and the call is
            // planned as an ordinary one.
#if SHC_RELEASE == 5010
            if ((g_request->cpu == SHCGEN_CPU_SH1 &&
                 (builtin == SHCGEN_BUILTIN_MACL ||
                  builtin == SHCGEN_BUILTIN_MACLL)) ||
                (g_request->cpu < SHCGEN_CPU_SH3 &&
                 builtin == SHCGEN_BUILTIN_PREFETCH) ||
                (SHCGEN_FPU_LEVEL() != R10_FPU_SH4 &&
                 builtin >= SHCGEN_BUILTIN_SET_FPSCR &&
                 builtin <= SHCGEN_BUILTIN_FSRRA)) {
                SHCGEN_REPORT_HERE(SHCGEN_MSG_UNSUPPORTED_TARGET);
            }
            if (SHCGEN_FPU_LEVEL() == 0 &&
                (call->desc->builtin == SHCGEN_BUILTIN_FABSF ||
                 call->desc->builtin == SHCGEN_BUILTIN_SQRTF)) {
                callee = call->child;
                report_stage_message(SHCGEN_MSG_RESERVED_NAME, callee->filn,
                                     (unsigned int)callee->line,
                                     (int)callee->listno,
                                     SHCGEN_NODE_SYMBOL(callee).name);
            }
#else
            if ((g_request->cpu == SHCGEN_CPU_SH1 &&
                 (builtin == SHCGEN_BUILTIN_MACL ||
                  builtin == SHCGEN_BUILTIN_MACLL)) ||
                (g_request->cpu < SHCGEN_CPU_SH3 &&
                 builtin == SHCGEN_BUILTIN_PREFETCH)) {
                msg_no = SHCGEN_MSG_UNSUPPORTED_TARGET;
            }
            if (g_request->cpu == SHCGEN_CPU_SH4) {
                if (g_request->fpu_precision == SHCGEN_PRECISION_DOUBLE) {
                    if (builtin >= SHCGEN_BUILTIN_FIPR &&
                        builtin <= SHCGEN_BUILTIN_FSRRA) {
                        msg_no = SHCGEN_MSG_UNSUPPORTED_TARGET;
                    } else if (builtin == SHCGEN_BUILTIN_FABSF ||
                               builtin == SHCGEN_BUILTIN_SQRTF) {
                        msg_no = SHCGEN_MSG_RESERVED_NAME;
                    }
                } else if (g_request->fpu_precision ==
                           SHCGEN_PRECISION_SINGLE) {
                    if (builtin == SHCGEN_BUILTIN_FABS ||
                        builtin == SHCGEN_BUILTIN_SQRT) {
                        msg_no = SHCGEN_MSG_RESERVED_NAME;
                    }
                }
            } else if (g_request->cpu == SHCGEN_CPU_SH3 && SH3_HAS_FPU) {
                if (builtin >= SHCGEN_BUILTIN_FIPR &&
                    builtin <= SHCGEN_BUILTIN_FSRRA) {
                    msg_no = SHCGEN_MSG_UNSUPPORTED_TARGET;
                } else if (builtin == SHCGEN_BUILTIN_FABS ||
                           builtin == SHCGEN_BUILTIN_SQRT) {
                    msg_no = SHCGEN_MSG_RESERVED_NAME;
                }
#if SHC_RELEASE >= 5031
            } else if (g_request->cpu == SHCGEN_CPU_SH2 &&
                       (g_request->fpu_flags & SHCGEN_FPU_PRESENT) != 0) {
                // Of fabsf, sqrtf, fabs and sqrt, an SH-2E takes only fabsf.
                if (builtin == SHCGEN_BUILTIN_PREFETCH ||
                    (builtin >= SHCGEN_BUILTIN_FIPR &&
                     builtin <= SHCGEN_BUILTIN_FSRRA)) {
                    msg_no = SHCGEN_MSG_UNSUPPORTED_TARGET;
                } else if (builtin == SHCGEN_BUILTIN_SQRTF ||
                           builtin == SHCGEN_BUILTIN_FABS ||
                           builtin == SHCGEN_BUILTIN_SQRT) {
                    msg_no = SHCGEN_MSG_RESERVED_NAME;
                }
#endif
            } else {
                if (builtin >= SHCGEN_BUILTIN_SET_FPSCR &&
                    builtin <= SHCGEN_BUILTIN_FSRRA) {
                    msg_no = SHCGEN_MSG_UNSUPPORTED_TARGET;
                } else if (builtin == SHCGEN_BUILTIN_FABSF ||
                           builtin == SHCGEN_BUILTIN_SQRTF ||
                           builtin == SHCGEN_BUILTIN_FABS ||
                           builtin == SHCGEN_BUILTIN_SQRT) {
                    msg_no = SHCGEN_MSG_RESERVED_NAME;
                }
            }
            if (msg_no != 0) {
                // The first reports at the statement's position. The second
                // names the builtin, and reports at the callee's.
                if (msg_no == SHCGEN_MSG_UNSUPPORTED_TARGET) {
                    SHCGEN_REPORT_HERE(msg_no);
                } else if (msg_no == SHCGEN_MSG_RESERVED_NAME) {
                    callee = call->child;
                    report_stage_message(SHCGEN_MSG_RESERVED_NAME, callee->filn,
                                         (unsigned int)callee->line,
                                         (int)callee->listno,
                                         SHCGEN_NODE_SYMBOL(callee).name);
                }
                call->desc->builtin = 0;
                args->desc->builtin = 0;
                prepare_ordinary_call(call);
            } else
#endif
            {
                SHCGEN_BEGIN_OPERAND(args->desc, call->desc);
                desc = args->desc;
                // desc is args->desc, but the originals store fpref_regs
                // through the node, as ordinary_call.inc does too. Through
                // desc, VC4.1's function has 2505 bytes, not 2509, in R32. In
                // VC6's, 1995 of its 2621 bytes differ.
                if (desc->pref_regs == 0 && desc->fpref_regs == 0) {
                    desc->pref_regs = call->desc->pref_regs;
                    args->desc->fpref_regs = call->desc->fpref_regs;
                }
                // The GPRs that this first template clobbers leave args'
                // busy_regs, free for the arguments. They stay free even where
                // a RESELECT builtin takes another template later.
                args->desc->tmpl = select_builtin_template(1, args);
                tmpl = args->desc->tmpl;
                if (tmpl != 0) {
                    args->desc->busy_regs &= ~tmpl->clobbers;
                }
                if (call->desc->builtin == SHCGEN_BUILTIN_TRAPA_SVC) {
                    // The check runs before the list is counted, since it can
                    // pad the list. SHCGEN_TRAPA_FIXED_ARGS before the list's
                    // end is the value for R0.
                    check_trapa_svc_arguments(args);
                    assign_argument_registers(args, SHCGEN_TRAPA_FIXED_ARGS);
                    nth_operand(args,
                                count_operands(args) - SHCGEN_TRAPA_FIXED_ARGS)
                        ->desc->target_regs = SHCGEN_R0_MASK;
                }
                // SHCGEN_NO_CONST_REUSE marks the argument whose constant
                // stays an immediate. idx is its 1-based position, -1 for the
                // last, or 0 for none. Where a strcpy template sets both
                // KEEP_FIRST and KEEP_SECOND, only the first child, strcpy's
                // source, is marked.
                if ((args->desc->tmpl->flags2 &
                     SHCGEN_TMPL_KEEP_FIRST_CONSTANT) != 0) {
                    idx = 1;
                } else if ((args->desc->tmpl->flags2 &
                            SHCGEN_TMPL_KEEP_SECOND_CONSTANT) != 0) {
                    idx = 2;
                } else if ((args->desc->tmpl->flags2 &
                            SHCGEN_TMPL_KEEP_PENULTIMATE_CONSTANT) != 0) {
                    // count_operands counts E_ARG, so this is the child before
                    // it.
                    idx = -1;
                } else {
                    idx = 0;
                }
                if (idx != 0) {
                    if (idx > 0) {
                        arg = nth_operand(args, idx);
                    } else {
                        arg = nth_operand(args, count_operands(args) + idx);
                    }
                    if (arg != 0) {
                        arg->desc->selection_flags |= SHCGEN_NO_CONST_REUSE;
                    }
                }
                apply_template_operand_constraints(args);

                arg = args->child;
                // Each argument starts from the one before it, and the first
                // from args. Unlike SHCGEN_BEGIN_OPERAND, this passes on no
                // SHCGEN_NO_CONST_REUSE, which stays on the child marked
                // above.
                prev = args;
                while (arg->op != SHCGEN_IL_E_ARG) {
                    arg->desc->busy_regs = prev->desc->busy_regs;
                    arg->desc->fbusy_regs = prev->desc->fbusy_regs;
                    arg->desc->frame_top = prev->desc->frame_top;
                    prepare_node(arg);
                    call_desc = call->desc;
                    if (call_desc->builtin == SHCGEN_BUILTIN_TRAPA_SVC) {
                        if ((arg->desc->target_regs != 0 ||
                             arg->desc->ftarget_regs != 0) &&
                            ((cached = arg->desc->cached_regs) != 0 ||
                             arg->desc->fcached_regs != 0) &&
                            (call_desc->selection_flags &
                             SHCGEN_HAS_NESTED_CALL) != 0) {
                            invalidate_register_contents(SHCGEN_BOTH_BANKS(
                                cached, arg->desc->fcached_regs));
                        }
                    }
                    prev = arg;
                    arg = arg->next;
                }

                // builtin already holds call->desc->builtin. The originals read
                // the field again here and before each later test of it. Both
                // compilers build the originals only with this read. Without
                // it, VC4.1's function has 2529 bytes, not 2509, in R32. VC6's
                // function has 2645, not 2621.
                builtin = call->desc->builtin;
                switch (builtin) {
                case SHCGEN_BUILTIN_GBR_WRITE_BYTE:
                case SHCGEN_BUILTIN_GBR_WRITE_WORD:
                case SHCGEN_BUILTIN_GBR_WRITE_LONG:
                case SHCGEN_BUILTIN_STRCPY:
                case SHCGEN_BUILTIN_STRCMP:
                case SHCGEN_BUILTIN_FIPR:
                case SHCGEN_BUILTIN_FTRV:
                case SHCGEN_BUILTIN_MTRX4MUL:
                    // VC4.1 builds R03 only with the first argument read first,
                    // and R10 to R32 only with the second.
#if SHC_VC4 && SHC_RELEASE == 5103
                    arg = args->child;
                    prev = SHCGEN_SECOND_CHILD(args);
#else
                    prev = SHCGEN_SECOND_CHILD(args);
                    arg = args->child;
#endif
                    resolve_operand_register_conflicts(args, arg, prev);
                    call->desc->temp_regs |= args->child->desc->temp_regs;
                    call->desc->ftemp_regs |= args->child->desc->ftemp_regs;
                    call->desc->temp_regs |=
                        SHCGEN_SECOND_CHILD(args)->desc->temp_regs;
                    call->desc->ftemp_regs |=
                        SHCGEN_SECOND_CHILD(args)->desc->ftemp_regs;
                    break;
                case SHCGEN_BUILTIN_MACW:
                case SHCGEN_BUILTIN_MACWL:
                case SHCGEN_BUILTIN_MACL:
                case SHCGEN_BUILTIN_MACLL:
                case SHCGEN_BUILTIN_FTRVADD:
                case SHCGEN_BUILTIN_FTRVSUB:
                case SHCGEN_BUILTIN_ADD4:
                case SHCGEN_BUILTIN_SUB4:
                case SHCGEN_BUILTIN_MTRX4MULADD:
                case SHCGEN_BUILTIN_MTRX4MULSUB:
                case SHCGEN_BUILTIN_FSCA:
                    // Unless parameters may still be in R4..R7, R0..R7 leave
                    // g_var_gpr_mask for the move, which passes over the
                    // registers there.
                    saved_var_gpr_mask = g_var_gpr_mask;
                    if (!KEEP_PARAMETER_GPRS()) {
                        SHCGEN_SIGNED_REG_MASK(g_var_gpr_mask) &= ~R0_TO_R7;
                    }
                    move_builtin_arguments_clobbered_by_later_ones(args);
                    g_var_gpr_mask = saved_var_gpr_mask;
                    for (arg = args->child;
                         arg != 0 && arg->op != SHCGEN_IL_E_ARG;
                         arg = arg->next) {
                        call->desc->temp_regs |= arg->desc->temp_regs;
                        call->desc->ftemp_regs |= arg->desc->ftemp_regs;
                    }
                    break;
                case SHCGEN_BUILTIN_TRAPA_SVC:
                    // Only the last argument is skipped, the trap number,
                    // which stays an immediate. The value for R0 is kept as
                    // the arguments for R4..R7 are.
                    save_register_arguments_clobbered_by_later_ones(args, 1);
                    for (arg = args->child;
                         arg != 0 && arg->op != SHCGEN_IL_E_ARG;
                         arg = arg->next) {
                        call->desc->temp_regs |= arg->desc->temp_regs;
                        call->desc->ftemp_regs |= arg->desc->ftemp_regs;
                    }
                    break;
                default:
                    break;
                }

                // args is never dispatched itself. call's own dispatch, by
                // prepare_node, adds only its temporaries, as a second child's.
                // From R03 on, call also takes here what dispatching args would
                // have passed on.
#if SHC_RELEASE >= 5103
                call->desc->temp_regs |= args->desc->temp_regs;
                call->desc->ftemp_regs |= args->desc->ftemp_regs;
                call->desc->cached_regs |= args->desc->cached_regs;
                call->desc->reused_regs |= args->desc->reused_regs;
                call->desc->fcached_regs |= args->desc->fcached_regs;
                call->desc->freused_regs |= args->desc->freused_regs;
                // VC6 builds R04 and later only with args's frame_low read
                // twice, and VC4.1 R03 only with it held in idx.
#if SHC_VC4
                idx = args->desc->frame_low;
                if (call->desc->frame_low > idx) {
                    call->desc->frame_low = idx;
                }
#else
                if (args->desc->frame_low < call->desc->frame_low) {
                    call->desc->frame_low = args->desc->frame_low;
                }
#endif
                if ((args->desc->eval_flags & SHCGEN_HAS_DEREF) != 0) {
                    call->desc->eval_flags |= SHCGEN_HAS_DEREF;
                }
                if ((args->desc->emit_flags & SHCGEN_NO_DEFER_POST) != 0) {
                    call->desc->emit_flags |= SHCGEN_NO_DEFER_POST;
                }
#endif
                if ((g_builtin_info[call->desc->builtin].flags &
                     SHCGEN_BUILTIN_CHECK_IMMEDIATE) != 0) {
                    check_builtin_immediate_argument(args);
                }
                if ((g_builtin_info[call->desc->builtin].flags &
                     SHCGEN_BUILTIN_RESELECT) != 0) {
                    args->desc->tmpl = select_builtin_template(0, args);
                }
                // The first test can't fail where the second holds. Both
                // compilers build the originals only with the first test.
                // Without it, VC4.1's function has 2505 bytes, not 2509, in
                // R32. Both compilers also need the target masks below read as
                // shorts. With the masks unsigned, 2 bytes differ in VC4.1's
                // releases. VC6's function then has 2645 bytes, not 2621.
                desc = call->desc;
                if ((desc->dest.type & SHC_EA_MODE_MASK) != 0 &&
                    (desc->dest.type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
                    copy_ea_into(&args->desc->dest, &desc->dest);
                } else if (desc->target_regs != 0) {
                    reg = mask_to_register((int)(short)desc->target_regs);
                    fill_ea(&args->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
                } else if (desc->ftarget_regs != 0) {
                    reg =
                        float_mask_to_register((int)(short)desc->ftarget_regs);
                    fill_ea(&args->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
                }
                args->type = call->type;
                builtin = call->desc->builtin;
                if (builtin >= SHCGEN_BUILTIN_MACW &&
                    builtin <= SHCGEN_BUILTIN_MACLL) {
                    // A MAC template may take any of R0..R7, so they leave
                    // g_var_gpr_mask while its registers are chosen. Where
                    // parameters may still be in R4..R7, args' busy_regs stays
                    // as it is, and each of them the template takes joins
                    // saved_regs below. Otherwise the variables' registers in
                    // R4..R7 leave busy_regs.
                    saved_var_gpr_mask = g_var_gpr_mask;
                    save_if_used = 0;
                    if (KEEP_PARAMETER_GPRS()) {
                        SHCGEN_SIGNED_REG_MASK(g_var_gpr_mask) &= ~R0_TO_R3;
                        SHCGEN_SIGNED_REG_MASK(g_var_gpr_mask) &= ~R4_TO_R7;
                        save_if_used = R4_TO_R7;
                    } else {
                        SHCGEN_SIGNED_REG_MASK(g_var_gpr_mask) &= ~R0_TO_R7;
                        args->desc->busy_regs &=
                            ~(saved_var_gpr_mask & R4_TO_R7);
                    }
                    restore_mac_mask = 1;
                }
                apply_template_to_node(args, args->desc->tmpl,
                                       SHCGEN_SLOT_TEMPLATE, 0, 0,
                                       result_reg_exclusion_mask(args), call);
                // TAS and GBR_TST_BYTE answer in T. Used as a value, the
                // answer is in R0 for GBR_TST_BYTE and in template_regs[0] for
                // TAS. A branch on it tests T, as set up below.
                if (call->desc->usage == SHCGEN_USE_VALUE) {
                    builtin = call->desc->builtin;
                    if (builtin == SHCGEN_BUILTIN_GBR_TST_BYTE ||
                        builtin == SHCGEN_BUILTIN_TAS) {
                        // VC6 builds R04 and later only from the if, and VC4
                        // the earlier releases only from the conditional.
#if SHC_VC6
                        if (call->desc->builtin ==
                            SHCGEN_BUILTIN_GBR_TST_BYTE) {
                            reg = SHC_REG_R0;
                        } else {
                            reg = args->desc->template_regs[0];
                        }
#else
                        reg = (short)((builtin == SHCGEN_BUILTIN_GBR_TST_BYTE)
                                          ? SHC_REG_R0
                                          : args->desc->template_regs[0]);
#endif
                        fill_ea(&args->desc->value, SHC_EA_REG, reg, -1, 0, 0,
                                0);
                        // VC4.1 builds R10 only with reg's bit taken twice
                        // here, and with it held where cond_regs is set.
#if SHC_VC4 && SHC_RELEASE == 5010
                        args->desc->busy_regs |=
                            (unsigned short)SHCGEN_UNSIGNED_REG_BIT(reg);
                        g_used_gpr_mask |= args->desc->busy_regs;
                        args->desc->temp_regs |=
                            (unsigned short)SHCGEN_UNSIGNED_REG_BIT(reg);
#else
                        bit = (unsigned short)SHCGEN_UNSIGNED_REG_BIT(reg);
                        args->desc->busy_regs |= bit;
                        g_used_gpr_mask |= args->desc->busy_regs;
                        args->desc->temp_regs |= bit;
#endif
                    }
                }
                if (restore_mac_mask) {
                    g_var_gpr_mask = saved_var_gpr_mask;
                    if (save_if_used != 0) {
                        // emit_node_operands_and_template pushes saved_regs
                        // before args' template and pops them after.
                        // template_regs ends at its first -1. In
                        // template_move_regs, a -1 is an empty slot. That list
                        // ends where move_reg_spec is 0. The originals mask
                        // each bit again after its test. Without the masks,
                        // VC4.1's function has 2501 bytes, not 2509, in R32. In
                        // VC6's, 714 of its 2621 bytes differ.
                        for (j = 0; j < SHCGEN_TEMPLATE_REG_COUNT; j++) {
                            r = args->desc->template_regs[j];
                            if (r == -1) {
                                break;
                            }
                            if ((save_if_used & SHCGEN_UNSIGNED_REG_BIT(r)) !=
                                0) {
                                args->desc->saved_regs |=
                                    (unsigned short)(SHCGEN_UNSIGNED_REG_BIT(
                                                         r) &
                                                     save_if_used);
                            }
                        }
                        for (i = 0; i < SHCGEN_TEMPLATE_MOVE_COUNT; i++) {
                            if (args->desc->tmpl->move_reg_spec[i] == 0) {
                                break;
                            }
                            r = args->desc->template_move_regs[i];
                            if (r != -1 && (save_if_used &
                                            SHCGEN_UNSIGNED_REG_BIT(r)) != 0) {
                                args->desc->saved_regs |=
                                    (unsigned short)(SHCGEN_UNSIGNED_REG_BIT(
                                                         r) &
                                                     save_if_used);
                            }
                        }
                    }
                }
                if (args->desc->opnd_class == SHCGEN_OPND_CONSTANT) {
                    call_desc = call->desc;
                    call_desc->emit_flags |= SHCGEN_FORCE_OPERANDS;
                    if (call->desc->tmpl == 0) {
                        call->desc->emit_flags |= SHCGEN_SKIP_TEMPLATE;
                    }
                }
                call->desc->busy_regs = args->desc->busy_regs;
                call->desc->fbusy_regs = args->desc->fbusy_regs;
                call->desc->frame_top = args->desc->frame_top;
                desc = args->desc;
                copy_ea_into(&call->desc->value, SHCGEN_RESULT_EA(desc));
                call->desc->opnd_class = args->desc->opnd_class;
                if (call->desc->usage == SHCGEN_USE_CONDITION &&
                    (call->desc->builtin == SHCGEN_BUILTIN_GBR_TST_BYTE ||
                     call->desc->builtin == SHCGEN_BUILTIN_TAS)) {
                    call->desc->eval_flags |= SHCGEN_CONDITION_READY;
                    reg = choose_general_register(
                        (int)result_reg_exclusion_mask(call), 0, 0);
                    if (reg == -1) {
                        reg = choose_general_register(0, 0, 0);
                    }
#if SHC_VC4 && SHC_RELEASE == 5010
                    bit = (unsigned short)SHCGEN_UNSIGNED_REG_BIT(reg);
                    desc = call->desc;
                    desc->temp_regs |= bit;
#else
                    call->desc->temp_regs |=
                        (unsigned short)SHCGEN_UNSIGNED_REG_BIT(reg);
#endif
                    call->desc->cond_regs[SHCGEN_COND_BRANCH] =
                        (signed char)reg;
                }
                if ((args->desc->emit_flags & SHCGEN_NO_DEFER_POST) != 0) {
                    call->desc->emit_flags |= SHCGEN_NO_DEFER_POST;
                }
                // The builtins listed first make the cache forget its
                // variables, but not its constants and array addresses. SLEEP
                // and the traps make it forget every value, as an ordinary call
                // does. Any other builtin leaves the cache as it is. The
                // originals switch on the ID as an unsigned char. On the signed
                // ID, 253 of R32's 2509 bytes differ. In VC6's, 287 of its 2621
                // bytes differ.
                switch ((unsigned char)call->desc->builtin) {
                    // R10 to R03 give GET_VBR a case of its own, which leaves
                    // the cache as default does. VC4 keeps the case only with
                    // a body, the empty loop.
#if !SHC_VC6
                case SHCGEN_BUILTIN_GET_VBR:
                    do {
                    } while (0);
                    break;
#endif
                case SHCGEN_BUILTIN_GBR_READ_BYTE:
                case SHCGEN_BUILTIN_GBR_READ_WORD:
                case SHCGEN_BUILTIN_GBR_READ_LONG:
                case SHCGEN_BUILTIN_GBR_WRITE_BYTE:
                case SHCGEN_BUILTIN_GBR_WRITE_WORD:
                case SHCGEN_BUILTIN_GBR_WRITE_LONG:
                case SHCGEN_BUILTIN_GBR_AND_BYTE:
                case SHCGEN_BUILTIN_GBR_OR_BYTE:
                case SHCGEN_BUILTIN_GBR_XOR_BYTE:
                case SHCGEN_BUILTIN_GBR_TST_BYTE:
                case SHCGEN_BUILTIN_TAS:
                case SHCGEN_BUILTIN_STRCPY:
                case SHCGEN_BUILTIN_STRCMP:
                case SHCGEN_BUILTIN_MACW:
                case SHCGEN_BUILTIN_MACWL:
                case SHCGEN_BUILTIN_MACL:
                case SHCGEN_BUILTIN_MACLL:
                case SHCGEN_BUILTIN_PREFETCH:
                case SHCGEN_BUILTIN_SET_FPSCR:
                case SHCGEN_BUILTIN_FIPR:
                case SHCGEN_BUILTIN_FTRV:
                case SHCGEN_BUILTIN_LD_EXT:
                case SHCGEN_BUILTIN_ST_EXT:
                case SHCGEN_BUILTIN_FTRVADD:
                case SHCGEN_BUILTIN_FTRVSUB:
                case SHCGEN_BUILTIN_ADD4:
                case SHCGEN_BUILTIN_SUB4:
                case SHCGEN_BUILTIN_MTRX4MUL:
                case SHCGEN_BUILTIN_MTRX4MULADD:
                case SHCGEN_BUILTIN_MTRX4MULSUB:
                case SHCGEN_BUILTIN_FSCA:
                case SHCGEN_BUILTIN_FSRRA:
                    forget_variables_in_registers(SHCGEN_CALL_CACHE_MASK);
                    break;
                case SHCGEN_BUILTIN_SLEEP:
                case SHCGEN_BUILTIN_TRAPA:
                case SHCGEN_BUILTIN_TRAPA_SVC:
                    invalidate_register_contents(SHCGEN_CALL_CACHE_MASK);
                    break;
                default:
                    break;
                }
            }
        } else {
            // _builtin_asm has no template. call is charged with the registers
            // an ordinary call clobbers, and the cache forgets what one makes
            // it forget.
            if (args->child->op != SHCGEN_IL_CONST) {
                SHCGEN_REPORT_HERE(SHCGEN_MSG_ASM_NEEDS_CONSTANT);
            }
            invalidate_register_contents(SHCGEN_CALL_CACHE_MASK);
            call->desc->temp_regs |= R0_TO_R7;
            g_used_gpr_mask |= R0_TO_R7;
            SHCGEN_CALL_FPR_MASK(call->desc->ftemp_regs) |=
                (unsigned short)SHCGEN_CALL_FPRS(g_request->extra_reg);
            SHCGEN_CALL_FPR_MASK(g_used_fpr_mask) |=
                (unsigned short)SHCGEN_CALL_FPRS(g_request->extra_reg);
            g_r0_used = 1;
        }
    } else {
#if SHC_RELEASE == 5010
#include "ordinary_call.inc"
#else
        prepare_ordinary_call(call);
#endif
    }
    // call has no template of its own. SHCGEN_FORCE_OPERANDS has the callee
    // and ARG emitted all the same.
    call->desc->emit_flags |= SHCGEN_SKIP_TEMPLATE;
    call->desc->emit_flags |= SHCGEN_FORCE_OPERANDS;
}
