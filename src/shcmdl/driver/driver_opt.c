// process_input_functions and the three paths it chooses among for each
// function, and abort_function_optimization, which falls back from the
// other two to the first.
#include <setjmp.h>

#include "shcmdl/trace.h"
#include "shcmdl_driver.h"

// R4 through R14 and FR4 through FR15, before global register exclusions.
#define INITIAL_GPR_COUNT (SHCMDL_REG_R14 - SHCMDL_REG_R4 + 1)
#define INITIAL_FPR_COUNT (SHCMDL_REG_FR15 - SHCMDL_REG_FR4 + 1)

void SHC_CDECL process_function_op0_inline(il_node *func)
{
    func = read_il_operands(func);
    if (func == 0) {
        abort_function_optimization();
    }
    if ((g_debug_flags & SHCMDL_DEBUG_DUMP_TREES) != 0) {
        dump_tree(func, 0, TRACE_OP0INLINE_READ_TREE);
    }
    g_pool_bytes_in_use = 0;
    prepare_function_for_optimization(func);
    if ((g_debug_flags & SHCMDL_DEBUG_SKIP_OPT_EXP) == 0) {
        g_suppress_no_effect_warning = 0;
        opt_exp_all_blocks();
    }
    mark_referenced_functions();
    if ((g_debug_flags & SHCMDL_DEBUG_DUMP_TREES) != 0) {
        dump_tree(func, 0, TRACE_OP0INLINE_WRITE_TREE);
    }
    write_function_and_free(func);
    if ((g_debug_flags & SHCMDL_DEBUG_SKIP_POOL_CHECK) == 0) {
        if (g_pool_bytes_in_use > 0) {
            fatal_error(SHCMDL_MSG_POOL_LEAK);
        } else if (g_pool_bytes_in_use < 0) {
            fatal_error(SHCMDL_MSG_POOL_OVERFREED);
        }
    }
}

void SHC_CDECL process_function_expressions_only(void)
{
    il_node *node;
    il_node *condition_parent;
    int nested_blocks;
    short filn;
    unsigned short line;
    short listno;

    stock_fseek((shc_file *)g_tree_in_file, g_function_file_pos, SEEK_SET);
    // Copy IL_FUNC and its opening IL_BLOCK. Only the blocks inside this one
    // count toward nested_blocks.
    node = read_il_node();
    write_il_node(node);
    free_node(node);
    node = read_il_node();
    write_il_node(node);
    free_node(node);

    nested_blocks = 0;
    // The real parent has already been written. Give set_value_used_flag an
    // IL_IF condition so it treats the expression's result as used.
    condition_parent = alloc_node_or_null();
    condition_parent->op = IL_IF;
    while (1) {
        node = read_il_node();
        if (node->op == IL_E_BLOCK && nested_blocks == 0) {
            break;
        }
        if (node->op >= IL_CAST) {
            node = read_il_operands(node);
            if (node == 0) {
                fatal_error(SHC_MSG_READ_FAILED);
            }
            condition_parent->child = node;
            node->parent = condition_parent;
            if ((g_debug_flags & SHCMDL_DEBUG_SKIP_OPT_EXP) == 0) {
                // opt_exp can replace the root. Keep its source location for
                // the fold warnings and the IL output.
                filn = node->filn;
                line = node->line;
                listno = node->listno;
                g_suppress_no_effect_warning = 0;
                node = opt_exp(node);
                node->filn = filn;
                node->line = line;
                node->listno = listno;
                report_fold_warnings(node);
            }
            mark_referenced_functions_in_tree(node);
#if SHC_RELEASE >= 5103
            mark_address_taken_symbols(node);
#endif
            write_il_tree(node);
            free_tree(node);
        } else {
            if (node->op == IL_BLOCK) {
                nested_blocks++;
            } else if (node->op == IL_E_BLOCK) {
                nested_blocks--;
            }
            write_il_node(node);
            free_node(node);
        }
    }
    write_il_node(node);
    free_node(node);
    free_node(condition_parent);
}

void SHC_CDECL abort_function_optimization(void)
{
    label_rec *label;
    label_rec *next;
    int bucket;

    for (bucket = 0; bucket < CFG_LABEL_BUCKETS; bucket++) {
        for (label = g_label_hash[bucket]; label != 0; label = next) {
            next = label->next;
            free_list_cells(label->pending);
            pool_free(label, sizeof(*label));
        }
        g_label_hash[bucket] = 0;
    }
    free_list_cells(g_cfg_pending_jumps);
    free_list_cells(g_cfg_continue_jumps);
    free_list_cells(g_cfg_break_jumps);
    free_list_cells(g_return_preds);
    g_return_preds = 0;
    g_cfg_break_jumps = 0;
    g_cfg_continue_jumps = 0;
    // VC6 builds R04 to R13's original only with g_cfg_pending_jumps stored
    // before g_function_aborted: 13 of 360 bytes differ the other way. VC4.1
    // builds R10 to R03 either way.
    g_cfg_pending_jumps = 0;
    g_function_aborted = 1;
#if SHC_RELEASE >= 5103
    // The reread loses the function's expansions. R01 frees the field table
    // below but leaves this bit set.
    g_symtab[g_func_node->symx].extra_flags &= ~SYM_INLINE_EXPANDED;
#endif

    free_merge_tables();
    cse_free_tables();
#if SHC_RELEASE >= 5101
    free_aggregate_fields();
#endif
    free_induction_tables();
    free_register_allocation_tables();
    free_all_bblocks();
    free_loop_tree(g_loop_tree);
    g_loop_tree = 0;
    free_du_tables();
    pool_release_free_lists();
    report_message(SHCMDL_MSG_OPTIMIZATION_ABORTED, g_func_node,
                   g_symtab[g_func_node->symx].name);
    // Only the inliner restores the saved symbol, label and switch counts.
    // It also discards the scopes and switch tables it hasn't committed.
    if ((g_inline_flags.mask & INLINE_READY) == INLINE_READY) {
        reset_inline_state();
    }
    // Keep the .reg file in step with the function about to be reread. Its
    // header records no allocation and no optimization.
    if (g_cmn_info->optimize != 0) {
        write_reg_header(g_func_node->symx, 0, 0);
        write_reg_trailer(g_func_node->symx);
    }
    reset_symbol_leaf_numbers();
    reset_il_node_pool();
    longjmp(g_error_jmp_buf, 1);
}

void SHC_CDECL prepare_function_for_optimization(il_node *func)
{
    if ((signed char)g_cmn_info->nestinline != 0) {
        g_inline_pass = 1;
    } else {
        g_inline_pass = 0;
    }
    g_inline_scopes_changed = 0;
    for (; g_inline_pass <= (signed char)g_cmn_info->nestinline;
         g_inline_pass++) {
        if ((g_inline_flags.mask & INLINE_READY) == INLINE_READY) {
            if (g_cmn_info->symbol_count < g_symbol_limit &&
                g_cmn_info->label_count < SHCMDL_LABEL_LIMIT) {
                expand_inline_calls(func->child);
            } else {
                if (g_inline_pass < 2) {
                    g_inline_flags.bits.enabled = 0;
                }
                warn_uninlined_calls(func->child);
            }
        } else {
            warn_uninlined_calls(func->child);
        }
    }
    // special_change looks for a function with two pointer parameters before
    // its graph is built.
    if (g_cmn_info->optimize != 0 && g_cmn_info->speed == 1 &&
        SHCMDL_SPECIAL_CHANGE_ENABLED(g_cmn_info)) {
        special_change();
    }
    g_leaf_cond_depth = 0;
    build_control_flow_graph(func->child);
    insert_parameter_self_assignments();
    assign_leaf_numbers(func);
}

void SHC_CDECL process_input_functions(void)
{
    il_node *node;

    g_last_warned_line = 0;
    g_preg_map_general = g_gpr_alloc_order;
    g_int_reg_count = INITIAL_GPR_COUNT;
    g_preg_map_float = g_fpr_alloc_order;
#if SHC_RELEASE >= 5026
    g_preg_map_double = g_preg_map_double_table;
#endif
    g_float_reg_count = INITIAL_FPR_COUNT;
    g_float_arg_regs = (signed char)g_cmn_info->extra_reg;
    g_float_arg_reg_limit = g_float_arg_regs + 1;
    build_register_allocation_order();

    g_function_file_pos = (int)stock_ftell((shc_file *)g_tree_in_file);
    for (;;) {
        node = read_il_node();
        if (node->op != IL_FUNC && node->op != IL_ASM) {
            break;
        }
        if (node->op == IL_ASM) {
            write_il_node(node);
            free_node(node);
        } else {
            // VC6 builds R04 to R13's original only with g_opt_exp_pass stored
            // before g_fold_warnings: 9 of 525 bytes differ the other way.
            // VC4.1 builds R10 to R03 either way.
            g_opt_exp_pass = 0;
            g_fold_warnings = 0;
            if (g_cmn_info->optimize == 0 && g_inline_flags.bits.enabled == 0) {
                process_function_expressions_only();
            } else {
                g_saved_symbol_count = (short)g_cmn_info->symbol_count;
                g_saved_label_count = (short)g_cmn_info->label_count;
                g_saved_switch_count = g_cmn_info->next_switch_table;
                g_func_node = node;
                g_temp_symx = 0;
                // reset_symbol_leaf_numbers frees the list but leaves its
                // head in place. A failed operand read can reach that cleanup
                // before the first new leaf is numbered.
                g_leafed_symbols = 0;
                g_leaf_count = 0;
                g_function_aborted = 0;
                if (setjmp(g_error_jmp_buf) != 0) {
                    // The node pool is already reset. g_function_aborted stays
                    // 1, which keeps opt_exp from expanding unsigned float
                    // conversions during the reread. The next IL_FUNC resets
                    // the fold warnings and the expression pass.
                    process_function_expressions_only();
                } else if (g_cmn_info->optimize == 0 &&
                           g_inline_flags.bits.enabled != 0) {
                    process_function_op0_inline(node);
                } else {
                    node = read_il_operands(node);
                    if (node == 0) {
                        abort_function_optimization();
                    }
                    if ((g_debug_flags & SHCMDL_DEBUG_DUMP_TREES) != 0) {
                        dump_tree(node, 0, "read tree");
                    }
                    g_pool_bytes_in_use = 0;
                    prepare_function_for_optimization(node);
                    optimize_function();
                    if ((g_debug_flags & SHCMDL_DEBUG_DUMP_TREES) != 0) {
                        dump_tree(node, 0, TRACE_WRITE_TREE);
                    }
                    write_function_and_free(node);
                    if ((g_debug_flags & SHCMDL_DEBUG_SKIP_POOL_CHECK) == 0) {
                        if (g_pool_bytes_in_use > 0) {
                            fatal_error(SHCMDL_MSG_POOL_LEAK);
                        } else if (g_pool_bytes_in_use < 0) {
                            fatal_error(SHCMDL_MSG_POOL_OVERFREED);
                        }
                    }
                }
            }
        }
        g_function_file_pos = (int)stock_ftell((shc_file *)g_tree_in_file);
    }
    write_il_node(node);
}
