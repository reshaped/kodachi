// Make a path absolute, and take its file name.
#include "shctil_io.h"

char *SHC_CDECL get_full_path(const char *rel_path, char *abs_buf)
{
    return stock_fullpath(abs_buf, rel_path, SHCTIL_FULL_PATH_SIZE);
}

char *SHC_CDECL file_name_of(const char *path)
{
    return (copy_file_name(g_file_name_buf, path) != -1) ? g_file_name_buf : 0;
}

short SHC_CDECL copy_file_name(char *dst, const char *src)
{
    short off;
    short rc;

    rc = 0;
    if (src == 0 || dst == 0) {
        return -1;
    }
    off = (short)file_name_offset(src);
    if (off == 0) {
        rc = 1;
    }
    copy_path_string(dst, src + off);
    return rc;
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

    for (i = 0; (dst[i] = src[i]) != '\0'; i++) {
    }
    // The loop stored the NUL, and the original stores it again.
    dst[i] = '\0';
    return 0;
}
