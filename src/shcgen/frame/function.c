// Generate one function: its storage, its body, its frame sizes and the
// registers it saves.
#include "shcgen_cache.h"
#include "shcgen_call.h"
#include "shcgen_db2.h"
#include "shcgen_frame.h"
#include "shcgen_ilb.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_psd.h"
#include "shcgen_reg_file.h"
#include "shcgen_statement.h"
#include "shcgen_sym_io.h"

// ADD #imm,R15 adds at most 127 and subtracts at most 128. EXIT therefore
// frees a frame of EXIT_NEEDS_R1 bytes or more through R1. ENTER allocates
// a frame of ENTER_NEEDS_R0 bytes or more through R0.
#define EXIT_NEEDS_R1 128
#define ENTER_NEEDS_R0 129

// The r0_var_reg that has SHCPEP copy no register into R0 on entry.
#define NO_R0_VAR_REG 0xff

// node's function symbol.
#define CURRENT_FUNCTION_SYMBOL                                                \
    g_symbol_table[SHCGEN_ABS_INDEX(                                           \
        (int)(short)(node->symx + SHCGEN_SYMBOL_BIAS))]

void SHC_CDECL end_function_code(shcgen_node *node)
{
    unsigned int fixed_bytes;
    unsigned int i;

    if (g_return_label != 0 && g_return_label_used != 0) {
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, g_return_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
    }
    g_current_aux_record->r0_var_reg = NO_R0_VAR_REG;
    if (g_request->optimize != 0 && g_no_reg_ranges == 0) {
        remap_register_variables_to_scratch_registers();
        g_used_gpr_mask |=
            (unsigned short)(g_function_temp_regs & SHCGEN_ARG_GPR_MASK);
    }
    // VC6 adds these as the originals do only with g_local_frame_size first.
    fixed_bytes = g_local_frame_size + g_max_temp_frame;
    if (fixed_bytes >= EXIT_NEEDS_R1) {
        g_used_gpr_mask |= SHCGEN_R1_MASK;
        if (fixed_bytes >= ENTER_NEEDS_R0) {
            g_used_gpr_mask |= SHCGEN_R0_MASK;
        }
    }
    // A function saves only the callee-saved registers it uses. An
    // interrupt handler saves every one it uses, R0 and R1 included.
    if ((CURRENT_FUNCTION_SYMBOL.sym_flags & SHCGEN_SYMFLAG_INTERRUPT) == 0) {
        g_used_gpr_mask &= SHCGEN_CALLEE_GPR_MASK;
        g_used_fpr_mask &= (unsigned short)SHCGEN_CALLEE_FPR_MASK();
    }
    if ((CURRENT_FUNCTION_SYMBOL.attr & SHCGEN_ATTR_REGSAVE) != 0) {
        g_used_gpr_mask |= SHCGEN_CALLEE_GPR_MASK;
        g_mac_regs_used |= SHC_SAVE_MACL | SHC_SAVE_MACH;
        g_used_fpr_mask |= (unsigned short)SHCGEN_CALLEE_FPR_MASK();
        g_saved_sys_mask |= SHC_SAVE_FPUL | SHC_SAVE_FPSCR;
    } else if ((CURRENT_FUNCTION_SYMBOL.attr & SHCGEN_ATTR_NOREGSAVE) != 0 ||
               (CURRENT_FUNCTION_SYMBOL.attr & SHCGEN_ATTR_NOREGALLOC) != 0) {
        SHCGEN_SIGNED_REG_MASK(g_used_gpr_mask) &= ~SHCGEN_CALLEE_GPR_MASK;
        // VC4.1 masks these bytes in memory, as the originals of R10 to R03
        // do, only through signed lvalues.
#if SHC_VC4
        *(signed char *)&g_mac_regs_used &= ~(SHC_SAVE_MACL | SHC_SAVE_MACH);
        g_used_fpr_mask &= (unsigned short)~SHCGEN_CALLEE_FPR_MASK();
        *(signed char *)&g_saved_sys_mask &= ~(SHC_SAVE_FPUL | SHC_SAVE_FPSCR);
#else
        g_mac_regs_used &= ~(SHC_SAVE_MACL | SHC_SAVE_MACH);
        g_used_fpr_mask &= (unsigned short)~SHCGEN_CALLEE_FPR_MASK();
        g_saved_sys_mask &= ~(SHC_SAVE_FPUL | SHC_SAVE_FPSCR);
#endif
    }
    // A #pragma global_register register keeps what the function leaves in
    // it. No save restores such a register, even under #pragma regsave.
    g_used_gpr_mask &=
        (unsigned short)~(g_request->global_reg_mask & SHCGEN_CALLEE_GPR_MASK);
    g_used_fpr_mask &= (unsigned short)~(
        SHCGEN_CALLEE_FPR_MASK() &
        (unsigned short)((int)g_request->global_reg_mask >> 16));
    if ((CURRENT_FUNCTION_SYMBOL.sym_flags & SHCGEN_SYMFLAG_INTERRUPT) == 0 &&
        g_request->macsave == 0) {
        g_mac_regs_used &= (unsigned char)~(SHC_SAVE_MACL | SHC_SAVE_MACH);
    }
    if ((CURRENT_FUNCTION_SYMBOL.sym_flags & SHCGEN_SYMFLAG_INTERRUPT) == 0) {
        g_saved_sys_mask = 0;
    }
    if (SHCGEN_FPU_LEVEL() == 0) {
        g_used_fpr_mask = 0;
        g_saved_sys_mask = 0;
    }
    g_current_aux_record->frame_size = fixed_bytes;
    g_current_aux_record->gpr_mask = g_used_gpr_mask;
    g_current_aux_record->fpr_mask = g_used_fpr_mask;
    g_current_aux_record->mac_mask = g_mac_regs_used;
    g_current_aux_record->sys_mask = g_saved_sys_mask;
    g_current_aux_record->max_frame =
        g_max_sptravel + g_max_temp_frame + g_local_frame_size;
    for (i = 0; i < sizeof(g_current_aux_record->used_routines); i++) {
        ((unsigned char *)g_used_routine_bits)[i] |=
            g_current_aux_record->used_routines[i];
    }
    if ((int)g_current_aux_record->frame_size < 0 ||
        (int)g_current_aux_record->max_frame < 0) {
        report_stage_message(SHCGEN_MSG_FRAME_OVERFLOW, node->filn,
                             (unsigned int)node->line, (int)node->listno, 0);
    }
    g_current_aux_record->end_serial = g_stmt_serial;
    fill_psd_record(&g_psd_scratch, SHC_OP_EXIT, SHC_SIZE_LONG, 0,
                    g_stmt_serial, g_msg_filn, g_msg_line, 0, 0, 0, 0);
    emit_psd_record(&g_psd_scratch, 0);
    // An EXIT that emit_psd_record dropped as unreachable restores nothing,
    // so ENTER saves nothing, PR included.
    if (g_exit_record_dropped != 0) {
        g_current_aux_record->gpr_mask = 0;
        g_current_aux_record->fpr_mask = 0;
        g_current_aux_record->mac_mask = 0;
        g_current_aux_record->sys_mask = 0;
        // Through a short lvalue, VC4 and VC6 OR the whole word, as the
        // originals do. On the unsigned field they OR only its high byte.
        *(short *)&g_current_aux_record->flags |= (short)SHC_AUX_NO_PR_SAVE;
#if SHC_RELEASE >= 5103
        g_current_aux_record->flags |= SHCGEN_AUX_DROPPED_EXIT;
#endif
    }
}

void SHC_CDECL generate_function(shcgen_node *func)
{
    g_msg_filn = func->filn;
    g_msg_line = func->line;
    g_current_aux_record = &g_aux_records[SHCGEN_NODE_SYMBOL(func).func_index];
    if (g_current_section->id != SHCGEN_NODE_SYMBOL(func).section_id) {
        g_current_section =
            find_section_record(g_request, SHCGEN_NODE_SYMBOL(func).section_id);
        fill_section_record(&g_psd_scratch, SHC_OP_PROGRAM,
                            SHCGEN_NODE_SYMBOL(func).section_id);
        emit_psd_record(&g_psd_scratch, 0);
        g_avoid_reg_mask = 0;
    }
    fill_line_record(&g_psd_scratch, SHC_OP_LINE, func->filn, func->line,
                     SHCGEN_LINE_BLOCK);
    emit_psd_record(&g_psd_scratch, 0);
    if (g_request->optimize == 0) {
        fill_psd_record(&g_psd_scratch, SHC_OP_BBGN, SHC_SIZE_LONG, 0,
                        g_stmt_serial, g_msg_filn, g_msg_line, 0, 0, 0, 0);
        emit_psd_record(&g_psd_scratch, 0);
    }
    if (read_ilb_node(g_ilb_file) == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, func->filn,
                             (unsigned int)func->line, (int)func->listno, 0);
    }
    // read_ilb_node attaches func's outermost block as its child, and
    // assign_function_storage places the locals from that block's symbol.
    assign_function_storage(func);
    // DB2 records where each parameter arrives and where it lives. The
    // symbol's storage holds the first only until begin_function_code moves
    // the parameter home.
    if (g_request->debug_enabled != 0) {
        write_db2_function_locations(func);
    }
    begin_function_code(func);
    generate_statement(func->child);
    unlink_and_free_subtree(func->child);
    end_function_code(func);
    if (g_request->debug_enabled != 0) {
        write_db2_lreg_table();
    }
    if (g_request->optimize == 0) {
        fill_psd_record(&g_psd_scratch, SHC_OP_BEND, SHC_SIZE_LONG, 0,
                        g_stmt_serial, g_msg_filn, g_msg_line, 0, 0, 0, 0);
        emit_psd_record(&g_psd_scratch, 0);
    }
}

void SHC_CDECL assign_function_storage(shcgen_node *func)
{
    unsigned short lreg_gprs;
    unsigned short lreg_fprs;
    shcgen_reg_range *range;
    shcgen_reg_range *next;
    // VC4.1 builds R10's original only with lreg_fprs copied to this signed
    // short. Without it the function has 700 bytes, not 698.
#if SHC_VC4 && SHC_RELEASE == 5010
    short saved_fpr_mask;
#endif
    short reg;
    int i;

    g_frame_end = SHCGEN_FRAME_START;
    // Each compiler builds its releases only with these stores in its own
    // order.
#if SHC_VC6
    lreg_gprs = 0;
    lreg_fprs = 0;
    SHCGEN_SIGNED_REG_MASK(g_used_gpr_mask) = 0;
    g_var_gpr_mask = 0;
    g_used_fpr_mask = 0;
    g_var_fpr_mask = 0;
    g_function_temp_regs = 0;
    g_mac_regs_used = 0;
    g_saved_sys_mask = 0;
    g_sptravel = 0;
    g_local_frame_size = 0;
    g_last_chosen_reg = -1;
    g_max_sptravel = 0;
    g_max_temp_frame = 0;
    g_stmt_serial = 0;
    g_lreg_entry_count = 0;
    g_assigned_symbol_count = 0;
#else
    lreg_gprs = 0;
    SHCGEN_SIGNED_REG_MASK(g_used_gpr_mask) = 0;
    g_var_gpr_mask = 0;
    g_mac_regs_used = 0;
    g_used_fpr_mask = 0;
    g_saved_sys_mask = 0;
    g_var_fpr_mask = 0;
    g_sptravel = 0;
    g_function_temp_regs = 0;
    g_local_frame_size = 0;
    g_lreg_entry_count = 0;
    g_max_sptravel = 0;
    g_max_temp_frame = 0;
    g_assigned_symbol_count = 0;
    g_stmt_serial = 0;
    lreg_fprs = 0;
#endif
#if SHC_RELEASE >= 5103
    g_lreg_gpr_mask = 0;
    g_lreg_fpr_mask = 0;
#endif
    g_gpr_contents_stack = 0;
#if SHC_RELEASE != 5010
    g_fpscr_pr_stack = 0;
#endif
#if SHC_RELEASE >= 5103
    g_last_call_record = 0;
#endif
#if !SHC_VC6
    g_last_chosen_reg = -1;
#endif
#if SHC_RELEASE != 5010
    // A function starts with FPSCR.PR set only on an SH-4 compiled for double
    // precision.
    if (g_request->cpu == SHCGEN_CPU_SH4 &&
        g_request->fpu_precision == SHCGEN_PRECISION_DOUBLE) {
        g_fpscr_pr = SHCGEN_FPSCR_PR_DOUBLE;
    } else {
        g_fpscr_pr = SHCGEN_FPSCR_PR_SINGLE;
    }
#endif
    // Each cache slot's free ranges belong to the function before. Free
    // them, then clear the slot.
    for (i = 0; i < SHCGEN_CACHE_SLOTS; i++) {
        range = g_gpr_contents[i].free_ranges;
        while (range != 0) {
            next = range->next;
            pool_free(range, sizeof *range);
            range = next;
        }
        zero_words(&g_gpr_contents[i],
                   (int)(sizeof(shcgen_reg_content) / sizeof(unsigned int)));
        range = g_fpr_contents[i].free_ranges;
        while (range != 0) {
            next = range->next;
            pool_free(range, sizeof *range);
            range = next;
        }
        zero_words(&g_fpr_contents[i],
                   (int)(sizeof(shcgen_reg_content) / sizeof(unsigned int)));
    }
    // lreg_gprs and lreg_fprs reserve the registers REG gives out, from R4 and
    // FR4 up. From R26 on, a DR reserves both its FRs.
    if (g_request->optimize != 0) {
        read_reg_file_lreg_table();
        if (g_no_reg_ranges == 0) {
            for (i = 0; g_lreg_table[i].lreg != 0; i++) {
                reg = g_lreg_table[i].reg;
                if (reg <= SHC_REG_SP && reg >= SHC_REG_R4) {
                    lreg_gprs |= (unsigned short)(1 << reg);
                } else if (reg <= SHC_REG_FR15 && reg >= SHC_REG_FR4) {
                    lreg_fprs |= (unsigned short)(1 << (reg - SHC_REG_FR0));
#if SHC_RELEASE != 5010
                } else if (reg <= SHC_REG_DR14 && reg >= SHC_REG_DR4) {
                    lreg_fprs |= (unsigned short)SHCGEN_DR_PAIR_BITS(reg);
#endif
                }
            }
        }
    }
#if SHC_VC4 && SHC_RELEASE == 5010
    saved_fpr_mask = (short)lreg_fprs;
    SHCGEN_SIGNED_REG_MASK(g_used_gpr_mask) = lreg_gprs;
    g_used_fpr_mask = saved_fpr_mask;
#else
    SHCGEN_SIGNED_REG_MASK(g_used_gpr_mask) = lreg_gprs;
    g_used_fpr_mask = lreg_fprs;
#endif
#if SHC_RELEASE >= 5103
    // These hold REG's registers alone, before the pragmas and the parameters
    // add theirs. record_call_registers takes them out of a call's reg_mask,
    // and puts back those live at the call.
    g_lreg_gpr_mask = (short)lreg_gprs;
    g_lreg_fpr_mask = (short)lreg_fprs;
#endif
    // #pragma regsave and noregalloc reserve every callee-saved register
    // before the parameters get homes. noregsave changes the exit masks
    // alone.
    if ((SHCGEN_NODE_SYMBOL(func).attr & SHCGEN_ATTR_REGSAVE) != 0 ||
        (SHCGEN_NODE_SYMBOL(func).attr & SHCGEN_ATTR_NOREGALLOC) != 0) {
        SHCGEN_SIGNED_REG_MASK(g_used_gpr_mask) = SHCGEN_CALLEE_GPR_MASK;
        g_used_fpr_mask = (unsigned short)SHCGEN_CALLEE_FPR_MASK();
    }
    SHCGEN_SIGNED_REG_MASK(g_used_gpr_mask) |=
        (unsigned short)((unsigned short)g_request->global_reg_mask &
                         SHCGEN_CALLEE_GPR_MASK);
    g_var_gpr_mask = SHCGEN_SIGNED_REG_MASK(g_used_gpr_mask);
    g_used_fpr_mask |=
        (unsigned short)(SHCGEN_CALLEE_FPR_MASK() &
                         (unsigned short)((int)g_request->global_reg_mask >>
                                          16));
    g_var_fpr_mask = g_used_fpr_mask;
    assign_parameter_storage(func);
    // Moving a parameter can free its incoming register, which REG may give
    // a logical register too. REG's registers go back in before the locals
    // are placed.
    SHCGEN_SIGNED_REG_MASK(g_used_gpr_mask) |= lreg_gprs;
    g_var_gpr_mask = SHCGEN_SIGNED_REG_MASK(g_used_gpr_mask);
#if SHC_VC4 && SHC_RELEASE == 5010
    g_used_fpr_mask |= saved_fpr_mask;
#else
    g_used_fpr_mask |= lreg_fprs;
#endif
    g_var_fpr_mask = g_used_fpr_mask;
    assign_block_local_storage((int)func->child->symx + SHCGEN_SYMBOL_BIAS,
                               g_frame_end);
    // The originals test the remainder before they mask. With the mask alone,
    // the function is 18 bytes shorter in VC4.1's releases. In VC6's, it is 2
    // bytes shorter.
    if ((g_frame_end % 4) != 0) {
        g_frame_end &= ~3;
    }
    if (g_request->optimize != 0 && g_no_reg_ranges == 0) {
        assign_lreg_storage();
        // mark_arg_register_lregs_holding_parameters reads
        // g_current_function, which begin_function_code sets only later.
        g_current_function = (short)(func->symx + SHCGEN_SYMBOL_BIAS);
        mark_arg_register_lregs_holding_parameters();
    }
    g_local_frame_size = (unsigned int)(SHCGEN_FRAME_START - g_frame_end);
}

int SHC_CDECL is_register_parameter_of_current_function(short symno)
{
    shcgen_param_block *blk;
    int found;
    unsigned int i;
    short param_sym;

    found = 0;
    param_sym = 0;
    for (blk = g_symbol_table[SHCGEN_ABS_INDEX((int)g_current_function)]
                   .info.params;
         blk != 0 && param_sym != -1; blk = blk->next) {
        for (i = 0; i < sizeof blk->symno / sizeof blk->symno[0]; i++) {
            param_sym = blk->symno[i];
            if (param_sym == -1) {
                break;
            }
            if (param_sym == symno &&
                (blk->state[i] & SHCGEN_PARAM_IN_REG) != 0) {
                found = 1;
            }
        }
    }
    return found;
}
