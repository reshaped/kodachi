// _fullpath for the native tools, on POSIX paths.
#ifndef SHC_DOS_FULLPATH_H
#define SHC_DOS_FULLPATH_H

#include <string.h>
#include <unistd.h>

// Return abs_buf with the absolute POSIX path. Either slash at the
// start selects the root. Other names, even an empty one, start in
// the current directory. Fold . and .. without following symlinks or
// requiring the file to exist. SHCASM adds its DOS drive afterward.
//
// abs_buf and name must not overlap. Each intermediate path must fit in
// path[]. The result must fit in max_len bytes including the NUL. On failure
// return null and write an empty string if abs_buf has room. SHCTIL checks
// for that empty string before printing the original name.
static char *shc_dos_fullpath(char *abs_buf, const char *name,
                              unsigned int max_len)
{
    char path[1024];
    const char *part;
    size_t len;
    size_t part_len;

    if (abs_buf == 0 || max_len == 0) {
        return 0;
    }
    abs_buf[0] = '\0';
    if (name == 0) {
        return 0;
    }
    if (name[0] == '/' || name[0] == '\\') {
        strcpy(path, "/");
    } else if (getcwd(path, sizeof(path)) == 0) {
        return 0;
    }

    len = strlen(path);
    part = name;
    while (*part != '\0') {
        if (*part == '/' || *part == '\\') {
            part++;
            continue;
        }
        part_len = strcspn(part, "/\\");
        if (part_len == 2 && part[0] == '.' && part[1] == '.') {
            while (len > 1 && path[len - 1] != '/') {
                len--;
            }
            if (len > 1) {
                len--;
            }
        } else if (part_len != 1 || part[0] != '.') {
            if (len + (len > 1) + part_len >= sizeof(path)) {
                return 0;
            }
            if (len > 1) {
                path[len++] = '/';
            }
            memcpy(path + len, part, part_len);
            len += part_len;
        }
        part += part_len;
    }
    if (len >= max_len) {
        return 0;
    }
    memcpy(abs_buf, path, len);
    abs_buf[len] = '\0';
    return abs_buf;
}

#endif // SHC_DOS_FULLPATH_H
