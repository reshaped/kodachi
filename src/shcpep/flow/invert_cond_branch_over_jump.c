// A conditional branch over a lone jump can take the jump's target.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_crt.h"
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_state.h"

void SHC_CDECL invert_cond_branch_over_jump(shcpep_psd *label)
{
    // Where labno is declared sets the operand order of one comparison
    // of labels, CMP WORD PTR [ESP+0x10],CX in the originals. The R10
    // recipe, which also builds R28, declares it first. The R32 and
    // R03 recipes declare it between the targets. Where R26 declares
    // it, VC4.1 reverses the operands in the other releases.
#if SHC_VC4 && SHC_RELEASE == 5010
    short labno;
#endif
    shcpep_node *dest;
    shcpep_node *jump_block;
    shcpep_node *branch_block;
    shcpep_psd *jump;
    shcpep_sym_ref_edge *prev;
    shcpep_psd *branch;
    shcpep_symbol *sym;
    shcpep_sym_ref_edge *edge;
#if !SHC_VC4 || (SHC_RELEASE != 5010 && SHC_RELEASE < 5031)
    short labno;
#endif
    short branch_target;
#if SHC_VC4 && SHC_RELEASE >= 5031
    short labno;
#endif
    short jump_target;

    prev = 0;
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_fmt_invbr_start);
    }
    if (label == 0 || label->op != SHC_OP_LABEL) {
        return;
    }
    labno = label->u1.labno;
    dest = (shcpep_node *)((char *)label - SHC_OFFSETOF(shcpep_node, recs));
    // dest can't be null. Without the originals' test the function is six
    // bytes shorter under VC4.1 and seven under VC6.
    if (dest == 0) {
        return;
    }
    jump_block = find_preceding_nonempty_block(dest);
    while (jump_block != 0 && !block_has_code_records(jump_block)) {
        jump_block = find_preceding_nonempty_block(jump_block);
    }
    if (jump_block == 0) {
        return;
    }
    jump_target = jump_block->target_labno;
    if (jump_block->labno != 0 || jump_target == 0) {
        return;
    }
    jump = find_block_final_record(jump_block);
    if (jump == 0 || (jump->op != SHC_OP_JUMP && jump->op != SHC_OP_RETURN)) {
        return;
    }
    if (find_previous_psd_record(jump_block, jump) != 0) {
        return;
    }
    branch_block = find_preceding_nonempty_block(jump_block);
    if (branch_block == 0) {
        return;
    }
    branch = find_block_final_record(branch_block);
    if (branch == 0 ||
        (branch->op != SHC_OP_JUMPT && branch->op != SHC_OP_JUMPF)) {
        return;
    }
    branch_target = branch_block->target_labno;
    if (branch_target == 0 || branch_target != labno) {
        return;
    }
    if (branch->op == SHC_OP_JUMPT) {
        branch->op = SHC_OP_JUMPF;
    } else if (branch->op == SHC_OP_JUMPF) {
        branch->op = SHC_OP_JUMPT;
    }
    // The new branch takes over the jump's reference.
    release_label_refs_of_record(branch, SHCPEP_RELEASE_BRANCHES);
    branch->u1.ea1->labels->lab0 = jump_target;
    // The originals read the jump's target again. With jump_target, VC4.1's
    // function is four bytes shorter. Under VC6, 170 or 171 of its 455 bytes
    // differ.
    branch_block->target_labno = jump_block->target_labno;
    sym = find_label_symbol(jump_target);
    for (edge = sym->ref_edges; edge != 0; edge = edge->next) {
        if (edge->block == jump_block) {
            edge->block = 0;
            if (prev != 0) {
                prev->next = edge->next;
                pool_free(edge, sizeof(*edge));
                break;
            }
        }
        prev = edge;
    }
    delete_psd_record(jump);
    jump_block->target_labno = 0;
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        // The original trace path repeats this store.
        jump_block->target_labno = 0;
        stock_printf(g_fmt_delbr_del, jump, 0);
    }
}
