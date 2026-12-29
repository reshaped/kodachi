// Count the uses that choose the statement's R0 candidate.
#include "shcgen_r0.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

void SHC_CDECL count_deref_use(shcgen_node *id)
{
    shcgen_deref_count *entry;

    entry = find_deref_count(id->symx, id->lreg);
    if (entry != 0) {
        entry->count++;
    } else {
        entry = g_deref_count_cursor;
        entry->symx = id->symx;
        entry->lreg = (short)SHCGEN_ABS_INDEX((int)id->lreg);
        entry->count = 1;
        g_deref_count_cursor++;
    }
#if defined(SHC_SATURN) || defined(SHC_SF3)
    if (g_r0_candidate == 0 ||
        SHCGEN_R0VAR_REPLACES(g_r0_candidate->count, entry->count)) {
#else
    if (g_r0_candidate == 0 || g_r0_candidate->count < entry->count) {
#endif
        g_r0_candidate = entry;
    }
}

void SHC_CDECL count_indexed_address_operands(shcgen_node *deref)
{
    shcgen_node *sum;
    shcgen_node *left;
    shcgen_node *right;
    int shape;

    sum = deref->child;
    if (sum->op == SHCGEN_IL_ADD) {
        left = sum->child;
        right = SHCGEN_SECOND_CHILD(sum);
        shape = classify_indexed_address_operands(left, right);
        if (shape != SHCGEN_INDEX_NONE) {
            // The originals read sum's children again, though left and right
            // hold them. With left and right, the function has 78 bytes, not
            // 102, in VC4.1's releases. In VC6's, it has 96, not 113.
            g_deref_total++;
            count_deref_use((shape == SHCGEN_INDEX_DIRECT) ? sum->child
                                                           : sum->child->child);
            count_deref_use(SHCGEN_SECOND_CHILD(sum));
        }
    }
}
