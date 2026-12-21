#include "shcgen_addr.h"
#include "shcgen_memory.h"

shcgen_label_ref *SHC_CDECL combine_label_ref_lists(shcgen_label_ref *left,
                                                    shcgen_label_ref *right,
                                                    int add)
{
    shcgen_label_ref *merged;
    shcgen_label_ref *candidate;
    shcgen_label_ref *current;
    shcgen_label_ref *previous;
    shcgen_label_ref *pair;
    shcgen_label_ref *next;
    shcgen_label_ref *before_tail;

    if (left != 0 && right != 0) {
        current = copy_label_ref_list(left);
        merged = current;
        while (current->next != 0) {
            current = current->next;
        }
        current->next = copy_label_ref_list(right);
        if (add == SHCGEN_LABEL_SUBTRACT) {
            for (candidate = current->next; candidate != 0;
                 candidate = candidate->next) {
                candidate->lab0 = (short)-candidate->lab0;
                candidate->lab1 = (short)-candidate->lab1;
            }
        }

        // Cancel each pair of opposite terms. SHC_LABEL_GBR_BASE is -32768,
        // which negation as a short leaves as it is. Two of them sum to -65536
        // as ints, not 0. So the markers stay even where a GBR reference is
        // subtracted from an identical one.
        for (pair = merged; pair != 0; pair = pair->next) {
            for (candidate = pair; candidate != 0;
                 candidate = candidate->next) {
                if (candidate == pair) {
                    if (candidate->lab0 + candidate->lab1 == 0) {
                        candidate->lab0 = 0;
                        candidate->lab1 = 0;
                    }
                } else {
                    if (candidate->lab0 + pair->lab0 == 0) {
                        pair->lab0 = 0;
                        candidate->lab0 = 0;
                    } else if (candidate->lab1 + pair->lab0 == 0) {
                        pair->lab0 = 0;
                        candidate->lab1 = 0;
                    }
                    if (candidate->lab0 + pair->lab1 == 0) {
                        pair->lab1 = 0;
                        candidate->lab0 = 0;
                    } else if (candidate->lab1 + pair->lab1 == 0) {
                        pair->lab1 = 0;
                        candidate->lab1 = 0;
                    }
                }
            }
        }

        // Drop the empty nodes, and close up the terms of the rest. merged
        // can't be 0 while current isn't, but the originals test it. Without
        // the test, VC4.1's function has 531 bytes, not 539. VC6's function
        // has 496, not 500.
        previous = 0;
        current = merged;
        while (current != 0 && merged != 0) {
            if (current->lab0 == 0 && current->lab1 == 0) {
                if (previous == 0) {
                    merged = current->next;
                    pool_free(current, sizeof(*current));
                    current = merged;
                } else {
                    previous->next = current->next;
                    pool_free(current, sizeof(*current));
                    current = previous->next;
                }
            } else {
                if (current->lab0 == 0) {
                    current->lab0 = current->lab1;
                    current->lab1 = 0;
                }
                if (current->lab1 == 0 && current->next != 0) {
                    // Fill current->lab1 by moving each later term back one
                    // place, zeros included. Free the last node if that
                    // empties it. A zero moved into a lab1 stays, and
                    // write_sua_label_list stops at the first zero. Yet
                    // count_label_refs counts every node toward
                    // SHCGEN_MAX_FOLDED_LABEL_NODES.
                    pair = current;
                    before_tail = 0;
                    for (next = current->next; next != 0; next = next->next) {
                        pair->lab1 = next->lab0;
                        next->lab0 = next->lab1;
                        next->lab1 = 0;
                        before_tail = pair;
                        pair = next;
                    }
                    if (pair->lab0 == 0 && pair->lab1 == 0) {
                        before_tail->next = 0;
                        pool_free(pair, sizeof(*pair));
                    }
                }
                previous = current;
                current = current->next;
            }
        }
    } else if (left == 0 && right == 0) {
        // The next arm gives 0 as well, since copy_label_ref_list returns 0
        // for an empty list. Without this arm, VC4.1's function has 522 bytes,
        // not 539. VC6's function has 496, not 500.
        merged = 0;
    } else if (left == 0) {
        merged = copy_label_ref_list(right);
        if (add == SHCGEN_LABEL_SUBTRACT) {
            for (pair = merged; pair != 0; pair = pair->next) {
                pair->lab0 = (short)-pair->lab0;
                pair->lab1 = (short)-pair->lab1;
            }
        }
    } else {
        merged = copy_label_ref_list(left);
    }
    return merged;
}
