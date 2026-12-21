// Allocating, cloning, inspecting, and splicing IL tree nodes and operands.
#include "shcmdl_driver.h"
#include "shcmdl_fp.h"
#include "shcmdl_io.h"
#include "shcmdl_tree.h"

il_node *SHC_CDECL alloc_node(void)
{
    il_node *node;

    node = alloc_node_or_null();
    if (node == 0) {
        abort_function_optimization();
    }
    return node;
}

il_node *SHC_CDECL alloc_node_or_null(void)
{
    il_node *node;

    if (g_node_free_list == 0) {
        return 0;
    }
    node = g_node_free_list;
    g_node_free_list = node->next;
    clear_bytes((char *)node, (int)sizeof(il_node));
    node->nodes = 1;
    return node;
}

void SHC_CDECL free_node(il_node *node)
{
    node->next = g_node_free_list;
    g_node_free_list = node;
}

void SHC_CDECL free_tree(il_node *node)
{
    if (node != 0) {
        free_tree(node->next);
        free_tree(node->child);
        free_node(node);
    }
}

int SHC_CDECL operand_index(il_node *node)
{
    il_node *cur;
    int idx;

    if (node == 0 || node->parent == 0) {
        fatal_error(SHCMDL_MSG_BAD_OPERAND_PARENT);
    }
    cur = node->parent->child;
    idx = 1;
    while (cur != 0) {
        if (cur == node) {
            return idx;
        }
        cur = cur->next;
        idx++;
    }
    return -1;
}

il_node *SHC_CDECL make_node(int op, int type, il_node *op1, il_node *op2,
                             il_node *op3)
{
    il_node *node;
    il_node *cur;

    node = alloc_node_or_null();
    if (node == 0) {
        abort_function_optimization();
    }
    node->op = (char)op;
    node->type = (unsigned char)type;
    node->child = op1;
    if (op1 != 0) {
        op1->parent = node;
        node->child->next = op2;
        if (op2 != 0) {
            node->child->next->next = op3;
            op2->parent = node;
            if (op3 != 0) {
                op3->parent = node;
            }
        }
    }
    node->flag |=
        (unsigned short)(((node->op >= IL_CALL && node->op <= IL_POD) ||
                          (node->op >= IL_A_ADD && node->op <= IL_ASSIGN))
                             ? IL_HAS_SIDE_EFFECT
                             : 0);
    // VC6 sign-extends the masked byte (movsx dx,cl) only from a char. From
    // the unsigned byte it zero-extends it instead.
    node->flag |=
        (unsigned short)(((char)node->type & TY_VOLATILE) != 0 ? IL_HAS_VOLATILE
                                                               : 0);
    for (cur = node->child; cur != 0; cur = cur->next) {
        node->nodes = (unsigned char)(node->nodes + cur->nodes);
        node->flag |= (unsigned short)((cur->flag & IL_HAS_SIDE_EFFECT)
                                           ? IL_HAS_SIDE_EFFECT
                                           : 0);
        node->flag |=
            (unsigned short)((cur->flag & IL_HAS_VOLATILE) ? IL_HAS_VOLATILE
                                                           : 0);
        node->flag |=
            (unsigned short)((cur->flag & IL_HAS_CALL) ? IL_HAS_CALL : 0);
    }
    return node;
}

int SHC_CDECL swap_operands(il_node *node)
{
    if (node == 0 || node->child == 0 || node->child->next == 0 ||
        node->child->next->next != 0) {
        return -1;
    }
    node->child->next->next = node->child;
    node->child = node->child->next;
    node->child->next->next = 0;
    return 0;
}

il_node *SHC_CDECL copy_tree(int mode, il_node *node)
{
    il_node *copy;
    il_node *next_copy;
    il_node *child_copy;
    il_node *cur;

    // VC6 zeroes the locals in the order written. With copy first it stores
    // EAX, not a literal 0, to child_copy.
    next_copy = 0;
    child_copy = 0;
    copy = 0;
    if (node != 0) {
        if ((copy = alloc_node_or_null()) == 0) {
            abort_function_optimization();
        }
        switch (mode) {
        case COPY_SIBLING_LIST:
            next_copy = copy_tree(COPY_SIBLING_LIST, node->next);
            // fall through
        case COPY_SUBTREE:
            child_copy = copy_tree(COPY_SIBLING_LIST, node->child);
            for (cur = child_copy; cur != 0; cur = cur->next) {
                cur->parent = copy;
            }
            // fall through
        case COPY_NODE:
            *copy = *node;
            copy->next = next_copy;
            copy->child = child_copy;
            copy->refchn = 0;
            copy->duptr = 0;
            copy->invno = 0;
            copy->ivno = 0;
            break;
        }
    }
    return copy;
}

void SHC_CDECL replace_node(il_node *old_nd, il_node *new_nd)
{
    il_node *parent;
    il_node *cur;

    if (old_nd == 0 || new_nd == 0) {
        fatal_error(SHCMDL_MSG_BAD_REPLACE_NODE);
    }
    if (old_nd == new_nd) {
        return;
    }
    parent = old_nd->parent;
    if (parent->child == old_nd) {
        parent->child = new_nd;
    } else {
        cur = parent->child;
        while (cur != 0 && cur->next != old_nd) {
            cur = cur->next;
        }
        if (cur != 0) {
            cur->next = new_nd;
        }
    }
    new_nd->parent = parent;
    new_nd->next = old_nd->next;
    old_nd->parent = 0;
    old_nd->next = 0;
    parent->flag |= (unsigned short)((new_nd->flag & IL_HAS_SIDE_EFFECT)
                                         ? IL_HAS_SIDE_EFFECT
                                         : 0);
    parent->flag |=
        (unsigned short)((new_nd->flag & IL_HAS_VOLATILE) ? IL_HAS_VOLATILE
                                                          : 0);
    new_nd->flag &= ~IL_VALUE_USED;
    new_nd->flag |=
        (unsigned short)((old_nd->flag & IL_VALUE_USED) ? IL_VALUE_USED : 0);
}

void SHC_CDECL replace_and_free_node(il_node *old_node, il_node *new_node)
{
    if (old_node == 0 || new_node == 0) {
        fatal_error(SHCMDL_MSG_BAD_REPLACE_FREE);
    }
    replace_node(old_node, new_node);
    free_tree(old_node);
}

void SHC_CDECL insert_before(il_node *node, il_node *new_sib)
{
    il_node *parent;
    il_node *cur;

    if (node == 0 || new_sib == 0) {
        fatal_error(SHCMDL_MSG_BAD_INSERT_BEFORE);
    }
    parent = node->parent;
    if (parent->child == node) {
        parent->child = new_sib;
    } else {
        cur = parent->child;
        while (cur != 0 && cur->next != node) {
            cur = cur->next;
        }
        if (cur != 0) {
            cur->next = new_sib;
        }
    }
    new_sib->parent = parent;
    new_sib->next = node;
    parent->flag |= (unsigned short)((new_sib->flag & IL_HAS_SIDE_EFFECT)
                                         ? IL_HAS_SIDE_EFFECT
                                         : 0);
    parent->flag |=
        (unsigned short)((new_sib->flag & IL_HAS_VOLATILE) ? IL_HAS_VOLATILE
                                                           : 0);
    parent->flag |=
        (unsigned short)((new_sib->flag & IL_HAS_CALL) ? IL_HAS_CALL : 0);
    set_value_used_flag(new_sib);
}

void SHC_CDECL insert_after(il_node *pos, il_node *node)
{
    if (pos == 0 || node == 0) {
        fatal_error(SHCMDL_MSG_BAD_INSERT_AFTER);
    }
    node->parent = pos->parent;
    node->next = pos->next;
    pos->next = node;
}

il_node *SHC_CDECL last_operand(il_node *node)
{
    il_node *cur;

    if (node == 0 || node->child == 0) {
        fatal_error(SHCMDL_MSG_BAD_LAST_OPERAND);
    }
    cur = node->child;
    while (cur->next != 0) {
        cur = cur->next;
    }
    return cur;
}

il_node *SHC_CDECL new_node(int op, int type)
{
    il_node *node;

    node = alloc_node_or_null();
    if (node == 0) {
        abort_function_optimization();
    }
    node->op = (char)op;
    node->type = (unsigned char)type;
    return node;
}

il_node *SHC_CDECL new_temp_id(int type)
{
    il_node *node;
    short symx;

    node = alloc_node_or_null();
    if (node == 0) {
        abort_function_optimization();
    }
    node->op = IL_ID;
    g_temp_symx--;
    symx = g_temp_symx;
    node->symx = symx;
    node->nleaf = new_leaf(symx);
    node->type = (unsigned char)type;
    return node;
}

il_node *SHC_CDECL nth_operand(int n, il_node *node)
{
    il_node *cur;

    cur = node->child;
    while (--n != 0) {
        cur = cur->next;
    }
    return cur;
}

il_node *SHC_CDECL alloc_inline_node(void)
{
    il_node *node;

    if (g_inline_node_free_list == 0) {
        return 0;
    }
    node = g_inline_node_free_list;
    g_inline_node_free_list = node->next;
    clear_bytes((char *)node, (int)sizeof(il_node));
    node->nodes = 1;
    return node;
}

void SHC_CDECL insert_operands(il_node *parent, il_node *child, int pos)
{
    il_node *cur;
    il_node *prev;
    int i;

    prev = 0;
    if (parent == 0 || child == 0 || pos <= 0) {
        fatal_error(SHCMDL_MSG_BAD_INSERT_ARGS);
    }
    cur = parent->child;
    i = 1;
    // VC6 keeps the fatal_error call at the function's end only from this
    // loop. From while (i != pos) it moves the call ahead of the splice.
    for (;;) {
        if (i == pos) {
            break;
        }
        prev = cur;
        if (cur != 0) {
            cur = cur->next;
        }
        i++;
        if (cur == 0) {
            fatal_error(SHCMDL_MSG_INSERT_POS_RANGE);
            return;
        }
    }
    if (i == 1) {
        parent->child = child;
    } else {
        prev->next = child;
    }
    child->parent = parent;
    while (child->next != 0) {
        child->next->parent = parent;
        child = child->next;
    }
    child->next = cur;
}

void SHC_CDECL insert_parent(il_node *node, il_node *new_parent)
{
    il_node *parent;
    il_node *cur;

    if (node == 0 || new_parent == 0) {
        fatal_error(SHCMDL_MSG_BAD_INSERT_PARENT);
    }
    parent = node->parent;
    if (parent->child == node) {
        parent->child = new_parent;
    } else {
        cur = parent->child;
        while (cur != 0 && cur->next != node) {
            cur = cur->next;
        }
        if (cur != 0) {
            cur->next = new_parent;
        }
    }
    new_parent->parent = parent;
    new_parent->next = node->next;
    new_parent->child = node;
    node->parent = new_parent;
    node->next = 0;
    new_parent->nodes = (unsigned char)(new_parent->nodes + node->nodes);
    new_parent->flag &= ~IL_VALUE_USED;
    new_parent->flag |=
        (unsigned short)((node->flag & IL_VALUE_USED) ? IL_VALUE_USED : 0);
    new_parent->flag |=
        (unsigned short)((node->flag & IL_HAS_CALL) ? IL_HAS_CALL : 0);
    parent->flag |= (unsigned short)((new_parent->flag & IL_HAS_SIDE_EFFECT)
                                         ? IL_HAS_SIDE_EFFECT
                                         : 0);
    parent->flag |=
        (unsigned short)((new_parent->flag & IL_HAS_VOLATILE) ? IL_HAS_VOLATILE
                                                              : 0);
    set_value_used_flag(node);
}

int SHC_CDECL replace_operand(il_node *parent, il_node *new_op, int index)
{
    int i;
    int pos;
    il_node *cur;
    il_node *prev SHCMDL_NATIVE_INIT(0);

    if (parent == 0 || new_op == 0) {
        fatal_error(SHCMDL_MSG_BAD_REPLACE_OPERAND);
    }
    cur = parent->child;
    i = 1;
    pos = index;
    // VC6 keeps the fatal_error call at the function's end only from this
    // loop. From while (i != pos) it moves the call ahead of the splice.
    for (;;) {
        if (i == pos) {
            break;
        }
        prev = cur;
        if (cur != 0) {
            cur = cur->next;
        }
        i++;
        if (cur == 0) {
            return fatal_error(SHCMDL_MSG_REPLACE_POS_RANGE);
        }
    }
    if (i == 1) {
        parent->child = new_op;
    } else {
        prev->next = new_op;
    }
    new_op->parent = parent;
    new_op->next = cur->next;
    cur->next = 0;
    free_tree(cur);
    return 0;
}

void SHC_CDECL delete_operand(il_node *parent, int pos)
{
    il_node *cur;
    il_node *prev;
    int i;

    if (parent == 0 || parent->child == 0) {
        fatal_error(SHCMDL_MSG_BAD_DELETE_OPERAND);
    }
    if (pos == 1) {
        cur = parent->child;
        parent->child = cur->next;
        free_node(cur);
        return;
    }
    i = 2;
    prev = parent->child;
    for (cur = prev->next; cur != 0; cur = cur->next) {
        if (pos == i) {
            prev->next = cur->next;
            free_node(cur);
            return;
        }
        i++;
        prev = cur;
    }
    fatal_error(SHCMDL_MSG_DELETE_POS_RANGE);
}

il_node *SHC_CDECL new_const_node(int type, int val)
{
    il_node *nd;

    nd = alloc_node_or_null();
    if (nd == 0) {
        abort_function_optimization();
    }
    nd->op = IL_CONST;
    nd->type = (unsigned char)type;
    if (TY_IS_ARRAY(nd->type)) {
        nd->type = TY_ULONG;
    }
    nd->nodes = 1;
    if ((nd->type & TY_BASE_MASK) == TY_FLOAT) {
        convert_int_to_float((const unsigned int *)&val,
                             (unsigned int *)&nd->val);
        return nd;
    }
    if ((nd->type & TY_BASE_MASK) == TY_DOUBLE) {
        convert_int_to_double((const unsigned int *)&val,
                              (unsigned int *)&nd->val);
        return nd;
    }
    if ((nd->type & TY_BASE_MASK) == TY_LDOUBLE) {
        convert_int_to_ldouble((const unsigned int *)&val,
                               (unsigned int *)&nd->val);
        return nd;
    }
    // Non-integer types whose TY_SIZE_MASK | TY_UNSIGNED bits are zero (such as
    // TY_POINTER = 0x40 and TY_STRUCT = 0x60) fall into the TY_CHAR arm and
    // truncate val to a signed byte.
    switch ((int)(signed char)nd->type & (TY_SIZE_MASK | TY_UNSIGNED)) {
    case TY_CHAR:
        nd->val = (signed char)val;
        break;
    case TY_UCHAR:
        nd->val = (unsigned char)val;
        break;
    case TY_SHORT:
        nd->val = (short)val;
        break;
    case TY_USHORT:
        nd->val = (unsigned short)val;
        break;
    default:
        nd->val = val;
        break;
    }
    return nd;
}
