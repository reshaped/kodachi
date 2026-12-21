// Deferral of a load, a reversible update and a store to the same address.
#include "shcpep_flow.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

// These records occupy consecutive slots. Even a LINE or an empty slot
// counts, unlike the search for the next instruction in the copy passes.
#define EXPECT_NEXT(node, slot, dest, prev)                                    \
    do {                                                                       \
        if ((slot) >= SHCPEP_NODE_CAPACITY) {                                  \
            (node) = (node)->next;                                             \
            if ((node) == 0 || ((dest) = (node)->recs) == 0) {                 \
                return 0;                                                      \
            }                                                                  \
            (slot) = 0;                                                        \
        } else {                                                               \
            (dest) = (prev) + 1;                                               \
        }                                                                      \
    } while (0)

#define STEP(node, slot, rec, prev)                                            \
    do {                                                                       \
        if ((slot) >= SHCPEP_NODE_CAPACITY) {                                  \
            (node) = (node)->next;                                             \
            if ((node) != 0 && ((rec) = (node)->recs) != 0) {                  \
                (slot) = 0;                                                    \
            }                                                                  \
        } else {                                                               \
            (rec) = (prev) + 1;                                                \
        }                                                                      \
    } while (0)

// A register outside the two mask words has no bit. The Windows
// originals test each mask pointer, even though none can be null.
#define MASK_INCLUDES(m, r)                                                    \
    ((REG_MASK_PTR(m) != 0 && (r) >= 0 && (r) < SHCPEP_HIGH_REG)               \
         ? ((m)[0] & g_reg_mask_table[(r)]) != 0                               \
         : (REG_MASK_PTR(m) != 0 && (r) >= SHCPEP_HIGH_REG &&                  \
                    REG_MASK_IN_TABLE(r)                                       \
                ? ((m)[1] & g_reg_mask_table[(r)]) != 0                        \
                : 0))

char SHC_CDECL defer_memory_post_increment(shcpep_node *node, shcpep_psd *load,
                                           int index)
{
    shcpep_node *current;
    shcpep_node *from;
    shcpep_psd *rec;
    shcpep_psd *update;
    shcpep_psd *store;
    shcpep_psd *undo;
    shcpep_psd *movi;
    shcpep_psd *last_read;
    shcpep_psd *src;
    shcpep_psd saved_movi;
    shcpep_psd saved_update;
    shcpep_psd saved_store;
    shcpep_psd *pending;
    unsigned int address[2];
    int slot;
    int src_slot;
    char blocked;
    unsigned char op;
    signed char value;
    signed char amount;
    char has_movi;

    blocked = 0;
    current = node;
    slot = index + 1;
    EXPECT_NEXT(current, slot, rec, load);
    if (SHC_EA_MODE(rec->u1.ea1) != SHC_EA_IMMEDIATE ||
        rec->u1.ea1->labels != 0) {
        return 0;
    }
    op = rec->op;
    if (op == SHC_OP_ADD) {
        has_movi = 0;
#if !defined(_MSC_VER)
        // Only the MOVI form has an amount register. The original
        // leaves it unset for ADD. The native sentinel is -1.
        amount = -1;
#endif
        update = rec;
    } else if (op == SHC_OP_MOVI) {
        has_movi = 1;
        slot++;
        EXPECT_NEXT(current, slot, update, rec);
        if ((update->misc & SHCPEP_POST_UPDATE) != SHCPEP_POST_UPDATE ||
            ((op = update->op) != SHC_OP_ADD && op != SHC_OP_SUB) ||
            !operands_equal(rec->u2.ea2, update->u1.ea1)) {
            return 0;
        }
        movi = rec;
    } else {
        return 0;
    }
    if (!operands_equal(load->u2.ea2, update->u2.ea2)) {
        return 0;
    }
    slot++;
    EXPECT_NEXT(current, slot, store, update);
    if ((store->misc & SHCPEP_POST_UPDATE) != SHCPEP_POST_UPDATE ||
        store->op != SHC_OP_MOV ||
        ((store->flg ^ load->flg) & SHC_SIZE_MASK) != 0 ||
        !operands_equal(store->u1.ea1, load->u2.ea2) ||
        !operands_equal(store->u2.ea2, load->u1.ea1) ||
        operand_uses_register(store, value = store->u1.ea1->base, 2)) {
        return 0;
    }
    slot++;
    EXPECT_NEXT(current, slot, undo, store);
    if ((undo->misc & SHCPEP_POST_UPDATE) != SHCPEP_POST_UPDATE ||
        is_record_volatile(undo) ||
        !operands_equal(undo->u2.ea2, update->u2.ea2)) {
        return 0;
    }
    if (!has_movi) {
        if (undo->op != SHC_OP_ADD ||
            SHC_EA_MODE(undo->u1.ea1) != SHC_EA_IMMEDIATE ||
            undo->u1.ea1->labels != 0 ||
            update->u1.ea1->disp + undo->u1.ea1->disp != 0) {
            return 0;
        }
    } else {
        if (!((op == SHC_OP_ADD && undo->op == SHC_OP_SUB) ||
              (op == SHC_OP_SUB && undo->op == SHC_OP_ADD)) ||
            SHC_EA_MODE(undo->u1.ea1) != SHC_EA_REG) {
            return 0;
        }
        amount = update->u1.ea1->base;
        if (amount != undo->u1.ea1->base) {
            return 0;
        }
    }

    CLEAR_QUERY_MASK(address);
    CLEAR_REGISTER_MASK(g_common_use_mask);
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    // The second test gives R32 and R01 two immediate stores of
    // zero. With one test VC4.1 clears EAX and stores it twice.
    if (REG_MASK_PTR(g_common_def_mask) != 0) {
        if (REG_MASK_PTR(g_common_def_mask) != 0) {
            g_common_def_mask[0] = 0;
        }
        g_common_def_mask[1] = 0;
    }
#else
    CLEAR_REGISTER_MASK(g_common_def_mask);
#endif
    // The store uses every address register that the load uses.
    accumulate_operand_register_masks(load, 1);
    COPY_REGISTER_MASK(address, g_common_use_mask);

    slot++;
    STEP(current, slot, rec, undo);
    from = current;
    src = rec;
    src_slot = slot;
    last_read = 0;
    while (current != 0) {
        while (rec != 0 && slot < SHCPEP_NODE_CAPACITY) {
#if SHC_RELEASE >= 5104
            if (SHCPEP_GOPTIMIZE_BARRIER(rec)) {
                return 0;
            }
#endif
#if SHC_RELEASE == 5010
            if (SHCPEP_R10_BARRIER(rec)) {
                return 0;
            }
#endif
            if (rec->op == SHC_OP_CALL) {
                return 0;
            }
            if (rec->op == SHC_OP_CASEJMP) {
                if (value == SHC_REG_R0) {
                    return 0;
                }
                break;
            }
            if (compute_record_register_masks(rec)) {
                return 0;
            }
            if (MASK_INCLUDES(g_common_def_mask, value)) {
                if (psd_overwrites_register(rec, value) == 0) {
                    return 0;
                }
                break;
            }
            // A read here or later would move the store past a memory
            // access, a write to an address register or a write to
            // the register loaded by MOVI.
            if (MASK_INCLUDES(g_common_use_mask, SHCPEP_REG_MEMORY)) {
                blocked = 1;
            }
            if (REG_MASK_INTERSECT(g_common_def_mask, address)) {
                blocked = 1;
            }
            if (has_movi == 1 && MASK_INCLUDES(g_common_def_mask, amount)) {
                blocked = 1;
            }
            if (MASK_INCLUDES(g_common_use_mask, value)) {
                if (blocked == 1) {
                    last_read = 0;
                    break;
                }
                last_read = rec;
            }
            rec++;
            slot++;
        }
        if (slot < SHCPEP_NODE_CAPACITY) {
            break;
        }
        current = current->next;
        if (current != 0 && (rec = current->recs) != 0) {
            slot = 0;
        }
    }

    // Returning early here makes VC4.1 put three failure returns
    // before the copy loop in R26. One follows it in the original.
    if (last_read != 0) {
        current = node;
        slot = index + 1;
        STEP(current, slot, rec, load);
        if (has_movi == 1) {
            saved_movi = g_zero_psd;
            pending = &saved_movi;
            move_psd_record(movi, pending);
        }
        saved_update = g_zero_psd;
        move_psd_record(update, &saved_update);
        saved_store = g_zero_psd;
        move_psd_record(store, &saved_store);

        // Source and destination can reach node boundaries on different
        // iterations. Both cursors stop on the last read.
        while (from != 0) {
            while (rec != 0 && src != 0 && slot < SHCPEP_NODE_CAPACITY &&
                   src_slot < SHCPEP_NODE_CAPACITY) {
                move_psd_record(src, rec);
                if (src == last_read) {
                    break;
                }
                rec++;
                src++;
                slot++;
                src_slot++;
            }
            if (slot < SHCPEP_NODE_CAPACITY &&
                src_slot < SHCPEP_NODE_CAPACITY) {
                break;
            }
            if (slot == SHCPEP_NODE_CAPACITY) {
                current = current->next;
                if (current != 0 && (rec = current->recs) != 0) {
                    slot = 0;
                }
            }
            if (src_slot == SHCPEP_NODE_CAPACITY) {
                from = from->next;
                if (from != 0 && (src = from->recs) != 0) {
                    src_slot = 0;
                }
            }
        }
        if (has_movi == 1) {
            slot++;
            STEP(current, slot, rec, rec);
            move_psd_record(pending, rec);
        }
        slot++;
        STEP(current, slot, rec, rec);
        move_psd_record(&saved_update, rec);
        slot++;
        STEP(current, slot, rec, rec);
        move_psd_record(&saved_store, rec);
        delete_psd_record(last_read);
        return 1;
    }
    return 0;
}
