// An IL node's operands: the list that links them, and the bytes a node's
// value takes.
#include "shcgen_ilb.h"
#include "shcgen_tree.h"

int SHC_CDECL operand_index(shcgen_node *node)
{
    shcgen_node *cur;
    int pos;

    if (node == 0 || node->parent == 0) {
        return -1;
    }
    cur = node->parent->child;
    pos = 1;
    while (cur != 0) {
        if (cur == node) {
            break;
        }
        cur = cur->next;
        pos++;
    }
    if (cur == 0) {
        return -1;
    }
    return pos;
}

shcgen_node *SHC_CDECL find_previous_operand(shcgen_node *node)
{
    shcgen_node *prev;
    shcgen_node *cur;

    if (node == 0 || node->parent == 0) {
        return 0;
    }
    prev = node->parent->child;
    if (prev == node) {
        return 0;
    }
    cur = prev->next;
    while (cur != 0 && cur != node) {
        prev = cur;
        cur = cur->next;
    }
    if (cur == 0) {
        return 0;
    }
    return prev;
}

short SHC_CDECL prepend_operand(shcgen_node *parent, shcgen_node *operand)
{
    shcgen_node *old_child;

    if (operand->next != 0) {
        return -1;
    }
    old_child = parent->child;
    parent->child = operand;
    operand->next = old_child;
    operand->parent = parent;
    return 0;
}

shcgen_node *SHC_CDECL nth_operand(shcgen_node *node, int n)
{
    shcgen_node *cur;
    short idx;

    if (n <= 0) {
        return 0;
    }
    if (n == 1) {
        return node->child;
    }
    cur = node->child;
    for (idx = 1; cur != 0 && idx < n; idx++) {
        cur = cur->next;
    }
    if (idx < n) {
        return 0;
    }
    return cur;
}

int SHC_CDECL count_operands(shcgen_node *node)
{
    shcgen_node *cur;
    int count;

    cur = node->child;
    count = 0;
    while (cur != 0) {
        cur = cur->next;
        count++;
    }
    return count;
}

shcgen_node *SHC_CDECL last_operand(shcgen_node *node)
{
    shcgen_node *cur;

    cur = node->child;
    if (cur == 0) {
        return 0;
    }
    while (cur->next != 0) {
        cur = cur->next;
    }
    return cur;
}

void SHC_CDECL unlink_and_free_subtree(shcgen_node *node)
{
    int depth;
    shcgen_node *prev;

    if (node != 0) {
        if (node->parent != 0) {
            g_unlink_parent = node->parent;
            if (operand_index(node) >= 2) {
                prev = find_previous_operand(node);
                // VC4.1 and VC6 build the originals only with this test of
                // next, and the one below.
                if (node->next != 0) {
                    prev->next = node->next;
                } else {
                    prev->next = 0;
                }
            } else {
                if (node->next != 0) {
                    g_unlink_parent->child = node->next;
                } else {
                    g_unlink_parent->child = 0;
                }
            }
        } else {
            g_unlink_parent = 0;
        }
        // Where free_node_subtree moved g_ilb_cursor to g_unlink_parent,
        // g_ilb_depth follows, counted up to the root.
        free_node_subtree(node);
        if (g_unlink_parent == g_ilb_cursor && g_unlink_parent != 0) {
            depth = 0;
            while (g_unlink_parent->parent != 0) {
                g_unlink_parent = g_unlink_parent->parent;
                depth++;
            }
            g_ilb_depth = depth;
        }
        g_unlink_parent = 0;
    }
}

// Bits 3 and 4 of a type, which pick the type within its kind: the size of an
// integer or a floating type, and a pointer, a function or void. VC6 builds
// R04 to R13 only with the type read as a signed char.
#define TYPE_SUBKIND(t) ((t) & 0x18)

int SHC_CDECL node_value_size(shcgen_node *node)
{
    int size_bytes;

    size_bytes = 0;
    switch ((signed char)node->type & SHCGEN_TY_KIND_MASK) {
    case SHCGEN_TY_INTEGER:
        switch (TYPE_SUBKIND((signed char)node->type)) {
        case TYPE_SUBKIND(SHCGEN_TY_CHAR):
            size_bytes = 1;
            break;
        case TYPE_SUBKIND(SHCGEN_TY_SHORT):
            size_bytes = 2;
            break;
        default:
            size_bytes = 4;
            break;
        }
        break;
    case SHCGEN_TY_FLOATING:
        switch (TYPE_SUBKIND((signed char)node->type)) {
        case TYPE_SUBKIND(SHCGEN_TY_FLOAT):
            size_bytes = 4;
            break;
        case TYPE_SUBKIND(SHCGEN_TY_DOUBLE):
            size_bytes = 8;
            break;
        default:
            size_bytes = 8;
            break;
        }
        break;
    case SHCGEN_TY_POINTER:
        if (TYPE_SUBKIND((signed char)node->type) ==
                TYPE_SUBKIND(SHCGEN_TY_POINTER) ||
            TYPE_SUBKIND((signed char)node->type) ==
                TYPE_SUBKIND(SHCGEN_TY_FUNCTION)) {
            size_bytes = 4;
        }
        break;
    case SHCGEN_TY_STRUCT:
        size_bytes = node->val;
        break;
    case SHCGEN_TY_ARRAY:
        size_bytes = 4;
        break;
    }
    return size_bytes;
}
