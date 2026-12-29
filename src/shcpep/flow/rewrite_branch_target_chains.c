// A label followed immediately by a jump can stand for its target.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_crt.h"
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_state.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

void SHC_CDECL rewrite_branch_target_chains(shcpep_psd *rec)
{
    // The position of prior steers VC4.1's register choices in
    // R10, R28 and R03. R28 also puts alias before sym and R03
    // puts sym after both label numbers.
#if SHC_VC4 && SHC_RELEASE == 5010
    shcpep_sym_ref_edge *prior;
#elif SHC_VC4 && SHC_RELEASE == 5028
    short alias;
#endif
#if !SHC_VC4 || SHC_RELEASE != 5103
    shcpep_symbol *sym;
#endif
    short labno;
#if SHC_VC4 && SHC_RELEASE == 5028
    shcpep_sym_ref_edge *prior;
#else
    short alias;
#endif
#if SHC_VC4 && SHC_RELEASE == 5103
    shcpep_symbol *sym;
#endif
    short old_labno;
    shcpep_node *scan;
    shcpep_node *active;
    shcpep_node *before;
    shcpep_node *prev;
    shcpep_node *saved_active;
    shcpep_node *saved_last;
    shcpep_psd *label;
    shcpep_psd *branch;
#if SHC_VC4 && SHC_RELEASE == 5103
    shcpep_sym_ref_edge *edge;
    shcpep_sym_ref_edge *prior;
#else
#if !SHC_VC4 || (SHC_RELEASE != 5010 && SHC_RELEASE != 5028)
    shcpep_sym_ref_edge *prior;
#endif
    shcpep_sym_ref_edge *edge;
#endif
    shcpep_symbol *old;

    prior = 0;
    prev = 0;
    if (g_stage_flags & SHCPEP_TRACE_LABELS) {
        stock_printf(g_str_br_brchg_start);
    }
    // VC6 in R04 to R13 tests each label, each alias and the old label's edge
    // list in memory before it saves them. Assigning inside the label and alias
    // tests as VC4.1 does, without the casts in SHCPEP_BRANCH_BUCKET, makes the
    // function 53 bytes shorter. Saving the edge list before its test changes
    // 307 bytes.
    if (rec != 0 &&
        (rec->op == SHC_OP_JUMP || rec->op == SHC_OP_RETURN ||
         rec->op == SHC_OP_JUMPT || rec->op == SHC_OP_JUMPF) &&
        rec->u1.ea1 != 0 && rec->u1.ea1->labels != 0 &&
#if SHC_VC6
        rec->u1.ea1->labels->lab0 != 0) {
        labno = rec->u1.ea1->labels->lab0;
#else
        (labno = rec->u1.ea1->labels->lab0) != 0) {
#endif
        g_current_symbol = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
        while (g_current_symbol != 0 && g_current_symbol->labno != labno) {
            g_current_symbol = g_current_symbol->hash_next;
        }
        if (g_current_symbol != 0 &&
#if SHC_VC6
            g_current_symbol->alias_labno != 0) {
            alias = g_current_symbol->alias_labno;
#else
            (alias = g_current_symbol->alias_labno) != 0) {
#endif
            if (g_stage_flags & SHCPEP_TRACE_LABELS) {
                stock_printf(g_str_br_brchg_cp, rec);
                stock_printf(g_str_br_brchg_label_save, labno,
                             g_current_symbol->alias_labno);
            }
            while (alias != 0) {
                labno = alias;
                sym = g_label_hash_table[SHCPEP_BRANCH_BUCKET(alias)];
                while (sym->labno != alias) {
                    sym = sym->hash_next;
                }
                alias = sym->alias_labno;
            }
            release_label_refs_of_record(rec, SHCPEP_RELEASE_BRANCHES);
            g_current_symbol->alias_labno = sym->labno;
            rec->u1.ea1->labels->lab0 = g_current_symbol->alias_labno;
            active = g_active_block;
            active->target_labno = rec->u1.ea1->labels->lab0;
            if (g_stage_flags & SHCPEP_TRACE_LABELS) {
                stock_printf(g_str_br_brchg_end_cp, rec);
                stock_printf(g_str_br_brchg_labelno, labno);
            }
            // In either walk a matching head entry stays in place
            // with its block cleared. Free the first later match.
            edge = g_current_symbol->ref_edges;
            while (edge != 0) {
                if (edge->block == active) {
                    edge->block = 0;
                    if (prior != 0) {
                        prior->next = edge->next;
                        pool_free(edge, sizeof(*edge));
                        break;
                    }
                }
                prior = edge;
                edge = edge->next;
            }
            increment_label_ref_count(active->target_labno);
            labno = active->target_labno;
            g_current_symbol = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
            while (g_current_symbol->labno != labno) {
                g_current_symbol = g_current_symbol->hash_next;
            }
            if (g_current_symbol != 0) {
                merge_common_block_tails(find_block_final_record(active));
            }
        }

        // The merge may have replaced the branch or the active block.
        if (rec->op == SHC_OP_JUMP || rec->op == SHC_OP_RETURN) {
            active = g_active_block;
            label = find_previous_psd_record(active, rec);
            before = find_preceding_nonempty_block(active);
            // The originals test label before the loop and twice in each
            // pass. A while loop makes VC4.1's function 22 bytes shorter, in
            // R10 to R03. VC6 builds either.
            if (label != 0) {
                do {
                    if (label != 0) {
                        if (label->op != SHC_OP_LABEL &&
                            label->op != SHC_OP_CLABEL &&
                            label->op != SHC_OP_DLABEL) {
                            return;
                        }
                    }
                    if (label != 0) {
                        labno = label->u1.labno;
                        g_current_symbol =
                            g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
                        while (g_current_symbol->labno != labno) {
                            g_current_symbol = g_current_symbol->hash_next;
                        }
                        // Keep an existing alias. Without one, a
                        // branch back to this label ends the walk.
                        if (g_current_symbol != 0 &&
                            g_current_symbol->alias_labno == 0 &&
                            g_current_symbol->labno !=
                                rec->u1.ea1->labels->lab0) {
                            g_current_symbol->alias_labno =
                                rec->u1.ea1->labels->lab0;
                        } else if (g_current_symbol != 0 &&
                                   g_current_symbol->alias_labno == 0) {
                            return;
                        }
                        scan = g_current_node_list;
                        while (scan != 0) {
                            branch = find_block_final_record(scan);
                            if (branch != 0 &&
                                (branch->op == SHC_OP_JUMP ||
                                 branch->op == SHC_OP_JUMPT ||
                                 branch->op == SHC_OP_JUMPF) &&
                                branch->u1.ea1 != 0 &&
                                branch->u1.ea1->labels != 0 &&
#if SHC_VC6
                                branch->u1.ea1->labels->lab0 != 0 &&
                                branch->u1.ea1->labels->lab0 ==
                                    label->u1.labno) {
                                labno = branch->u1.ea1->labels->lab0;
#else
                                (labno = branch->u1.ea1->labels->lab0) != 0 &&
                                label->u1.labno == labno) {
#endif
                                old_labno = labno;
                                g_current_symbol =
                                    g_label_hash_table[SHCPEP_BRANCH_BUCKET(
                                        labno)];
                                while (g_current_symbol != 0 &&
                                       g_current_symbol->labno != labno) {
                                    g_current_symbol =
                                        g_current_symbol->hash_next;
                                }
                                if (g_current_symbol != 0 &&
#if SHC_VC6
                                    g_current_symbol->alias_labno != 0) {
                                    alias = g_current_symbol->alias_labno;
#else
                                    (alias = g_current_symbol->alias_labno) !=
                                        0) {
#endif
                                    if (g_stage_flags & SHCPEP_TRACE_LABELS) {
                                        stock_printf(g_str_br_brchg_wcp,
                                                     branch);
                                        stock_printf(
                                            g_str_br_brchg_label_save, labno,
                                            g_current_symbol->alias_labno);
                                    }
                                    // Only the trace uses the last label.
                                    // The operand takes the first alias.
                                    while (alias != 0) {
                                        labno = alias;
                                        sym = g_label_hash_table
                                            [SHCPEP_BRANCH_BUCKET(alias)];
                                        while (sym->labno != alias) {
                                            sym = sym->hash_next;
                                        }
                                        alias = sym->alias_labno;
                                    }
                                    release_label_refs_of_record(
                                        branch, SHCPEP_RELEASE_BRANCHES);
                                    branch->u1.ea1->labels->lab0 =
                                        g_current_symbol->alias_labno;
                                    scan->target_labno = active->target_labno;
                                    if (rec->op == SHC_OP_RETURN &&
                                        branch->op == SHC_OP_JUMP) {
                                        branch->op = SHC_OP_RETURN;
                                        // The .sua reader also gives
                                        // every RETURN R1.
                                        branch->tmp = SHC_REG_R1;
                                    }
                                    increment_label_ref_count(
                                        scan->target_labno);
                                    if (g_stage_flags & SHCPEP_TRACE_LABELS) {
                                        stock_printf(g_str_br_brchg_end);
                                        stock_printf(g_str_br_brchg_wcp_short,
                                                     branch);
                                        stock_printf(g_str_br_brchg_labelno,
                                                     labno);
                                    }
                                    if (scan->next_block != 0 &&
                                        scan->next_block->recs[0].op ==
                                            SHC_OP_LABEL) {
                                        delete_branch_to_next_label(
                                            scan->next_block->recs);
                                    }
                                    old =
                                        g_label_hash_table[SHCPEP_BRANCH_BUCKET(
                                            old_labno)];
                                    while (old != 0 &&
                                           old->labno != old_labno) {
                                        old = old->hash_next;
                                    }
#if SHC_VC6
                                    if (old->ref_edges != 0) {
                                        edge = old->ref_edges;
#else
                                    edge = old->ref_edges;
                                    if (edge != 0) {
#endif
                                        prior = 0;
                                        while (edge != 0) {
                                            if (edge->block == scan) {
                                                edge->block = 0;
                                                if (prior != 0) {
                                                    prior->next = edge->next;
                                                    pool_free(edge,
                                                              sizeof(*edge));
                                                    break;
                                                }
                                            }
                                            prior = edge;
                                            edge = edge->next;
                                        }
                                    }
                                    labno = scan->target_labno;
                                    if (labno != 0) {
                                        g_current_symbol = g_label_hash_table
                                            [SHCPEP_BRANCH_BUCKET(labno)];
                                        while (g_current_symbol->labno !=
                                               labno) {
                                            g_current_symbol =
                                                g_current_symbol->hash_next;
                                        }
                                        if (g_current_symbol != 0) {
                                            branch =
                                                find_block_final_record(scan);
                                            saved_active = g_active_block;
                                            saved_last = g_last_block;
                                            g_active_block = scan;
                                            g_last_block = prev;
                                            g_branch_rewrite_pass = 1;
                                            merge_common_block_tails(branch);
                                            g_active_block = saved_active;
                                            g_last_block = saved_last;
                                            g_branch_rewrite_pass = 0;
                                        }
                                    }
                                }
                            }
                            prev = scan;
                            scan = scan->next_block;
                        }
                    }
                    label = 0;
                    g_current_symbol =
                        find_label_symbol_of_label_only_block(before);
#if defined(SHC_SATURN) || defined(SHC_SF3)
                    if (g_current_symbol != 0 &&
                        SHCPEP_SWEND_KEPT(g_current_symbol->labno)) {
                        break;
                    }
#endif
                    if (g_current_symbol != 0) {
                        g_current_symbol->alias_labno = active->target_labno;
                        label = g_current_symbol->def_record;
                        before = find_preceding_nonempty_block(before);
                    }
                } while (label != 0);
            }
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_LABELS) {
        stock_printf(g_str_br_brchg_end);
    }
}
