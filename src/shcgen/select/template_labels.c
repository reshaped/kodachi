// The label numbers of a template's LABEL entries.
#include "shcgen_addr.h"
#include "shcgen_memory.h"
#include "shcgen_template_plan.h"

void SHC_CDECL make_template_labels(shcgen_node *node, shcgen_tmpl_header *tmpl)
{
    shcgen_label_ref *tail;
    const shcgen_tmpl_entry *entry;
    short label;

    tail = 0;
    for (entry = tmpl->entries; entry != 0 && entry->op != SHCGEN_TEMPLATE_END;
         entry++) {
        if (entry->op == SHC_OP_LABEL) {
            label = make_new_label_number();
            if (tail != 0) {
                if (tail->lab1 == 0) {
                    tail->lab1 = label;
                } else {
                    tail->next = alloc_zeroed(sizeof *tail);
                    tail = tail->next;
                    tail->lab0 = label;
                }
            } else {
                tail = alloc_zeroed(sizeof *tail);
                node->desc->template_labels = tail;
                tail->lab0 = label;
            }
        }
    }
}

short SHC_CDECL find_template_label(shcgen_node *node, short number)
{
    short found;
    short position;
    short is_odd;
    const shcgen_label_ref *ref;

    found = 0;
    is_odd = (short)(number % 2);
    position = 1;
    ref = node->desc->template_labels;
    while (ref != 0 && found == 0) {
        if (is_odd != 0) {
            if (ref->lab0 != 0 && position == number) {
                found = ref->lab0;
            }
        } else {
            // This step is never undone, so an even number is compared with
            // positions 2, 5, 8 and so on. SHCGEN's templates number their
            // labels 1 and 2 only.
            position++;
            if (ref->lab1 != 0 && position == number) {
                found = ref->lab1;
            }
        }
        position = (short)(position + 2);
        ref = ref->next;
    }
    return found;
}
