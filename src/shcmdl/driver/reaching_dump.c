// Print the gen, kill, in and out sets of each block on g_f_chain to stdout,
// each with its address. The set labeled Kill is keep_defs, KILL's
// complement. compute_dataflow calls this before it clears gen, keep_defs and
// reach_out.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"

// Write c to f as the Microsoft runtime's putc macro does. Native builds keep
// cnt at zero, so every character goes through stock_flsbuf.
#define REACHING_PUTC(c, f)                                                    \
    (--(f)->cnt >= 0 ? (int)(*(f)->ptr++ = (char)(c)) : stock_flsbuf((c), (f)))

void SHC_CDECL dump_reaching_sets(void)
{
    bblock *blk;
    definition_bits *in_set;
    definition_bits *keep_set;
    definition_bits *gen_set;
    definition_bits *out_set;

    for (blk = g_f_chain; blk != 0; blk = blk->f_next) {
        gen_set = blk->sets->gen;
        keep_set = blk->sets->keep_defs;
        out_set = blk->sets->reach_out;
        in_set = blk->reach_in;
        stock_fprintf(&g_stdout_file, TRACE_REACHING_BLOCK, (long)blk->number);
        stock_fprintf(&g_stdout_file, TRACE_G_ARRAY, (unsigned long)gen_set);
        dump_bitset(gen_set->words, REACH_DEF_WORDS,
                    TRACE_CURRENT_BASIC_BLOCK_GEN);
        REACHING_PUTC('\n', &g_stdout_file);
        stock_fflush(&g_stdout_file);
        stock_fprintf(&g_stdout_file, TRACE_K_ARRAY, (unsigned long)keep_set);
        dump_bitset(keep_set->words, REACH_DEF_WORDS,
                    TRACE_CURRENT_BASIC_BLOCK_KILL);
        REACHING_PUTC('\n', &g_stdout_file);
        stock_fflush(&g_stdout_file);
        stock_fprintf(&g_stdout_file, TRACE_I_ARRAY, (unsigned long)in_set);
        dump_bitset(in_set->words, REACH_DEF_WORDS,
                    TRACE_CURRENT_BASIC_BLOCK_IN);
        REACHING_PUTC('\n', &g_stdout_file);
        stock_fflush(&g_stdout_file);
        stock_fprintf(&g_stdout_file, TRACE_O_ARRAY, (unsigned long)out_set);
        dump_bitset(out_set->words, REACH_DEF_WORDS,
                    TRACE_CURRENT_BASIC_BLOCK_OUT);
        REACHING_PUTC('\n', &g_stdout_file);
        stock_fflush(&g_stdout_file);
    }
}
