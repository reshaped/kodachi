// Fixed 2048-node AST free-list pool, subtree release, cursor stack updates,
// and first-child / sibling tree mutation helpers.
#include "shcfrt_ast.h"
#include "shcfrt_crt.h"

// The x86 build requires the 40-byte prefix cleared on release; native builds
// require room for the full host shcfrt_expr record.
#if defined(_MSC_VER)
#define AST_MIN_NODE_BYTES 0x28
#else
#define AST_MIN_NODE_BYTES ((short)sizeof(shcfrt_expr))
#endif

// Cleared prefix length (40 bytes on 32-bit x86), spanning through the word
// after data.extra (source location before R03, string length from R03 on).
#define POOL_EXTRA_OFFSET                                                      \
    (SHC_OFFSETOF(shcfrt_expr, data) + SHC_OFFSETOF(shcfrt_expr_data, extra))
#define POOL_LAST_WORD_OFFSET (POOL_EXTRA_OFFSET + sizeof(int))
#define POOL_PREFIX_BYTES ((int)(POOL_LAST_WORD_OFFSET + sizeof(int)))

short SHC_CDECL ast_pool_init(short node_size, short count)
{
    shcfrt_expr *cur;
    short i;

    if (node_size < AST_MIN_NODE_BYTES || count <= 0) {
        return -1;
    }
    g_ast_node_size = (int)node_size;
    g_ast_pool_head = (shcfrt_expr *)stock_calloc(1, (unsigned int)node_size);
    if (g_ast_pool_head == 0) {
        return -1;
    }
    cur = g_ast_pool_head;
    for (i = 1; i < count; i++) {
        cur->next_sib = (shcfrt_expr *)stock_calloc(1, (unsigned int)node_size);
        if (cur->next_sib == 0) {
            return -1;
        }
        cur->parent = 0;
        cur->first_child = 0;
        cur = cur->next_sib;
    }
    cur->next_sib = 0;
    cur->parent = 0;
    cur->first_child = 0;
    g_ast_free_tail = cur;
    g_ast_cursor_stack = (shcfrt_expr **)stock_calloc(
        SHCFRT_AST_CURSOR_SLOTS, sizeof(*g_ast_cursor_stack));
    return (short)((g_ast_cursor_stack == 0) ? -1 : 0);
}

short SHC_CDECL ast_pool_term(void)
{
    shcfrt_expr *next;

    if (g_ast_pool_head == 0) {
        return -1;
    }
    next = g_ast_pool_head->next_sib;
    while (next != 0) {
        stock_free(g_ast_pool_head);
        g_ast_pool_head = next;
        next = next->next_sib;
    }
    return 0;
}

int SHC_CDECL ast_child_index(shcfrt_expr *node)
{
    shcfrt_expr *cur;
    int idx;

    if (node == 0 || node->parent == 0) {
        return -1;
    }
    cur = node->parent->first_child;
    idx = 1;
    while (cur != 0) {
        if (cur == node) {
            break;
        }
        cur = cur->next_sib;
        idx++;
    }
    if (cur == 0) {
        return -1;
    }
    return idx;
}

short SHC_CDECL ast_insert_second_child(shcfrt_expr *parent, shcfrt_expr *child)
{
    shcfrt_expr *first;
    shcfrt_expr *old_second;

    if (child->next_sib != 0) {
        return -1;
    }
    first = parent->first_child;
    old_second = first->next_sib;
    first->next_sib = child;
    child->next_sib = old_second;
    child->parent = parent;
    return 0;
}

int SHC_CDECL ast_count_children(shcfrt_expr *parent)
{
    shcfrt_expr *cur;
    int count;

    cur = parent->first_child;
    count = 0;
    while (cur != 0) {
        cur = cur->next_sib;
        count++;
    }
    return count;
}

shcfrt_expr *SHC_CDECL ast_last_child(shcfrt_expr *parent)
{
    shcfrt_expr *cur;

    cur = parent->first_child;
    if (cur == 0) {
        return 0;
    }
    while (cur->next_sib != 0) {
        cur = cur->next_sib;
    }
    return cur;
}

short SHC_CDECL ast_append_child(shcfrt_expr *parent, shcfrt_expr *child)
{
    shcfrt_expr *last;

    last = ast_last_child(parent);
    if (last == 0) {
        parent->first_child = child;
        child->parent = parent;
        return 0;
    }
    last->next_sib = child;
    child->parent = last->parent;
    return 0;
}

short SHC_CDECL ast_set_oom_handler(shcfrt_ast_oom_fn fn)
{
    if (fn == 0) {
        return -1;
    }
    g_ast_oom_cb = fn;
    return 0;
}

shcfrt_expr *SHC_CDECL ast_prev_sibling(shcfrt_expr *node)
{
    shcfrt_expr *prev;
    shcfrt_expr *cur;

    if (node == 0 || node->parent == 0) {
        return 0;
    }
    prev = node->parent->first_child;
    if (prev == node) {
        return 0;
    }
    cur = prev->next_sib;
    while (cur != 0 && cur != node) {
        prev = cur;
        cur = cur->next_sib;
    }
    if (cur == 0) {
        return 0;
    }
    return prev;
}

short SHC_CDECL ast_unlink_splice_node(shcfrt_expr *node)
{
    short err;
    shcfrt_expr *child;
    shcfrt_expr *prev;

    if (node == 0) {
        return -1;
    }
    if (node == g_ast_cursor) {
        g_ast_cursor = node->parent;
    }
    // Each branch that succeeds stores 0 in err again, as the originals do.
    // Without those stores, VC4.1 emits 360 bytes instead of 363, and VC6
    // emits 368 instead of 369.
    err = 0;
    if (node->parent == 0) {
        if (node->first_child != 0) {
            if (node->next_sib != 0) {
                if (node->first_child->next_sib != 0) {
                    err = -1;
                } else {
                    node->first_child->next_sib = node->next_sib;
                }
            }
            for (child = node->first_child; child != 0;
                 child = child->next_sib) {
                child->parent = 0;
            }
        }
    } else if (ast_child_index(node) <= 1) {
        if (node->next_sib == 0) {
            node->parent->first_child = node->first_child;
            if (node->first_child != 0) {
                node->first_child->parent = node->parent;
                for (child = node->first_child->next_sib; child != 0;
                     child = child->next_sib) {
                    child->parent = node->parent;
                }
            }
            err = 0;
        } else if (node->first_child != 0) {
            if (node->first_child->next_sib == 0) {
                node->first_child->next_sib = node->next_sib;
                node->parent->first_child = node->first_child;
                node->first_child->parent = node->parent;
                err = 0;
            } else {
                err = -1;
            }
        } else {
            node->parent->first_child = node->next_sib;
            err = 0;
        }
    } else {
        prev = ast_prev_sibling(node);
        if (node->next_sib == 0) {
            prev->next_sib = node->first_child;
            if (node->first_child != 0) {
                node->first_child->parent = node->parent;
                for (child = node->first_child->next_sib; child != 0;
                     child = child->next_sib) {
                    child->parent = node->parent;
                }
            }
            err = 0;
        } else if (node->first_child != 0) {
            if (node->first_child->next_sib == 0) {
                node->first_child->next_sib = node->next_sib;
                node->first_child->parent = node->parent;
                prev->next_sib = node->first_child;
                err = 0;
            } else {
                err = -1;
            }
        } else {
            prev->next_sib = node->next_sib;
            err = 0;
        }
    }
    if (err == 0) {
        ast_cursor_fixup_on_remove(node);
        ast_pool_free_node(node);
    }
    return err;
}

void SHC_CDECL ast_delete_subtree(shcfrt_expr *node)
{
    shcfrt_expr *prev;
    int depth;

    if (node == 0) {
        return;
    }
    if (node->parent != 0) {
        g_ast_tmp_parent = node->parent;
        // A literal 0 for the last child emits the separate store under both
        // VC4.1 and VC6.
        if (ast_child_index(node) >= 2) {
            prev = ast_prev_sibling(node);
            if (node->next_sib != 0) {
                prev->next_sib = node->next_sib;
            } else {
                prev->next_sib = 0;
            }
        } else {
            if (node->next_sib != 0) {
                g_ast_tmp_parent->first_child = node->next_sib;
            } else {
                g_ast_tmp_parent->first_child = 0;
            }
        }
    } else {
        g_ast_tmp_parent = 0;
    }
    ast_free_subtree_rec(node);
    if (g_ast_tmp_parent == g_ast_cursor && g_ast_tmp_parent != 0) {
        depth = 0;
        while (g_ast_tmp_parent->parent != 0) {
            g_ast_tmp_parent = g_ast_tmp_parent->parent;
            depth++;
        }
        g_ast_depth = depth;
    }
    g_ast_tmp_parent = 0;
}

void SHC_CDECL ast_cursor_fixup_on_remove(shcfrt_expr *node)
{
    int steps;
    int j;

    if (node == 0 || node->next_sib != 0) {
        return;
    }
    steps = 0;
    while (node->first_child != 0) {
        node = ast_last_child(node);
        steps++;
    }
    if (node == g_ast_cursor) {
        // The loop makes this test too, and the originals make it twice.
        // Without it here, VC4.1 emits 114 bytes instead of 116, and 69 of
        // VC6's 121 bytes differ.
        if (steps != 0) {
            for (j = steps - 1; steps > 0; steps--, j--) {
                g_ast_cursor_stack[g_ast_depth - steps] =
                    g_ast_cursor_stack[g_ast_depth - j];
            }
        }
        g_ast_cursor_stack[g_ast_depth] = 0;
        g_ast_depth--;
    }
}

void SHC_CDECL ast_free_subtree_rec(shcfrt_expr *node)
{
    shcfrt_expr *first_child;
    shcfrt_expr *next_sibling;

    if (node->parent == 0 && node->op == AST_UNIT_BEGIN) {
        g_ast_cursor = 0;
    }
    if (node == g_ast_cursor) {
        g_ast_cursor = g_ast_tmp_parent;
    }
    // ast_pool_free_node clears first_child and next_sib, so capture each link
    // before returning the node that owns it.
    first_child = node->first_child;
    next_sibling = first_child != 0 ? first_child->next_sib : 0;
    ast_pool_free_node(node);
    node = first_child;
    while (node != 0) {
        ast_free_subtree_rec(node);
        node = next_sibling;
        if (next_sibling != 0) {
            next_sibling = next_sibling->next_sib;
        }
    }
}

short SHC_CDECL ast_prepend_child(shcfrt_expr *parent, shcfrt_expr *node)
{
    shcfrt_expr *old_first;

    if (parent == 0 || node == 0) {
        return -1;
    }
    if (node->next_sib != 0) {
        return -1;
    }
    old_first = parent->first_child;
    parent->first_child = node;
    node->next_sib = old_first;
    node->parent = parent;
    return 0;
}

void SHC_CDECL ast_pool_free_node(shcfrt_expr *node)
{
    int extra;
#if SHC_VC6
    void *const zero = 0;
    int i;
#endif

    g_ast_free_tail->next_sib = node;
    g_ast_free_tail = node;
    node->op = 0;
    node->tbtype = 0;
    node->flags_01 = 0;
    node->byte_04 = 0;
    node->flags_02 = 0;
    node->list_no = 0;
    // VC6 builds the originals of R04 and later only with the clears in slot
    // order, by memcpy from zero, and the tail by a counted loop. From the
    // memsets of the #else arms it has 125 bytes for 113. VC4.1 builds its
    // originals only from those memsets, interleaved as they stand: from
    // VC6's spelling it has 136 bytes for 115.
#if SHC_VC6
    node->parent = 0;
    node->first_child = 0;
    node->next_sib = 0;
    memcpy(&node->typep, &zero, sizeof(shcfrt_ast_halfslot));
    memcpy((unsigned char *)&node->typep + sizeof(shcfrt_ast_halfslot), &zero,
           sizeof(shcfrt_ast_halfslot));
    memcpy(&node->data.value, &zero, sizeof(void *));
    memcpy((unsigned char *)&node->data.value + sizeof(void *), &zero,
           sizeof(void *));
    memcpy(&node->data.extra, &zero, sizeof(int));
    memcpy((unsigned char *)node + POOL_LAST_WORD_OFFSET, &zero, sizeof(short));
    memcpy((unsigned char *)node + POOL_LAST_WORD_OFFSET + sizeof(short), &zero,
           sizeof(short));
#else
    memset(&node->typep, 0, sizeof(shcfrt_ast_halfslot));
    node->parent = 0;
    memset((unsigned char *)&node->typep + sizeof(shcfrt_ast_halfslot), 0,
           sizeof(shcfrt_ast_halfslot));
    node->first_child = 0;
    memset((unsigned char *)node + POOL_LAST_WORD_OFFSET, 0, sizeof(short));
    node->next_sib = 0;
    memset((unsigned char *)node + POOL_LAST_WORD_OFFSET + sizeof(short), 0,
           sizeof(short));
    memset(&node->data.value, 0, sizeof(void *));
    memset((unsigned char *)&node->data.value + sizeof(void *), 0,
           sizeof(void *));
    memset(&node->data.extra, 0, sizeof(int));
#endif
    if (g_ast_node_size > POOL_PREFIX_BYTES) {
        extra = g_ast_node_size - POOL_PREFIX_BYTES;
#if SHC_VC6
        for (i = 0; i < extra; i++) {
            ((unsigned char *)node + POOL_PREFIX_BYTES)[i] = 0;
        }
#else
        if (extra > 0) {
            memset((unsigned char *)node + POOL_PREFIX_BYTES, 0,
                   (unsigned int)extra);
        }
#endif
    }
}

shcfrt_expr *SHC_CDECL ast_pool_alloc_node(int op)
{
    shcfrt_expr *node;
    shcfrt_expr **link;

    node = g_ast_pool_head;
    if (node == g_ast_free_tail) {
        g_ast_oom_cb();
        return 0;
    }
    // node is g_ast_pool_head, and the originals unlink it through link. With
    // node->next_sib read and cleared, VC4.1 emits 45 bytes instead of 53.
    // VC6 emits 48 instead of 49.
    link = &g_ast_pool_head->next_sib;
    g_ast_pool_head = *link;
    *link = 0;
    node->op = (signed char)op;
    return node;
}

short SHC_CDECL ast_insert_first_child(shcfrt_expr *parent, shcfrt_expr *child)
{
    shcfrt_expr *old_first;

    if (child->next_sib != 0) {
        return -1;
    }
    old_first = parent->first_child;
    parent->first_child = child;
    child->next_sib = old_first;
    child->parent = parent;
    return 0;
}

short SHC_CDECL ast_insert_nth_child(shcfrt_expr *parent, int position,
                                     shcfrt_expr *child)
{
    shcfrt_expr *prev;
    shcfrt_expr *next;
    short slot;

    if (position <= 0) {
        return -1;
    }
    if (child->next_sib != 0) {
        return -1;
    }
    if (position == 1) {
        return ast_insert_first_child(parent, child);
    }
    prev = parent->first_child;
    for (slot = 2; prev != 0 && slot < position; slot++) {
        prev = prev->next_sib;
    }
    if (prev == 0) {
        return -1;
    }
    next = prev->next_sib;
    prev->next_sib = child;
    child->next_sib = next;
    child->parent = parent;
    return 0;
}
