// The merge of two logical registers' R0 uses, for registers that share a
// physical register.
#include "shcgen_memory.h"
#include "shcgen_r0.h"

shcgen_serial_block *SHC_CDECL merge_r0_use_lists(shcgen_serial_block *left,
                                                  shcgen_serial_block *right)
{
    shcgen_serial_block *out_head;
    shcgen_serial_block *out_block;
    shcgen_serial_block *consumed;
    int out_slot;
    int left_slot;
    int right_slot;

    out_head = 0;
    SHCGEN_HOST_INIT(out_block, 0);
    if (left != 0 || right != 0) {
        out_block = alloc_zeroed(sizeof *out_block);
        out_head = out_block;
        out_block->next = 0;
    }
    out_slot = 0;
    right_slot = 0;
    left_slot = 0;
    while (left != 0 && left->serial[left_slot] != 0 && right != 0 &&
           right->serial[right_slot] != 0) {
        if (left->serial[left_slot] < right->serial[right_slot]) {
            out_block->serial[out_slot++] = left->serial[left_slot++];
        } else {
            out_block->serial[out_slot++] = right->serial[right_slot++];
        }
        if (out_slot >= SHCGEN_SERIALS_PER_BLOCK) {
            out_block->next = alloc_zeroed(sizeof *out_block);
            out_block = out_block->next;
            out_block->next = 0;
            out_slot = 0;
        }
        if (left_slot >= SHCGEN_SERIALS_PER_BLOCK) {
            consumed = left;
            left = left->next;
            left_slot = 0;
            pool_free(consumed, sizeof *consumed);
        }
        if (right_slot >= SHCGEN_SERIALS_PER_BLOCK) {
            consumed = right;
            right = right->next;
            right_slot = 0;
            pool_free(consumed, sizeof *consumed);
        }
    }
    while (left != 0 && left->serial[left_slot] != 0) {
        out_block->serial[out_slot++] = left->serial[left_slot++];
        if (out_slot >= SHCGEN_SERIALS_PER_BLOCK) {
            out_block->next = alloc_zeroed(sizeof *out_block);
            out_block = out_block->next;
            out_block->next = 0;
            out_slot = 0;
        }
        if (left_slot >= SHCGEN_SERIALS_PER_BLOCK) {
            consumed = left;
            left = left->next;
            left_slot = 0;
            pool_free(consumed, sizeof *consumed);
        }
    }
    while (right != 0 && right->serial[right_slot] != 0) {
        out_block->serial[out_slot++] = right->serial[right_slot++];
        if (out_slot >= SHCGEN_SERIALS_PER_BLOCK) {
            out_block->next = alloc_zeroed(sizeof *out_block);
            out_block = out_block->next;
            out_block->next = 0;
            out_slot = 0;
        }
        if (right_slot >= SHCGEN_SERIALS_PER_BLOCK) {
            consumed = right;
            right = right->next;
            right_slot = 0;
            pool_free(consumed, sizeof *consumed);
        }
    }
    return out_head;
}
