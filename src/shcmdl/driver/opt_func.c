// optimize_function, the passes the full optimizer runs on one function, in
// their order.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"
#if defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

// Repeat eliminate_dead_stores and the expression passes while it changes the
// tree. VC6 builds R04 to R13's original only from this do-while: its code
// jumps from the end of the passes back to the call. From a for loop that
// breaks when g_tree_changed is 0, VC6 repeats the call and the test there,
// and optimize_function is 1166 bytes, not 1144. VC4.1 builds R10 to R03 from
// either.
#define ELIMINATE_DEAD_STORES()                                                \
    do {                                                                       \
        eliminate_dead_stores();                                               \
        if (g_tree_changed != 0) {                                             \
            opt_exp_all_blocks();                                              \
            build_dag_chains(DAG_WITH_DEF_USE);                                \
            g_opt_exp_identical_only = 1;                                      \
            opt_exp_all_blocks();                                              \
            g_opt_exp_identical_only = 0;                                      \
            free_du_tables();                                                  \
            optimize_all_block_expressions();                                  \
        } else {                                                               \
            break;                                                             \
        }                                                                      \
    } while (1)

void SHC_CDECL optimize_function(void)
{
#if defined(SHC_SF3)
    g_shcmdl_gcse_unrolled = 0;
#endif
#if SHC_RELEASE >= 5101
    g_aggregate_pass_done = 0;
#endif
    // Warn on the first sweep, while the source expressions are still
    // recognizable. The next sweep uses the DAG to find identical operands.
    // Later rounds can revisit the same statements.
    g_suppress_no_effect_warning = 0;
    opt_exp_all_blocks();
    g_suppress_no_effect_warning = 1;
    build_dag_chains(DAG_WITH_DEF_USE);
    g_opt_exp_identical_only = 1;
    opt_exp_all_blocks();
    g_opt_exp_identical_only = 0;
    free_du_tables();
    optimize_all_block_expressions();
    optimize_tail_calls();
    g_tree_changed = 1;

    if (g_loop_tree != 0) {
        g_do_test_changed = 0;
        move_increment_out_of_do_test(g_loop_tree);
        if (g_do_test_changed != 0) {
            rebuild_cfg_and_leaves();
        }
        build_dag_chains(DAG_WITH_DEF_USE);
        compute_dataflow(DATAFLOW_REACHING_DEFS);
        g_licm_pass = 0;
        hoist_loop_invariants(g_loop_tree);
        compute_loop_trip_counts(g_loop_tree);
        g_tree_changed = 0;
        optimize_loop_induction(g_loop_tree);
        if (g_tree_changed != 0) {
            free_du_tables();
            reoptimize_loop_expressions(g_loop_tree);
        }
    }

    // R01 and R03 always run both aggregate passes. From R04 on, each runs
    // only for a request with structreg set.
#if SHC_RELEASE >= 5104
    if (g_cmn_info->structreg != 0) {
        propagate_aggregate_addresses();
    }
#elif SHC_RELEASE >= 5101
    propagate_aggregate_addresses();
#endif
    ELIMINATE_DEAD_STORES();

    if (g_loop_tree != 0) {
        free_du_tables();
        reoptimize_loop_expressions(g_loop_tree);
        build_dag_chains(DAG_WITH_DEF_USE);
        compute_dataflow(DATAFLOW_REACHING_DEFS);
        g_licm_pass = 1;
        hoist_loop_invariants(g_loop_tree);
        if (g_cmn_info->cpu != SHCMDL_CPU_SH1 && g_loop_tree != 0) {
            g_dt_opt_changed = 0;
            convert_loops_to_decrement_test(g_loop_tree);
            if (g_dt_opt_changed != 0) {
                free_du_tables();
                optimize_all_block_expressions();
                g_tree_changed = 1;
                eliminate_dead_stores();
                g_tree_changed = 0;
                build_dag_chains(DAG_WITH_DEF_USE);
                compute_dataflow(DATAFLOW_REACHING_DEFS);
            }
        }
        if ((signed char)g_cmn_info->loop != 0 && g_loop_tree != 0) {
            // The unroller edits the IL tree. Drop the old links before
            // replacing the blocks they name, then number sites again.
            unroll_counted_loops(g_loop_tree);
            free_du_tables();
            rebuild_cfg_and_leaves();
            build_dag_chains(DAG_WITH_DEF_USE);
            compute_dataflow(DATAFLOW_REACHING_DEFS);
            if (g_loop_tree != 0) {
                compute_loop_trip_counts(g_loop_tree);
            }
        }
        invert_loops_to_guarded_do(g_loop_tree);
        if ((g_debug_flags & SHCMDL_DEBUG_LOOP_FLATTENING) != 0) {
            dump_tree(g_func_node, 0, TRACE_BEFORE_LP_FLAT);
            dump_cfg_blocks();
        }
        g_loops_flattened = 0;
        if (g_loop_tree != 0) {
            flatten_single_trip_loops(g_loop_tree);
        }
        if (g_loops_flattened != 0) {
            if ((g_debug_flags & SHCMDL_DEBUG_LOOP_FLATTENING) != 0) {
                dump_tree(g_func_node, 0, TRACE_AFTER_LOOPFLAT_S);
            }
            remove_unused_parameter_assignments();
            free_du_tables();
            reset_symbol_leaf_numbers();
            free_all_bblocks();
            free_loop_tree(g_loop_tree);
            // VC6 builds R04 to R13's original only with g_leaf_count stored
            // after the other two, here and after the CSE below: 15 of 1144
            // bytes differ with it first here. VC4.1 builds R10 to R03 either
            // way.
            g_loop_tree = 0;
            g_leafed_symbols = 0;
            g_leaf_count = 0;
            g_leaf_cond_depth = 0;
            build_control_flow_graph(g_func_node->child);
            insert_parameter_self_assignments();
            assign_leaf_numbers(g_func_node);
            if ((g_debug_flags & SHCMDL_DEBUG_LOOP_FLATTENING) != 0) {
                dump_tree(g_func_node, 0, TRACE_AFTER_LOOPFLAT_E);
            }
            g_tree_changed = 1;
            ELIMINATE_DEAD_STORES();
        }
    }

#if SHC_RELEASE >= 5101
#if SHC_RELEASE >= 5104
    if (g_cmn_info->structreg != 0) {
        split_aggregate_fields();
    }
#else
    split_aggregate_fields();
#endif
    // common_expression_to_temp can now share IL_QUALIFY nodes, even where
    // structreg left the fields in their structure.
    g_aggregate_pass_done = 1;
#endif
    free_du_tables();
    opt_exp_all_blocks();
    build_dag_chains(DAG_WITH_DEF_USE);
    g_opt_exp_identical_only = 1;
    opt_exp_all_blocks();
    g_opt_exp_identical_only = 0;
    free_du_tables();
    optimize_all_block_expressions();

    // A merge inserts jumps into the tree. Rebuild the graph to find which
    // copies of the shared statements are still reachable.
    if (g_cmn_info->size_flag != 0) {
        g_code_merged = 0;
        merge_common_code();
        if (g_code_merged != 0) {
            rebuild_cfg_and_leaves();
        }
    }

#if defined(SHC_SF3)
    shcmdl_iv_start0();
#endif
    global_cse();
    g_cse_changed = 0;
    common_subexpression_elimination();
    if (g_cse_changed != 0) {
        remove_unused_parameter_assignments();
        reset_symbol_leaf_numbers();
        free_all_bblocks();
        free_loop_tree(g_loop_tree);
        g_loop_tree = 0;
        g_leafed_symbols = 0;
        g_leaf_count = 0;
        g_leaf_cond_depth = 0;
        build_control_flow_graph(g_func_node->child);
        insert_parameter_self_assignments();
        assign_leaf_numbers(g_func_node);
        opt_exp_all_blocks();
        optimize_all_block_expressions();
    }

    if (g_loop_tree != 0 &&
        (g_loops_flattened != 0 || g_cse_changed != 0 || g_code_merged != 0)) {
        build_dag_chains(DAG_WITH_DEF_USE);
        compute_dataflow(DATAFLOW_REACHING_DEFS);
        compute_loop_trip_counts(g_loop_tree);
        free_du_tables();
    }

    allocate_registers();
    convert_for_loops_to_do(g_loop_tree);
    mark_referenced_functions();
    if ((g_debug_flags & SHCMDL_DEBUG_DUMP_LEAF_TABLE) != 0) {
        dump_leaf_table();
    }
}
