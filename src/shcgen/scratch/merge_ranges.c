#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_reg_file.h"

// Whether any serial lies between a range ending at end and one starting
// at start. Only such a gap keeps two ranges apart.
#define HAS_GAP(end, start) ((end) < (start) && (end) + 1 != (start))

shcgen_reg_range *SHC_CDECL merge_live_range_lists(shcgen_reg_range *left,
                                                   shcgen_reg_range *right)
{
    shcgen_reg_range *merged_head;
    shcgen_reg_range *cur;
    shcgen_reg_range *next_node;
    shcgen_reg_range *tail;

    if (left != 0 && right != 0) {
        if (left->start < right->start) {
            merged_head = left;
            left = left->next;
        } else {
            merged_head = right;
            right = right->next;
        }
        tail = merged_head;
        tail->next = 0;
        while (left != 0 || right != 0) {
            // VC4.1 and VC4.2 build the originals before R04 only with left
            // tested in both arms. With left tested once, the function has
            // 269 bytes, not 277. VC6 builds the later ones from either.
            if ((left != 0 && right == 0) ||
                (left != 0 && right != 0 && left->start < right->start)) {
                cur = left;
                if (HAS_GAP(tail->end, left->start)) {
                    tail->next = cur;
                    left = left->next;
                    tail = tail->next;
                    tail->next = 0;
                } else {
                    if (tail->end < left->end) {
                        tail->end = left->end;
                    }
                    next_node = left->next;
                    pool_free(left, (int)sizeof *left);
                    left = next_node;
                }
            } else {
                cur = right;
                if (HAS_GAP(tail->end, right->start)) {
                    tail->next = cur;
                    right = right->next;
                    tail = tail->next;
                    tail->next = 0;
                } else {
                    if (tail->end < right->end) {
                        tail->end = right->end;
                    }
                    next_node = right->next;
                    pool_free(right, (int)sizeof *right);
                    right = next_node;
                }
            }
            // Never so: every step of the merge leaves tail->next 0.
            if (tail == tail->next) {
                report_stage_message(SHCGEN_MSG_RANGE_CYCLE, 1, 0, 0, 0);
            }
        }
    } else {
        // VC6 builds R04 and later only from the conditional, and VC4 the
        // earlier releases only with left taking right first.
#if SHC_VC4
        if (right != 0) {
            left = right;
        }
        merged_head = left;
#else
        merged_head = right != 0 ? right : left;
#endif
    }
    return merged_head;
}
