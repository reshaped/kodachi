// Find, copy and check the file name at the end of a path.
#include "shcprm_io.h"

short SHC_CDECL copy_file_name(char *dst, const char *src)
{
    short bare_name;
    short name_offset;

    bare_name = 0;
    if (src == 0 || dst == 0) {
        return -1;
    }
    name_offset = (short)file_name_offset(src);
    if (name_offset == 0) {
        bare_name = 1;
    }
    copy_path_string(dst, src + name_offset);
    return bare_name;
}

int SHC_CDECL file_name_offset(const char *path)
{
    int i;

    for (i = 0; path[i] != '\0'; i++) {
    }
    while (i >= 0) {
        if (path[i] == '\\' || path[i] == ':' || path[i] == '/') {
            break;
        }
        i--;
    }
    return i + 1;
}

int SHC_CDECL copy_path_string(char *dst, const char *src)
{
    short i;

    i = 0;
    while ((dst[i] = src[i]) != '\0') {
        i++;
    }
    // The loop has stored the NUL already. The originals store it again.
    // Without this line, VC4.1 and VC6 emit no second store.
    dst[i] = '\0';
    return 0;
}

#if SHC_RELEASE >= 5031
int SHC_CDECL is_valid_dos_basename(const char *path, int len,
                                    const char **invalid)
#else
int SHC_CDECL is_valid_dos_basename(const char *path, int len)
#endif
{
    int i;
    int last_backslash;
    short in_mb;
    short ok;

    in_mb = 0;
    last_backslash = 0;
    ok = 1;
    for (i = 0; i < len; i++) {
        if (in_mb == 1) {
            in_mb = 0;
        } else if ((g_mbctype[(unsigned char)path[i] + 1] & SHCPRM_MBCS_LEAD) !=
                   0) {
            in_mb = 1;
        } else if (path[i] == '\\') {
            last_backslash = i;
        }
    }
#if SHC_RELEASE >= 5031
    for (i = last_backslash; i < len && ok != 0; i++) {
#else
    for (i = last_backslash; i < len; i++) {
#endif
        if ((unsigned char)path[i] > 0x80U || path[i] == ' ' ||
            path[i] == '-') {
            ok = 0;
#if SHC_RELEASE >= 5031
            if (invalid != 0) {
                *invalid = &path[i];
            }
#endif
        }
    }
    return (int)ok;
}

char *SHC_CDECL file_name_of(const char *path)
{
    return (copy_file_name(g_file_name_buf, path) != -1) ? g_file_name_buf : 0;
}
