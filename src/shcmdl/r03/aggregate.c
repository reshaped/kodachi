// propagate_aggregate_addresses and split_aggregate_fields, which from R01 on
// keep a local structure's float fields in temporaries.
//
// Clearing SPLIT_COPY or SPLIT_FIELDS changes extra_flags in memory only. No
// release marks the table changed for it, so the .sym file carries the
// cleared bits only when write_symbol_file rewrites it for another reason.
#include "shcmdl_driver.h"

void SHC_CDECL propagate_aggregate_addresses(void)
{
    bblock *block;

    for (block = g_f_chain->f_next; block != 0; block = block->f_next) {
        propagate_block_addresses(block);
    }
}

void SHC_CDECL propagate_block_addresses(bblock *block)
{
    node_list *stmt;

    build_dag_chains(DAG_WITH_DEF_USE);
    compute_dataflow(DATAFLOW_REACHING_DEFS);
    g_memory_clobbered = 0;
    for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
        stmt->node = propagate_address_tree(stmt->node);
    }
    free_du_tables();
    g_tree_changed = 1;
}

il_node *SHC_CDECL propagate_address_tree(il_node *node)
{
    il_node *child;
    il_node *assignment;

    for (child = node->child; child != 0; child = child->next) {
        child = propagate_address_tree(child);
    }
    if (node->op == IL_ID && TY_IS_STRUCT(node->type) &&
        node->parent->op == IL_ARG) {
        g_symtab[node->symx].extra_flags &= ~SPLIT_FIELDS;
        g_symtab[node->symx].extra_flags &= ~SPLIT_COPY;
    }
    if (node->op == IL_ID && TY_IS_STRUCT(node->type) &&
        (g_symtab[node->symx].extra_flags & SPLIT_FIELDS) != 0 &&
        node->parent->op == IL_AMPER) {
        assignment = node->parent->parent;
        if (assignment->op == IL_ASSIGN && assignment->child->op == IL_ID &&
            (assignment->child->type & TY_BASE_MASK) == TY_POINTER) {
            if (has_non_dereference_use(assignment) == 0) {
                substitute_aggregate_address(node, assignment);
            } else {
                g_symtab[node->symx].extra_flags &= ~SPLIT_FIELDS;
                g_symtab[node->symx].extra_flags &= ~SPLIT_COPY;
            }
        }
    }
    return node;
}

int SHC_CDECL has_non_dereference_use(il_node *node)
{
    il_node *ref;
    node_list *use;
    int found;

    // VC6 builds R04 to R13's original only with this ternary and the test of
    // links below. With ref set by an if, as substitute_aggregate_address sets
    // it, and no test of links, 97 of 101 bytes differ. VC4.1 builds R01 and
    // R03 either way.
    found = 0;
    ref = node->op == IL_ID ? node : node->refchn;
    for (; ref != 0; ref = ref->refchn) {
        if (ref->parent->op != IL_ASTER) {
            return 1;
        }
    }
    if (node->cmnexp != 0 && node->cmnexp->duptr != 0 &&
        node->cmnexp->duptr->kind == DU_DEFINITION &&
        node->cmnexp->duptr->links != 0) {
        for (use = node->cmnexp->duptr->links; use != 0; use = use->next) {
            found += has_non_dereference_use(use->node);
            if (found != 0) {
                break;
            }
        }
    }
    return found;
}

void SHC_CDECL substitute_aggregate_address(il_node *aggregate, il_node *node)
{
    il_node *next;
    il_node *ref;
    il_node *address;
    node_list *use;

    ref = node;
    if (node->op != IL_ID) {
        ref = node->refchn;
    }
    for (; ref != 0; ref = next) {
        address = copy_tree(COPY_NODE, aggregate);
        address = make_node(IL_AMPER, TY_POINTER, address, 0, 0);
        next = ref->refchn;
        replace_and_free_node(ref, address);
    }
    // VC6 builds R04 to R13's original only with the test of links: 34 of 124
    // bytes differ without it. VC4.1 builds R01 and R03 either way.
    if (node->cmnexp != 0 && node->cmnexp->duptr != 0 &&
        node->cmnexp->duptr->kind == DU_DEFINITION &&
        node->cmnexp->duptr->links != 0) {
        for (use = node->cmnexp->duptr->links; use != 0; use = use->next) {
            substitute_aggregate_address(aggregate, use->node);
        }
    }
}

void SHC_CDECL split_aggregate_fields(void)
{
    bblock *block;

    for (block = g_f_chain; block != 0; block = block->f_next) {
        collect_block_fields(block);
    }
    for (block = g_f_chain; block != 0; block = block->f_next) {
        replace_block_fields(block);
    }
    free_aggregate_fields();
}

void SHC_CDECL collect_block_fields(bblock *block)
{
    node_list *stmt;

    g_memory_clobbered = 0;
    g_in_address_expression = 0;
    for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
        stmt->node = expand_aggregate_copy(stmt->node);
        collect_field_accesses(stmt->node);
    }
}

void SHC_CDECL collect_field_accesses(il_node *node)
{
    il_node *child;
    field_entry *entry;

    for (child = node->child; child != 0; child = child->next) {
        if (node->op == IL_AMPER) {
            g_in_address_expression = 1;
        }
        collect_field_accesses(child);
    }
    if (node->op == IL_ID && TY_IS_STRUCT(node->type) &&
        node->parent->op == IL_ASSIGN) {
        g_symtab[node->symx].extra_flags &= ~SPLIT_FIELDS;
    }
    if (node->op == IL_ID && TY_IS_STRUCT(node->type) &&
        (node->parent->op == IL_ARG || g_in_address_expression != 0)) {
        g_symtab[node->symx].extra_flags &= ~SPLIT_FIELDS;
    }
    if (node->op == IL_ID && TY_IS_STRUCT(node->type) &&
        node->parent->op == IL_COND) {
        g_symtab[node->symx].extra_flags &= ~SPLIT_FIELDS;
    }
    if (node->op == IL_QUALIFY && (node->type & TY_BASE_MASK) == TY_FLOAT &&
        node->child->op == IL_ID && TY_IS_STRUCT(node->child->type) &&
        (g_symtab[node->child->symx].extra_flags & SPLIT_FIELDS) != 0) {
        entry = find_aggregate_field(node);
        if (entry != 0) {
            node->field_next = entry->node->field_next;
            entry->node->field_next = node;
        } else {
            add_aggregate_field(node);
        }
    }
    if (node->op == IL_AMPER) {
        g_in_address_expression = 0;
    }
}

field_entry *SHC_CDECL find_aggregate_field(il_node *node)
{
    short symx;
    // VC6 builds R04 to R13's original only with bucket an int and entry's
    // offset on the left of its comparison. With R01's short bucket and node's
    // offset on the left, the function is 76 bytes, not 71. VC4.1 builds R01
    // and R03 either way.
    int bucket;
    field_entry *entry;

    symx = node->child->symx;
    bucket = symx % FIELD_BUCKETS;
    for (entry = g_aggregate_fields[bucket]; entry != 0; entry = entry->next) {
        if (entry->node->child->symx == symx &&
            entry->node->val2 == node->val2) {
            break;
        }
    }
    return entry;
}

void SHC_CDECL add_aggregate_field(il_node *node)
{
    int bucket;
    field_entry *entry;

    // VC6 builds R04 to R13's original only with the remainder uncast: a
    // cast to short makes the function 74 bytes, not 71. VC4.1 builds R01 and
    // R03 either way.
    bucket = node->child->symx % FIELD_BUCKETS;
    entry = (field_entry *)pool_alloc(sizeof(field_entry));
    if (entry == 0) {
        abort_aggregate_split();
    }
    entry->node = node;
    entry->next = g_aggregate_fields[bucket];
    g_aggregate_fields[bucket] = entry;
}

void SHC_CDECL replace_block_fields(bblock *block)
{
    node_list *stmt;

    for (stmt = block->ilnode; stmt != 0; stmt = stmt->next) {
        stmt->node = replace_field_accesses(stmt->node, block);
    }
}

il_node *SHC_CDECL replace_field_accesses(il_node *node, bblock *block)
{
    // VC6 builds R04 to R13's original only with the result in res: without
    // it the function is 224 bytes, not 230. VC4.1 builds R01 and R03 either
    // way.
    il_node *res;
    il_node *child;
    il_node *temp;
    il_node *ref;
    il_node *next;
    field_entry *entry;
    node_list *stmt;
    bblock *blk;
    int found;

    res = node;
    for (child = node->child; child != 0; child = child->next) {
        child = replace_field_accesses(child, block);
    }
    if (node->op == IL_QUALIFY && (node->type & TY_BASE_MASK) == TY_FLOAT &&
        node->field_next != 0 &&
        (g_symtab[node->child->symx].extra_flags & SPLIT_FIELDS) != 0) {
        entry = find_aggregate_field(node);
        if (entry != 0) {
            for (ref = node; ref != 0; ref = next) {
                temp = aggregate_field_temp(ref, entry);
                if (res == ref) {
                    res = temp;
                }
                next = ref->field_next;
                replace_operand(ref->parent, temp, operand_index(ref));
                found = 0;
                for (blk = block; blk != 0; blk = blk->f_next) {
                    for (stmt = blk->ilnode; stmt != 0; stmt = stmt->next) {
                        if (stmt->node == ref) {
                            found = 1;
                            stmt->node = temp;
                            break;
                        }
                    }
                    if (found != 0) {
                        break;
                    }
                }
            }
        }
    }
    return res;
}

il_node *SHC_CDECL aggregate_field_temp(il_node *node, field_entry *entry)
{
    il_node *temp;

    // pool_alloc zeroed the entry, so symx is 0 until the first call.
    if (entry->symx == 0) {
        temp = new_temp_id((char)node->type);
        temp->flag2 |= IL_AGGREGATE_TEMP;
        entry->symx = temp->symx;
        entry->node = temp;
    } else {
        temp = copy_tree(COPY_NODE, entry->node);
        temp->flag2 |= IL_AGGREGATE_TEMP;
    }
    return temp;
}

void SHC_CDECL free_aggregate_fields(void)
{
    // VC4.1 builds R01's and R03's original only with the bucket pointer: 9
    // of 52 bytes differ with the index. VC6 builds R04 to R13's only with the
    // index: 1 of 52 bytes differs with the pointer.
#if SHC_VC4
    field_entry **bucket;
#else
    int i;
#endif
    field_entry *next;
    field_entry *entry;

#if SHC_VC4
    for (bucket = g_aggregate_fields;
         bucket < &g_aggregate_fields[FIELD_BUCKETS]; bucket++) {
        entry = *bucket;
#else
    for (i = 0; i < FIELD_BUCKETS; i++) {
        entry = g_aggregate_fields[i];
#endif
        while (entry != 0) {
            next = entry;
            entry = entry->next;
            pool_free(next, sizeof(field_entry));
        }
#if SHC_VC4
        *bucket = 0;
#else
        g_aggregate_fields[i] = 0;
#endif
    }
}

void SHC_CDECL abort_aggregate_split(void)
{
    free_aggregate_fields();
    abort_function_optimization();
}

il_node *SHC_CDECL expand_aggregate_copy(il_node *node)
{
    il_node *child;
    il_node *result;
    il_node *rhs;
    il_node *lhs;
    il_node *left;
    il_node *right;
    il_node *assignment;
    int size;
    int offset;
    int eligible;

    result = node;
    node->flag &= ~IL_HAS_SIDE_EFFECT;
    node->flag &= ~IL_HAS_VOLATILE;
    set_value_used_flag(node);
#if !defined(_MSC_VER)
    // The originals leave size unset when neither side of a copy is a
    // structure identifier. Starting it at zero keeps such a copy whole.
    size = 0;
#endif
    // g_memory_clobbered is set before each operand of a call, and
    // g_in_address_expression before each of an address expression.
    for (child = node->child; child != 0; child = child->next) {
        if (node->op == IL_CALL) {
            g_memory_clobbered = 1;
        }
        if (node->op == IL_AMPER) {
            g_in_address_expression = 1;
        }
        child = expand_aggregate_copy(child);
    }
    if (node->op == IL_ASSIGN && TY_IS_STRUCT(node->type)) {
        lhs = node->child;
        rhs = node->child->next;
        eligible = 1;
        if (rhs->op == IL_COND || (node->flag & IL_VALUE_USED) != 0 ||
            (lhs->flag & (IL_HAS_VOLATILE | IL_HAS_SIDE_EFFECT)) != 0 ||
            (rhs->flag & (IL_HAS_VOLATILE | IL_HAS_SIDE_EFFECT)) != 0) {
            eligible = 0;
        }
        if (lhs->op == IL_ID && TY_IS_STRUCT(lhs->type)) {
            if (g_memory_clobbered != 0 || g_in_address_expression != 0 ||
                eligible == 0) {
                g_symtab[lhs->symx].extra_flags &= ~SPLIT_FIELDS;
                g_symtab[lhs->symx].extra_flags &= ~SPLIT_COPY;
                eligible = 0;
            }
            size = g_symtab[lhs->symx].size;
        }
        if (rhs->op == IL_ID && TY_IS_STRUCT(rhs->type)) {
            if (g_memory_clobbered != 0 || g_in_address_expression != 0 ||
                eligible == 0) {
                g_symtab[rhs->symx].extra_flags &= ~SPLIT_FIELDS;
                g_symtab[rhs->symx].extra_flags &= ~SPLIT_COPY;
                eligible = 0;
            }
            size = g_symtab[rhs->symx].size;
        }
        if (eligible == 1 &&
            ((g_symtab[lhs->symx].extra_flags & SPLIT_COPY) != 0 ||
             (g_symtab[rhs->symx].extra_flags & SPLIT_COPY) != 0)) {
            for (offset = 0; offset < size; offset += FLOAT_BYTES) {
                left = copy_tree(COPY_SIBLING_LIST, lhs);
                right = copy_tree(COPY_SIBLING_LIST, rhs);
                left = make_node(IL_QUALIFY, TY_FLOAT, left, 0, 0);
                right = make_node(IL_QUALIFY, TY_FLOAT, right, 0, 0);
                left->val = FLOAT_BYTES;
                right->val = FLOAT_BYTES;
                left->val2 = offset;
                right->val2 = offset;
                assignment =
                    make_node(IL_ASSIGN, (char)left->type, left, right, 0);
                if (offset != 0) {
                    assignment = make_node(IL_COMMA, (char)assignment->type,
                                           assignment, result, 0);
                }
                result = assignment;
            }
            replace_operand(node->parent, result, operand_index(node));
        }
    }
    // The end of any call clears g_memory_clobbered, a nested one's included.
    // A copy after a nested call in the same operand can then split.
    // g_in_address_expression clears the same way.
    if (result->op == IL_CALL) {
        g_memory_clobbered = 0;
    }
    if (result->op == IL_AMPER) {
        g_in_address_expression = 0;
    }
    node->flag |=
        (unsigned short)(((result->op >= IL_CALL && result->op <= IL_POD) ||
                          (result->op >= IL_A_ADD && result->op <= IL_ASSIGN))
                             ? IL_HAS_SIDE_EFFECT
                             : 0);
    // VC6 builds R04 to R13's original only with the shift: the function is
    // 766 bytes, not 765, with the test. VC4.1 builds R01's and R03's only
    // with the test: 840 bytes, not 845, with the shift.
#if SHC_VC6
    node->flag |= (unsigned short)(((signed char)result->type & TY_VOLATILE)
                                   << IL_VOLATILE_SHIFT);
#else
    node->flag |=
        (unsigned short)((result->type & TY_VOLATILE) != 0 ? IL_HAS_VOLATILE
                                                           : 0);
#endif
    for (child = result->child; child != 0; child = child->next) {
        result->flag |= (unsigned short)((child->flag & IL_HAS_SIDE_EFFECT)
                                             ? IL_HAS_SIDE_EFFECT
                                             : 0);
        result->flag |=
            (unsigned short)((child->flag & IL_HAS_VOLATILE) ? IL_HAS_VOLATILE
                                                             : 0);
    }
    return result;
}
