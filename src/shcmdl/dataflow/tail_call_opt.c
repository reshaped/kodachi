// The tail call pass: marking the calls that end the function, and turning a
// call of the function itself into a jump to its entry.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_dataflow.h"
#include "shcmdl_driver.h"
#include "shcmdl_inline.h"

void SHC_CDECL optimize_tail_calls(void)
{
    char no_vol_local;
    char no_setjmp;
    char simple_params;
    char no_agg_local;
    int i;
    short symno;
    func_info *fi;
    char pcnt;
    unsigned char ptype;
    // VC4.1 builds R03's original only with pred_next and arg_rem declared
    // ahead of pred. In the others' order, 10 of its 735 bytes differ. It
    // builds R10's only with arg_rem declared after kind, but not last.
    // Declared ahead of kind, 18 of R10's 738 bytes differ, and declared last,
    // it has 740 bytes for 738.
#if SHC_VC4 && SHC_RELEASE == 5103
    block_list *pred_next;
    char arg_rem;
    block_list *pred;
#else
    block_list *pred;
    block_list *pred_next;
#endif
    bblock *blk;
    node_list **stmt_pp;
    node_list *stmt_cell;
    il_node *arg;
#if SHC_VC4 && SHC_RELEASE == 5010
    unsigned char kind;
#endif
#if !(SHC_VC4 && SHC_RELEASE == 5103)
    char arg_rem;
#endif
    node_list *entry_nl;
    il_node *entry_stmt;

    // A volatile local or a call of setjmp rules out every tail call. A local
    // aggregate rules out marking one, but not turning a self call into a
    // jump.
    no_vol_local = 1;
    no_setjmp = 1;
    for (i = 1; i <= g_leaf_count; i++) {
        if ((g_leaf_table[i].flag & LF_STATIC) == 0 &&
            (g_leaf_table[i].flag & (LF_IMPVOL | LF_EXPVOL)) != 0) {
            no_vol_local = 0;
            break;
        }
        symno = g_leaf_table[i].symno;
        if (symno >= 0 &&
            (g_symtab[symno].type & TY_BASE_MASK) == TY_FUNCTION &&
            strcmp(g_symtab[symno].name, "setjmp") == 0) {
            no_setjmp = 0;
            break;
        }
    }
    no_agg_local = 1;
    for (i = 1; i <= g_leaf_count; i++) {
        if ((g_leaf_table[i].flag & LF_STATIC) == 0) {
            symno = g_leaf_table[i].symno;
            if (symno >= 0) {
                ptype = g_symtab[symno].type;
                if (g_symtab[symno].sclass != SYM_STRING &&
                    (ptype & TY_KIND_MASK) >= TY_STRUCT) {
                    no_agg_local = 0;
                    break;
                }
            }
        }
    }
    // A self call becomes a jump only if every parameter is an integer, a
    // float or a pointer. Otherwise it is marked like any other.
    simple_params = 1;
    fi = &g_symtab[g_func_node->symx].info->function;
    pcnt = fi->nparams;
    while (pcnt-- != 0) {
        int pidx;

        // VC4.1 builds R10's original only with the index copied to pidx.
        // From pcnt, it has 735 bytes, not 738.
        pidx = pcnt;
        ptype = g_symtab[fi->params[pidx]].type;
        if ((ptype & TY_KIND_MASK) != TY_INTEGER &&
            !((ptype & TY_KIND_MASK) == TY_FLOATING &&
              (ptype & TY_SIZE_MASK) == TY_SIZE_FLOAT) &&
            (ptype & TY_BASE_MASK) != TY_POINTER) {
            simple_params = 0;
            break;
        }
    }
    for (pred = g_exit_block->prelst; pred != 0; pred = pred_next) {
        pred_next = pred->next;
        blk = pred->block;
        // The entry block ends g_b_chain, so its b_next is null.
        if (blk->b_next == 0) {
            continue;
        }
        // VC6 builds R04 to R13 only with the list tested before stmt_pp
        // points at it. From the other order, 361 of its 784 bytes differ.
        // VC4.1 builds R03 only from the other order. From VC6's, AL and CL
        // swap in the argument test, 15 of 735 bytes. R10 to R01 build from
        // either.
#if SHC_VC6
        if (blk->ilnode == 0) {
            continue;
        }
        stmt_pp = &blk->ilnode;
#else
        stmt_pp = &blk->ilnode;
        if (*stmt_pp == 0) {
            continue;
        }
#endif
        while ((*stmt_pp)->next != 0) {
            stmt_pp = &(*stmt_pp)->next;
        }
        stmt_cell = *stmt_pp;
        if (stmt_cell->node->op != IL_CALL || no_vol_local == 0 ||
            no_setjmp == 0 || is_not_control_condition(stmt_cell->node) == 0) {
            continue;
        }
        if (simple_params != 0 &&
            stmt_cell->node->child->symx == g_func_node->symx) {
            // The arguments must match the parameters in number, each an
            // integer, floating value or pointer. A self call whose arguments
            // fail is left alone. VC4.1 builds R10's original only with the
            // argument's kind in a local. Without it AL and CL swap.
            arg_rem = g_symtab[g_func_node->symx].info->function.nparams;
            arg = stmt_cell->node->child->next->child;
            while (arg->op != IL_E_ARG) {
#if SHC_VC4 && SHC_RELEASE == 5010
                ptype = arg->type;
                kind = ptype & TY_KIND_MASK;
                if (kind != TY_INTEGER && kind != TY_FLOATING &&
                    (ptype & TY_BASE_MASK) != TY_POINTER) {
#else
                if ((arg->type & TY_KIND_MASK) != TY_INTEGER &&
                    (arg->type & TY_KIND_MASK) != TY_FLOATING &&
                    (arg->type & TY_BASE_MASK) != TY_POINTER) {
#endif
                    arg_rem = -1;
                    break;
                }
                arg = arg->next;
                arg_rem--;
            }
            if (arg_rem != 0) {
                continue;
            }
            // The entry label goes after the entry block's statements,
            // unless one is already there.
            if (g_bn_chain->ilnode != 0) {
                for (entry_nl = g_bn_chain->ilnode; entry_nl->next != 0;
                     entry_nl = entry_nl->next) {
                }
                entry_stmt = entry_nl->node->next;
            } else {
                entry_stmt = g_func_node->child->child;
            }
            if (entry_stmt->op != IL_GLABEL ||
                entry_stmt->symx != CFG_ENTRY_LABEL) {
                insert_entry_label(entry_stmt);
            }
            convert_self_tail_call_to_jump(blk, stmt_cell, stmt_pp);
        } else if (no_agg_local != 0 &&
                   (g_symtab[g_func_node->symx].attr & ATTR_REGSAVE) == 0) {
            stmt_cell->node->call_flags |= IL_CALL_TAIL_CANDIDATE;
        }
    }
    if ((g_debug_flags & SHCMDL_DEBUG_TAIL_CALLS) != 0) {
        dump_tree(g_func_node, 0, TRACE_AFTER_ESP_OPTIMIZE);
        dump_cfg_blocks();
    }
}

void SHC_CDECL redirect_block_to_function_entry(bblock *block)
{
    block_list **pl;
    block_list *cur;
    bblock *blk;

    pl = &g_exit_block->prelst;
    while ((*pl)->block != block) {
        pl = &(*pl)->next;
    }
    cur = *pl;
    *pl = cur->next;
    pool_free(cur, (int)sizeof(block_list));

    pl = &block->suclst;
    while ((*pl)->block != g_exit_block) {
        pl = &(*pl)->next;
    }
    cur = *pl;
    *pl = cur->next;
    pool_free(cur, (int)sizeof(block_list));

    cur = (block_list *)pool_alloc((int)sizeof(block_list));
    if (cur == 0) {
        abort_function_optimization();
    }
    cur->block = g_bn_chain->suclst->block;
    cur->next = block->suclst;
    block->suclst = cur;

    cur = (block_list *)pool_alloc((int)sizeof(block_list));
    if (cur == 0) {
        abort_function_optimization();
    }
    cur->block = block;
    cur->next = g_bn_chain->suclst->block->prelst;
    g_bn_chain->suclst->block->prelst = cur;

    for (blk = g_bn_chain; blk != 0; blk = blk->bn_next) {
        blk->flag &= ~BB_RPO_VISITED;
    }
    g_f_chain = 0;
    link_blocks_reverse_postorder(g_bn_chain);
    compute_dominators();
}

il_node *SHC_CDECL insert_entry_label(il_node *stmt)
{
    il_node *lbl;

    lbl = alloc_node();
    lbl->op = IL_GLABEL;
    lbl->symx = CFG_ENTRY_LABEL;
    insert_before(stmt, lbl);
    return lbl;
}

int SHC_CDECL is_not_control_condition(il_node *node)
{
    int idx;

    idx = operand_index(node);
    // Keep IL_FOR after IL_WHILE and IL_DO: VC6 emits R04 to R13's tests in
    // the order of the cases.
    switch (node->parent->op) {
    case IL_SWITCH:
    case IL_IF:
        return idx != IL_IF_TEST;
    case IL_WHILE:
    case IL_DO:
        return idx != IL_WHILE_TEST;
    case IL_FOR:
        return idx != IL_FOR_TEST;
    default:
        return 1;
    }
}
