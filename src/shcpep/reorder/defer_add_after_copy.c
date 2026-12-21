// The old value lives in the source until the deferred ADD.
#include "shcpep_copy.h"
#include "shcpep_literals.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

#if SHC_VC4 && SHC_RELEASE == 5103
// VC4.1 in R03 keeps the destination mode for MOV.L and the
// source mode for the other widths. Reading both fields at every
// test shortens the scan.
#define MOV_FIXES_R0(p)                                                        \
    (((p)->flg & SHC_SIZE_MASK) == SHC_SIZE_LONG                               \
         ? SHCPEP_MOV_LONG_R0(SHC_EA_MODE((p)->u1.ea1),                        \
                              mode = SHC_EA_MODE((p)->u2.ea2),                 \
                              SHC_EA_MODE((p)->u1.ea1), mode)                  \
         : SHCPEP_MOV_SHORT_R0(p, mode = SHC_EA_MODE((p)->u1.ea1), mode))
#else
#define MOV_FIXES_R0 SHCPEP_MOV_FIXES_R0
#endif

void SHC_CDECL defer_add_after_copy(shcpep_node *node, shcpep_psd *copy,
                                    int index)
{
    // VC4.1 keeps the ADD in ESI in R10 and EDI in R28 and R03.
    // With the common order, R10 takes EDI, R28 ESI and R03 EBP.
#if SHC_VC4 && SHC_RELEASE == 5103
    shcpep_psd *scan;
    shcpep_psd *source_write;
    shcpep_psd *move;
    shcpep_psd *last_read;
    shcpep_psd *source_use;
    shcpep_psd *overwrite;
    shcpep_psd *add;
#elif SHC_VC4 && SHC_RELEASE == 5028
    shcpep_psd *add;
    shcpep_psd *source_use;
    shcpep_psd *source_write;
    shcpep_psd *overwrite;
    shcpep_psd *move;
    shcpep_psd *scan;
    shcpep_psd *last_read;
#else
    shcpep_psd *last_read;
    shcpep_psd *source_use;
    shcpep_psd *source_write;
    shcpep_psd *overwrite;
    shcpep_psd *move;
#if SHC_VC4 && SHC_RELEASE == 5010
    shcpep_psd *add;
    shcpep_psd *scan;
#else
    shcpep_psd *scan;
    shcpep_psd *add;
#endif
#endif
    shcpep_psd *out;
    shcpep_psd saved;
#if SHC_VC4 && SHC_RELEASE == 5103
    unsigned char mode;
#endif
    int slot;
    int stopped;
    int check_write;
    int out_slot;
    signed char dst;
    signed char src;
    char short_scan;

    last_read = 0;
    source_use = 0;
    source_write = 0;
    stopped = 0;
    check_write = 0;
    saved = g_zero_psd;
    dst = copy->u2.ea2->base;
    src = copy->u1.ea1->base;
    add = find_next_psd_record(node, copy);
    copy_psd_record(add, &saved);
    out = add;
    slot = index + 2;
    if ((copy->misc & SHCPEP_REMAP_MARK) && !(add->misc & SHCPEP_REMAP_MARK)) {
        check_write = 1;
    }

    // From R03 a call cannot be last_read. If MOV R1,R5 is
    // followed by JSR @R1, the rewrite can drop the copy to R1
    // but leave the call using R1. From R04 -goptimize stops at
    // the call before any rewrite.
    scan = find_next_psd_record(node, add);
    overwrite =
        find_register_overwrite(node, scan, dst, check_write, &short_scan);
    if (overwrite == 0 && (short_scan || dst > SHC_REG_R3 || check_write)) {
        return;
    }
    while (scan != 0) {
#if SHC_RELEASE >= 5104
        if (SHCPEP_GOPTIMIZE_BARRIER(scan)) {
            return;
        }
#endif
#if SHC_RELEASE == 5010
        if (SHCPEP_R10_BARRIER(scan)) {
            return;
        }
#endif
        if (dst == SHC_REG_R0) {
            if ((scan->op == SHC_OP_CMP_EQ || scan->op == SHC_OP_TST) &&
                SHC_EA_MODE(scan->u1.ea1) == SHC_EA_IMMEDIATE) {
                return;
            }
            if (scan->op == SHC_OP_MOV && MOV_FIXES_R0(scan)) {
                return;
            }
            if ((scan->u1.ea1 != 0 &&
                 SHC_EA_MODE(scan->u1.ea1) == SHC_EA_GBR_INDEXED) ||
                (scan->u2.ea2 != 0 &&
                 SHC_EA_MODE(scan->u2.ea2) == SHC_EA_GBR_INDEXED)) {
                return;
            }
        }
        if (scan->u1.ea1 != 0) {
            if (operand_uses_register(scan, dst, 1)
#if SHC_RELEASE >= 5103
                && !SHCPEP_MOVE_CALL(scan->op)
#endif
            ) {
                last_read = scan;
            }
            // The originals test each operand again before its source
            // query. Without the second tests the function is 12 to 21
            // bytes shorter under VC4.1 and 11 under VC6.
            if (scan->u1.ea1 != 0 && operand_uses_register(scan, src, 1)) {
                source_use = scan;
                break;
            }
        }
        if (scan->u2.ea2 != 0) {
            if (operand_uses_register(scan, dst, 2)
#if SHC_RELEASE >= 5103
                && !SHCPEP_MOVE_CALL(scan->op)
#endif
            ) {
                last_read = scan;
            }
            if (scan->u2.ea2 != 0 && operand_uses_register(scan, src, 2)) {
                source_use = scan;
                break;
            }
        }
        if (record_changes_register(scan, src) ||
            call_register_effect(scan, src, 0)) {
            source_write = scan;
            break;
        }
        if (scan == overwrite) {
            break;
        }
        scan = find_next_psd_record(node, scan);
    }
    if ((source_use != 0 && last_read == 0) ||
        (source_use != 0 && source_use == last_read) ||
#if SHC_RELEASE < 5103
        source_write != 0 ||
#endif
        (overwrite == 0 && dst > SHC_REG_R3) || last_read == 0) {
        return;
    }
    if (source_use != 0 && source_use != overwrite &&
        register_referenced_between(node, source_use, overwrite, dst)) {
        return;
    }
    if (last_read != 0) {
        shcpep_node *current;

        if (overwrite != 0 && last_read == overwrite &&
            overwrite->op != SHC_OP_EXTS && overwrite->op != SHC_OP_EXTU &&
            psd_overwrites_register(overwrite, dst) == 0) {
            return;
        }
#if SHC_VC4
        // Without this second store to out, VC4.1 exchanges ESI and EDI in
        // R10 and R28.
        out = add;
        move = out + 1;
#else
        move = add + 1;
#endif
        current = node;
        while (current != 0) {
            while (move != 0 && slot < SHCPEP_NODE_CAPACITY &&
                   move != source_use && move != source_write) {
                if (rename_register_until_redefined(move, dst, src) ||
                    ((move->op == SHC_OP_EXTS || move->op == SHC_OP_EXTU) &&
                     src == move->u1.ea1->base)) {
                    if ((move->op == SHC_OP_EXTS || move->op == SHC_OP_EXTU) &&
                        src == move->u1.ea1->base) {
                        out_slot = slot - 1;
                        if (out_slot < 0) {
                            out_slot += SHCPEP_NODE_CAPACITY;
                        }
                        // The helper may go past last_read. A follower
                        // that reads dst still names the deleted copy.
                        out = move_extension_and_shift_followers(
                            current, move, out, slot, out_slot);
                        copy_psd_record(&saved, out);
                        delete_psd_record(copy);
                        return;
                    }
                    // A redefinition moves with the reads only if
                    // its first operand now names the source.
                    if (move->u1.ea1 != 0 &&
                        SHC_EA_MODE(move->u1.ea1) != SHC_EA_IMMEDIATE &&
                        src == move->u1.ea1->base) {
                        copy_psd_record(move, out);
                        out = move;
                    }
                    stopped = 1;
                    break;
                }
                if (stopped == 1) {
                    break;
                }
                copy_psd_record(move, out);
                out = move;
                if (last_read == move) {
                    break;
                }
                move++;
                slot++;
            }
            if (slot < SHCPEP_NODE_CAPACITY) {
                break;
            }
            current = current->next;
            if (current != 0) {
                move = current->recs;
                slot = 0;
            }
        }
        // Passing out directly to the final copy adds a jump and
        // a reload under VC4.1, in R10 to R03.
        add = out;
    }
    copy_psd_record(&saved, add);
    delete_psd_record(copy);
}
