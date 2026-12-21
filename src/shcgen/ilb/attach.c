// Build the IL tree from ILB, whose records come in prefix order, each node
// before its operands. g_ilb_cursor is the node the last record attached, and
// g_ilb_depth its depth, 0 at the root. The path is the nodes from the root
// down to the cursor. g_ilb_operand_counts[d] counts the operands attached to
// the node at depth d on the path, and an end record sets that count to
// SHCGEN_ILB_LIST_CLOSED. Each attach_ilb_ function climbs the path from the
// cursor until it finds where its record attaches.
#include "shcgen_crt.h"
#include "shcgen_ilb.h"
#include "shcgen_request.h"
#include "shcgen_tree.h"

// Climb from the cursor to its parent. The count of the level left behind
// goes to 0.
#define LEAVE_ILB_LEVEL()                                                      \
    do {                                                                       \
        g_ilb_operand_counts[g_ilb_depth] = 0;                                 \
        g_ilb_depth--;                                                         \
        g_ilb_cursor = g_ilb_cursor->parent;                                   \
    } while (0)

// LEAVE_ILB_LEVEL from a cursor that is full. VC4.1 and VC6 build the originals
// only with the cursor moved first here.
#define LEAVE_FULL_NODE()                                                      \
    do {                                                                       \
        g_ilb_cursor = g_ilb_cursor->parent;                                   \
        g_ilb_operand_counts[g_ilb_depth] = 0;                                 \
        g_ilb_depth--;                                                         \
    } while (0)

// Link node as the cursor's last operand, and make node the cursor. last is
// the caller's local for the operand that was last.
#define LINK_ILB_OPERAND(node, last)                                           \
    do {                                                                       \
        (last) = last_operand(g_ilb_cursor);                                   \
        if ((last) != 0) {                                                     \
            (last)->next = (node);                                             \
        } else {                                                               \
            g_ilb_cursor->child = (node);                                      \
        }                                                                      \
        (node)->parent = g_ilb_cursor;                                         \
        g_ilb_cursor = (node);                                                 \
    } while (0)

// Go down to the level of the new cursor, which has no operands yet.
#define ENTER_ILB_LEVEL()                                                      \
    do {                                                                       \
        g_ilb_depth++;                                                         \
        g_ilb_operand_counts[g_ilb_depth] = 0;                                 \
    } while (0)

// Attach node as the cursor's last operand, and count it. The count stops at
// SHCGEN_ILB_COUNT_MAX while a list of any length grows on. Unlinking the
// operand later doesn't lower it.
#define APPEND_ILB_OPERAND(node, last)                                         \
    do {                                                                       \
        LINK_ILB_OPERAND(node, last);                                          \
        if (g_ilb_operand_counts[g_ilb_depth] < SHCGEN_ILB_COUNT_MAX) {        \
            g_ilb_operand_counts[g_ilb_depth]++;                               \
        }                                                                      \
        ENTER_ILB_LEVEL();                                                     \
    } while (0)

// Attach node, an end record, as the last operand of the cursor's list, which
// it closes.
#define CLOSE_ILB_LIST(node, last)                                             \
    do {                                                                       \
        LINK_ILB_OPERAND(node, last);                                          \
        g_ilb_operand_counts[g_ilb_depth] = SHCGEN_ILB_LIST_CLOSED;            \
        ENTER_ILB_LEVEL();                                                     \
    } while (0)

// Whether op is a statement that can hold another.
#define HOLDS_STATEMENTS(op)                                                   \
    ((op) == SHCGEN_IL_BLOCK || (op) == SHCGEN_IL_IF ||                        \
     (op) == SHCGEN_IL_SWITCH || (op) == SHCGEN_IL_FOR ||                      \
     (op) == SHCGEN_IL_WHILE || (op) == SHCGEN_IL_DO ||                        \
     (op) == SHCGEN_IL_CLABEL || (op) == SHCGEN_IL_DLABEL ||                   \
     (op) == SHCGEN_IL_GLABEL)

short SHC_CDECL ilb_node_operands_full(shcgen_node *node, int depth)
{
    int arity;
    int count;

    // SHCGEN_ILB_LIST_CLOSED and SHCGEN_ILB_VARIABLE_ARITY are both -1, so
    // the count is tested first.
    count = g_ilb_operand_counts[depth];
    if (count == SHCGEN_ILB_LIST_CLOSED) {
        return 1;
    }
    arity = (int)g_il_op_arity[node->op];
    if (arity == SHCGEN_ILB_INVALID_ARITY) {
        report_message_by_code(0, 0, SHCGEN_MSG_NO_IL_ARITY, 0);
        stock_exit(SHCGEN_EXIT_INTERNAL);
    }
    if (arity == SHCGEN_ILB_VARIABLE_ARITY) {
        return 0;
    }
    if (count >= 0 && arity > count) {
        return 0;
    }
    return 1;
}

shcgen_node *SHC_CDECL begin_ilb_file(shcgen_node *node)
{
    short i;

    if (g_ilb_cursor != 0) {
        while (g_ilb_cursor->op != SHCGEN_IL_FILE && g_ilb_depth > 0) {
            LEAVE_ILB_LEVEL();
        }
        unlink_and_free_subtree(g_ilb_cursor);
    }
    g_ilb_depth = 0;
    for (i = 0; i < SHCGEN_ILB_LEVELS; i++) {
        g_ilb_operand_counts[i] = 0;
    }
    g_ilb_cursor = node;
    return node;
}

shcgen_node *SHC_CDECL attach_ilb_function(shcgen_node *node)
{
    shcgen_node *last;

    while (g_ilb_depth > 0 && g_ilb_cursor->op != SHCGEN_IL_FUNC &&
           g_ilb_cursor->op != SHCGEN_IL_ASM) {
        LEAVE_ILB_LEVEL();
    }
    if (g_ilb_depth > 0) {
        g_ilb_cursor->next = node;
        node->parent = g_ilb_cursor->parent;
        g_ilb_cursor = node;
        if (g_ilb_operand_counts[g_ilb_depth - 1] < SHCGEN_ILB_COUNT_MAX) {
            g_ilb_operand_counts[g_ilb_depth - 1]++;
        }
        g_ilb_operand_counts[g_ilb_depth] = 0;
    } else {
        if (g_ilb_cursor->op == SHCGEN_IL_FILE) {
            last = last_operand(g_ilb_cursor);
            if (last != 0) {
                last->next = node;
            } else {
                g_ilb_cursor->child = node;
            }
        }
        node->parent = g_ilb_cursor;
        g_ilb_cursor = node;
        if (g_ilb_operand_counts[g_ilb_depth] < SHCGEN_ILB_COUNT_MAX) {
            g_ilb_operand_counts[g_ilb_depth]++;
        }
        ENTER_ILB_LEVEL();
    }
    return node;
}

// The functions from here to attach_ilb_argument_end keep the node they attach
// in a local. Each returns it from one statement. Both compilers build the
// originals only so. With a return in each arm, VC4.1's attach_ilb_block has
// 295 bytes, not 318. VC6's function has 304, not 312.
shcgen_node *SHC_CDECL attach_ilb_block(shcgen_node *node)
{
    shcgen_node *last;
    shcgen_node *ret;
    unsigned char op;

    while (g_ilb_depth > 0) {
        op = g_ilb_cursor->op;
        if (op == SHCGEN_IL_FUNC || HOLDS_STATEMENTS(op)) {
            break;
        }
        LEAVE_ILB_LEVEL();
    }
    if (g_ilb_depth <= 0) {
        report_message_by_code(0, 0, SHCGEN_MSG_BLOCK_OUTSIDE_FUNCTION, 0);
        stock_exit(SHCGEN_EXIT_INTERNAL);
    }
    if (ilb_node_operands_full(g_ilb_cursor, g_ilb_depth) != 0) {
        LEAVE_FULL_NODE();
        ret = attach_ilb_block(node);
    } else {
        APPEND_ILB_OPERAND(node, last);
        ret = node;
    }
    return ret;
}

shcgen_node *SHC_CDECL attach_ilb_statement(shcgen_node *node)
{
    shcgen_node *last;
    shcgen_node *ret;
    unsigned char op;

    while (g_ilb_depth > 0) {
        op = g_ilb_cursor->op;
        if (op == SHCGEN_IL_FUNC || HOLDS_STATEMENTS(op)) {
            break;
        }
        LEAVE_ILB_LEVEL();
    }
    if (g_ilb_depth <= 0) {
        return 0;
    }
    if (ilb_node_operands_full(g_ilb_cursor, g_ilb_depth) != 0) {
        LEAVE_FULL_NODE();
        ret = attach_ilb_statement(node);
    } else {
        APPEND_ILB_OPERAND(node, last);
        ret = node;
    }
    return ret;
}

shcgen_node *SHC_CDECL attach_ilb_nested_statement(shcgen_node *node)
{
    shcgen_node *last;
    shcgen_node *ret;
    unsigned char op;

    while (g_ilb_depth > 0) {
        op = g_ilb_cursor->op;
        if (HOLDS_STATEMENTS(op)) {
            break;
        }
        LEAVE_ILB_LEVEL();
    }
    if (g_ilb_depth <= 0) {
        return 0;
    }
    if (ilb_node_operands_full(g_ilb_cursor, g_ilb_depth) != 0) {
        LEAVE_FULL_NODE();
        ret = attach_ilb_nested_statement(node);
    } else {
        APPEND_ILB_OPERAND(node, last);
        ret = node;
    }
    return ret;
}

shcgen_node *SHC_CDECL attach_ilb_leaf_operand(shcgen_node *node)
{
    shcgen_node *last;
    shcgen_node *ret;

    if (g_ilb_depth <= 0) {
        return 0;
    }
    if (ilb_node_operands_full(g_ilb_cursor, g_ilb_depth) != 0) {
        LEAVE_FULL_NODE();
        ret = attach_ilb_leaf_operand(node);
    } else {
        APPEND_ILB_OPERAND(node, last);
        ret = node;
    }
    return ret;
}

shcgen_node *SHC_CDECL attach_ilb_operator(shcgen_node *node)
{
    shcgen_node *last;
    shcgen_node *ret;

    if (g_ilb_depth <= 0) {
        return 0;
    }
    if (ilb_node_operands_full(g_ilb_cursor, g_ilb_depth) != 0) {
        LEAVE_FULL_NODE();
        ret = attach_ilb_operator(node);
    } else {
        APPEND_ILB_OPERAND(node, last);
        ret = node;
    }
    return ret;
}

shcgen_node *SHC_CDECL attach_ilb_argument(shcgen_node *node)
{
    shcgen_node *last;
    shcgen_node *attached;

    while (g_ilb_depth > 0 && g_ilb_cursor->op != SHCGEN_IL_CALL) {
        LEAVE_ILB_LEVEL();
    }
    if (g_ilb_depth <= 0) {
        return 0;
    }
    if (ilb_node_operands_full(g_ilb_cursor, g_ilb_depth) != 0) {
        LEAVE_FULL_NODE();
        attached = attach_ilb_argument(node);
    } else {
        LINK_ILB_OPERAND(node, last);
        g_ilb_operand_counts[g_ilb_depth]++;
        ENTER_ILB_LEVEL();
        attached = node;
    }
    return attached;
}

shcgen_node *SHC_CDECL attach_ilb_file_end(shcgen_node *node)
{
    shcgen_node *last;

    while (g_ilb_depth >= 0 && g_ilb_cursor->op != SHCGEN_IL_FILE) {
        LEAVE_ILB_LEVEL();
    }
    if (g_ilb_depth < 0) {
        return 0;
    }
    CLOSE_ILB_LIST(node, last);
    return node;
}

shcgen_node *SHC_CDECL attach_ilb_block_end(shcgen_node *node)
{
    shcgen_node *last;
    shcgen_node *attached;

    while (g_ilb_depth > 0 && g_ilb_cursor->op != SHCGEN_IL_BLOCK) {
        LEAVE_ILB_LEVEL();
    }
    if (g_ilb_depth <= 0) {
        return 0;
    }
    if (ilb_node_operands_full(g_ilb_cursor, g_ilb_depth) != 0) {
        LEAVE_FULL_NODE();
        attached = attach_ilb_block_end(node);
    } else {
        CLOSE_ILB_LIST(node, last);
        // A BLOCK right under FUNC is its body, and closing the body closes
        // FUNC's list too.
        if (g_ilb_cursor->parent->parent->op == SHCGEN_IL_FUNC) {
            g_ilb_operand_counts[g_ilb_depth - 2] = SHCGEN_ILB_LIST_CLOSED;
        }
        attached = node;
    }
    return attached;
}

shcgen_node *SHC_CDECL attach_ilb_argument_end(shcgen_node *node)
{
    shcgen_node *last;
    shcgen_node *attached;

    while (g_ilb_depth > 0 && g_ilb_cursor->op != SHCGEN_IL_ARG) {
        LEAVE_ILB_LEVEL();
    }
    if (g_ilb_depth <= 0) {
        return 0;
    }
    if (ilb_node_operands_full(g_ilb_cursor, g_ilb_depth) != 0) {
        LEAVE_FULL_NODE();
        attached = attach_ilb_argument_end(node);
    } else {
        CLOSE_ILB_LIST(node, last);
        attached = node;
    }
    return attached;
}

shcgen_node *SHC_CDECL attach_ilb_node(shcgen_node *node)
{
    int i;
    shcgen_node *walk;
    int depth;
    shcgen_node *ret;

    if (g_ilb_cursor != 0) {
        // Where g_ilb_depth is past the cursor's own depth, it comes back to
        // it, and the counts of the levels below go to 0.
        // unlink_and_free_subtree sets g_ilb_depth itself when it moves the
        // cursor.
        walk = g_ilb_cursor;
        depth = 0;
        while (walk->parent != 0) {
            depth++;
            walk = walk->parent;
        }
        if (g_ilb_depth > depth) {
            for (i = depth + 1; i <= g_ilb_depth; i++) {
                g_ilb_operand_counts[i] = 0;
            }
            g_ilb_depth = depth;
        }
        // The originals switch on the op as a signed char. On the unsigned
        // byte, 301 of VC4.1's 498 bytes differ. VC6's function has 434
        // bytes, not 430.
        switch ((signed char)node->op) {
        case SHCGEN_IL_FILE:
            ret = begin_ilb_file(node);
            break;
        case SHCGEN_IL_FUNC:
        case SHCGEN_IL_ASM:
            ret = attach_ilb_function(node);
            break;
        case SHCGEN_IL_BLOCK:
            ret = attach_ilb_block(node);
            break;
        case SHCGEN_IL_SWITCH:
        case SHCGEN_IL_IF:
        case SHCGEN_IL_FOR:
        case SHCGEN_IL_WHILE:
        case SHCGEN_IL_DO:
        case SHCGEN_IL_RETURN:
        case SHCGEN_IL_GLABEL:
        case SHCGEN_IL_CLABEL:
        case SHCGEN_IL_DLABEL:
            ret = attach_ilb_statement(node);
            break;
        case SHCGEN_IL_ARG:
            ret = attach_ilb_argument(node);
            break;
        case SHCGEN_IL_E_FILE:
            ret = attach_ilb_file_end(node);
            break;
        case SHCGEN_IL_E_BLOCK:
            ret = attach_ilb_block_end(node);
            break;
        case SHCGEN_IL_E_ARG:
            ret = attach_ilb_argument_end(node);
            break;
        case SHCGEN_IL_ID:
        case SHCGEN_IL_CONST:
            ret = attach_ilb_leaf_operand(node);
            break;
        case SHCGEN_IL_EMPTY:
        case SHCGEN_IL_BREAK:
        case SHCGEN_IL_CONTINUE:
        case SHCGEN_IL_GOTO:
            ret = attach_ilb_nested_statement(node);
            break;
        default:
            ret = attach_ilb_operator(node);
            break;
        }
    } else {
        g_ilb_cursor = node;
        g_ilb_depth = 0;
        for (i = 0; i < SHCGEN_ILB_LEVELS; i++) {
            g_ilb_operand_counts[i] = 0;
        }
        ret = node;
    }
    // The test changes no value. Without it VC4.1 builds 474 bytes for 498.
    return ret ? ret : 0;
}
