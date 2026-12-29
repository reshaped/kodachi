// The dominator pass's driver, and its numbering of constants and variables
// into classes that span blocks.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

int SHC_CDECL in_conditional_operator(il_node *node)
{
    while ((node->flag & IL_STATEMENT_ROOT) == 0) {
        if (node->op == IL_OR || node->op == IL_COND || node->op == IL_AND) {
            return 1;
        }
        node = node->parent;
    }
    if (node->op == IL_OR || node->op == IL_COND || node->op == IL_AND) {
        return 1;
    }
    return 0;
}

void SHC_CDECL global_cse(void)
{
    bblock *block;
    node_list *cell;

    // VC6 emits these stores in the order written.
    g_cse_variables = 0;
    g_value_number = 0;
    g_cse_cond_depth = 0;
    for (block = g_f_chain->f_next; block != 0; block = block->f_next) {
        gcse_number_block(block);
    }
    for (cell = g_cse_variables; cell != 0; cell = cell->next) {
        if (cell->node->op == IL_ID) {
            g_leaf_table[cell->node->nleaf].lastnd = 0;
        }
    }
#if defined(SHC_SF3)
    shcmdl_castmul_begin();
#endif
    for (block = g_f_chain->f_next; block != 0; block = block->f_next) {
        cse_global_block(block);
    }
    cse_free_tables();
    if (g_debug_flags == SHCMDL_DEBUG_DUMP_TREES) {
        dump_tree(g_func_node, 0, TRACE_AFTER_GLBX_CNT_TREE);
    }
}

void SHC_CDECL gcse_number_block(bblock *block)
{
    node_list *stmt;

    g_in_builtin_call = 0;
    g_memory_clobbered = 0;
    for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
        gcse_number_tree(stmt->node, block);
    }
}

int SHC_CDECL is_memory_safe_builtin(char *name)
{
    int i;

    for (i = 0; g_memory_safe_builtins[i] != 0; i++) {
        if (strcmp(g_memory_safe_builtins[i], name) == 0) {
            return 1;
        }
    }
    return 0;
}

void SHC_CDECL gcse_number_conditional(il_node *node, bblock *block)
{
    il_node *child;

    child = node->child;
    gcse_number_tree(child, block);
    g_cse_cond_depth++;
    for (child = child->next; child != 0; child = child->next) {
        gcse_number_tree(child, block);
    }
    g_cse_cond_depth--;
    cse_clear_node(node);
}

void SHC_CDECL gcse_number_constant(il_node *node, bblock *block)
{
    il_node *match;

    match = find_equal_constant(node);
    if (match != 0) {
        cse_join_class(match, node);
        node->cse_block = block;
    } else if (g_cse_cond_depth) {
        cse_clear_node(node);
    } else {
        cse_new_class(node, block);
        cse_hash_constant(node);
    }
}

void SHC_CDECL gcse_number_variable(il_node *node, bblock *block)
{
    il_node *parent;
    il_node *head;

    parent = node->parent;
    if (parent->op == IL_AMPER || (node->type & TY_VOLATILE) != 0 ||
        (g_leaf_table[node->nleaf].flag & LF_CNDASS) != 0) {
        cse_clear_node(node);
        return;
    }
    if ((g_op_class[(int)parent->op] & OP_DEFINES_LEAF) != 0 &&
        parent->child == node) {
        return;
    }
    // A clobber stops a memory-dependent read from joining the class, but
    // leaves the class in lastnd. With no class, such a read starts one even
    // after a clobber, unless the read may not run.
    head = g_leaf_table[node->nleaf].lastnd;
    if (head != 0) {
        if (TY_IS_STRUCT(node->type) || TY_IS_ARRAY(node->type) ||
            (node->type & TY_BASE_MASK) == TY_FUNCTION ||
            (g_leaf_table[node->nleaf].flag &
             (LF_STATIC | LF_CNDASS | LF_IMPVOL)) != 0) {
            if (!g_memory_clobbered) {
                cse_join_class(head, node);
                node->cse_block = block;
            } else {
                cse_clear_node(node);
            }
        } else {
            cse_join_class(head, node);
            node->cse_block = block;
        }
    } else if (TY_IS_STRUCT(node->type) || TY_IS_ARRAY(node->type) ||
               (node->type & TY_BASE_MASK) == TY_FUNCTION ||
               (g_leaf_table[node->nleaf].flag &
                (LF_STATIC | LF_CNDASS | LF_IMPVOL)) != 0) {
        if (g_cse_cond_depth) {
            cse_clear_node(node);
        } else {
            cse_new_class(node, block);
            g_leaf_table[node->nleaf].lastnd = node;
            cse_record_variable(node, block);
        }
    } else {
        cse_new_class(node, block);
        g_leaf_table[node->nleaf].lastnd = node;
        cse_record_variable(node, block);
    }
}

void SHC_CDECL cse_join_class(il_node *head, il_node *node)
{
    node->cse_head = head;
    node->cse_next = head->cse_next;
    head->cse_next = node;
    node->refcnt = 0;
    if (head->pp != 0) {
        node->pp = head->pp;
    } else if (node->cse_next != 0) {
        node->pp = node->cse_next->pp;
    } else {
        g_value_number++;
        node->pp = (unsigned short)g_value_number;
    }
    if (!TY_IS_STRUCT(head->type)) {
        head->refcnt++;
    }
}

void SHC_CDECL cse_new_class(il_node *node, bblock *block)
{
    // VC6 emits these stores in the order written.
    node->cse_block = block;
    node->cse_head = node;
    node->cse_next = 0;
    node->refcnt = 1;
    g_value_number++;
    node->pp = (unsigned short)g_value_number;
}

void SHC_CDECL cse_hash_constant(il_node *node)
{
    int bucket;
    node_cell *cell;

    bucket =
        SHCMDL_CONST_HASH_REMAINDER(node->val2, node->val3.word, node->val);
    if (bucket < 0) {
        bucket = -bucket;
    }
    cell = (node_cell *)pool_alloc(sizeof(node_cell));
    if (cell == 0) {
        cse_out_of_memory();
    }
    cell->node = node;
    cell->next = g_const_hash[bucket];
    g_const_hash[bucket] = cell;
}

void SHC_CDECL cse_record_variable(il_node *node, bblock *block)
{
    node_list *cell;

    cell = (node_list *)pool_alloc(sizeof(node_list));
    if (cell == 0) {
        cse_out_of_memory();
    }
    node->cse_block = block;
    cell->node = node;
    cell->next = g_cse_variables;
    g_cse_variables = cell;
}

void SHC_CDECL cse_clear_node(il_node *node)
{
    // VC6 emits these stores in the order written.
    node->cse_block = 0;
    node->cse_head = 0;
    node->cse_next = 0;
    node->refcnt = 0;
    node->pp = 0;
}

// cse_global_block is defined ahead of cse_record_memory_ref. In the other
// order VC4.1 gives the statement cursor of R32's cse_global_block, which R28
// links too, EDI for ESI.
void SHC_CDECL cse_global_block(bblock *block)
{
    node_list *stmt;

    for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
        cse_global_tree(stmt->node, block);
    }
}

void SHC_CDECL cse_record_memory_ref(il_node *node, bblock *block)
{
    node_list *cell;

    cell = (node_list *)pool_alloc(sizeof(node_list));
    if (cell == 0) {
        cse_out_of_memory();
    }
    cell->node = node;
    cell->next = g_memory_refs;
    g_memory_refs = cell;
    node->cse_block = block;
}

il_node *SHC_CDECL cse_global_tree(il_node *node, bblock *block)
{
    il_node *child;
    bblock *blk;

    for (child = node->child; child != 0; child = child->next) {
        child = cse_global_tree(child, block);
    }
    if ((node->op == IL_ID && node->symx > 0 &&
         g_symtab[node->symx].sclass >= SYM_GLOBAL &&
         g_symtab[node->symx].sclass <= SYM_BLOCK_STATIC) ||
        g_op_class[(int)node->op] == OP_ORDERED ||
        g_op_class[(int)node->op] == OP_COMMUTATIVE ||
        g_op_class[(int)node->op] == OP_MEMORY) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (tree_has_temp_id(node) && shcmdl_temp_expr_skip(node)) {
            return node;
        }
#else
        if (tree_has_temp_id(node)) {
            return node;
        }
#endif
        node = cse_eliminate_node(node, block);
        for (blk = g_f_chain->f_next; blk != 0; blk = blk->f_next) {
            blk->flag &= ~(CSE_PATH_VISITED | CSE_EXPR_KILLED);
        }
    }
    return node;
}
