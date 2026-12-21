// Recording a definition or use site in its block's set and its leaf's.
#include "shcmdl/trace.h"
#include "shcmdl_dataflow.h"

// The Windows callers promote site and nwords to int. Only the low 16 bits
// of each reach the bitset calculations.
void SHC_CDECL add_to_gen_use_sets(unsigned int *block_set, short site,
                                   il_node *node, short nwords,
                                   unsigned int *leaf_set)
{
#if SHC_VC6
    short leaf_word;
#endif
    int word;
    int bit;

    if (nwords == REACH_DEF_WORDS) {
        g_def_nodes[site] = node;
    }
    // VC6 builds R04 to R13 only with the word's index in a short, which it
    // shifts as a 16-bit word (sar ax,5). From word alone it shifts the
    // promoted site.
#if SHC_VC6
    leaf_word = (short)(site >> SHCMDL_WORD_SHIFT);
    word = leaf_word;
#else
    word = (short)(site >> SHCMDL_WORD_SHIFT);
#endif
    bit = site & (SHCMDL_WORD_BITS - 1);
    block_set[word] |= 1U << (SHCMDL_WORD_BITS - 1 - bit);
#if SHC_VC6
    leaf_set[leaf_word] |= 1U << (SHCMDL_WORD_BITS - 1 - bit);
#else
    leaf_set[word] |= 1U << (SHCMDL_WORD_BITS - 1 - bit);
#endif
    if ((g_debug_flags & SHCMDL_DEBUG_DATAFLOW) != 0) {
        if (nwords == REACH_DEF_WORDS) {
            dump_bitset(leaf_set, REACH_DEF_WORDS, TRACE_LEAF_TABLE_GEN);
        } else if (nwords == LIVE_USE_WORDS) {
            dump_bitset(leaf_set, LIVE_USE_WORDS, TRACE_LEAF_TABLE_USE);
        }
    }
}
