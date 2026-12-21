#include "shcgen_r0.h"

shcgen_deref_count *SHC_CDECL find_deref_count(short symx, short lreg)
{
    shcgen_deref_count *entry;
    int found;
    short abs_lreg;

    // VC4 builds the originals before R04 only with found tested after the
    // loop. With a return from the loop, the function has 56 bytes, not 70.
    // VC6 builds the later ones from either.
    abs_lreg = (short)SHCGEN_ABS_INDEX((int)lreg);
    found = 0;
    for (entry = g_deref_counts; entry < g_deref_count_cursor; entry++) {
        if (entry->symx == symx && entry->lreg == abs_lreg) {
            found = 1;
            break;
        }
    }
    if (!found) {
        entry = 0;
    }
    return entry;
}

int SHC_CDECL classify_indexed_address_operands(shcgen_node *left,
                                                shcgen_node *right)
{
    int shape;

    if (right->op != SHCGEN_IL_ID) {
        return SHCGEN_INDEX_NONE;
    }
    switch ((signed char)left->op) {
    case SHCGEN_IL_CAST:
    case SHCGEN_IL_ASSIGN:
        shape = SHCGEN_INDEX_WRAPPED;
        if (left->child->op != SHCGEN_IL_ID) {
            return SHCGEN_INDEX_NONE;
        }
        break;
        // VC6 builds R04 and later only with the choice as a value, and VC4.1
        // the earlier releases only with a case of its own.
#if SHC_VC6
    default:
        shape =
            left->op == SHCGEN_IL_ID ? SHCGEN_INDEX_DIRECT : SHCGEN_INDEX_NONE;
        break;
#else
    case SHCGEN_IL_ID:
        shape = SHCGEN_INDEX_DIRECT;
        break;
    default:
        return SHCGEN_INDEX_NONE;
#endif
    }
    return shape;
}
