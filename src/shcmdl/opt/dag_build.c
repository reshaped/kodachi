// Building each block's DAG, and marking the functions and symbols a tree
// refers to.
#include "shcmdl/trace.h"
#include "shcmdl_dag.h"
#include "shcmdl_driver.h"
#include "shcmdl_io.h"
#include "shcmdl_regalloc.h"

// The leaves and reads that get def-use records. A tracked leaf has none of
// LF_STATIC, LF_CNDASS and LF_IMPVOL: it is not static, not assigned inside a
// conditional operand, and not implicitly volatile. A tracked read also reads
// no structure, array or function.
#define TRACKED_LEAF(n)                                                        \
    ((g_leaf_table[(n)->nleaf].flag & (LF_STATIC | LF_CNDASS | LF_IMPVOL)) == 0)
#define TRACKED_READ(n)                                                        \
    (!TY_IS_STRUCT((n)->type) && !TY_IS_ARRAY((n)->type) &&                    \
     ((n)->type & TY_BASE_MASK) != TY_FUNCTION && TRACKED_LEAF(n))

// R01 and R03 define constants_equal and add_constant_to_hash here, and R10 to
// R32 further down, as VC4.1 needs. With every release's here, no count of
// names brings out R26's find_equal_operator. With every release's below,
// --fit settles no count for R03's constants_equal in 3000 tries.
#if SHC_RELEASE >= 5101
int SHC_CDECL constants_equal(il_node *a, il_node *b)
{
    char type_a;
    char type_b;

    // VC6 builds R04's to R13's originals only with type_a read first: from
    // type_b first, 12 of 100 bytes differ. VC4.1 builds R03's only with
    // type_b first: from type_a first, 6 of its 94 bytes differ.
#if SHC_VC6
    type_a = (char)a->type;
    type_b = (char)b->type;
#else
    type_b = (char)b->type;
    type_a = (char)a->type;
#endif
    if (SAME_VALUE_TYPE(type_a, type_b) && a->val == b->val &&
        a->val2 == b->val2 && a->val3.word == b->val3.word) {
        return 1;
    }
    return 0;
}
#endif

il_node *SHC_CDECL find_equal_operator(il_node *node)
{
    // VC6 builds R04's to R13's originals only with its operand orders and
    // two locals: from VC4.1's spelling, 19 of 277 bytes differ. VC4.1 builds
    // R10's to R03's only with rhs_number and match side by side in a struct,
    // and its own orders: from VC6's, 8 of 296 bytes differ in all six.
#if SHC_VC6
    il_node *current;
    il_node *rhs;
    int lhs_number;
    int hash;
    node_list *entry;
    int rhs_number;
    il_node *match;
    int candidate_lhs;
    unsigned char candidate_type;
    int candidate_rhs;

    current = node->child;
    match = 0;
    rhs = current->next;
    if (current != current->cmnexp && (rhs == 0 || rhs != rhs->cmnexp)) {
        hash =
            ((rhs != 0 ? (short)rhs->pp : 0) + (short)current->pp + node->op) %
            EXPR_HASH_BUCKETS;
        lhs_number = (short)current->pp;
        rhs_number = rhs != 0 ? (short)rhs->pp : 0;
        for (entry = g_expr_hash[hash]; entry != 0; entry = entry->next) {
            current = entry->node;
            candidate_lhs = (short)current->child->pp;
            candidate_rhs =
                current->child->next != 0 ? (short)current->child->next->pp : 0;
            if (node->op == current->op) {
                candidate_type = current->type;
                if (SAME_VALUE_TYPE(node->type, candidate_type)) {
                    if ((lhs_number == candidate_lhs &&
                         rhs_number == candidate_rhs) ||
                        (lhs_number == candidate_rhs &&
                         rhs_number == candidate_lhs &&
                         (g_op_class[(int)node->op] & OP_COMMUTATIVE) != 0)) {
                        match = current;
                        break;
                    }
                }
            }
        }
    }
    return match;
#else
    il_node *current;
    il_node *rhs;
    int lhs_number;
    int hash;
    node_list *entry;
    struct {
        int rhs_number;
        il_node *match;
    } lookup;
    int candidate_lhs;
    unsigned char candidate_type;
    int candidate_rhs;

    current = node->child;
    lookup.match = 0;
    rhs = current->next;
    if (current->cmnexp != current && (rhs == 0 || rhs->cmnexp != rhs)) {
        hash =
            ((rhs != 0 ? (short)rhs->pp : 0) + (short)current->pp + node->op) %
            EXPR_HASH_BUCKETS;
        lhs_number = (short)current->pp;
        lookup.rhs_number = rhs != 0 ? (short)rhs->pp : 0;
        for (entry = g_expr_hash[hash]; entry != 0; entry = entry->next) {
            current = entry->node;
            candidate_lhs = (short)current->child->pp;
            candidate_rhs =
                current->child->next != 0 ? (short)current->child->next->pp : 0;
            if (current->op == node->op) {
                candidate_type = current->type;
                if (SAME_VALUE_TYPE(node->type, candidate_type)) {
                    if ((lhs_number == candidate_lhs &&
                         candidate_rhs == lookup.rhs_number) ||
                        (candidate_rhs == lhs_number &&
                         candidate_lhs == lookup.rhs_number &&
                         (g_op_class[(int)node->op] & OP_COMMUTATIVE) != 0)) {
                        lookup.match = current;
                        break;
                    }
                }
            }
        }
    }
    return lookup.match;
#endif
}

void SHC_CDECL mark_referenced_functions(void)
{
    bblock *blk;
    node_list *stmt;

    for (blk = g_bn_chain; blk != 0; blk = blk->bn_next) {
        for (stmt = blk->ilnode; stmt != 0; stmt = stmt->next) {
            mark_referenced_functions_in_tree(stmt->node);
#if SHC_RELEASE >= 5103
            mark_address_taken_symbols(stmt->node);
#endif
        }
    }
}

void SHC_CDECL mark_referenced_functions_in_tree(il_node *node)
{
    il_node *child;

    for (child = node->child; child != 0; child = child->next) {
        mark_referenced_functions_in_tree(child);
    }
    if (node->op == IL_ID && (node->type & TY_BASE_MASK) == TY_FUNCTION &&
        node->symx > 0 && (g_symtab[node->symx].attr & ATTR_SKIP_BODY) != 0 &&
        (g_symtab[node->symx].function_flags & SYM_INLINE_ASM) == 0) {
        g_symtab[node->symx].attr &= ~ATTR_SKIP_BODY;
        g_symbol_table_modified = 1;
    }
    if (node->op == IL_ID && node->parent->op != IL_CALL &&
        (node->type & TY_BASE_MASK) == TY_FUNCTION && node->symx > 0 &&
        (g_symtab[node->symx].attr & ATTR_SKIP_BODY) != 0 &&
        (g_symtab[node->symx].function_flags & SYM_INLINE_ASM) != 0) {
        g_symtab[node->symx].attr &= (0xff ^ ATTR_SKIP_BODY);
        g_symbol_table_modified = 1;
    }
}

void SHC_CDECL build_dag(il_node *node)
{
    il_node *child;
    char saved;

    if ((g_op_class[(int)node->op] & OP_CONDITIONAL) != 0) {
        dag_conditional(node);
        return;
    }
    for (child = node->child; child != 0; child = child->next) {
        saved = g_in_builtin_call;
        // VC6 builds R04's to R13's originals only with the global tested
        // here, not saved: from saved, 4 of 520 bytes differ. VC4.1 takes
        // either.
        if (!g_in_builtin_call && node->op == IL_CALL &&
            node->child->op == IL_ID && node->child->symx >= 0 &&
            is_builtin_name(g_symtab[node->child->symx].name)) {
            g_in_builtin_call = 1;
        }
        build_dag(child);
        g_in_builtin_call = saved;
    }
    switch ((signed char)g_op_class[(int)node->op]) {
    case OP_CONSTANT:
        if (g_in_builtin_call != 0) {
            clear_common_links(node);
        } else {
            dag_constant(node);
        }
        break;
    case OP_VARIABLE:
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5103
        if (g_in_builtin_call != 0 && node->parent->parent->op == IL_CALL &&
            node->parent->parent->child->op == IL_ID &&
            node->parent->parent->child->symx >= 0 &&
            strcmp(g_symtab[node->parent->parent->child->symx].name,
                   "_builtin_strcpy") == 0 &&
            operand_index(node) == 1 &&
            (node->type & (TY_ARRAY | TY_CONST)) == (TY_ARRAY | TY_CONST)) {
            clear_common_links(node);
            break;
        }
#endif
        dag_variable(node);
        break;
    case OP_ORDERED:
    case OP_COMMUTATIVE:
        dag_operator(node);
        break;
    case OP_MEMORY:
        if (node->op == IL_ASTER && TY_IS_ARRAY(node->type)) {
            dag_operator(node);
        } else {
            dag_indirection(node);
        }
        break;
    case OP_DEFINES_LEAF:
        dag_assignment(node);
        break;
    case OP_CALL:
        clear_common_links(node);
        invalidate_memory_leaf_values();
        free_memory_refs();
        break;
    default:
        clear_common_links(node);
        break;
    }
}

void SHC_CDECL dag_conditional(il_node *node)
{
    il_node *child;

    child = node->child;
    build_dag(child);
    g_cse_cond_depth++;
    for (child = child->next; child != 0; child = child->next) {
        build_dag(child);
    }
    g_cse_cond_depth--;
    clear_common_links(node);
}

void SHC_CDECL dag_constant(il_node *node)
{
    il_node *head;

    head = find_equal_constant(node);
    if (head != 0) {
        link_common_chain(head, node);
    } else if (g_cse_cond_depth != 0) {
        clear_common_links(node);
    } else {
        start_common_chain(node);
        add_constant_to_hash(node);
    }
}

void SHC_CDECL dag_variable(il_node *node)
{
    il_node *head;

    if (node->parent->op == IL_AMPER || (node->type & TY_VOLATILE) != 0 ||
        (g_leaf_table[node->nleaf].flag & LF_CNDASS) != 0) {
        clear_common_links(node);
    } else if ((g_op_class[(int)node->parent->op] & OP_DEFINES_LEAF) == 0 ||
               node->parent->child != node) {
        head = g_leaf_table[node->nleaf].lastnd;
        if (head != 0) {
            link_common_chain(head, node);
            if (node->refchn == 0 &&
                (g_op_class[(int)node->cmnexp->op] & OP_DEFINES_LEAF) != 0 &&
                TRACKED_READ(node)) {
                new_web(node);
            } else {
                node->duptr = 0;
            }
        } else if (TRACKED_READ(node)) {
            start_common_chain(node);
            g_leaf_table[node->nleaf].lastnd = node;
            record_defined_leaf(node);
            new_web(node);
        } else {
            if (g_cse_cond_depth != 0) {
                clear_common_links(node);
            } else {
                start_common_chain(node);
                g_leaf_table[node->nleaf].lastnd = node;
                record_defined_leaf(node);
            }
            node->duptr = 0;
        }
        if (g_make_du != 0) {
            record_block_use(node);
        }
    }
    node->flag &= ~(IL_LAST_LOCAL_USE | IL_LAST_USE);
}

void SHC_CDECL dag_operator(il_node *node)
{
    il_node *child;
    int valid;
    il_node *head;

    valid = 1;
    for (child = node->child; child != 0; child = child->next) {
        if (child->pp == 0) {
            valid = 0;
            break;
        }
    }
    if (valid) {
        head = find_equal_operator(node);
        if (head != 0) {
            link_common_chain(head, node);
        } else if (g_cse_cond_depth != 0) {
            clear_common_links(node);
        } else {
            start_common_chain(node);
            add_operator_to_hash(node);
        }
    } else {
        clear_common_links(node);
    }
}

void SHC_CDECL dag_assignment(il_node *node)
{
    il_node *lhs;
    il_node *head;

    lhs = node->child;
    if (lhs->op == IL_ID && (lhs->type & TY_VOLATILE) == 0 &&
        (g_leaf_table[lhs->nleaf].flag & LF_CNDASS) == 0) {
        if (node->op == IL_ASSIGN) {
            clear_common_links(lhs);
            head = g_leaf_table[lhs->nleaf].lastnd;
            if (head == 0) {
                record_defined_leaf(lhs);
            } else if (head->refchn != 0) {
                head->refchn->flag |= IL_LAST_LOCAL_USE | IL_LAST_USE;
            } else if ((g_op_class[(int)head->op] & OP_DEFINES_LEAF) == 0) {
                head->flag |= IL_LAST_LOCAL_USE | IL_LAST_USE;
            }
        } else {
            head = g_leaf_table[lhs->nleaf].lastnd;
            if (head == 0) {
                start_common_chain(lhs);
                if (!TY_IS_STRUCT(lhs->type) && TRACKED_LEAF(lhs)) {
                    new_web(lhs);
                } else {
                    lhs->duptr = 0;
                }
                record_defined_leaf(lhs);
            } else {
                link_common_chain(head, lhs);
                if (lhs->refchn == 0 &&
                    (g_op_class[(int)lhs->cmnexp->op] & OP_DEFINES_LEAF) != 0 &&
                    !TY_IS_STRUCT(lhs->type) && TRACKED_LEAF(lhs)) {
                    new_web(lhs);
                } else {
                    lhs->duptr = 0;
                }
            }
            lhs->flag |= IL_LAST_LOCAL_USE | IL_LAST_USE;
            if (g_make_du != 0) {
                record_block_use(lhs);
            }
        }
        // VC6 builds R04's to R13's originals only with refchn stored before
        // refcnt and node's type on the left below: from the other orders, it
        // has 602 bytes, not 600. VC4.1 takes either.
        node->cmnexp = node;
        node->refchn = 0;
        node->refcnt = 0;
        if (node->op == IL_POI || node->op == IL_POD ||
            node->type != node->child->type) {
            node->pp = 0;
        } else {
            node->pp = (unsigned short)(++g_value_number);
        }
        g_leaf_table[lhs->nleaf].lastnd = node;
        if (!TY_IS_STRUCT(lhs->type) && !TY_IS_ARRAY(lhs->type) &&
            (g_leaf_table[lhs->nleaf].flag & LF_STATIC) == 0 &&
            (g_leaf_table[lhs->nleaf].flag & LF_IMPVOL) == 0) {
            new_web(node);
            if (head != 0 &&
                (g_op_class[(int)head->op] & OP_DEFINES_LEAF) != 0) {
                node->flag |= IL_REDEFINITION;
            }
        } else {
            free_memory_refs();
            node->duptr = 0;
        }
    } else if ((g_op_class[(int)lhs->op] & OP_MEMORY) != 0) {
        clear_common_links(node);
        invalidate_memory_leaf_values();
        free_memory_refs();
    } else if (lhs->op == IL_ID && (lhs->type & TY_VOLATILE) == 0 &&
               (TY_IS_STRUCT(lhs->type) || TY_IS_ARRAY(lhs->type) ||
                (g_leaf_table[lhs->nleaf].flag & LF_STATIC) != 0 ||
                (g_leaf_table[lhs->nleaf].flag & LF_IMPVOL) != 0)) {
        clear_common_links(node);
        free_memory_refs();
    } else {
        clear_common_links(node);
    }
}

#if SHC_RELEASE >= 5101
void SHC_CDECL add_constant_to_hash(il_node *node)
{
    node_cell *cell;
    int bucket;

    bucket =
        SHCMDL_CONST_HASH_REMAINDER(node->val, node->val2, node->val3.word);
    if (bucket < 0) {
        bucket = -bucket;
    }
    cell = pool_alloc(sizeof(node_cell));
    if (cell == 0) {
        free_def_tables_and_abort();
    }
    cell->node = node;
    cell->next = g_const_hash[bucket];
    g_const_hash[bucket] = cell;
}
#endif

void SHC_CDECL link_common_chain(il_node *head, il_node *node)
{
    node->cmnexp = head;
    node->refchn = head->refchn;
    head->refchn = node;
    node->refcnt = 0;
    if (head->pp != 0) {
        node->pp = head->pp;
    } else if (node->refchn != 0) {
        node->pp = node->refchn->pp;
    } else {
        node->pp = (unsigned short)(++g_value_number);
    }
    if (!TY_IS_STRUCT(head->type)) {
        head->refcnt++;
    }
}

void SHC_CDECL start_common_chain(il_node *node)
{
    // VC6 builds R04's to R13's originals only with these stores in this
    // order: from refcnt first and cmnexp last, 15 of 41 bytes differ. VC4.1
    // takes either.
    node->cmnexp = node;
    node->refchn = 0;
    node->refcnt = 1;
    node->pp = (unsigned short)(++g_value_number);
}

il_node *SHC_CDECL find_equal_constant(il_node *node)
{
    int bucket;
    node_cell *cell;

    bucket =
        SHCMDL_CONST_HASH_REMAINDER(node->val, node->val2, node->val3.word);
    if (bucket < 0) {
        bucket = -bucket;
    }
    for (cell = g_const_hash[bucket]; cell != 0; cell = cell->next) {
        if (constants_equal(node, cell->node)) {
            break;
        }
    }
    if (cell != 0) {
        return cell->node;
    }
    return 0;
}

// R10 to R32 define add_constant_to_hash here: see constants_equal.
#if SHC_RELEASE < 5101
void SHC_CDECL add_constant_to_hash(il_node *node)
{
    int bucket;
    node_cell *cell;

    bucket =
        SHCMDL_CONST_HASH_REMAINDER(node->val, node->val2, node->val3.word);
    if (bucket < 0) {
        bucket = -bucket;
    }
    cell = pool_alloc(sizeof(node_cell));
    if (cell == 0) {
        free_def_tables_and_abort();
    }
    cell->node = node;
    cell->next = g_const_hash[bucket];
    g_const_hash[bucket] = cell;
}
#endif

void SHC_CDECL record_defined_leaf(il_node *node)
{
    struct leaf_id_cell *cell;

    cell = pool_alloc(sizeof(*cell));
    if (cell == 0) {
        free_def_tables_and_abort();
    }
    cell->nleaf = node->nleaf;
    cell->next = g_defined_leaves;
    g_defined_leaves = cell;
}

void SHC_CDECL add_operator_to_hash(il_node *node)
{
    il_node *lhs;
    il_node *rhs;
    int rhs_number;
    int bucket;
    node_list *cell;

    lhs = node->child;
    rhs = lhs->next;
    if (rhs != 0) {
        rhs_number = (short)rhs->pp;
    } else {
        rhs_number = 0;
    }
    bucket = ((short)lhs->pp + (int)node->op + rhs_number) % EXPR_HASH_BUCKETS;
    cell = pool_alloc(sizeof(node_list));
    if (cell == 0) {
        free_def_tables_and_abort();
    }
    cell->node = node;
    cell->next = g_expr_hash[bucket];
    g_expr_hash[bucket] = cell;
}

void SHC_CDECL clear_common_links(il_node *node)
{
    // VC6 builds R04's to R13's originals only with these stores in this
    // order: from refcnt, cmnexp, pp and refchn, 12 of 21 bytes differ. VC4.1
    // takes either.
    node->cmnexp = 0;
    node->refchn = 0;
    node->refcnt = 0;
    node->pp = 0;
}

void SHC_CDECL add_memory_reference(il_node *node)
{
    node_list *cell;

    cell = pool_alloc(sizeof(node_list));
    if (cell == 0) {
        free_def_tables_and_abort();
    }
    cell->node = node;
    cell->next = g_memory_refs;
    g_memory_refs = cell;
}

void SHC_CDECL new_web(il_node *node)
{
    dutbl *record;

    if (g_make_du != 0) {
        record = pool_alloc(sizeof(dutbl));
        if (record == 0) {
            free_def_tables_and_abort();
        }
        node->duptr = record;
        record->block = g_dag_block;
        record->node = node;
        record->all_next = g_du_tables;
        g_du_tables = record;
    }
}

void SHC_CDECL record_block_use(il_node *node)
{
    use_bits *leaf_uses;

    if (TY_IS_STRUCT(node->type) || TY_IS_ARRAY(node->type) ||
        (node->type & TY_BASE_MASK) == TY_FUNCTION) {
        return;
    }
    if (!TRACKED_LEAF(node)) {
        return;
    }
    if ((g_op_class[(int)node->cmnexp->op] & OP_DEFINES_LEAF) != 0) {
        return;
    }
    if (g_use_count >= MAX_USES) {
        free_def_tables_and_abort();
    }
    leaf_uses = g_leaf_table[node->nleaf].uses;
    if (leaf_uses == 0) {
        leaf_uses = pool_alloc(sizeof(*leaf_uses));
        if (leaf_uses == 0) {
            free_def_tables_and_abort();
        }
        g_leaf_table[node->nleaf].uses = leaf_uses;
    }
    add_to_gen_use_sets(g_dag_block->sets->use->words, (int)g_use_count, node,
                        LIVE_USE_WORDS, leaf_uses->words);
    if ((g_debug_flags & SHCMDL_DEBUG_DU_TABLES) != 0) {
        stock_printf(TRACE_SET_BLOCK_USE_USE_NO, node, (int)g_use_count);
    }
    g_use_count++;
}

il_node *SHC_CDECL get_increment_target(il_node *node)
{
    il_node *lhs;
    il_node *rhs;
    il_node *res;

    res = 0;
    switch (node->op) {
    case IL_PRI:
    case IL_PRD:
    case IL_POI:
    case IL_POD:
    case IL_A_ADD:
    case IL_A_SUB:
        if ((node->type & TY_KIND_MASK) == TY_INTEGER) {
            res = node->child;
        }
        break;
    case IL_ASSIGN:
        if ((node->type & TY_KIND_MASK) == TY_INTEGER) {
            lhs = node->child;
            rhs = lhs->next;
            // VC6 builds R04's to R13's originals only with the second test
            // reading the right operand through lhs: from rhs, it has 180
            // bytes, not 172. VC4.1 takes either.
            if (rhs->op == IL_ADD) {
                if (rhs->child->nleaf == lhs->nleaf ||
                    rhs->child->next->nleaf == lhs->nleaf) {
                    res = lhs;
                }
            } else if (lhs->next->op == IL_SUB) {
                if (rhs->child->nleaf == lhs->nleaf) {
                    res = lhs;
                }
            }
        }
        break;
    }
    return res;
}

void SHC_CDECL invalidate_memory_leaf_values(void)
{
    struct leaf_id_cell *next_cell;
    struct leaf_id_cell **link;
    struct leaf_id_cell *cur;
    unsigned char stype;
    il_node *last;
    // VC6 builds R04's to R13's originals only with the leaf number in a
    // local: without it, 207 of 238 bytes differ. VC4.1 builds R10's to R03's
    // only without it: with it, 9 of 223 bytes differ.
#if SHC_VC6
    short leaf;
#define CURRENT_LEAF leaf
#else
#define CURRENT_LEAF cur->nleaf
#endif

    link = &g_defined_leaves;
    for (cur = g_defined_leaves; cur != 0; cur = next_cell) {
#if SHC_VC6
        leaf = cur->nleaf;
#endif
        next_cell = cur->next;
        if (g_leaf_table[CURRENT_LEAF].symno > 0) {
            stype = (unsigned char)(g_symtab[g_leaf_table[CURRENT_LEAF].symno]
                                        .type &
                                    TY_BASE_MASK);
        }
        if (((g_leaf_table[CURRENT_LEAF].flag & (LF_STATIC | LF_IMPVOL)) != 0 ||
             (g_leaf_table[CURRENT_LEAF].symno > 0 &&
              (stype == TY_STRUCT || stype == TY_STRUCT_ALIGN2 ||
               stype == TY_STRUCT_ALIGN4))) &&
            g_leaf_table[CURRENT_LEAF].symno > 0 && stype != TY_FUNCTION &&
            stype != TY_ARRAY && stype != TY_ARRAY_ALIGN2 &&
            stype != TY_ARRAY_ALIGN4) {
#undef CURRENT_LEAF
            last = g_leaf_table[cur->nleaf].lastnd;
            if (last->refchn != 0) {
                last->refchn->flag |= IL_LAST_LOCAL_USE | IL_LAST_USE;
            } else if ((g_op_class[(int)last->op] & OP_DEFINES_LEAF) == 0) {
                last->flag |= IL_LAST_LOCAL_USE | IL_LAST_USE;
            }
            g_leaf_table[cur->nleaf].lastnd = 0;
            *link = cur->next;
            pool_free(cur, sizeof(*cur));
        } else {
            link = &cur->next;
        }
    }
}

// R10 to R32 define constants_equal here: see its first definition.
#if SHC_RELEASE < 5101
int SHC_CDECL constants_equal(il_node *a, il_node *b)
{
    char type_a;
    char type_b;

    type_b = (char)b->type;
    type_a = (char)a->type;
    if (SAME_VALUE_TYPE(type_a, type_b) && a->val == b->val &&
        a->val2 == b->val2 && a->val3.word == b->val3.word) {
        return 1;
    }
    return 0;
}
#endif

#if SHC_RELEASE >= 5103
void SHC_CDECL mark_address_taken_symbols(il_node *node)
{
    il_node *child;

    for (child = node->child; child != 0; child = child->next) {
        mark_address_taken_symbols(child);
    }
    if (node->op == IL_ID && node->symx > 0) {
        if (node->parent->op == IL_AMPER) {
            g_symtab[node->symx].extra_flags |= SYM_ADDRESS_TAKEN;
            g_symbol_flags_modified = 1;
        } else if ((node->type & TY_BASE_MASK) == TY_FUNCTION &&
                   (node->parent->op != IL_CALL || operand_index(node) != 1)) {
            g_symtab[node->symx].extra_flags |= SYM_ADDRESS_TAKEN;
            g_symbol_flags_modified = 1;
        }
    }
}
#endif
