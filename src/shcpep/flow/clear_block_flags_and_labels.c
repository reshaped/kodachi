// Reset a block's flags and labels, and delete the final branches to a
// label.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_records.h"

#include "shcpep_state.h"

void SHC_CDECL clear_block_flags_and_labels(shcpep_node *block)
{
    if (block != 0) {
        block->flags = 0;
        block->psd_count = 0;
        block->labno = 0;
        block->target_labno = 0;
    }
}

void SHC_CDECL delete_trailing_branches_to_label(shcpep_node *block,
                                                 shcpep_psd *label)
{
    shcpep_node *walk;
    shcpep_node *previous;
    shcpep_psd *last;
    shcpep_symbol *sym;
    shcpep_sym_ref_edge *head;
    shcpep_sym_ref_edge *edge;
    shcpep_sym_ref_edge *prev;
    int mode;
    short target;

    mode = SHCPEP_RELEASE_BRANCHES;
    prev = 0;
    last = 0;
    while (block != 0) {
        while (block_has_code_records(block) == 0) {
            if (block == g_current_node_list) {
                return;
            }
            // A block on the list other than its head has a predecessor.
            for (walk = g_current_node_list; walk != 0;
                 walk = walk->next_block) {
                if (walk == block) {
                    break;
                }
                previous = walk;
            }
            block = previous;
        }
        // block can't be null here. Without the originals' test, VC4.1's
        // function is eight bytes shorter. Under VC6, 244 or 245 of its 344
        // bytes differ.
        if (block != 0) {
            last = find_block_final_record(block);
        }
        if (last == 0) {
            return;
        }
        if (last->op != SHC_OP_JUMP && last->op != SHC_OP_JUMPT &&
            last->op != SHC_OP_JUMPF && last->op != SHC_OP_RETURN) {
            break;
        }
        if (last->op == SHC_OP_RETURN) {
            mode = SHCPEP_RELEASE_ANY;
        }
        target = last->u1.ea1->labels->lab0;
        if (label->u1.labno != target) {
            break;
        }
        if (last->op == SHC_OP_JUMP) {
            // The originals widen the label to an int for the division
            // and the comparisons. With the short, VC4.1 in R10 to R03 divides
            // in 16 bits, two bytes shorter. VC6 in R04 to R13 changes 160 of
            // the function's 344 bytes.
            int labno;
            labno = target;
            sym = g_label_hash_table[labno % SHCPEP_LABEL_BUCKETS];
            while (sym->labno != labno) {
                sym = sym->hash_next;
            }
            head = sym->ref_edges;
            if (head != 0) {
                if (head->block == block) {
                    head->block = 0;
                }
                edge = head->next;
                while (edge != 0) {
                    // block is never null here. Without the originals'
                    // test the function is six bytes shorter under VC4.1
                    // and eight under VC6.
                    if (edge->block != 0 && edge->block == block) {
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
        }
        release_label_refs_of_record(last, mode);
        delete_psd_record(last);
        block->target_labno = 0;
        last = 0;
        mode = SHCPEP_RELEASE_BRANCHES;
        prev = 0;
    }
}
