// Drive Z: for the native assembler and linker. Its root and its working
// directory are the host's.
#ifndef SHC_DOS_DRIVE_H
#define SHC_DOS_DRIVE_H

#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <unistd.h>

// Copy name to path as the host spells it. Drop a leading Z: or z: only
// before a slash or backslash. Each backslash becomes a slash. path has
// room for PATH_MAX bytes. Return 0, or -1 with errno ENAMETOOLONG.
static int shc_host_path(const char *name, char *path)
{
    size_t i;

    if ((name[0] == 'Z' || name[0] == 'z') && name[1] == ':' &&
        (name[2] == '\\' || name[2] == '/')) {
        name += 2;
    }
    for (i = 0; name[i]; ++i) {
        if (i == PATH_MAX - 1) {
            errno = ENAMETOOLONG;
            return -1;
        }
        path[i] = name[i] == '\\' ? '/' : name[i];
    }
    path[i] = 0;
    return 0;
}

// The C runtime's _getcwd. Write Z: and the host's working directory to out,
// with each slash a backslash. Return out, or 0 on failure.
static char *shc_dos_getcwd(char *out, int capacity)
{
    char *p;

    if (capacity < 4 || !getcwd(out + 2, capacity - 2)) {
        return 0;
    }
    out[0] = 'Z';
    out[1] = ':';
    for (p = out + 2; *p; ++p) {
        if (*p == '/') {
            *p = '\\';
        }
    }
    return out;
}

// The C runtime's _getdcwd. Drives count from 1 for A:. Only 26 (Z:) and
// 0 (the current drive) are valid. Write the directory as shc_dos_getcwd
// does. Return out, or 0 on failure.
static char *shc_dos_getdcwd(int drive, char *out, int capacity)
{
    if (drive != 0 && drive != 'Z' - 'A' + 1) {
        return 0;
    }
    return shc_dos_getcwd(out, capacity);
}

#endif // SHC_DOS_DRIVE_H
