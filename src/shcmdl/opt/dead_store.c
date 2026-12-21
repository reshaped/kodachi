// Dead-store elimination over the function's blocks.
#include "shcmdl_dag.h"
#include "shcmdl_driver.h"

void SHC_CDECL eliminate_dead_stores(void)
{
    bblock *blk;
    node_list *stmt;

    if (g_tree_changed == 1) {
        build_dag_chains(DAG_WITH_DEF_USE);
        compute_dataflow(DATAFLOW_REACHING_DEFS);
    }
    g_tree_changed = 0;
    for (blk = g_f_chain->f_next; blk != 0; blk = blk->f_next) {
        for (stmt = blk->ilnode; stmt != 0; stmt = stmt->next) {
            stmt->node = eliminate_dead_stores_in_tree(stmt->node);
            if ((g_debug_flags & SHCMDL_DEBUG_DEAD_STORES) != 0) {
                dump_tree(stmt->node, 0, "ggg");
            }
        }
    }
    if (g_tree_changed == 1) {
        free_du_tables();
    }
}

il_node *SHC_CDECL eliminate_dead_stores_in_tree(il_node *node)
{
    il_node *cur;

    set_value_used_flag(node);
    for (cur = node->child; cur != 0; cur = cur->next) {
        cur = eliminate_dead_stores_in_tree(cur);
    }
    return eliminate_dead_store(node);
}
