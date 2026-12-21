// Tell whether a callee is a MAC builtin or, in R10 and from R31, a vector
// builtin. lreg_spans_call does not count a call to one.
// lreg_conflicts_with_call lets no value keep an argument register across
// one.
#include "shcmdl_driver.h"

int SHC_CDECL is_mac_builtin_name(char *name)
{
    int idx;

    for (idx = 0; g_mac_builtin_names[idx] != 0; idx++) {
        if (strcmp(g_mac_builtin_names[idx], name) == 0) {
            return 1;
        }
    }
    return 0;
}

#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
int SHC_CDECL is_vector_builtin_name(char *name)
{
    int idx;

    for (idx = 0; g_vector_builtin_names[idx] != 0; idx++) {
        if (strcmp(g_vector_builtin_names[idx], name) == 0) {
            return 1;
        }
    }
    return 0;
}
#endif
