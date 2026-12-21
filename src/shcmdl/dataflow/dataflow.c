// Solving the dataflow sets and linking each use to the definitions that reach
// it, with their debug dumps. negate_step_operator, a loop helper, lives here
// too.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_dataflow.h"
#include "shcmdl_driver.h"

// putc for an shc_file. A full buffer goes through stock_flsbuf.
#define DATAFLOW_PUTC(c, f)                                                    \
    (--(f)->cnt >= 0 ? (int)(*(f)->ptr++ = (char)(c)) : stock_flsbuf((c), (f)))

#define DEFINITION_AT(word, offset)                                            \
    (g_def_nodes[((word) << SHCMDL_WORD_SHIFT) + (offset)])
#define REPRESENTATIVE_DU(node) ((node)->cmnexp->duptr)

void SHC_CDECL negate_step_operator(il_node *step)
{
    switch (step->op) {
    case IL_PRI:
    case IL_POI:
        // IL_PRD and IL_POD follow IL_PRI and IL_POI.
        step->op++;
        break;
    case IL_A_ADD:
        step->op = IL_A_SUB;
        break;
    case IL_A_SUB:
        step->op = IL_A_ADD;
        break;
    }
}

void SHC_CDECL compute_dataflow(char mode)
{
    bblock *block;
    int word;

    for (block = g_f_chain; block != 0; block = block->f_next) {
        if (mode == DATAFLOW_WITH_LIVENESS) {
            if ((g_debug_flags & SHCMDL_DEBUG_DATAFLOW) != 0) {
                stock_fprintf(&g_stdout_file, TRACE_MAKE_BLOCK_NO_DEF,
                              (long)block->number);
            }
            build_kill_or_def_set((short)block->startpp, (short)block->endpp,
                                  block->sets->keep_uses->words,
                                  LIVE_USE_WORDS);
        }
        if ((g_debug_flags & SHCMDL_DEBUG_DATAFLOW) != 0) {
            stock_fprintf(&g_stdout_file, TRACE_MAKE_BLOCK_NO_KILL,
                          (long)block->number);
        }
        build_kill_or_def_set((short)block->startpp, (short)block->endpp,
                              block->sets->keep_defs->words, REACH_DEF_WORDS);
    }
    if (mode == DATAFLOW_WITH_LIVENESS) {
        solve_live_variables();
    }
    solve_reaching_definitions();
    build_ud_du_chains();
    if ((g_debug_flags & SHCMDL_DEBUG_DATAFLOW) != 0) {
        if (mode == DATAFLOW_WITH_LIVENESS) {
            stock_printf(TRACE_FUNCNAME, g_symtab[g_func_node->symx].name);
            dump_live_sets();
        }
        dump_reaching_sets();
        dump_du_chains();
    }
    // The next DAG build starts numbering at zero and ORs sites into gen and
    // use. The keep masks also accumulate bits before inversion.
    for (block = g_f_chain; block != 0; block = block->f_next) {
        for (word = 0; word < REACH_DEF_WORDS; word++) {
            block->sets->gen->words[word] = 0;
            block->sets->keep_defs->words[word] = 0;
            block->sets->reach_out->words[word] = 0;
        }
        for (word = 0; word < LIVE_USE_WORDS; word++) {
            block->sets->use->words[word] = 0;
            block->sets->keep_uses->words[word] = 0;
        }
    }
}

void SHC_CDECL dump_live_sets(void)
{
    bblock *block;
    use_bits *use_set;
    use_bits *keep_set;
    use_bits *in_set;
    use_bits *out_set;

    for (block = g_f_chain; block != 0; block = block->f_next) {
        use_set = block->sets->use;
        keep_set = block->sets->keep_uses;
        in_set = block->live_in;
        out_set = block->live_out;
        stock_fprintf(&g_stdout_file, TRACE_BASIC_BLOCK_NO,
                      (long)block->number);
        stock_fprintf(&g_stdout_file, TRACE_U_ARRAY, (unsigned long)use_set);
        dump_bitset(use_set->words, LIVE_USE_WORDS,
                    TRACE_CURRENT_BASIC_BLOCK_USE);
        DATAFLOW_PUTC('\n', &g_stdout_file);
        stock_fflush(&g_stdout_file);
        stock_fprintf(&g_stdout_file, TRACE_D_ARRAY, (unsigned long)keep_set);
        dump_bitset(keep_set->words, LIVE_USE_WORDS,
                    TRACE_CURRENT_BASIC_BLOCK_DEF);
        DATAFLOW_PUTC('\n', &g_stdout_file);
        stock_fflush(&g_stdout_file);
        stock_fprintf(&g_stdout_file, TRACE_I_ARRAY, (unsigned long)in_set);
        dump_bitset(in_set->words, LIVE_USE_WORDS,
                    TRACE_CURRENT_BASIC_BLOCK_IN);
        DATAFLOW_PUTC('\n', &g_stdout_file);
        stock_fflush(&g_stdout_file);
        stock_fprintf(&g_stdout_file, TRACE_O_ARRAY, (unsigned long)out_set);
        dump_bitset(out_set->words, LIVE_USE_WORDS,
                    TRACE_CURRENT_BASIC_BLOCK_OUT);
        DATAFLOW_PUTC('\n', &g_stdout_file);
        stock_fflush(&g_stdout_file);
    }
}

void SHC_CDECL build_ud_du_chains(void)
{
    bblock *block;
    node_list *statement;

    for (block = g_f_chain; block != 0; block = block->f_next) {
        for (statement = block->ilnode; statement != 0;
             statement = statement->next) {
            link_ud_du_chains(block, statement->node);
        }
    }
}

void SHC_CDECL dump_du_chains(void)
{
    bblock *block;
    node_list *statement;

    for (block = g_f_chain; block != 0; block = block->f_next) {
        for (statement = block->ilnode; statement != 0;
             statement = statement->next) {
            dump_du_chains_in_tree(statement->node);
        }
    }
}

void SHC_CDECL dump_du_chains_in_tree(il_node *node)
{
    il_node *child;

    for (child = node->child; child != 0; child = child->next) {
        dump_du_chains_in_tree(child);
    }
    if (node->duptr != 0) {
        dump_du_chain(node);
    }
}

void SHC_CDECL link_ud_du_chains(bblock *blk, il_node *node)
{
    il_node *child;
    char type;
    const unsigned int *incoming;
    unsigned int reaching[REACH_DEF_WORDS];
    int word;
    int offset;
#if SHC_VC6
    int shift;
#endif
    int next_count;
    node_list *link;
    il_node *use;
    bblock *block;

    // VC4.1 builds R26's, R01's and R03's originals only with node and blk
    // copied to use and block. Without the copies, each has 443 bytes, not
    // 439. The solver found no match at any name count it tried.
    use = node;
    block = blk;
    for (child = use->child; child != 0; child = child->next) {
        link_ud_du_chains(block, child);
    }

    if (use->op != IL_ID) {
        return;
    }
    type = use->type;
    if (TY_IS_ARRAY(type) || (type & TY_BASE_MASK) == TY_FUNCTION ||
        (type & TY_VOLATILE) != 0 || TY_IS_STRUCT(type)) {
        return;
    }
    // Only the first read of an incoming value represents itself. After a
    // local store, the first read's cmnexp is the store. Register allocation
    // links that pair later, in link_def_use_webs.
    //
    // VC4.1 builds R10's and R01's originals only with cmnexp copied to child
    // first, and R26's, R28's and R32's only without. Each way round it turns
    // one comparison's operands round.
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5101)
    if ((child = use->cmnexp) != use || child->duptr == 0) {
#else
    if (use->cmnexp != use || use->cmnexp->duptr == 0) {
#endif
        return;
    }
    if (g_leaf_table[use->nleaf].definitions == 0) {
        return;
    }

    // Each bit identifies one store. Different stores to the same leaf can
    // reach a join, and a back edge can bring this block's last store to an
    // earlier read in the next iteration.
    //
    // VC6 builds R04 to R13 only from the index, and VC4.1 builds R10 to R03
    // only from the moving pointer. From the other, each makes 4 bytes more.
    incoming = block->reach_in->words;
    for (word = 0; word < REACH_DEF_WORDS; word++) {
#if SHC_VC6
        reaching[word] =
            g_leaf_table[use->nleaf].definitions->words[word] & incoming[word];
#else
        reaching[word] =
            g_leaf_table[use->nleaf].definitions->words[word] & *incoming++;
#endif
    }

    // Site zero is the high bit of the first word. Prepending reverses the
    // scan order, so the use lists the highest site first. Only the use counts
    // links. An empty intersection leaves its fresh record with kind and count
    // both zero. Each compiler needs its loop of dump_loop_table's two.
    next_count = 1;
    for (word = 0; word < REACH_DEF_WORDS; word++) {
#if SHC_VC6
        for (offset = 0, shift = SHCMDL_WORD_BITS - 1; shift > -1;
             offset++, shift--) {
            if ((reaching[word] & (1U << shift)) == 0) {
#else
        for (offset = 0; offset < SHCMDL_WORD_BITS; offset++) {
            if ((reaching[word] & (1U << (SHCMDL_WORD_BITS - 1 - offset))) ==
                0) {
#endif
                continue;
            }
            link = pool_alloc(sizeof(*link));
            if (link == 0) {
                abort_function_optimization();
            }
            link->next = REPRESENTATIVE_DU(use)->links;
            REPRESENTATIVE_DU(use)->links = link;
            REPRESENTATIVE_DU(use)->links->node = DEFINITION_AT(word, offset);
            REPRESENTATIVE_DU(use)->kind = DU_USE;
            REPRESENTATIVE_DU(use)->count = (short)next_count++;

            // The forward link names the actual store in g_def_nodes. The
            // store's representative collects the reverse links.
            link = pool_alloc(sizeof(*link));
            if (link == 0) {
                abort_function_optimization();
            }
            link->next = REPRESENTATIVE_DU(DEFINITION_AT(word, offset))->links;
            REPRESENTATIVE_DU(DEFINITION_AT(word, offset))->links = link;
            REPRESENTATIVE_DU(DEFINITION_AT(word, offset))->links->node = use;
            REPRESENTATIVE_DU(DEFINITION_AT(word, offset))->kind =
                DU_DEFINITION;
        }
    }
}
