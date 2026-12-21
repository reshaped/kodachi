// The next label can fall outside the block list already built.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_records.h"
#include "shcpep_reorder.h"
#include "shcpep_state.h"

#if SHC_RELEASE >= 5031

void SHC_CDECL remove_branch_to_following_label(shcpep_psd *lbl_rec)
{
    shcpep_node *cursor;
    // VC4.1 in R32 and R01 compares last with source in ESI,EAX.
    // R03 compares source with last in ECX,EDI. The order of these
    // declarations settles that of the comparison.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    shcpep_node *source;
#endif
    shcpep_node *last;
    shcpep_psd *jump;
    shcpep_symbol *sym;
    shcpep_sym_ref_edge *head;
    shcpep_sym_ref_edge *edge;
#if !SHC_VC4 || (SHC_RELEASE != 5031 && SHC_RELEASE != 5032)
    shcpep_node *source;
#endif
    shcpep_sym_ref_edge *prev;
    short target;

    last = 0;
    jump = 0;
    prev = 0;
    if (lbl_rec->op != SHC_OP_LABEL && lbl_rec->op != SHC_OP_FLABEL) {
        return;
    }

    // Only the address of a possible containing node is compared.
    // The reader can pass its own record, outside any node.
    cursor = (shcpep_node *)((unsigned long)lbl_rec -
                             SHC_OFFSETOF(shcpep_node, recs));
    while (cursor != 0 && !block_has_code_records(last)) {
        last = find_last_block_with_records(cursor);
        cursor = last;
    }
    if (last != 0) {
        jump = find_block_final_record(last);
    }
    if (jump == 0 || jump->op != SHC_OP_JUMP) {
        return;
    }
    target = jump->u1.ea1->labels->lab0;
    if (lbl_rec->u1.labno == target) {
        // The originals widen the label to an int for the division and
        // the comparisons. With the short, VC4.1 in R32 to R03 divides in 16
        // bits, two bytes shorter. Under VC6, in R04 to R13, the function is
        // six bytes shorter.
        int labno = target;
        sym = g_label_hash_table[labno % SHCPEP_LABEL_BUCKETS];
        while (sym->labno != labno) {
            sym = sym->hash_next;
        }
        head = sym->ref_edges;
        if (head != 0) {
            // The head stays in the list even when its block goes.
            if (head->block == last) {
                head->block = 0;
            }
            edge = head->next;
            while (edge != 0) {
                source = edge->block;
                // last is never null here. Without the originals' test the
                // function is six bytes shorter under VC4.1 and VC6.
                if (source != 0 && source == last) {
                    edge->block = 0;
                    if (prev == 0) {
                        prev = head;
                    }
                    prev->next = edge->next;
                    pool_free(edge, sizeof(*edge));
                    break;
                }
                prev = edge;
                edge = edge->next;
            }
        }
        release_label_refs_of_record(jump, SHCPEP_RELEASE_BRANCHES);
        delete_psd_record(jump);
        last->target_labno = 0;
    }
}

shcpep_node *SHC_CDECL find_last_block_with_records(shcpep_node *block)
{
    shcpep_node *scan;
    shcpep_node *last;

    last = 0;
    // With the assignment in the test, as in the originals, VC4.1 reads
    // g_current_node_list once. Reading it again in the for makes the
    // function four bytes longer, in R32 to R03. VC6 builds either.
    if (block != 0 && block != (scan = g_current_node_list)) {
        for (; scan != 0; scan = scan->next_block) {
            if (find_block_final_record(scan) != 0) {
                last = scan;
            }
        }
    }
    return last;
}
#endif
