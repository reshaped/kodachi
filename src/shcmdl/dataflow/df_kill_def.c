// A block's mask of the sites its definitions leave alone: the complement of
// KILL for reaching definitions, and of DEF for live uses.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_dataflow.h"
#include "shcmdl_tree.h"

void SHC_CDECL build_kill_or_def_set(int first, int last, unsigned int *out_set,
                                     int nwords)
{
    // VC4.1 builds R32's original only with def_index declared first. In the
    // other order it turns the two comparisons of def_index with end_def
    // round.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    int def_index;
    int end_def;
#else
    int end_def;
    int def_index;
#endif
    int word;
    int def_word;
    unsigned int def_bit;
    const use_bits *uses;
    unsigned int *kill;
    il_node **definition;

    def_index = (short)first;
    end_def = (short)last;
    // VC4.1 builds R10's original, which R28 links, only from the test written
    // the other way round. R26, R01, R03 and the VC6 releases need the plain
    // test, and R32 builds from either. From the wrong test, cmp's operands
    // swap and jge and jle trade places, 2 bytes.
#if SHC_VC4 && SHC_RELEASE == 5010
    if (end_def > (short)first) {
#else
    if (def_index < end_def) {
#endif
        definition = &g_def_nodes[def_index];
        do {
            def_word = def_index >> SHCMDL_WORD_SHIFT;
            def_bit = 1U << (SHCMDL_WORD_BITS - 1 -
                             (def_index & (SHCMDL_WORD_BITS - 1)));
            switch (nwords) {
            case REACH_DEF_WORDS:
                kill = out_set;
                for (word = 0; word < REACH_DEF_WORDS; word++) {
                    kill[word] |= g_leaf_table[(*definition)->nleaf]
                                      .definitions->words[word];
                }
                // The loop has already ORed in this word whole, so the
                // masked OR changes nothing. The mask therefore drops the
                // block's own definitions too. The solver's OR with GEN
                // restores them.
                out_set[def_word] |= g_leaf_table[(*definition)->nleaf]
                                         .definitions->words[def_word] &
                                     ~def_bit;
                break;
            case LIVE_USE_WORDS:
                // A leaf's uses stays null until record_block_use records
                // the leaf's first use.
                for (word = 0; word < LIVE_USE_WORDS; word++) {
                    uses = g_leaf_table[(*definition)->nleaf].uses;
                    if (uses != 0) {
                        // R04 to R13 read nleaf again after the null test.
                        // The volatile read makes VC6 do so.
#if SHC_VC6
                        out_set[word] |=
                            g_leaf_table[((const volatile il_node *)*definition)
                                             ->nleaf]
                                .uses->words[word];
#else
                        out_set[word] |= uses->words[word];
#endif
                    }
                }
                break;
            default:
                if ((g_debug_flags & SHCMDL_DEBUG_DATAFLOW) != 0) {
                    stock_fprintf(&g_stdout_file, TRACE_STOPPER_ERROR);
                }
                break;
            }
            def_index++;
            definition++;
        } while (def_index < end_def);
    }
    for (word = 0; word < nwords; word++) {
        out_set[word] = ~out_set[word];
    }
    if ((g_debug_flags & SHCMDL_DEBUG_DATAFLOW) != 0) {
        if (nwords == REACH_DEF_WORDS) {
            dump_bitset(out_set, REACH_DEF_WORDS, "mk_kill");
        } else {
            dump_bitset(out_set, LIVE_USE_WORDS, "mk_def");
        }
    }
}
