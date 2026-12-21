#include "shcgen_cache.h"
#include "shcgen_io.h"

// The most values that a bank of four slots holds.
#define CACHE_VALUE_LIMIT 2

void SHC_CDECL evict_oldest_register_content(shcgen_reg_content *contents)
{
    short oldest;
    int used;
    short i;

    used = 0;
    oldest = -1;
    for (i = SHCGEN_CACHE_SLOTS - 1; i >= 0; i--) {
        if (SHCGEN_CACHE_OCCUPIED(contents[i])) {
            if (oldest == -1 || contents[oldest].stamp > contents[i].stamp) {
                oldest = i;
            }
            used++;
        }
    }
    if (used == CACHE_VALUE_LIMIT) {
        invalidate_register_contents((contents == g_fpr_contents)
                                         ? (1U << (oldest + SHC_REG_FR0))
                                         : (1U << oldest));
    } else if (used > CACHE_VALUE_LIMIT) {
        SHCGEN_REPORT_HERE(SHCGEN_MSG_CACHE_OVERFLOW);
    }
}
