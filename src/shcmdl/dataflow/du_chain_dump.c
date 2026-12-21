// The debug dump of one node's def-use links, as a table.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_dataflow.h"
#include "shcmdl_tree.h"

// The width of the id name column. A longer name is cut to fit.
#define NAME_COLUMNS 15

// A compiler temporary prints as this prefix and its symbol number negated.
#define TEMP_PREFIX "temp"

void SHC_CDECL dump_du_chain(il_node *node)
{
    const node_list *link;
    int row;
    int symbol;
    unsigned int length;
    char name[NAME_COLUMNS + 1];

    row = 0;
    for (link = node->duptr->links; link != 0; link = link->next) {
        if (node->op == IL_ID) {
            symbol = g_leaf_table[node->nleaf].symno;
        } else {
            symbol = g_leaf_table[node->child->nleaf].symno;
        }
        if (symbol > 0) {
            length = g_symtab[symbol].name_len > NAME_COLUMNS
                         ? NAME_COLUMNS
                         : g_symtab[symbol].name_len;
            strncpy(name, g_symtab[symbol].name, length);
            name[length] = '\0';
        } else {
            // A compiler temporary's symbol number is zero or below.
            strcpy(name, TEMP_PREFIX);
            sprintf(&name[sizeof(TEMP_PREFIX) - 1], "%d", -symbol);
        }
        if (row == 0) {
            printf(TRACE_DU_CHAIN_TABLE);
            printf("NODE: %s\n", g_op_names_upper[(int)node->op]);
            printf(TRACE_DU_RULE);
            printf(TRACE_NO_B_NO);
            printf(TRACE_DU_RULE);
            printf(TRACE_DU_FIRST_ROW, (int)node->nleaf,
                   (int)node->duptr->block->number, name, symbol,
                   node->duptr->kind, (unsigned long)link->node,
                   (unsigned long)node);
        } else {
            printf(TRACE_DU_ROW, "", "", "", "", node->duptr->kind,
                   (unsigned long)link->node, (unsigned long)node);
        }
        row++;
        printf(TRACE_DU_RULE);
    }
}
