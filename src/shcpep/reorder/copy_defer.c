// Defer a two-instruction update and shift uses of an extended copy.
#include "shcpep_copy.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

// The output trails the input by one or two slots. At the end of its
// node, output resumes at the start of the node being read.
#define ADVANCE_OUTPUT(out, index, node)                                       \
    do {                                                                       \
        (index)++;                                                             \
        if ((index) == SHCPEP_NODE_CAPACITY) {                                 \
            (out) = (node)->recs;                                              \
            (index) = 0;                                                       \
        } else {                                                               \
            (out)++;                                                           \
        }                                                                      \
    } while (0)

#if SHC_VC4 && SHC_RELEASE == 5010
// R10 keeps the output in ESI. Updating dst and dst_index as
// arguments instead of locals makes VC4.1 use EDI.
shcpep_psd *SHC_CDECL move_extension_and_shift_followers(shcpep_node *node,
                                                         shcpep_psd *extension,
                                                         shcpep_psd *first,
                                                         int ext_index,
                                                         int first_index)
#else
shcpep_psd *SHC_CDECL move_extension_and_shift_followers(shcpep_node *node,
                                                         shcpep_psd *extension,
                                                         shcpep_psd *dst,
                                                         int ext_index,
                                                         int dst_index)
#endif
{
    shcpep_psd *scan;
#if SHC_VC4 && SHC_RELEASE == 5010
    shcpep_psd *dst = first;
#endif
    shcpep_psd *exclude;
    shcpep_psd *include;
    signed char result;
#if SHC_VC4 && SHC_RELEASE == 5010
    int dst_index = first_index;
#endif
    signed char source;
    char uses_result;
    char uses_source;

    include = 0;
    exclude = 0;
    uses_result = 0;
    uses_source = 0;
    copy_psd_record(extension, dst);
    ADVANCE_OUTPUT(dst, dst_index, node);
    result = extension->u2.ea2->base;
    source = extension->u1.ea1->base;
    scan = find_next_psd_record(node, extension);
    while (scan != 0) {
        if (scan->u1.ea1 != 0) {
            uses_result = operand_uses_register(scan, result, 1);
            uses_source = operand_uses_register(scan, source, 1);
        }
        if (scan->u2.ea2 != 0) {
            uses_result |= operand_uses_register(scan, result, 2);
            uses_source |= operand_uses_register(scan, source, 2);
        }
        if (uses_source) {
            exclude = scan;
            break;
        }
        if (uses_result) {
            include = scan;
            break;
        }
        scan = find_next_psd_record(node, scan);
    }
    if (uses_result) {
        // The search skips LINE and empty slots. The copy must keep
        // every slot between the extension and the stopping record.
        int slot = ext_index + 1;

        extension++;
        while (node != 0) {
            while (extension != 0 && slot < SHCPEP_NODE_CAPACITY &&
                   exclude != extension) {
                copy_psd_record(extension, dst);
                ADVANCE_OUTPUT(dst, dst_index, node);
                if (include == extension) {
                    break;
                }
                extension++;
                slot++;
            }
            if (slot < SHCPEP_NODE_CAPACITY) {
                break;
            }
            node = node->next;
            if (node != 0) {
                extension = node->recs;
                slot = 0;
            }
        }
    }
    return dst;
}

#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
// R32, R01 and R03 load the source mode once in each arm. VC4.1
// does this in R03 without mode. In R32 and R01 removing mode
// moves the first fetch from AL to CL.
#define MOV_FIXES_R0(p)                                                        \
    (((p)->flg & SHC_SIZE_MASK) == SHC_SIZE_LONG                               \
         ? SHCPEP_MOV_LONG_R0(mode = SHC_EA_MODE((p)->u1.ea1),                 \
                              SHC_EA_MODE((p)->u2.ea2), mode,                  \
                              SHC_EA_MODE((p)->u2.ea2))                        \
         : SHCPEP_MOV_SHORT_R0(p, mode = SHC_EA_MODE((p)->u1.ea1), mode))
#else
#define MOV_FIXES_R0 SHCPEP_MOV_FIXES_R0
#endif

#if SHC_VC4 && SHC_RELEASE == 5010
// VC4.1 in R10 loads the opcode once after the barrier and uses
// that byte for both the R0 tests and the call test. Without op
// it compares the barrier opcodes in DL in place of AL.
#define SCAN_OP op
#else
#define SCAN_OP scan->op
#endif

void SHC_CDECL defer_movi_add_after_copy(shcpep_node *node, shcpep_psd *copy,
                                         int index)
{
    // Moving scan up in R10 reverses VC4.1's comparisons of EDI
    // with overwrite and last_read. In R28 moving source_write up
    // reverses the comparison against ESI in the copy loop.
#if SHC_VC4 && SHC_RELEASE == 5010
    shcpep_psd *overwrite;
    shcpep_psd *last_read;
    shcpep_psd *out;
    shcpep_psd *source_write;
    shcpep_psd *update;
    shcpep_psd *source_use;
    shcpep_psd *amount_use;
    shcpep_psd *scan;
#elif SHC_VC4 && SHC_RELEASE == 5028
    shcpep_psd *source_use;
    shcpep_psd *amount_use;
    shcpep_psd *update;
    shcpep_psd *scan;
    shcpep_psd *out;
    shcpep_psd *overwrite;
    shcpep_psd *last_read;
    shcpep_psd *source_write;
#else
    shcpep_psd *update;
    shcpep_psd *scan;
#if !SHC_VC4
    shcpep_psd *movi;
#endif
    shcpep_psd *out;
    shcpep_psd *overwrite;
    shcpep_psd *last_read;
    shcpep_psd *source_use;
    shcpep_psd *amount_use;
    shcpep_psd *source_write;
#endif
    shcpep_node *current;
    shcpep_node *owner;
    shcpep_psd saved_movi;
    shcpep_psd saved_update;
    int stopped;
    int check_write;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    unsigned char mode;
#endif
    int slot;
    int out_slot;
    signed char dst;
    signed char src;
    signed char amount;
    char effect;
#if SHC_VC4 && SHC_RELEASE == 5010
    unsigned char op;
#endif

    source_write = 0;
    last_read = 0;
    amount_use = 0;
    source_use = 0;
    stopped = 0;
    check_write = 0;
    saved_movi = g_zero_psd;
    saved_update = g_zero_psd;
    dst = copy->u2.ea2->base;
    src = copy->u1.ea1->base;
    // VC4.1 in R10 to R03 uses the MOVI pointer as the output cursor. In R04 to
    // R13, sharing it makes VC6 exchange ESI and EDI at the first lookup.
#if SHC_VC4
#define MOVI_RECORD out
#else
#define MOVI_RECORD movi
#endif
    MOVI_RECORD = find_next_psd_record(node, copy);
    update = find_next_psd_record(node, MOVI_RECORD);
    if (update == 0 || (update->op != SHC_OP_ADD && update->op != SHC_OP_SUB) ||
        (update->misc & SHCPEP_POST_UPDATE) != SHCPEP_POST_UPDATE) {
        return;
    }
    amount = update->u1.ea1->base;
    copy_psd_record(MOVI_RECORD, &saved_movi);
#undef MOVI_RECORD
#if !SHC_VC4
    out = movi;
#endif
    copy_psd_record(update, &saved_update);
    // VC4.1 in R10 to R03 forms the output index with LEA EAX,[EBP-2]. VC6 in
    // R04 to R13 adds one to the original index with LEA ECX,[EAX+1] before
    // advancing EAX by three.
#if SHC_VC4
    slot = index + 3;
    out_slot = slot - 2;
#else
    out_slot = index + 1;
    slot = index + 3;
#endif
    if ((copy->misc & SHCPEP_REMAP_MARK) &&
        !(update->misc & SHCPEP_REMAP_MARK)) {
        check_write = 1;
    }
    scan = find_next_psd_record(node, update);
    overwrite = find_register_overwrite(node, scan, dst, check_write, 0);
    if (overwrite == 0) {
        return;
    }
    while (scan != 0) {
#if SHC_RELEASE == 5010
        if (SHCPEP_R10_BARRIER(scan)) {
            return;
        }
#endif
#if SHC_VC4 && SHC_RELEASE == 5010
        op = scan->op;
#endif
        if (dst == SHC_REG_R0) {
            if ((SCAN_OP == SHC_OP_CMP_EQ || SCAN_OP == SHC_OP_TST) &&
                SHC_EA_MODE(scan->u1.ea1) == SHC_EA_IMMEDIATE) {
                return;
            }
            if (SCAN_OP == SHC_OP_MOV && MOV_FIXES_R0(scan)) {
                return;
            }
            if ((scan->u1.ea1 != 0 &&
                 SHC_EA_MODE(scan->u1.ea1) == SHC_EA_GBR_INDEXED) ||
                (scan->u2.ea2 != 0 &&
                 SHC_EA_MODE(scan->u2.ea2) == SHC_EA_GBR_INDEXED)) {
                return;
            }
        }
        if (IS_CALL_OP(SCAN_OP)) {
#if SHC_RELEASE >= 5104
            if (g_driver_info->iop_enabled) {
                return;
            }
#endif
            // For R8 outside the global register mask, the save-bit
            // test in call_register_effect lets this scan cross
            // even a BSR to a noregsave function.
            effect = call_register_effect(scan, amount, check_write);
            if (effect == -1) {
                return;
            }
            // In every release a clobber ends the scan before the
            // call can count as last_read. A JSR through the copy
            // can keep naming it after the MOV is gone.
            if (effect == 1) {
                if (last_read == scan) {
                    return;
                }
                if (scan != overwrite) {
                    if (register_referenced_between(node, scan, overwrite,
                                                    dst)) {
                        return;
                    }
                    overwrite = scan;
                }
                break;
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
            if (operand_uses_register(scan, amount, 1)) {
                amount_use = scan;
                break;
            }
            if (operand_uses_register(scan, src, 1)) {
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
            if (operand_uses_register(scan, amount, 2)) {
                amount_use = scan;
                break;
            }
            if (operand_uses_register(scan, src, 2)) {
                source_use = scan;
                break;
            }
        }
        if (record_changes_register(scan, amount) ||
            call_register_effect(scan, amount, 0)) {
            if (last_read == scan) {
                return;
            }
            if (scan != overwrite) {
                if (register_referenced_between(node, scan, overwrite, dst)) {
                    return;
                }
                overwrite = scan;
            }
            break;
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
    // The final test repeats an earlier one. Without it VC4.1 in
    // R26 changes the stack slots for the saved uses.
    if ((source_use != 0 && last_read == 0) ||
        (source_use != 0 && source_use == last_read) ||
#if SHC_RELEASE < 5103
        source_write != 0 ||
#endif
        (amount_use != 0 && last_read == 0) ||
        (amount_use != 0 && amount_use == last_read) || overwrite == 0 ||
        last_read == 0 || (amount_use != 0 && last_read == 0)) {
        return;
    }
    if (source_use != 0 && source_use != overwrite &&
        register_referenced_between(node, source_use, overwrite, dst)) {
        return;
    }
    if (amount_use != 0 && amount_use != overwrite &&
        register_referenced_between(node, amount_use, overwrite, dst)) {
        return;
    }
    if (last_read != 0) {
        if (overwrite != 0 && last_read == overwrite &&
            overwrite->op != SHC_OP_EXTS && overwrite->op != SHC_OP_EXTU &&
            psd_overwrites_register(overwrite, dst) == 0) {
            return;
        }
        scan = update + 1;
        current = node;
        while (current != 0) {
            while (scan != 0 && slot < SHCPEP_NODE_CAPACITY &&
                   scan != source_use && scan != source_write) {
                if (rename_register_until_redefined(scan, dst, src) ||
                    ((scan->op == SHC_OP_EXTS || scan->op == SHC_OP_EXTU) &&
                     src == scan->u1.ea1->base)) {
                    if ((scan->op == SHC_OP_EXTS || scan->op == SHC_OP_EXTU) &&
                        src == scan->u1.ea1->base) {
                        // The helper can pass both last_read and
                        // amount_use. A follower can still name the
                        // deleted copy or read the amount register
                        // before the MOVI sets it.
                        out = move_extension_and_shift_followers(
                            current, scan, out, slot, out_slot);
                        copy_psd_record(&saved_movi, out);
                        // With no followers moved, out is one slot
                        // behind scan. This walk can pass the end of
                        // the chain. In defer_add_after_copy the
                        // helper would return scan itself.
#if SHC_VC4 && (SHC_RELEASE == 5026 || SHC_RELEASE == 5028)
                        // R26 and R28 compare EBX to ESI. Reversing
                        // the operands reverses both VC4.1 CMPs.
                        while (out != scan) {
#else
                        while (scan != out) {
#endif
                            scan++;
                            slot++;
                            if (slot == SHCPEP_NODE_CAPACITY) {
                                current = current->next;
                                if (current != 0) {
                                    scan = current->recs;
                                    slot = 0;
                                }
                            }
                        }
                        if (slot == SHCPEP_LAST_SLOT) {
                            if (current->next != 0) {
                                out = current->next->recs;
                            }
                        } else {
                            out++;
                        }
                        copy_psd_record(&saved_update, out);
                        delete_psd_record(copy);
                        return;
                    }
                    // A write to the copy moves only if its first
                    // operand now names the source.
                    if (scan->u1.ea1 != 0 &&
                        SHC_EA_MODE(scan->u1.ea1) != SHC_EA_IMMEDIATE &&
                        src == scan->u1.ea1->base) {
                        copy_psd_record(scan, out);
                        out_slot++;
                        if (out_slot < SHCPEP_NODE_CAPACITY) {
                            out++;
                        } else {
                            out_slot = 0;
                            out = current->recs;
                        }
                    }
                    stopped = 1;
                    break;
                }
                if (stopped == 1) {
                    break;
                }
                copy_psd_record(scan, out);
                out_slot++;
                if (out_slot < SHCPEP_NODE_CAPACITY) {
                    out++;
                } else {
                    // R04 to R13 store zero after the LEA here. VC6 follows the
                    // order of these two assignments.
                    out = current->recs;
                    out_slot = 0;
                }
                if (last_read == scan) {
                    break;
                }
                scan++;
                slot++;
            }
            if (slot < SHCPEP_NODE_CAPACITY) {
                break;
            }
            current = current->next;
            if (current != 0) {
                scan = current->recs;
                if (slot > SHCPEP_NODE_CAPACITY) {
                    slot -= SHCPEP_NODE_CAPACITY;
                    scan++;
                } else {
                    slot = 0;
                }
            }
        }
    }
    copy_psd_record(&saved_movi, out);
    out_slot++;
    if (out_slot == SHCPEP_NODE_CAPACITY) {
        owner = find_node_containing_record(node, out);
        if (owner->next != 0) {
            out = owner->next->recs;
        }
    } else {
        out++;
    }
    copy_psd_record(&saved_update, out);
    delete_psd_record(copy);
}
