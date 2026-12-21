// Copy the start of a name for a trace, and compare two strings of given
// lengths.
#include "shcfrt_emit.h"
#include "shcfrt_io.h"

char *SHC_CDECL format_sym_name_preview(const char *name, signed char len)
{
    short i;

    for (i = 0; i < len && i < SHCFRT_IDENT_TRUNC_MAX; i++) {
        g_ident_trunc_buf[i] = name[i];
    }
    g_ident_trunc_buf[i] = '\0';
    return g_ident_trunc_buf;
}

int SHC_CDECL compare_sized_strings(int len1, int len2, const char *s1,
                                    const char *s2)
{
    int res;

    if (len1 != len2) {
        res = 1;
    } else {
        res = 0;
        while (len1 > 0) {
            if (*s1 != *s2) {
                res = 1;
                break;
            }
            s1++;
            s2++;
            len1--;
        }
    }
    return res;
}
