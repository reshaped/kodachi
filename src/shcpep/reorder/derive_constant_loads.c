// A labeled MOVI or a value outside a signed byte takes a literal
// pool load. An ADD to a register holding a nearby value avoids it.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_copy.h"
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_reorder.h"
#include "shcpep_state.h"

// A reused slot retains flags above the width field. The MOV in
// front of it starts with those flags clear.
#define BEGIN_ADD(slot, move, delta)                                           \
    do {                                                                       \
        (slot)->op = SHC_OP_ADD;                                               \
        (slot)->flg &= (unsigned char)~SHC_SIZE_MASK;                          \
        (slot)->flg |= SHC_SIZE_LONG;                                          \
        (slot)->expno = (move)->expno;                                         \
        (slot)->filno = (move)->filno;                                         \
        (slot)->linno = (move)->linno;                                         \
        (slot)->u1.ea1 = alloc_zeroed_flushing_blocks(sizeof(shcpep_ea));      \
        (slot)->u1.ea1->mode = SHC_EA_IMMEDIATE;                               \
        (slot)->u1.ea1->disp = (delta);                                        \
    } while (0)

void SHC_CDECL derive_constant_loads_from_previous(shcpep_node *node)
{
    shcpep_symbol *callee;
    int delta;
    shcpep_node *insert;
    int label;
    signed char reg;
    int i;
#if SHC_VC4 && SHC_RELEASE == 5026
    // In R26 VC4.1 compares ECX with EAX in the shift loop. The
    // order below puts prev first and dst last among the records.
    // With dst next to first the comparison reverses.
    shcpep_psd *prev;
    shcpep_label_ref *labels;
    shcpep_psd *scan;
    shcpep_psd *slot;
    shcpep_ea *dest;
    shcpep_psd *cur;
    shcpep_psd *first;
    shcpep_node *part;
    shcpep_psd *dst;
#else
    shcpep_psd *first;
    shcpep_psd *dst;
    shcpep_label_ref *labels;
    shcpep_psd *scan;
    shcpep_psd *slot;
    shcpep_ea *dest;
    shcpep_psd *cur;
    shcpep_psd *prev;
    shcpep_node *part;
#endif

#if !defined(_MSC_VER)
    // label is read only after a labeled first load sets it. The search for
    // scan's node always sets i. Without these stores GCC warns that both may
    // be read unset. The originals leave them unset.
    label = 0;
    i = 0;
#endif
    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        stock_printf(g_fmt_moviconst_start, (unsigned long)node);
        dump_node_list_debug(node);
    }
    first = node->recs;
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_fmt_moviconst_cp, (unsigned long)first);
    }
    while (first != 0) {
        if (first->op == SHC_OP_MOVI &&
            SHC_EA_MODE(first->u1.ea1) == SHC_EA_IMMEDIATE &&
            ((first->u1.ea1->labels != 0 && first->u1.ea1->labels->lab0 != 0 &&
              first->u1.ea1->labels->lab1 == 0) ||
             first->u1.ea1->labels == 0) &&
            SHC_EA_MODE(first->u2.ea2) == SHC_EA_REG) {
            reg = first->u2.ea2->base;
            if (first->u1.ea1->labels != 0) {
                label = first->u1.ea1->labels->lab0;
            }
            scan = find_next_psd_record(node, first);
            if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                stock_printf(g_fmt_ncp, (unsigned long)scan);
            }
            while (scan != 0) {
#if SHC_RELEASE == 5010
                if (SHCPEP_R10_BARRIER(scan)) {
                    break;
                }
#endif
                if (scan->op == SHC_OP_CASEJMP) {
                    break;
                }
                if (IS_CALL_OP(scan->op)) {
                    if (IS_CALL_TEMP_REG(reg) || IS_CALL_ARG_REG(reg)) {
                        break;
                    }
                    if (IS_CALLEE_SAVED_REG(reg)) {
                        // Label 0 finds no symbol either way. Without the
                        // originals' lab0 != 0 test, VC4.1's function is one to
                        // eight bytes shorter. VC6's is one byte shorter.
                        callee = find_label_symbol(
                            scan->u1.ea1 != 0 && scan->u1.ea1->labels != 0 &&
                                    scan->u1.ea1->labels->lab0 != 0
                                ? scan->u1.ea1->labels->lab0
                                : 0);
                        if (callee != 0 && CALLEE_OMITS_SAVES(callee)) {
                            break;
                        }
                        if (IS_GLOBAL_REG(reg)) {
                            break;
                        }
                    }
                }
                // The originals test for MOVI again after the call.
                // Without the second test, every release loses a CMP and
                // its JNE.
                if (scan->op == SHC_OP_MOVI &&
                    !is_movi_feeding_stack_add(node, scan) &&
                    !(scan->op == SHC_OP_MOVI && scan->u1.ea1->labels == 0 &&
                      find_next_psd_record(node, scan) == 0) &&
                    SHC_EA_MODE(scan->u1.ea1) == SHC_EA_IMMEDIATE &&
                    ((first->u1.ea1->labels != 0 &&
                      (labels = scan->u1.ea1->labels) != 0 &&
                      labels->lab0 == label && labels->lab1 == 0) ||
                     (first->u1.ea1->labels == 0 && scan->u1.ea1->labels == 0 &&
                      !SHCPEP_FITS_SIGNED_BYTE(scan->u1.ea1->disp))) &&
                    SHC_EA_MODE(dest = scan->u2.ea2) == SHC_EA_REG) {
                    delta = SHCPEP_MOVI_DELTA(scan->u1.ea1->disp,
                                              first->u1.ea1->disp);
                    if (!SHCPEP_FITS_SIGNED_BYTE(delta)) {
                        break;
                    }
                    if (reg == dest->base) {
                        scan->op = SHC_OP_ADD;
                        scan->flg = SHC_SIZE_LONG;
                        scan->u1.ea1->disp = delta;
                        release_label_refs_of_record(scan, SHCPEP_RELEASE_ANY);
                        if (scan->u1.ea1->labels != 0) {
                            pool_free(scan->u1.ea1->labels,
                                      sizeof(shcpep_label_ref));
                        }
                        scan->u1.ea1->labels = 0;
                    } else {
                        slot = 0;
                        scan->op = SHC_OP_MOV;
                        scan->flg = SHC_SIZE_LONG;
                        release_label_refs_of_record(scan, SHCPEP_RELEASE_ANY);
                        // The old immediate loses its references but
                        // the original leaves the operand allocated.
                        scan->u1.ea1 = copy_ea(first->u2.ea2);
                        part = find_node_containing_record(node, scan);
                        // part is never null, but the originals test it.
                        // Without the test the function is 10 to 15 bytes
                        // shorter under VC4.1 and 17 under VC6.
                        if (part != 0) {
                            cur = part->recs;
                            for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, cur++) {
                                if (cur == 0 || cur == scan) {
                                    break;
                                }
                            }
                        }
                        if (i < SHCPEP_LAST_SLOT) {
                            slot = scan + 1;
                        }
                        if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                            stock_printf(g_fmt_moviconst_ncp,
                                         (unsigned long)slot);
                        }
                        if (slot != 0 && slot->op == SHC_OP_DUMMY) {
                            BEGIN_ADD(slot, scan, delta);
                            // copy_ea overwrites this pointer without
                            // freeing the operand. The allocation can
                            // flush a block to output.
                            slot->u2.ea2 =
                                alloc_zeroed_flushing_blocks(sizeof(shcpep_ea));
                            slot->u2.ea2 = copy_ea(scan->u2.ea2);
                        } else {
                            insert =
                                alloc_zeroed_flushing_blocks(sizeof(*insert));
                            insert->next = part->next;
                            part->next = insert;
                            if (slot != 0 && slot->op != SHC_OP_DUMMY) {
                                // Spill the last slot into the new node.
                                // Shift the rest backward from that slot
                                // until the ADD fits after the MOV.
                                cur = part->recs;
                                for (i = 0; i < SHCPEP_NODE_CAPACITY;
                                     cur++, i++) {
                                    if (cur == 0) {
                                        break;
                                    }
                                    prev = cur;
                                }
                                copy_psd_record(prev, insert->recs);
                                dst = prev;
                                while (slot != dst) {
                                    cur = scan;
                                    for (i = 0; i < SHCPEP_NODE_CAPACITY;
                                         i++, cur++) {
                                        if (dst == cur) {
                                            break;
                                        }
                                        prev = cur;
                                    }
                                    copy_psd_record(prev, dst);
                                    dst = prev;
                                }
                                clear_psd_record(slot);
                            } else {
                                // A MOV in the last slot leaves the ADD
                                // first in the new node.
                                slot = insert->recs;
                            }
                            if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                                stock_printf(g_fmt_moviconst_ncp,
                                             (unsigned long)slot);
                            }
                            BEGIN_ADD(slot, scan, delta);
                            slot->u2.ea2 = copy_ea(scan->u2.ea2);
                        }
                    }
                }
                // Either replacement now names the original register.
                if (operand_uses_register(scan, reg, 1) ||
                    operand_uses_register(scan, reg, 2) ||
                    record_changes_register(scan, reg)) {
                    break;
                }
                scan = find_next_psd_record(node, scan);
                if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                    stock_printf(g_fmt_ncp, (unsigned long)scan);
                }
            }
        }
        first = find_next_psd_record(node, first);
        if (g_stage_flags & SHCPEP_TRACE_SCAN) {
            stock_printf(g_fmt_cp, (unsigned long)first);
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        dump_node_list_debug(node);
        stock_printf(g_fmt_moviconst_end);
    }
}
