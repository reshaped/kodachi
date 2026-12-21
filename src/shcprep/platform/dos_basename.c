// The DOS file name check for #include. It has a file of its own because
// VC4.1 builds R28's original only with i and len as new names. In files.c,
// below buf_write, which declares both, VC4.1 compares i with len. The
// original compares len with i.
#include "shcprep_io.h"

#if SHC_RELEASE >= 5031
int SHC_CDECL is_valid_dos_basename(char *path, int len, char **invalid)
#else
int SHC_CDECL is_valid_dos_basename(const char *path, int len)
#endif
{
    int i;
    int last_backslash;
    short trail;
    short valid;

    trail = 0;
    last_backslash = 0;
    valid = 1;
    for (i = 0; i < len; ++i) {
        if (trail == 1) {
            trail = 0;
        } else if ((g_mbctype_table[(unsigned char)path[i] + 1] &
                    SHCPREP_MBCTYPE_LEAD) != 0) {
            trail = 1;
        } else if (path[i] == '\\') {
            last_backslash = i;
        }
    }
#if SHC_RELEASE >= 5031
    for (i = last_backslash; i < len && valid != 0; ++i) {
#else
    for (i = last_backslash; i < len; ++i) {
#endif
        if ((unsigned char)path[i] > 0x80 || path[i] == ' ' || path[i] == '-') {
            valid = 0;
#if SHC_RELEASE >= 5031
            if (invalid != 0) {
                *invalid = &path[i];
            }
#endif
        }
    }
    return valid;
}
