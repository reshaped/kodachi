// Emission of a call, or of the assembly body that replaces it.
#include "shcgen_addr.h"
#include "shcgen_crt.h"
#include "shcgen_emit.h"
#include "shcgen_expr.h"
#include "shcgen_frame.h"
#include "shcgen_io.h"
#include "shcgen_psd.h"
#include "shcgen_reg_choice.h"
#include "shcgen_select.h"
#include "shcgen_tree.h"

#define IS_INTERRUPT ((short)(g_current_aux_record->flags & SHC_AUX_INTERRUPT))
// The argument FRs' bits.
#define ARG_FPR_MASK SHCGEN_ARG_FPR_MASK(g_request->extra_reg)

// The name of callee's symbol.
#define CALLEE_NAME(callee) SHCGEN_NODE_SYMBOL(callee).name

// A double result that comes back in memory, as it does where
// SHCGEN_DOUBLE_IN_REGS is false. g_ea_imm_minus8 reserves it.
#define INDIRECT_DOUBLE_BYTES 8

void SHC_CDECL emit_call_node(shcgen_node *args)
{
    int asm_size;
    unsigned char call_flags;
    signed char left_type;
    signed char right_type;
    shcgen_node_desc *target;
    unsigned char nested_release;
    unsigned char saved_type;
    int arg_bytes;
    shcgen_ea *slots[SHCGEN_OPERAND_SLOTS];
    shcgen_node *arg;
    shcgen_node *call;
    int struct_bytes;
    int xfer_kind;
    unsigned char has_stack_arg;
    unsigned char quick_strcmp;
    shcgen_node *arg2;
    int stack_before;
    shcgen_node *callee;
    int body_offset;
    shcgen_node_desc *desc;
    unsigned char push_type;
    int reg;
    unsigned char reserved_result;
    int i;
    signed char saved_nested;
    shcgen_ea *target_ea;
    shcgen_tmpl_header *tmpl;

    SHCGEN_HOST_INIT(struct_bytes, 0);
    call_flags = 0;
    has_stack_arg = 0;
    reserved_result = 0;
    quick_strcmp = 0;
    call = args->parent;
    callee = call->child;
    if (args->desc->builtin == 0) {
        // A result returned in memory with no storage of its own takes stack
        // above the arguments. A struct has storage in its value or its dest,
        // and a double only in its dest. g_sptravel follows an ADD #imm to R15
        // by itself, but has to be told of an ADD of a register.
        if ((call->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT &&
            (call->desc->value.type & SHC_EA_MODE_MASK) == 0 &&
            (call->desc->dest.type & SHC_EA_MODE_MASK) == 0) {
            struct_bytes = node_value_size(call);
            if ((struct_bytes & 3) != 0) {
                struct_bytes = (struct_bytes & ~3) + 4;
            }
            slots[0] =
                new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, -struct_bytes, 0, 0);
            if (struct_bytes > SHCGEN_MAX_SP_IMMEDIATE) {
                slots[1] = new_ea_operand(
                    SHC_EA_REG, (int)call->desc->template_move_regs[0], -1, 0,
                    0, 0);
                slots[2] = copy_ea(slots[1]);
                emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, slots[0],
                                  slots[1], 0);
                emit_psd_for_node(SHC_OP_ADD, -1, 0, SHC_SIZE_LONG, slots[2],
                                  copy_ea(&g_ea_r15), 0);
                update_stack_travel(1, struct_bytes, 0);
            } else {
                emit_psd_for_node(SHC_OP_ADD, -1, 0, SHC_SIZE_LONG, slots[0],
                                  copy_ea(&g_ea_r15), 0);
            }
            reserved_result = 1;
        } else if ((call->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE &&
                   (call->desc->dest.type & SHC_EA_MODE_MASK) == 0 &&
                   !SHCGEN_DOUBLE_IN_REGS(g_request)) {
            emit_psd_for_node(SHC_OP_ADD, -1, 0, SHC_SIZE_LONG,
                              copy_ea(&g_ea_imm_minus8), copy_ea(&g_ea_r15), 0);
            reserved_result = 1;
        }

        stack_before = g_sptravel;
        saved_nested = g_nested_operand_emit;
        g_nested_operand_emit = 1;
        // The arguments go in list order. count_operands counts E_ARG, the last
        // child, too. A call among them finds g_nested_operand_emit set, and
        // marks its release nested.
        for (i = 1; i < count_operands(args); i++) {
#if SHC_RELEASE >= 5103
            if (i == 1) {
                SHCGEN_TAKE_BUSY_REGS(nth_operand(args, i), args);
            } else {
                SHCGEN_TAKE_BUSY_REGS(nth_operand(args, i),
                                      nth_operand(args, i - 1));
            }
#endif
            emit_node_code(nth_operand(args, i));
        }
        g_nested_operand_emit = saved_nested;

        // Each register argument whose value waits in its dest or on the stack
        // is loaded now. The loop runs against the order of evaluation, so each
        // pop takes its own argument's push. An argument without a target
        // register stays on the stack for the callee.
        for (i = count_operands(args) - 1; i > 0; i--) {
            if ((nth_operand(args, i)->desc->target_regs != 0 ||
                 nth_operand(args, i)->desc->ftarget_regs != 0) &&
                ((nth_operand(args, i)->desc->dest.type & SHC_EA_MODE_MASK) !=
                     0 ||
                 (nth_operand(args, i)->desc->eval_flags &
                  SHCGEN_PUSH_RESULT) != 0)) {
                if ((SHCGEN_FPU_LEVEL() != 0 &&
                     (nth_operand(args, i)->type & SHCGEN_TY_BASE_MASK) ==
                         SHCGEN_TY_FLOAT) ||
                    (SHCGEN_DOUBLE_IN_REGS(g_request) &&
                     (nth_operand(args, i)->type & SHCGEN_TY_BASE_MASK) ==
                         SHCGEN_TY_DOUBLE)) {
                    reg = float_mask_to_register(
                        (int)(short)nth_operand(args, i)->desc->ftarget_regs);
                } else {
                    reg = single_bit_position(
                        (int)(short)nth_operand(args, i)->desc->target_regs);
                }
                load_slot_register_operands(SHCGEN_REGS_ADDRESS,
                                            nth_operand(args, i), slots);
                if ((nth_operand(args, i)->desc->eval_flags &
                     SHCGEN_PUSH_RESULT) != 0) {
                    slots[0] = &g_ea_postinc_r15;
                } else {
                    slots[0] = &nth_operand(args, i)->desc->dest;
                }
                slots[1] = new_ea_operand(SHC_EA_REG, (int)(signed char)reg, -1,
                                          0, 0, 0);
                tmpl = select_transfer_template(
                    0, SHCGEN_TRANSFER_AUTO, slots[0], slots[1], slots[2],
                    (int)(signed char)nth_operand(args, i)->type,
                    (int)nth_operand(args, i)->desc->usage,
                    nth_operand(args, i));
                if (tmpl != 0) {
                    emit_template_record_sequence_for_node(
                        nth_operand(args, i), tmpl->entries, slots,
                        (int)(signed char)nth_operand(args, i)->type);
                }
                free_slot_register_operands(SHCGEN_REGS_ADDRESS, slots);
                free_ea(slots[1]);
            }
        }

        // The stack the arguments hold: what their evaluation pushed, less what
        // the loads above popped.
        arg_bytes = g_sptravel - stack_before;
        if (SHCGEN_INDIRECT_DOUBLE(call) ||
            (call->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT) {
            // Push the address of the memory the result comes back in: a
            // struct's value, the call's dest, or the space reserved above. A
            // push of any address but R15 itself takes template_move_regs[1] as
            // its scratch register.
            SHCGEN_CLEAR_OPERANDS_FROM_3(slots)
            if ((call->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT &&
                (call->desc->value.type & SHC_EA_MODE_MASK) != 0) {
                slots[0] = &call->desc->value;
                slots[1] = &g_ea_predec_r15;
                slots[2] = new_ea_operand(
                    SHC_EA_REG, (int)call->desc->template_move_regs[1], -1, 0,
                    0, 0);
                tmpl = select_transfer_template(0, SHCGEN_TRANSFER_PUSH_ADDRESS,
                                                slots[0], slots[1], slots[2],
                                                (int)(signed char)call->type,
                                                (int)call->desc->usage, call);
                if (tmpl != 0) {
                    emit_template_record_sequence_for_node(
                        call, tmpl->entries, slots,
                        (int)(signed char)call->type);
                }
                free_ea(slots[2]);
            } else {
                desc = call->desc;
                // VC4 builds the originals of R10, R26, R28 and R03 only with
                // dest tested through desc, and VC6 those of R04 and later only
                // with call->desc read again. VC4 builds R32's and R01's from
                // either.
#if SHC_VC4
                if ((desc->dest.type & SHC_EA_MODE_MASK) != 0) {
#else
                if ((call->desc->dest.type & SHC_EA_MODE_MASK) != 0) {
#endif
                    // With SHCGEN_INDIRECT_RESULT dest holds the result's
                    // address, so dest itself is pushed, as a pointer.
                    // Otherwise dest's address is.
                    saved_type = call->type;
                    if ((desc->emit_flags & SHCGEN_INDIRECT_RESULT) != 0) {
                        xfer_kind = SHCGEN_TRANSFER_PUSH;
                        push_type = SHCGEN_TY_POINTER;
                        call->type = SHCGEN_TY_POINTER;
                    } else {
                        xfer_kind = SHCGEN_TRANSFER_PUSH_ADDRESS;
                        push_type = call->type;
                    }
                    slots[0] = &call->desc->dest;
                    slots[1] = &g_ea_predec_r15;
                    slots[2] = new_ea_operand(
                        SHC_EA_REG, (int)call->desc->template_move_regs[1], -1,
                        0, 0, 0);
                    // The first move register is the same one.
                    slots[2 + SHCGEN_TRANSFER_REG_COUNT] = new_ea_operand(
                        SHC_EA_REG, (int)call->desc->template_move_regs[1], -1,
                        0, 0, 0);
                    tmpl = select_transfer_template(
                        0, xfer_kind, slots[0], slots[1], slots[2],
                        (int)(signed char)push_type, (int)call->desc->usage,
                        call);
                    if (tmpl != 0) {
                        emit_template_record_sequence_for_node(
                            call, tmpl->entries, slots,
                            (int)(signed char)push_type);
                    }
                    call->type = saved_type;
                    free_ea(slots[2]);
                    free_ea(slots[2 + SHCGEN_TRANSFER_REG_COUNT]);
                } else {
                    // The reserved space starts arg_bytes above R15.
                    if (arg_bytes != 0) {
                        slots[1] = new_ea_operand(
                            SHC_EA_REG, (int)desc->template_move_regs[1], -1, 0,
                            0, 0);
                        slots[0] = new_ea_operand(SHC_EA_IMMEDIATE, -1, -1,
                                                  arg_bytes, 0, 0);
                        emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG,
                                          slots[0], copy_ea(slots[1]), 0);
                        emit_psd_for_node(SHC_OP_ADD, -1, 0, SHC_SIZE_LONG,
                                          copy_ea(&g_ea_r15), copy_ea(slots[1]),
                                          0);
                        emit_psd_for_node(SHC_OP_MOV, -1, 0, SHC_SIZE_LONG,
                                          slots[1], copy_ea(&g_ea_predec_r15),
                                          0);
                    } else {
                        emit_psd_for_node(SHC_OP_MOV, -1, 0, SHC_SIZE_LONG,
                                          copy_ea(&g_ea_r15),
                                          copy_ea(&g_ea_predec_r15), 0);
                    }
                }
            }
            arg_bytes += SHCGEN_RESULT_POINTER_BYTES;
        }

        load_node_address_register(callee);
        // SHCMDL marks a call in tail position SHCGEN_CALL_TAIL_CANDIDATE. A
        // jump in its place leaves no caller to release arguments from the
        // stack or to collect a result from memory, so either keeps the call.
        // So does an interrupt function.
        if ((call->val3 & SHCGEN_CALL_TAIL_CANDIDATE) != 0 &&
            IS_INTERRUPT == 0 &&
            (call->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_STRUCT &&
            (SHCGEN_DOUBLE_IN_REGS(g_request) ||
             (call->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_DOUBLE)) {
            // An argument that targets neither R4 to R7 nor an argument FPR is
            // on the stack.
            for (i = count_operands(args) - 1; i > 0; i--) {
                if ((nth_operand(args, i)->desc->target_regs &
                     SHCGEN_ARG_GPR_MASK) == 0 &&
                    (ARG_FPR_MASK &
                     (int)(short)nth_operand(args, i)->desc->ftarget_regs) ==
                        0) {
                    has_stack_arg = 1;
                }
            }
            if (count_operands(args) == 1 || has_stack_arg == 0) {
                call_flags = SHCGEN_TAIL_CALL;
            }
        }

        // From R26 on, prepare_argument_list_node sets SHCGEN_SET_FPSCR_PR
        // where FPSCR.PR may be 1 at the call. The FPRSET selects single
        // precision through two temporary registers.
#if SHC_RELEASE >= 5026
        if ((args->desc->mode_flags & SHCGEN_SET_FPSCR_PR) != 0) {
            slots[2] = new_ea_operand(
                SHC_EA_REG, (int)args->desc->template_regs[2], -1, 0, 0, 0);
            slots[3] = new_ea_operand(
                SHC_EA_REG, (int)args->desc->template_regs[3], -1, 0, 0, 0);
            emit_psd_for_node(SHC_OP_FPRSET, -1, 0, SHCGEN_FPRSET_SINGLE,
                              slots[2], slots[3], args);
        }
#endif

        // The callee's result operand locates the function. @Rn or @(0,Rn)
        // takes a JSR through Rn. An address that is a label alone takes a
        // CALL, or gives way to its #pragma inline_asm body. Any other address
        // is loaded into args->desc->template_regs[0] for a JSR.
        desc = callee->desc;
        if ((SHCGEN_RESULT_EA(desc)->type & SHC_EA_MODE_MASK) !=
                SHCGEN_EA_DIRECT_MEMORY &&
            (SHCGEN_RESULT_EA(desc)->type & SHC_EA_MODE_MASK) !=
                SHC_EA_IMMEDIATE) {
            if (((SHCGEN_RESULT_EA(desc)->type & SHC_EA_MODE_MASK) ==
                     SHC_EA_INDIRECT ||
                 ((SHCGEN_RESULT_EA(desc)->type & SHC_EA_MODE_MASK) ==
                      SHC_EA_DISP &&
                  SHCGEN_RESULT_EA(desc)->disp == 0 &&
                  SHCGEN_RESULT_EA(desc)->labels == 0)) &&
                SHCGEN_RESULT_EA(desc)->base != SHCGEN_FRAME_BASE) {
                slots[0] = copy_ea(SHCGEN_RESULT_EA(desc));
                if (slots[0]->base >= SHC_REG_R8 &&
                    slots[0]->base <= SHC_REG_R14) {
                    call_flags &= (unsigned char)~SHCGEN_TAIL_CALL;
                }
                emit_psd_instruction(SHC_OP_JSR, -1, 0, SHC_SIZE_LONG,
                                     (int)call_flags, slots[0], 0);
            } else {
                report_stage_message(SHCGEN_MSG_BAD_CALL_TARGET, g_msg_filn,
                                     (unsigned int)g_msg_line,
                                     (int)g_msg_listno, 0);
                goto after_call;
            }

        } else {
            if (SHCGEN_SINGLE_CALL_LABEL(desc)) {
                // _builtin_strcmp has no builtin ID, so its call is known by
                // the callee's name. It goes to _quick_strcmp1 where
                // SHCGEN_ALIGNED_STRING_ARG finds both arguments four-byte
                // aligned, else to _slow_strcmp1, and is never a tail call.
                // Before R31 the name at any callee's symx is compared, even
                // where the callee isn't an ID with a name.
#if SHC_RELEASE >= 5031
                if (callee->op == SHCGEN_IL_ID && callee->symx > 0 &&
                    CALLEE_NAME(callee) != 0 &&
                    strcmp(CALLEE_NAME(callee), "_builtin_strcmp") == 0) {
#else
                if (strcmp(CALLEE_NAME(callee), "_builtin_strcmp") == 0) {
#endif
                    // The list starts at the last C argument, so arg is
                    // strcmp's right argument and arg2 its left.
                    arg = args->child;
                    arg2 = (arg != 0) ? arg->next : 0;
                    // quick_strcmp keeps the test's answer, as in the
                    // originals. With a branch on the test itself, the
                    // function is 12 or 13 bytes shorter in VC4's releases.
                    // VC6 builds from either.
                    if (SHCGEN_ALIGNED_STRING_ARG(arg, right_type, arg->type) &&
                        SHCGEN_ALIGNED_STRING_ARG(arg2, left_type, left_type)) {
                        quick_strcmp = 1;
                    }
                    if (quick_strcmp) {
                        slots[0] = new_label_operand(SHCGEN_RT_QUICK_STRCMP1);
                    } else {
                        slots[0] = new_label_operand(SHCGEN_RT_SLOW_STRCMP1);
                    }
                    call_flags &= (unsigned char)~SHCGEN_TAIL_CALL;
                } else {
                    // VC4 builds its originals only with callee->desc read
                    // again here: from desc, each is 6 to 8 bytes short. VC6
                    // builds those of R04 and later only from desc: from
                    // callee->desc, R04's has 4079 bytes for 4076.
#if SHC_VC4
                    target = callee->desc;
#else
                    target = desc;
#endif
                    target_ea = SHCGEN_RESULT_EA(target);
                    slots[0] = copy_ea(target_ea);
                    slots[0]->type =
                        SHCGEN_EA_WITH_MODE(slots[0]->type, SHC_EA_IMMEDIATE);
                    slots[0]->type &= (unsigned char)~SHCGEN_EA_ADDRESS;
                    if (args->desc->template_regs[0] >= SHC_REG_R8 &&
                        args->desc->template_regs[0] <= SHC_REG_R14) {
                        call_flags &= (unsigned char)~SHCGEN_TAIL_CALL;
                    }
                }
                if (callee->op == SHCGEN_IL_ID &&
                    (g_symbol_table[SHCGEN_ABS_INDEX((int)callee->symx +
                                                     SHCGEN_SYMBOL_BIAS)]
                         .sym_flags &
                     SHCGEN_SYMFLAG_INLINE_ASM) != 0) {
                    // The body replaces the call. slots[0], made for the call,
                    // is never freed, as in the original.
                    if (find_inline_asm_offset(g_request, (int)callee->symx,
                                               &body_offset) != 0 &&
                        find_inline_asm_size(g_request, (int)callee->symx,
                                             &asm_size) != 0) {
                        fill_asm_record(&g_psd_scratch, SHC_OP_ASM,
                                        args->child->filn, args->child->line,
                                        body_offset, asm_size);
                        emit_psd_record(&g_psd_scratch, 0);
                    } else {
                        report_stage_message(
                            SHCGEN_MSG_MISSING_ASM_BODY, g_msg_filn,
                            (unsigned int)g_msg_line, (int)g_msg_listno, 0);
                    }
                    goto after_call;
                }
                emit_psd_instruction(
                    SHC_OP_CALL, (int)args->desc->template_regs[0], 0,
                    SHC_SIZE_LONG, (int)call_flags, slots[0], 0);
            } else {
                slots[0] = copy_ea(SHCGEN_RESULT_EA(desc));
                slots[0]->type =
                    SHCGEN_EA_WITH_MODE(slots[0]->type, SHC_EA_IMMEDIATE);
                slots[0]->type &= (unsigned char)~SHCGEN_EA_ADDRESS;
                slots[1] = new_ea_operand(
                    SHC_EA_REG, (int)args->desc->template_regs[0], -1, 0, 0, 0);
                target_ea = copy_ea(slots[1]);
                emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, slots[0],
                                  slots[1], 0);
                slots[1] = target_ea;
                // SHCGEN_EA_WITH_MODE's store, made through a signed char. Only
                // then does VC6 load slots[1] again for the register test
                // below, as the originals of R04 and later do. VC4 builds its
                // originals from either.
                *(signed char *)&slots[1]->type =
                    (signed char)((slots[1]->type &
                                   SHCGEN_EA_KEEP_HIGH_NIBBLE) |
                                  SHC_EA_DISP);
                if (slots[1]->base >= SHC_REG_R8 &&
                    slots[1]->base <= SHC_REG_R14) {
                    call_flags &= (unsigned char)~SHCGEN_TAIL_CALL;
                }
                emit_psd_instruction(SHC_OP_JSR, -1, 0, SHC_SIZE_LONG,
                                     (int)call_flags, slots[1], 0);
            }
        }
    after_call:
        // Release the arguments' stack, with any result address pushed above
        // and a reserved result that the call discards. nested_release marks
        // the release for SHCPEP as one made while something else is on the
        // stack: a pushed operand, or this call's own result, which stays for
        // the parent.
        nested_release = (unsigned char)(g_nested_operand_emit == 1 ||
                                         g_stmt_pushed_operand == 1);
        if (call->desc->usage == SHCGEN_USE_DISCARD &&
            (call->desc->dest.type & SHC_EA_MODE_MASK) == 0) {
            if (SHCGEN_INDIRECT_DOUBLE(call)) {
                arg_bytes += INDIRECT_DOUBLE_BYTES;
            } else if ((call->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT) {
                arg_bytes += struct_bytes;
            }
        } else if (reserved_result == 1) {
            nested_release = 1;
        }
        slots[0] = new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, arg_bytes, 0, 0);
        if (arg_bytes > SHCGEN_MAX_SP_IMMEDIATE) {
            slots[1] = new_ea_operand(
                SHC_EA_REG, (int)args->desc->template_regs[1], -1, 0, 0, 0);
            emit_psd_for_node(SHC_OP_MOVI, -1, (int)nested_release,
                              SHC_SIZE_LONG, slots[0], copy_ea(slots[1]), 0);
            emit_psd_for_node(SHC_OP_ADD, -1, (int)nested_release,
                              SHC_SIZE_LONG, slots[1], copy_ea(&g_ea_r15), 0);
            update_stack_travel(1, -arg_bytes, 0);
        } else {
            if (arg_bytes != 0) {
                emit_psd_for_node(SHC_OP_ADD, -1, (int)nested_release,
                                  SHC_SIZE_LONG, slots[0], copy_ea(&g_ea_r15),
                                  0);
            }
        }
    } else {
        // _builtin_asm's arguments are its body's offset in .asl and the body's
        // size in bytes.
        arg = args->child;
        arg2 = (arg != 0) ? arg->next : 0;
        fill_asm_record(&g_psd_scratch, SHC_OP_ASM, arg->filn, arg->line,
                        arg->val, arg2->val);
        emit_psd_record(&g_psd_scratch, 0);
    }
}
