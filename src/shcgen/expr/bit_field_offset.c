// Where a bit field lies in its storage unit.
#include "shcgen_expr.h"
#include "shcgen_tree.h"

int SHC_CDECL bit_field_byte_offset(shcgen_node *node)
{
    shcgen_node_desc *desc;
    int bit_pos;

    if (g_request->little_endian == 0) {
        bit_pos = (int)node->desc->bit_offset;
    } else {
        desc = node->desc;
        bit_pos = node_value_size(node) * 8 - (int)desc->bit_offset -
                  (int)desc->bit_width;
    }
    return bit_pos / 8;
}

int SHC_CDECL bit_field_word_offset(shcgen_node *node)
{
    shcgen_node_desc *desc;
    int bit_pos;

    if (g_request->little_endian == 0) {
        bit_pos = (int)node->desc->bit_offset;
    } else {
        desc = node->desc;
        bit_pos = node_value_size(node) * 8 - (int)desc->bit_offset -
                  (int)desc->bit_width;
    }
    return (bit_pos / 16) * 2;
}
