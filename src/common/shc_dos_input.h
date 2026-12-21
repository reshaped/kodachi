// DOS file opening for the native tools.
#ifndef SHC_DOS_INPUT_H
#define SHC_DOS_INPUT_H

#include <stdio.h>

#include "shc_dos_path.h"

// Open path as DOS would. Reading retries a missing file with the spelling
// found on disk, and refuses a folder, which POSIX would open. Return the
// stream or null. The bridges pass a writable, slash-normalized copy to keep
// the original name for diagnostics.
static FILE *shc_open_file(char *path, const char *mode)
{
    FILE *fp;
    struct stat info;

    fp = fopen(path, mode);
    if (mode[0] != 'r') {
        return fp;
    }
    if (fp == 0 && errno == ENOENT && shc_resolve_input_path(path)) {
        fp = fopen(path, mode);
    }
    if (fp != 0 && fstat(fileno(fp), &info) == 0 && S_ISDIR(info.st_mode)) {
        fclose(fp);
        return 0;
    }
    return fp;
}

#endif // SHC_DOS_INPUT_H
