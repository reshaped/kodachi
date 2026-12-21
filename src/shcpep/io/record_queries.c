// Drop a block from the reference edges of the label it branches to.
// Read a record's first label.
#include "shcpep_records.h"
#include "shcpep_state.h"

void SHC_CDECL unlink_block_from_target_label_refs(shcpep_node *blk)
{
    shcpep_symbol *sym;
    shcpep_sym_ref_edge *edge;
    short labno;

    if (blk != 0 && blk->target_labno != 0) {
        labno = blk->target_labno;
        sym = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
        while (sym->labno != labno) {
            sym = sym->hash_next;
        }
        // The symbol walk already assumes a match. VC4 and VC6
        // still test the symbol and each edge's block for null.
        if (sym != 0) {
            for (edge = sym->ref_edges; edge != 0; edge = edge->next) {
                if (edge->block != 0 && edge->block == blk) {
                    edge->block = 0;
                }
            }
        }
    }
}

short SHC_CDECL get_record_source_labno(shcpep_psd *rec)
{
    short labno = 0;
    unsigned char op;

    if (rec != 0) {
        op = rec->op;
        if (op != SHC_OP_DUMMY && op != SHC_OP_CASEJMP && op != SHC_OP_CTBL &&
            op != SHC_OP_CENT && op != SHC_OP_LINE &&
            !(op >= SHC_OP_LABEL && op <= SHC_OP_FLABEL) && op != SHC_OP_ASM &&
            op != SHC_OP_SWBGN && op != SHC_OP_SWEND) {
            if (rec->u1.ea1 != 0 && rec->u1.ea1->labels != 0 &&
                rec->u1.ea1->labels->lab0 != 0) {
                labno = rec->u1.ea1->labels->lab0;
            } else {
                // labno is already 0. Without the originals' second store,
                // 11 of the function's bytes differ under VC4.1 and VC6.
                labno = 0;
            }
        }
    }
    return labno;
}
