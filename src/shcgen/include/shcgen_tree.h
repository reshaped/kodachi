// The operands of an IL node: the list from child through each next, in the
// order ILB stores them. An end record's node, such as E_ARG, counts as an
// operand.
#ifndef SHCGEN_TREE_H
#define SHCGEN_TREE_H

#include "shcgen_state.h"

// Return node's place among its parent's operands, counted from 1. Return -1
// for a null node, a root or a node its parent doesn't list.
int SHC_CDECL operand_index(shcgen_node *node);

// Return the operand before node. Return null for a null node, a root, a first
// operand or a node its parent doesn't list.
// The parent must have an operand.
shcgen_node *SHC_CDECL find_previous_operand(shcgen_node *node);

// Link operand as parent's first operand and return 0. Return -1 and link
// nothing if operand has a next. An operand that is the last of another list
// has none, so the caller must unlink it first.
short SHC_CDECL prepend_operand(shcgen_node *parent,
                                shcgen_node *operand);

// Return node's operand n, counted from 1, or null if it has none.
shcgen_node *SHC_CDECL nth_operand(shcgen_node *node, int n);

// Return how many operands node has.
int SHC_CDECL count_operands(shcgen_node *node);

// Return node's last operand, or null if it has none.
shcgen_node *SHC_CDECL last_operand(shcgen_node *node);

// Return the bytes node's value takes: 1, 2 or 4 for an integer, 4 for a float,
// and 8 for a double or a long double. A pointer, a function or an array takes
// the 4 of an address. A struct takes val, its size. void takes 0.
int SHC_CDECL node_value_size(shcgen_node *node);

// Free the descriptors of node and of every node below it, with the operands
// and label lists that they own. The nodes stay, and their desc keeps pointing
// to the freed descriptors.
void SHC_CDECL free_node_descriptor_tree(shcgen_node *node);

#endif // SHCGEN_TREE_H
