// The tree of the files read, which the first pass builds and the second
// walks, and the .LINE mappings that the second takes up.
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_source.h"

// Clear a new node of the tree, with parent_node as its parent. Each arm of
// add_source_node that makes a node holds its own copy in the originals.
// With one shared copy, R10's code is 115 bytes shorter and R26's 41.
#define CLEAR_NODE(node, parent_node)                                          \
    (node)->active = 0;                                                        \
    (node)->has_map = 0;                                                       \
    (node)->mapped = 0;                                                        \
    (node)->pad_03 = 0;                                                        \
    (node)->parent = (parent_node);                                            \
    (node)->child = NULL;                                                      \
    (node)->current = NULL;                                                    \
    (node)->first = NULL;                                                      \
    (node)->map = NULL;                                                        \
    (node)->next = NULL;                                                       \
    (node)->count = 0;                                                         \
    (node)->section = 0;                                                       \
    (node)->offset.high = 0;                                                   \
    (node)->offset.low = 0

void SHC_CDECL add_source_node(short mode)
{
    asmsh_source_node *node, *parent;
    size_t size;

    if (mode == NODE_PARENT) {
        parent = g_source_node;
        g_source_node = parent->parent;
        g_source_node->active = 0;
    } else if (mode == NODE_PRIMARY) {
        size = sizeof(*node);
        node = malloc(size);
        if (!node) {
            report_error(ASMSH_MEMORY_OVERFLOW_953, NULL);
        }
        if (!g_source_top) {
            g_source_tree = node;
            g_source_top = node;
        } else {
            g_source_top->next = node;
            g_source_top = node;
        }
        g_source_node = node;
        CLEAR_NODE(node, NULL);
    } else if (mode == NODE_INCLUDE) {
        size = sizeof(*node);
        node = malloc(size);
        if (!node) {
            report_error(ASMSH_MEMORY_OVERFLOW_953, NULL);
        }
        parent = g_source_node;
        parent->active = 1;
        if (!parent->child) {
            parent->child = node;
        } else {
            parent->current->next = node;
        }
        parent->current = node;
        g_source_node = node;
        CLEAR_NODE(node, parent);
    }
}

void SHC_CDECL step_source_node(short mode)
{
    asmsh_source_node *current, *node;

    if (mode == NODE_PARENT) {
        current = g_source_node;
        g_source_node = current->parent;
        g_source_node->active = 0;
    } else if (mode == NODE_PRIMARY) {
        if (!g_source_top) {
            g_source_top = g_source_tree;
            g_source_node = g_source_tree;
        } else {
            current = g_source_node;
            g_source_top = current->next;
            g_source_node = current->next;
        }
        node = g_source_top;
        if (node) {
            node->active = 0;
            node->current = NULL;
            node->map = NULL;
        }
    } else if (mode == NODE_INCLUDE) {
        current = g_source_node;
        current->active = 1;
        if (!current->current) {
            node = current->child;
        } else {
            node = current->current->next;
        }
        current->current = node;
        g_source_node = node;
        if (node) {
            node->active = 0;
            node->current = NULL;
            node->map = NULL;
        }
    }
}

void SHC_CDECL advance_mapping(void)
{
    const char *new_path;
    asmsh_line_map *prev;

    if (!(signed char)g_mapping_pending) {
        return;
    }
    if (!(signed char)g_source_node->mapped) {
        g_source_node->map = g_source_node->first;
    } else {
        prev = g_source_node->map;
        g_source_node->map = prev->next;
    }
    new_path = g_source_node->map->path;
    if (new_path) {
        copy_text_255(new_path, g_diagnostic_path);
    }
    g_source_node->mapped = 1;
    g_mapping_pending = 0;
}
