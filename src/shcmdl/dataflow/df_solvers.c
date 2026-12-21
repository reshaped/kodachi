// The fixed points of reaching definitions, live uses and dominators.
#include "shcmdl_dataflow.h"

void SHC_CDECL solve_reaching_definitions(void)
{
    int word;
    const bblock *block;
    const block_list *pred;
    unsigned int next_out[REACH_DEF_WORDS];
    unsigned int next_in[REACH_DEF_WORDS];
    int changed;

    // Start over, so that a loop cannot keep circulating a definition that no
    // longer reaches it. A block whose IN stays empty skips the transfer
    // below, so its OUT must already hold its own GEN.
    for (block = g_f_chain; block != 0; block = block->f_next) {
        for (word = 0; word < REACH_DEF_WORDS; word++) {
            block->sets->reach_out->words[word] = block->sets->gen->words[word];
            block->reach_in->words[word] = 0;
        }
    }

    // g_f_chain is in reverse postorder, so a block's predecessors along
    // forward edges come before it in each pass. A change carried by a back
    // edge takes another pass.
    do {
        changed = 0;
        for (block = g_f_chain; block != 0; block = block->f_next) {
            for (word = 0; word < REACH_DEF_WORDS; word++) {
                next_out[word] = 0;
            }
            for (word = 0; word < REACH_DEF_WORDS; word++) {
                next_in[word] = 0;
            }
            for (pred = block->prelst; pred != 0; pred = pred->next) {
                bitset_or(next_in, next_in, pred->block->sets->reach_out->words,
                          REACH_DEF_WORDS);
            }
            if (bitsets_differ(next_in, block->reach_in->words,
                               REACH_DEF_WORDS) != 0) {
                for (word = 0; word < REACH_DEF_WORDS; word++) {
                    block->reach_in->words[word] = next_in[word];
                }
                bitset_and(next_out, block->reach_in->words,
                           block->sets->keep_defs->words, REACH_DEF_WORDS);
                bitset_or(next_out, next_out, block->sets->gen->words,
                          REACH_DEF_WORDS);
                for (word = 0; word < REACH_DEF_WORDS; word++) {
                    block->sets->reach_out->words[word] = next_out[word];
                }
                changed = 1;
            }
        }
    } while (changed != 0);
}

void SHC_CDECL solve_live_variables(void)
{
    unsigned int next_in[LIVE_USE_WORDS];
    unsigned int next_out[LIVE_USE_WORDS];
    unsigned int old_in[LIVE_USE_WORDS];
    const block_list *succ;
    // VC4.1 builds R10's original only with changed declared first. In the
    // other order block and changed swap ESI and EDI.
#if SHC_VC4 && SHC_RELEASE == 5010
    int changed;
    const bblock *block;
#else
    const bblock *block;
    int changed;
#endif
    int word;

    // Clear IN before any predecessor can pick up uses from an earlier
    // graph.
    for (block = g_b_chain; block != 0; block = block->b_next) {
        for (word = 0; word < LIVE_USE_WORDS; word++) {
            block->live_in->words[word] = 0;
        }
    }

    do {
        changed = 0;
        for (block = g_b_chain; block != 0; block = block->b_next) {
            for (word = 0; word < LIVE_USE_WORDS; word++) {
                next_out[word] = 0;
                old_in[word] = block->live_in->words[word];
                next_in[word] = 0;
            }
            for (succ = block->suclst; succ != 0; succ = succ->next) {
                bitset_or(next_out, next_out, succ->block->live_in->words,
                          LIVE_USE_WORDS);
            }
            // A local assignment can hide a change in OUT from IN. The
            // allocator still needs OUT to find the last use.
            for (word = 0; word < LIVE_USE_WORDS; word++) {
                block->live_out->words[word] = next_out[word];
            }
            bitset_and(next_in, block->live_out->words,
                       block->sets->keep_uses->words, LIVE_USE_WORDS);
            bitset_or(next_in, next_in, block->sets->use->words,
                      LIVE_USE_WORDS);
            for (word = 0; word < LIVE_USE_WORDS; word++) {
                block->live_in->words[word] = next_in[word];
            }
            if (bitsets_differ(old_in, block->live_in->words, LIVE_USE_WORDS) !=
                0) {
                changed = 1;
            }
        }
    } while (changed != 0);
}

void SHC_CDECL compute_dominators(void)
{
    int word;
    int bit;
    const block_list *pred;
    bblock *block;
    int changed;
    unsigned int common[DOMINATOR_WORDS];

    for (word = 0; word < DOMINATOR_WORDS; word++) {
        g_f_chain->domlst[word] = 0;
    }
    bit = g_f_chain->number - 1;
    g_f_chain->domlst[bit / SHCMDL_WORD_BITS] = 1U << (bit % SHCMDL_WORD_BITS);

    for (block = g_f_chain->f_next; block != 0; block = block->f_next) {
        for (word = 0; word < DOMINATOR_WORDS; word++) {
            block->domlst[word] = ~0U;
        }
    }

    do {
        changed = 0;
        for (block = g_f_chain->f_next; block != 0; block = block->f_next) {
            // Each block after the entry was reached through a successor
            // edge, so its prelst is not empty.
            for (word = 0; word < DOMINATOR_WORDS; word++) {
                common[word] = block->prelst->block->domlst[word];
            }
            for (pred = block->prelst->next; pred != 0; pred = pred->next) {
                for (word = 0; word < DOMINATOR_WORDS; word++) {
                    common[word] &= pred->block->domlst[word];
                }
            }
            // VC6 builds R04 to R13 only with block->number - 1 written out
            // twice. From bit it loads and decrements the number where the
            // originals compute it with lea.
            common[(block->number - 1) / SHCMDL_WORD_BITS] |=
                1U << ((block->number - 1) % SHCMDL_WORD_BITS);
            for (word = 0; word < DOMINATOR_WORDS; word++) {
                if (common[word] != block->domlst[word]) {
                    changed = 1;
                }
                block->domlst[word] = common[word];
            }
        }
    } while (changed != 0);
}
