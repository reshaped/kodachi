#include "shcgen_memory.h"
#include "shcgen_r0.h"

void SHC_CDECL reset_r0_candidate(void)
{
    shcgen_deref_count *p;

    // The zeroing loop never runs. It needs a null cursor, and no entry lies
    // below a null cursor.
    if (g_deref_count_cursor == 0) {
        for (p = g_deref_counts; p < g_deref_count_cursor; p++) {
            zero_words(p, 2);
        }
    }
    g_deref_count_cursor = g_deref_counts;
    g_r0_candidate = 0;
    g_deref_total = 0;
    g_r0_used = 0;
}
