// The special change's matchers and the tree it builds, and
// new_temporary_leaf, which the register allocator calls.
#include "shcmdl_driver.h"
#include "shcmdl_opt.h"

int SHC_CDECL match_spec_load(il_node *node, char load_number)
{
    il_node *base;

    if (node->op != IL_CAST || (node->type & TY_BASE_MASK) != TY_INT ||
        node->child->op != IL_ASTER ||
        (node->child->type & TY_BASE_MASK) != TY_SHORT ||
        node->child->child->op != IL_ADD ||
        (node->child->child->type & TY_BASE_MASK) != TY_POINTER) {
        return 0;
    }
    if (match_spec_scale(node->child->child->child->next, 2) == 0) {
        return 0;
    }
    base = node->child->child->child;
    if (base->op != IL_QUALIFY || (base->type & TY_BASE_MASK) != TY_POINTER ||
        base->val2 != 0) {
        return 0;
    }
    base = base->child;
    if (base->op != IL_ASTER || (base->type & TY_KIND_MASK) != TY_STRUCT ||
        base->child->op != IL_ASTER ||
        (base->child->type & TY_BASE_MASK) != TY_POINTER) {
        return 0;
    }
    base = base->child->child;
    if (base->op != IL_ADD || (base->type & TY_BASE_MASK) != TY_POINTER ||
        base->child->op != IL_ID ||
        (base->child->type & TY_BASE_MASK) != TY_POINTER ||
        base->child->next->op != IL_MUL ||
        !IS_UNSIGNED_INTEGER(base->child->next->type) ||
        (base->child->next->type & TY_BASE_MASK) != TY_LONG) {
        return 0;
    }
    if (match_spec_scale(base->child->next, 1) == 0) {
        return 0;
    }
    if (load_number == 1) {
        g_spec_sym1 = base->child->symx;
    } else {
        g_spec_sym2 = base->child->symx;
    }
    return 1;
}

int SHC_CDECL match_spec_scale(il_node *node, char subscript)
{
    il_node *stride;
    il_node *cast;
    il_node *index;

    cast = node->child;
    if (cast->op != IL_CAST || !IS_UNSIGNED_INTEGER(cast->type) ||
        (cast->type & TY_BASE_MASK) != TY_LONG) {
        return 0;
    }
    // Subscript 1 steps by a pointer's size, and subscript 2 by a short's.
    if (subscript == 1) {
        stride = cast->next;
        if (stride->op != IL_CONST || !IS_UNSIGNED_INTEGER(stride->type) ||
            (stride->type & TY_BASE_MASK) != TY_LONG || stride->val != 4) {
            return 0;
        }
        index = cast->child;
        if (index->op != IL_CONST || (index->type & TY_BASE_MASK) != TY_INT ||
            index->val != 0) {
            return 0;
        }
        return 1;
    }
    stride = cast->next;
    if (stride->op != IL_CONST || !IS_UNSIGNED_INTEGER(stride->type) ||
        (stride->type & TY_BASE_MASK) != TY_LONG || stride->val != 2) {
        return 0;
    }
    index = cast->child;
    if (index->op != IL_ID || (index->type & TY_BASE_MASK) != TY_INT ||
        g_spec_index_sym != index->symx) {
        return 0;
    }
    return 1;
}

int SHC_CDECL match_spec_reset(il_node *node, short symx)
{
    il_node *test;
    il_node *reset;

    test = node->child;
    if ((test->type & TY_BASE_MASK) != TY_INT || test->child->op != IL_ID ||
        test->child->symx != symx || test->child->next->op != IL_CONST ||
        test->child->next->val != 2) {
        return 0;
    }
    reset = test->next;
    if ((reset->type & TY_BASE_MASK) != TY_INT || reset->child->op != IL_ID ||
        reset->child->symx != symx || reset->child->next->op != IL_CONST ||
        reset->child->next->val != 0) {
        return 0;
    }
    return 1;
}

il_node *SHC_CDECL build_spec_change_tree(il_node *node, short sym1, short sym2)
{
    // VC4.1 builds R10's and R28's, R26's, R32's and R03's originals only with
    // the locals in the order each has below: in another's, 4 to 43 of 669
    // bytes differ.
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5028
    il_node *zero;
    il_node *empty_else;
    il_node *unequal;
    il_node *a_id;
    il_node *root_if;
#if SHC_RELEASE >= 5101
    il_node *a_is_two;
    il_node *continue_stmt;
#else
    il_node *continue_stmt;
    il_node *a_is_two;
#endif
#if SHC_RELEASE >= 5031
    il_node *branch;
#else
    il_node *negative_return;
#endif
    il_node *b_is_two;
    il_node *test_b;
    il_node **child;
    il_node *neither_is_two;
    il_node *b_id;
#if SHC_RELEASE >= 5101
    il_node *anchor;
    il_node *negative_return;
    il_node *operand;
#else
    il_node *operand;
    il_node *anchor;
#if SHC_RELEASE >= 5031
    il_node *negative_return;
#else
    il_node *branch;
#endif
#endif
#else
    il_node *root_if;
    il_node *empty_else;
    il_node *anchor;
    il_node *a_id;
    il_node *b_id;
    il_node *unequal;
    il_node *branch;
    il_node *test_b;
    il_node *a_is_two;
    il_node *continue_stmt;
    il_node *negative_return;
    il_node *zero;
    il_node *neither_is_two;
    il_node *b_is_two;
    il_node *operand;
    il_node **child;
#endif

    node = alloc_node();
    root_if = node;
    node->op = IL_IF;

    empty_else = alloc_node();
    empty_else->op = IL_EMPTY;
    // With these orders, VC4.1 builds R10's and R03's originals only with the
    // link set through child: without that local, 2 of 669 bytes differ with
    // any count of names. The rest take either.
    child = &node->child;
    *child = empty_else;
    empty_else->parent = node;
    anchor = make_empty_block();
    insert_before(empty_else, anchor);

    a_id = new_node(IL_ID, TY_INT);
    b_id = new_node(IL_ID, TY_INT);
    unequal = make_node(IL_NE, TY_INT, a_id, b_id, 0);
    a_id->symx = sym1;
    b_id->symx = sym2;
    insert_before(anchor, unequal);

    branch = alloc_node();
    branch->op = IL_IF;
    operand = last_operand(anchor);
    insert_before(operand, branch);

    test_b = alloc_node();
    test_b->op = IL_IF;
    branch->child = test_b;
    test_b->parent = branch;

    a_is_two = make_empty_block();
    insert_before(test_b, a_is_two);
    insert_before(a_is_two, make_id_equals_const(sym1, 2));
    insert_two_if_nodes(last_operand(a_is_two));

    continue_stmt = add_continue_to_first_child(a_is_two);
    // VC6 builds R04's to R13's originals only with each zero test held in
    // node, and each return pair's IL_IF in operand: with the tests nested in
    // the calls, the function has 565 bytes, not 562, and with the operands
    // nested, 32 of its bytes differ. VC4.1 builds R10's to R03's from these
    // too.
    node = make_id_equals_const(sym2, 0);
    insert_before(continue_stmt, node);

    operand = a_is_two->child->next;
    negative_return = add_return_one_pair(operand);
    b_id = new_node(IL_ID, TY_INT);
    b_id->symx = sym2;
    zero = new_const_node(TY_INT, 0);
    insert_before(negative_return, make_node(IL_LT, TY_INT, zero, b_id, 0));

    neither_is_two = make_empty_block();
    test_b->child = neither_is_two;
    neither_is_two->parent = test_b;

    b_is_two = make_empty_block();
    insert_before(neither_is_two, b_is_two);
    insert_before(b_is_two, make_id_equals_const(sym2, 2));
    insert_two_if_nodes(last_operand(b_is_two));

    continue_stmt = add_continue_to_first_child(b_is_two);
    node = make_id_equals_const(sym1, 0);
    insert_before(continue_stmt, node);

    operand = b_is_two->child->next;
    negative_return = add_return_one_pair(operand);
    a_id = new_node(IL_ID, TY_INT);
    a_id->symx = sym1;
    zero = new_const_node(TY_INT, 0);
    insert_before(negative_return, make_node(IL_LT, TY_INT, a_id, zero, 0));

    anchor = last_operand(test_b->child->next->next);
    branch = alloc_node();
    branch->op = IL_IF;
    insert_before(anchor, branch);

    negative_return = add_return_one_pair(branch);
    a_id = new_node(IL_ID, TY_INT);
    a_id->symx = sym1;
    b_id = new_node(IL_ID, TY_INT);
    b_id->symx = sym2;
    insert_before(negative_return, make_node(IL_LT, TY_INT, a_id, b_id, 0));

    return root_if;
}

il_node *SHC_CDECL add_continue_to_first_child(il_node *blk)
{
    il_node *zero_test;
    il_node *empty_else;
    il_node *continue_stmt;

    zero_test = blk->child;
    empty_else = alloc_node();
    empty_else->op = IL_EMPTY;
    zero_test->child = empty_else;
    empty_else->parent = zero_test;
    continue_stmt = alloc_node();
    continue_stmt->op = IL_CONTINUE;
    insert_before(empty_else, continue_stmt);
    return continue_stmt;
}

il_node *SHC_CDECL add_return_one_pair(il_node *if_node)
{
    il_node *one;
    il_node *positive_return;
    il_node *magnitude;
    il_node *negative_return;
    il_node *minus_one;

    one = new_const_node(TY_INT, 1);
    positive_return = alloc_node();
    positive_return->op = IL_RETURN;
    positive_return->child = one;
    one->parent = positive_return;
    if_node->child = positive_return;
    positive_return->parent = if_node;
    magnitude = new_const_node(TY_INT, 1);
    minus_one = make_node(IL_MINUS, TY_INT, magnitude, 0, 0);
    negative_return = alloc_node();
    negative_return->op = IL_RETURN;
    negative_return->child = minus_one;
    minus_one->parent = negative_return;
    insert_before(positive_return, negative_return);
    return negative_return;
}

il_node *SHC_CDECL make_empty_block(void)
{
    il_node *blk;
    il_node *end;

    blk = alloc_node();
    blk->op = IL_BLOCK;
    end = alloc_node();
    end->op = IL_E_BLOCK;
    blk->child = end;
    end->parent = blk;
    insert_parent(end, blk);
    return blk;
}

il_node *SHC_CDECL make_id_equals_const(short symx, int val)
{
    il_node *id;
    il_node *constant;

    id = new_node(IL_ID, TY_INT);
    id->symx = symx;
    constant = new_const_node(TY_INT, val);
    return make_node(IL_EQ, TY_INT, id, constant, 0);
}

short SHC_CDECL new_temporary_leaf(void)
{
    g_temp_symx--;
    g_leaf_count++;
    if (g_leaf_count >= SHCMDL_LEAF_LIMIT) {
        abort_function_optimization();
    }
    g_leaf_table[g_leaf_count].lastnd = 0;
    g_leaf_table[g_leaf_count].symno = g_temp_symx;
    g_leaf_table[g_leaf_count].flag = 0;
    g_leaf_table[g_leaf_count].definitions = 0;
    g_leaf_table[g_leaf_count].uses = 0;
    return g_leaf_count;
}

void SHC_CDECL insert_two_if_nodes(il_node *target)
{
    int i;
    il_node *if_node;

    for (i = 0; i < 2; i++) {
        if_node = alloc_node();
        if_node->op = IL_IF;
        insert_before(target, if_node);
    }
}
