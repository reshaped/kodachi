// Run the register allocator over one function.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"

void SHC_CDECL allocate_registers(void)
{
    noalloc_leaf *leaf;

    if ((g_debug_flags & SHCMDL_DEBUG_SKIP_REGALLOC) != 0) {
        printf(TRACE_REGALLOC_SKIPPED);
        write_reg_header(g_func_node->symx, 1, 1);
        g_lreg_count = 1;
        // assign_registers_without_allocation deals g_int_reg_count itself
        // as the next register: R14 down to R4, then memory numbers from -1
        // down.
        g_int_reg_count = SHCMDL_REG_R14;
        g_noalloc_leaf_regs = 0;
        assign_registers_without_allocation(g_func_node);
        write_reg_trailer(g_func_node->symx);
        for (leaf = g_noalloc_leaf_regs; leaf != 0;
             leaf = g_noalloc_leaf_regs) {
            g_noalloc_leaf_regs = g_noalloc_leaf_regs->next;
            pool_free(leaf, sizeof(*leaf));
        }
        return;
    }
    if ((g_debug_flags & SHCMDL_DEBUG_REG_DUMP) != 0) {
        printf(TRACE_TARGET_FUNCTION_NAME, g_symtab[g_func_node->symx].name);
    }
    // The loop passes need only reaching definitions. A web's life ranges
    // also need the uses live on entry to and exit from each block.
    build_dag_chains(DAG_WITH_DEF_USE);
    compute_dataflow(DATAFLOW_WITH_LIVENESS);
    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        dump_tree(g_func_node, 0, TRACE_REGISTER_ALLOCATION_BEFORE);
    }
    link_def_use_webs();
    g_lreg_list = 0;
    g_candidate_list_tail = 0;
    prepare_register_allocation();
    g_regalloc_phase = 1;
    weigh_common_expression_candidates();
    compute_lreg_priorities_and_life_areas();
    build_lreg_clash_lists();
    coalesce_copy_webs();
    compute_lreg_profits();
    sort_lregs_by_profit();
    assign_argument_registers();
    assign_parameter_registers();
    g_regalloc_phase = 2;
    assign_physical_registers();
    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        dump_block_table(g_f_chain, TRACE_AFTER_PHYSICALREG);
    }
    g_regalloc_phase = 3;
    allocate_block_registers();
    collect_memory_frequencies();
    clear_unlinked_block_statements();
    if ((g_debug_flags & SHCMDL_DEBUG_REG_DUMP) != 0) {
        dump_tree(g_func_node, 0, TRACE_POST_REGALLOC_TREE);
    }
    if ((g_debug_flags & SHCMDL_DEBUG_REGALLOC) != 0) {
        dump_loop_tree_titled(g_loop_tree, TRACE_REGISTER_ALLOCATION_AFTER);
        dump_leaf_table();
        dump_logical_register_list(TRACE_AFTER_BLOCKREG);
    }
    remove_unused_parameter_assignments();
    g_next_expp = 1;
    number_expps(g_func_node);
    if (g_mem_freq_list != 0) {
        renumber_memory_locations();
    }
    write_register_allocation_table();
    free_register_allocation_tables();
    free_du_tables();
}
