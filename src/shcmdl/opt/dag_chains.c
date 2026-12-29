// The DAG over the function's blocks with its definitions, and where global
// common expressions go.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_cse.h"
#include "shcmdl_dag.h"
#include "shcmdl_driver.h"
#include "shcmdl_opt.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcmdl_v4_rules.h"
#endif

void SHC_CDECL build_dag_chains(int make_du)
{
    bblock *block;

    g_def_count = 0;
    g_use_count = 0;
    for (block = g_f_chain; block != 0; block = block->f_next) {
        // The original narrows make_du to a char for the call. Without the
        // cast VC4.1 has 50 bytes, not 51, and 24 of VC6's 55 differ.
        build_block_dag_chain(block, (char)make_du);
    }
}

void SHC_CDECL free_memory_refs(void)
{
    node_list *cell;
    node_list *next;

    for (cell = g_memory_refs; cell != 0; cell = next) {
        next = cell->next;
        pool_free(cell, sizeof(*cell));
    }
    g_memory_refs = 0;
}

void SHC_CDECL record_definition(il_node *node)
{
    definition_bits *leaf_defs;

    if ((g_op_class[(int)node->op] & OP_DEFINES_LEAF) == 0) {
        return;
    }
    if (TY_IS_STRUCT(node->child->type) || TY_IS_ARRAY(node->child->type)) {
        return;
    }
    if ((g_leaf_table[node->child->nleaf].flag &
         (LF_STATIC | LF_CNDASS | LF_IMPVOL)) != 0 ||
        (node->child->type & TY_VOLATILE) != 0) {
        return;
    }
    if (g_def_count >= MAX_DEFINITIONS) {
        free_def_tables_and_abort();
    }
    node->nleaf = node->child->nleaf;
    leaf_defs = g_leaf_table[node->nleaf].definitions;
    if (leaf_defs == 0) {
        leaf_defs = pool_alloc(sizeof(*leaf_defs));
        if (leaf_defs == 0) {
            free_def_tables_and_abort();
        }
        g_leaf_table[node->nleaf].definitions = leaf_defs;
    }
    add_to_gen_use_sets(g_dag_block->sets->gen->words, (int)g_def_count, node,
                        REACH_DEF_WORDS, leaf_defs->words);
    if ((g_debug_flags & SHCMDL_DEBUG_DU_TABLES) != 0) {
        stock_printf(TRACE_SET_BLOCK_GEN_DEF_NO, node, (int)g_def_count);
    }
    g_def_count++;
}

void SHC_CDECL free_def_tables_and_abort(void)
{
    struct leaf_id_cell *next_leaf;
    int i;
    // VC4.1 builds R32's original only with these locals in this order: from
    // the others' order, 8 of 177 bytes differ.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    node_list *next_expression;
    node_cell *next_constant;
    node_list *expression;
    node_cell *constant;
#else
    node_cell *constant;
    node_cell *next_constant;
    node_list *expression;
    node_list *next_expression;
#endif

    while (g_defined_leaves != 0) {
        g_leaf_table[g_defined_leaves->nleaf].lastnd = 0;
        next_leaf = g_defined_leaves->next;
        pool_free(g_defined_leaves, sizeof(*g_defined_leaves));
        g_defined_leaves = next_leaf;
    }
    // The loop leaves g_defined_leaves null already. Without this store,
    // VC4.0 and VC4.1 have 167 bytes, not 177. VC6 has 160, not 170.
    g_defined_leaves = 0;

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
    abort_function_optimization();
}

void SHC_CDECL dump_dag_chain_node(il_node *node)
{
    il_node *child;

    stock_printf(TRACE_DAG_ROW, node, (int)(short)node->pp, node->cmnexp,
                 node->refchn, (unsigned int)node->refcnt, node->duptr,
                 g_op_names_upper[(int)node->op]);
    for (child = node->child; child != 0; child = child->next) {
        dump_dag_chain_node(child);
    }
}

// VC6 builds R04's to R13's originals only with the parameter named previous
// and doubling as the cursor: from VC4.1's spelling, 433 of 467 bytes differ.
// VC4.1 builds R10's to R03's only with the parameter named head: from VC6's,
// the function has 543 bytes, not 539.
#if SHC_VC6
bblock *SHC_CDECL cse_find_common_block(il_node *previous, int memory_kind)
#else
bblock *SHC_CDECL cse_find_common_block(il_node *head, int memory_kind)
#endif
{
    // VC4.1 builds R10's and R26's code only with use_block declared first:
    // from dom first, 8 of 539 bytes differ.
#if SHC_RELEASE >= 5031
    bblock *dom;
    bblock *use_block;
#else
    bblock *use_block;
    bblock *dom;
#endif
    bblock *old_dom;
    bblock *block;
    il_node *use;
#if SHC_VC6
    il_node *head;
#else
    il_node *previous;
#endif
    node_list *statement;
    char used_preheader;

#if SHC_VC6
    head = previous;
    used_preheader = 0;
    // This volatile store keeps previous in its stack slot while head stays
    // in a register: without it, the function has 464 bytes, not 467.
    *(il_node *volatile *)&previous = head;
    dom = head->cse_block;
    use_block = head->cse_next->cse_block;
    use = head->cse_next;
#else
    used_preheader = 0;
    dom = head->cse_block;
    use = head->cse_next;
    previous = head;
    use_block = use->cse_block;
#endif
    g_cse_split_head = 0;
    g_cse_split_first = 0;
    while (use != 0 && use_block != 0) {
        old_dom = dom;
        dom = find_common_dominator(dom, use_block);
        if (dom == 0) {
            break;
        }
        if (dom->lptbl != 0 && dom->number == dom->lptbl->start->number) {
            // A dominator that starts a loop gives way to the loop's
            // preheader, and the temporary is then set before the loop. From
            // then on, used_preheader skips the stmts_modify_expr test of each
            // new dominator's last statement.
            used_preheader = 1;
            dom = dom->lptbl->pre;
        }
        if (old_dom->number != dom->number) {
            if (used_preheader == 0) {
                // used_preheader is 0 already. Without this store VC4.1
                // has 534 bytes, not 539, and VC6 464, not 467.
                statement = dom->ilnode;
                used_preheader = 0;
                while (statement->next != 0) {
                    statement = statement->next;
                }
                if (is_not_control_condition(statement->node) == 0) {
                    if (stmts_modify_expr(statement, head, memory_kind,
                                          CSE_SCAN_DOMINATOR_TAIL) != 0) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
                        shcmdl_gcse_reinsert(cse_drop_class_head(head));
#else
                        cse_reinsert_class(cse_drop_class_head(head));
#endif
                        dom = 0;
                        break;
                    }
                }
            }
            if (cse_paths_kill_expr(dom, old_dom, head, memory_kind) != 0) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
                shcmdl_gcse_reinsert(cse_drop_class_head(head));
#else
                cse_reinsert_class(cse_drop_class_head(head));
#endif
                dom = 0;
                break;
            }
            for (block = dom->f_next; block != 0; block = block->f_next) {
                block->flag &= ~CSE_PATH_VISITED;
            }
        } else {
            for (statement = dom->ilnode; statement != 0;
                 statement = statement->next) {
                if (tree_contains_node(statement->node, head) != 0) {
                    break;
                }
            }
            if (statement != 0) {
                if (stmts_modify_expr(statement, head, memory_kind,
                                      CSE_SCAN_DOMINATOR_TAIL) != 0) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
                    shcmdl_gcse_reinsert(cse_drop_class_head(head));
#else
                    cse_reinsert_class(cse_drop_class_head(head));
#endif
                    dom = 0;
                    break;
                }
            }
        }
        if (dom->number != use_block->number &&
            cse_paths_kill_expr(dom, use_block, use, memory_kind) != 0) {
            // An operand can change between dom and use, so use leaves the
            // class for the split class. Once the walk ends, a split class of
            // two or more goes back through cse_reinsert_class.
            previous->cse_next = use->cse_next;
            head->refcnt--;
            use->cse_next = 0;
            cse_add_to_split_class(use);
            use = previous;
            if (head->refcnt < 2) {
                dom = 0;
                break;
            }
        } else {
            previous = use;
        }
        use = use->cse_next;
        if (use == 0) {
            break;
        }
        use_block = use->cse_block;
        for (block = dom->f_next; block != 0; block = block->f_next) {
            block->flag &= ~CSE_PATH_VISITED;
        }
    }
    if (g_cse_split_head != 0) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
        shcmdl_gcse_split(g_cse_split_head);
#else
        cse_reinsert_class(g_cse_split_head);
#endif
    }
    return dom;
}

il_node *SHC_CDECL cse_replace_with_temp(il_node *stmt, il_node *head,
                                         bblock *blk)
{
    il_node *result;
    il_node *temp;
    il_node *use;
    il_node *last_use;
    il_node *next_use;
    il_node *copy;
    il_node *parent;
    // VC4.1 needs these orders of the locals, which differ by release, and
    // which set the operands of dst_rank > src_rank: from the first order of
    // each pair in all six, 2 to 12 of about 774 bytes differ in each.
#if SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE >= 5103
    bblock *block;
    node_list *statement;
#else
    node_list *statement;
    bblock *block;
#endif
#if SHC_RELEASE == 5010 || SHC_RELEASE == 5101
    int src_rank;
    int dst_rank;
#else
    int dst_rank;
    int src_rank;
#endif
    int temp_type;
    char eligible;
    char hoisted;
    char replaced;

    eligible = 0;
    last_use = 0;
    // A cast qualifies if it widens by node_type_rank's ranks, and so does a
    // cast of an unqualified float. Any other node qualifies unless it is a
    // logical negation.
    if (head->op == IL_CAST) {
        dst_rank = node_type_rank(head);
        src_rank = node_type_rank(head->child);
        if (dst_rank > src_rank || src_rank == FLOAT_RANK) {
            eligible = 1;
        }
        // VC6 builds R04's to R13's originals only with eligible set in an if
        // here and last_use on the left below: from VC4.1's spellings, it has
        // 760 bytes, not 755. VC4.1 builds R10's to R03's only from its own:
        // from VC6's, each is 4 bytes short.
#if SHC_VC6
    } else if (head->op != IL_NOT) {
        eligible = 1;
#else
    } else {
        eligible = (char)(head->op != IL_NOT);
#endif
    }
    if (eligible != 0 &&
        ((head->type & TY_KIND_MASK) == TY_INTEGER ||
         (head->type & TY_BASE_MASK) == TY_FLOAT ||
         (head->type & TY_BASE_MASK) == TY_POINTER ||
#if SHC_RELEASE >= 5103
         // From R03 on the source variable of an array assignment takes no
         // temporary. It stays for the aggregate pass to split the copy by
         // fields.
         (TY_IS_ARRAY(head->type) &&
          !(head->op == IL_ID && head->parent->op == IL_ASSIGN &&
            TY_IS_ARRAY(head->parent->type) && operand_index(head) == 2))) &&
#else
         TY_IS_ARRAY(head->type)) &&
#endif
        head == head->cse_head) {
        parent = head->parent;
        for (use = head; use != 0; use = use->cse_next) {
            if (MULTIPLY_CAST(use)) {
                if (head == use) {
                    return head;
                }
                head->refcnt--;
            } else {
                last_use = use;
            }
        }
        // The originals test head->refcnt in each arm. With one shared test,
        // VC4.1 has 10 bytes fewer, and VC6 has 752, not 755.
        if ((head->refcnt >= 2 && head->refcnt > parent->refcnt) ||
            (head->refcnt >= 2 && parent->op >= IL_A_ADD &&
             parent->op <= IL_ASSIGN)) {
            if (TY_IS_ARRAY(head->type)) {
                temp_type = TY_POINTER;
            } else {
                temp_type = (char)head->type;
            }
            hoisted = 0;
            if (stmt == 0) {
                result = cse_append_temp_assign(blk, head, temp_type);
                temp = result->child;
                head = temp->next;
                hoisted = 1;
                result = head;
                last_use = 0;
            } else {
                result = new_node(IL_ASSIGN, temp_type);
                result->filn = head->filn;
                result->line = head->line;
                result->listno = head->listno;
                temp = new_temp_id(temp_type);
                temp->flag2 |= CSE_TEMP;
                if (MULTIPLY_CAST(head)) {
                    insert_parent(last_use, result);
                    insert_before(last_use, temp);
                    for (statement = blk->ilnode; statement != 0;
                         statement = statement->next) {
                        if (statement->node == last_use) {
                            statement->node = result;
                            break;
                        }
                    }
                } else {
                    insert_parent(head, result);
                    insert_before(head, temp);
                    for (statement = blk->ilnode; statement != 0;
                         statement = statement->next) {
                        if (statement->node == head) {
                            statement->node = result;
                            break;
                        }
                    }
                    last_use = 0;
                }
            }
            for (use = head->cse_next; use != 0; use = next_use) {
                if (last_use != use && !MULTIPLY_CAST(use)) {
                    copy = copy_tree(COPY_NODE, temp);
                    next_use = use->cse_next;
                    replace_operand(use->parent, copy, operand_index(use));
                    if (head->cse_next == use && hoisted != 0) {
                        result = copy;
                    }
                    replaced = 0;
                    for (block = blk; block != 0; block = block->f_next) {
                        for (statement = block->ilnode; statement != 0;
                             statement = statement->next) {
                            if (statement->node == use) {
                                replaced = 1;
                                statement->node = copy;
                                break;
                            }
                        }
                        if (replaced != 0) {
                            break;
                        }
                    }
                } else {
                    next_use = use->cse_next;
                }
            }
            head = result;
        }
    }
    return head;
}
