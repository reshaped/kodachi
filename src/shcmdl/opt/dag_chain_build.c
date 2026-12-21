// One block's DAG, built anew.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_dag.h"
#include "shcmdl_driver.h"

void SHC_CDECL build_block_dag_chain(bblock *block, int make_du)
{
    const node_list *stmt;
    il_node *head;
    struct leaf_id_cell *next_leaf;
    node_cell *next_constant;
    node_cell *constant;
    node_list *next_expression;
    node_list *expression;
    int i;

    if ((g_debug_flags & SHCMDL_DEBUG_DAG_TRACE) != 0) {
        printf(TRACE_DAG_CHAIN_START);
    }
    g_make_du = (char)make_du;
    g_dag_block = block;

    block->startpp = (unsigned short)g_def_count;
    g_dag_reserved_1 = 0;
    g_dag_reserved_0 = 0;
    g_value_number = 0;
    g_defined_leaves = 0;
    g_in_builtin_call = 0;
    for (stmt = g_dag_block->ilnode; stmt != 0; stmt = stmt->next) {
        build_dag(stmt->node);
    }
    // Close each leaf's last chain in the block. Its newest read gets
    // IL_LAST_LOCAL_USE. With g_make_du set, a store that heads it reaches the
    // block's exit, and record_definition numbers it.
    while (g_defined_leaves != 0) {
        head = g_leaf_table[g_defined_leaves->nleaf].lastnd;
        if (head->refchn != 0) {
            head->refchn->flag |= IL_LAST_LOCAL_USE;
        } else if ((g_op_class[(int)head->op] & OP_DEFINES_LEAF) == 0) {
            head->flag |= IL_LAST_LOCAL_USE;
        }
        if (g_make_du != 0) {
            record_definition(head);
        }
        g_leaf_table[g_defined_leaves->nleaf].lastnd = 0;
        next_leaf = g_defined_leaves->next;
        pool_free(g_defined_leaves, sizeof(*g_defined_leaves));
        g_defined_leaves = next_leaf;
    }
    g_dag_block->endpp = (unsigned short)g_def_count;

    for (i = 0; i < CONST_HASH_BUCKETS; i++) {
        for (constant = g_const_hash[i]; constant != 0;
             constant = next_constant) {
            next_constant = constant->next;
            pool_free(constant, sizeof(*constant));
        }
        g_const_hash[i] = 0;
    }
    for (i = 0; i < EXPR_HASH_BUCKETS; i++) {
        for (expression = g_expr_hash[i]; expression != 0;
             expression = next_expression) {
            next_expression = expression->next;
            pool_free(expression, sizeof(*expression));
        }
        g_expr_hash[i] = 0;
    }
    free_memory_refs();
    if ((g_debug_flags & SHCMDL_DEBUG_DAG_TRACE) != 0) {
        printf(TRACE_DAG_CHAIN_END_BLOCK_NO, (int)g_dag_block->number);
        printf(TRACE_NODE_VAL_NO);
        for (stmt = g_dag_block->ilnode; stmt != 0; stmt = stmt->next) {
            dump_dag_chain_node(stmt->node);
        }
        stock_fflush(&g_stdout_file);
    }
}
