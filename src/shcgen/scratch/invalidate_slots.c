#include "shcgen_cache.h"
#include "shcgen_io.h"
#include "shcgen_reg_choice.h"

void SHC_CDECL invalidate_slot_registers(shcgen_node *node,
                                         unsigned char slot_kind,
                                         unsigned short mask)
{
    unsigned short slot_mask;
    signed char *slots;
    signed char *move_slots;
    int slot_count;
    int move_count;

    SHCGEN_HOST_INIT(slots, 0);
    SHCGEN_HOST_INIT(move_slots, 0);
    SHCGEN_HOST_INIT(slot_count, 0);
    SHCGEN_HOST_INIT(move_count, 0);
    slot_mask = 0;
    switch (slot_kind & SHCGEN_SLOT_GROUP_MASK) {
    case SHCGEN_SLOT_TRANSFER:
        slots = node->desc->transfer_regs;
        slot_count = SHCGEN_TRANSFER_REG_COUNT;
        move_slots = node->desc->transfer_move_regs;
        move_count = SHCGEN_TRANSFER_MOVE_COUNT;
        break;
    case SHCGEN_SLOT_SAVED_MOVE:
        slots = &node->desc->saved_move_reg;
        slot_count = 1;
        move_slots = 0;
        move_count = 0;
        break;
    default:
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_REGISTER_SPEC);
        break;
    }
    while (slot_count-- != 0) {
        if (*slots != -1) {
            slot_mask |= (unsigned short)SHCGEN_REG_BIT(*slots);
        }
        slots++;
    }
    if (move_slots != 0) {
        while (move_count-- != 0) {
            if (*move_slots != -1) {
                slot_mask |= (unsigned short)SHCGEN_REG_BIT(*move_slots);
            }
            move_slots++;
        }
    }
    if ((slot_mask & mask) != 0) {
        invalidate_register_contents(SHCGEN_GPRS_IN_BOTH(slot_mask & mask));
    }
}

// The count_clear_mask_bits that the program links. From R04 on,
// select/choose_move_register.c includes it too, since VC6 needs its body
// above choose_move_entry_register.
#include "count_clear_mask_bits.inc"
