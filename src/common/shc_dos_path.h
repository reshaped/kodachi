// Path lookup that ignores case, as DOS does, for the native tools.
#ifndef SHC_DOS_PATH_H
#define SHC_DOS_PATH_H

#include <dirent.h>
#include <errno.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

// name is the last component of path. Keep any spelling lstat accepts,
// even a dangling symlink. A missing name needs a unique match ignoring
// case. Only equal byte lengths leave the rest of the path in place.
static int shc_resolve_input_component(char *path, char *name)
{
    struct stat info;
    DIR *dir;
    struct dirent *entry;
    char first_char;
    int found;
    size_t len;

    if (lstat(path, &info) == 0) {
        return 1;
    }
    if (errno != ENOENT) {
        return 0;
    }
    first_char = *name;
    *name = '\0';
    dir = opendir(name == path ? "." : path);
    *name = first_char;
    if (dir == 0) {
        return 0;
    }
    len = strlen(name);
    found = 0;
    while ((entry = readdir(dir)) != 0) {
        if (strlen(entry->d_name) == len &&
            strcasecmp(entry->d_name, name) == 0) {
            if (found) {
                found = 0;
                break;
            }
            memcpy(name, entry->d_name, len);
            found = 1;
        }
    }
    closedir(dir);
    return found;
}

// Resolve case in a writable, slash-normalized copy. Return 1 if all
// components match. The caller still has to open the file or directory.
// A zero return leaves earlier replacements in place and, on ambiguity,
// the first spelling found. Only retry the open on success.
static int shc_resolve_input_path(char *path)
{
    char *part;
    char *end;
    char saved;

    part = path;
    while (*part != '\0') {
        if (*part == '/') {
            part++;
            continue;
        }
        end = part + strcspn(part, "/");
        saved = *end;
        *end = '\0';
        if (!shc_resolve_input_component(path, part)) {
            *end = saved;
            return 0;
        }
        *end = saved;
        part = end;
    }
    return 1;
}

#endif // SHC_DOS_PATH_H
