#include "shcgen_cache.h"

void SHC_CDECL forget_cached_variable(shcgen_node *node)
{
    shcgen_reg_content *contents;
    short i;
    short lreg;
    short abs_lreg;

    if (SHCGEN_CACHE_USES_FPR(node->type)) {
        contents = g_fpr_contents;
    } else {
        contents = g_gpr_contents;
    }
    lreg = node->lreg;
    if (lreg == 0) {
        for (i = 0; i < SHCGEN_CACHE_SLOTS; i++) {
            if (contents[i].u.lreg == 0 &&
                (contents[i].flags & SHCGEN_CACHE_CONSTANT) == 0 &&
                contents[i].value == (int)node->symx) {
                contents[i].value = 0;
            }
        }
    } else {
        abs_lreg = (short)SHCGEN_ABS_INDEX((int)lreg);
        for (i = 0; i < SHCGEN_CACHE_SLOTS; i++) {
            if (SHCGEN_CACHE_MATCHES_VARIABLE(contents[i], node, abs_lreg)) {
                contents[i].value = 0;
            }
        }
    }
}
