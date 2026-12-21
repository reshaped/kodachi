// The stage's start and end, leaf numbering, and a few helpers the passes
// share: type_arith_class, new_leaf, source_file_name and the power-of-two
// tests.
#include "shcmdl_driver.h"

void SHC_CDECL optimizer_main(int argc, char **argv)
{
    (void)argc;
#if SHC_RELEASE < 5101
    print_banner(SHC_CMN_MDL);
#endif
    initialize_optimizer(argv);
    process_input_functions();
    terminate_optimizer(argv);
}

void SHC_CDECL initialize_optimizer(char **argv)
{
    il_node *header;

    install_signal_handlers(0);
    g_cmn_info = read_cmn_file(SHC_CMN_MDL, argv[1]);
    g_debug_flags = (unsigned int)g_cmn_info->extra_mdl;
    g_inline_flags.mask = 0;
    if (g_cmn_info->inline_list != 0) {
        g_inline_flags.mask = INLINE_RECORDS;
    }
    open_work_files();
    read_symbol_table();
    g_max_error_level = 0;
    init_il_node_pool(SHCMDL_INITIAL_NODES);
    if (g_inline_flags.bits.records != 0) {
        g_inline_flags.bits.enabled = 1;
        g_float_arg_regs = (signed char)g_cmn_info->extra_reg;
        load_inline_bodies();
    }
    g_alloc_node_fn = alloc_node_or_null;
    // Both IL files start with this IL_FILE node, ahead of the functions.
    header = read_il_node();
    write_il_node(header);
    free_node(header);
}

void SHC_CDECL assign_leaf_numbers(il_node *node)
{
    il_node *child;
    int symx;
    int leaf;
    symbol_rec *sym;
    int i;
    int sclass;

    for (child = node->child; child != 0; child = child->next) {
        if ((node->op == IL_COND || node->op == IL_AND || node->op == IL_OR) &&
            operand_index(child) == 2) {
            g_leaf_cond_depth++;
        }
        assign_leaf_numbers(child);
    }
    switch (node->op) {
    case IL_ID:
        symx = node->symx;
        if (symx > 0) {
            if (g_symtab[symx].ms_leaf == 0) {
                leaf = new_leaf(symx);
                remember_leafed_symbol(symx);
                g_symtab[symx].ms_leaf = (short)leaf;
                sym = &g_symtab[symx];
                sclass = sym->sclass;
                if (sclass == SYM_GLOBAL || sclass == SYM_EXTERN ||
                    sclass == SYM_FILE_STATIC || sclass == SYM_BLOCK_STATIC) {
                    g_leaf_table[leaf].flag |= LF_STATIC;
                }
                if ((sym->type & TY_VOLATILE) != 0) {
                    g_leaf_table[leaf].flag |= LF_EXPVOL;
                }
                if (sym->address_taken != 0) {
                    g_leaf_table[leaf].flag |= LF_IMPVOL;
                }
            }
            node->nleaf = g_symtab[symx].ms_leaf;
        } else {
            for (i = 1; i <= g_leaf_count; i++) {
                if (g_leaf_table[i].symno == symx) {
                    break;
                }
            }
            if (i > g_leaf_count) {
                node->nleaf = new_leaf(symx);
            } else {
                node->nleaf = (short)i;
            }
        }
        break;
    case IL_AND:
    case IL_OR:
    case IL_COND:
        g_leaf_cond_depth--;
        break;
    case IL_PRI:
    case IL_PRD:
    case IL_POI:
    case IL_POD:
    case IL_A_ADD:
    case IL_A_SUB:
    case IL_A_MUL:
    case IL_A_DIV:
    case IL_A_MOD:
    case IL_A_SL:
    case IL_A_SR:
    case IL_A_AND:
    case IL_A_XOR:
    case IL_A_OR:
    case IL_ASSIGN:
        if (g_leaf_cond_depth != 0 && node->child->op == IL_ID) {
            g_leaf_table[node->child->nleaf].flag |= LF_CNDASS;
        }
        break;
    }
}

void SHC_CDECL write_function_and_free(il_node *func)
{
    write_il_tree(func);
    free_tree(func);
    reset_symbol_leaf_numbers();
    free_all_bblocks();
    free_loop_tree(g_loop_tree);
    g_loop_tree = 0;
    if ((g_inline_flags.mask & INLINE_READY) == INLINE_READY &&
        g_inline_scopes_changed == 1) {
        commit_updated_symbol_info();
        g_inline_scopes_changed = 0;
    }
    write_switch_tables();
    free_switch_tables();
}

void SHC_CDECL remember_leafed_symbol(int symx)
{
    shcmdl_leafed_symbol *entry;

    entry = (shcmdl_leafed_symbol *)pool_alloc(sizeof(*entry));
    if (entry == 0) {
        abort_function_optimization();
    }
    entry->sym_index = (short)symx;
    entry->next = g_leafed_symbols;
    g_leafed_symbols = entry;
}

void SHC_CDECL reset_symbol_leaf_numbers(void)
{
    shcmdl_leafed_symbol *entry;
    shcmdl_leafed_symbol *next;

    entry = g_leafed_symbols;
    while (entry != 0) {
        g_symtab[entry->sym_index].ms_leaf = 0;
        next = entry->next;
        pool_free(entry, sizeof(*entry));
        entry = next;
    }
}

void SHC_CDECL terminate_optimizer(char **argv)
{
    write_cmn_file(SHC_CMN_MDL, argv[1]);
    close_work_files();
    free_pool_nodes();
    if (g_inline_flags.bits.records != 0 || g_cmn_info->size_flag != 0 ||
#if SHC_RELEASE >= 5103
        g_symbol_flags_modified != 0 ||
#endif
        g_unroll_label_added != 0 || g_symbol_table_modified != 0) {
        write_symbol_file();
    }
    stock_exit(SHC_STAGE_EXIT_CODE(g_max_error_level));
}

void SHC_CDECL free_pool_nodes(void)
{
    // VC4.1 builds R32's original, which R28 takes, only with this cursor.
    // With the indexed loop the count is in ESI, not EDI, and 7 of 43 bytes
    // differ.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    int i;
    void **pool;

    i = 0;
    if (g_node_pool_count > i) {
        pool = g_node_pool_ptrs;
        do {
            stock_free(*pool);
            pool++;
            i++;
        } while (i < g_node_pool_count);
    }
#else
    int i;

    for (i = 0; i < g_node_pool_count; i++) {
        stock_free(g_node_pool_ptrs[i]);
    }
#endif
}

void SHC_CDECL rebuild_cfg_and_leaves(void)
{
    // The parameters' copies belong to both the function body and the old
    // entry block. Remove the unused ones while both lists still exist.
    remove_unused_parameter_assignments();
    reset_symbol_leaf_numbers();
    free_all_bblocks();
    free_loop_tree(g_loop_tree);
    // VC6 stores in this order in R04 to R13, and 13 of the function's 84
    // bytes differ with g_leaf_count first. VC4.1 builds R10 to R03 either
    // way.
    g_loop_tree = 0;
    g_leafed_symbols = 0;
    g_leaf_count = 0;
    g_leaf_cond_depth = 0;
    build_control_flow_graph(g_func_node->child);
    insert_parameter_self_assignments();
    assign_leaf_numbers(g_func_node);
}

int SHC_CDECL type_arith_class(unsigned char type)
{
    int cls;

    if (((type & TY_KIND_MASK) == TY_INTEGER && (type & TY_UNSIGNED) != 0) ||
        (type & (TY_KIND_MASK | TY_SIZE_MASK)) == TY_POINTER) {
        cls = ARITH_UINT;
    } else if ((type & TY_KIND_MASK) == TY_INTEGER) {
        cls = ARITH_INT;
    } else if ((type & TY_KIND_MASK) == TY_FLOATING &&
               (type & TY_SIZE_MASK) == TY_SIZE_FLOAT) {
        cls = ARITH_FLOAT;
    } else if ((type & TY_KIND_MASK) == TY_FLOATING &&
               (type & TY_SIZE_MASK) == TY_SIZE_DOUBLE) {
        cls = ARITH_DOUBLE;
    } else if ((type & TY_KIND_MASK) == TY_FLOATING &&
               (type & TY_SIZE_MASK) == TY_SIZE_LDOUBLE) {
        cls = ARITH_LDOUBLE;
    }
    // The original has no arm for another type and returns cls unset. The
    // native build returns ARITH_INT.
#if !defined(_MSC_VER)
    else {
        cls = ARITH_INT;
    }
#endif
    return cls;
}

short SHC_CDECL new_leaf(short symno)
{
    if (++g_leaf_count > SHCMDL_LEAF_LIMIT) {
        abort_function_optimization();
    }
    g_leaf_table[g_leaf_count].lastnd = 0;
    g_leaf_table[g_leaf_count].symno = symno;
    g_leaf_table[g_leaf_count].flag = 0;
    g_leaf_table[g_leaf_count].definitions = 0;
    g_leaf_table[g_leaf_count].uses = 0;
    return g_leaf_count;
}

char *SHC_CDECL source_file_name(int filn)
{
    shc_cmn_file_tag *fe;

    fe = g_cmn_info->file_tags;
    while (fe != 0 && fe->tag != filn) {
        fe = fe->next;
    }
    if (fe != 0) {
        copy_file_basename(g_file_name_buf, fe->name);
    }
    return g_file_name_buf;
}

int SHC_CDECL shift_to_power_of_two(int shift)
{
    if (shift >= 0 && shift <= 31) {
        return (int)(1U << shift);
    }
    return 0;
}

int SHC_CDECL power_of_two_index(int val, int reject_sign_bit)
{
    int found;
    int bit;

    found = 0;
    for (bit = 1; bit <= 32; bit++) {
        if ((val & 1) != 0) {
            if (found != 0) {
                found = 0;
                break;
            }
            found = bit;
        }
        val >>= 1;
    }
    if (reject_sign_bit != 0 && found == 32) {
        found = 0;
    }
    return found;
}
