// getenv as the tools see it. A native build also finds SHC's own variables
// spelled in another case.
#ifndef SHC_DOS_ENV_H
#define SHC_DOS_ENV_H

#include <stdlib.h>

#if defined(_MSC_VER)
#define shc_dos_getenv getenv
#else
#include <string.h>
#include <strings.h>

extern char **environ;

// An exact key wins even when its value is empty. Only requests for
// SHCPU or names starting with SHC_ or SHCPP_ accept a unique match
// ignoring case. Return a pointer into the environment or null.
// The value keeps its case, for detect_env_shcpu and for directory names.
static char *shc_dos_getenv(const char *name)
{
    char **entry;
    char *value;
    size_t key_len;

    value = getenv(name);
    if (value != 0 || environ == 0) {
        return value;
    }
    if (strncmp(name, "SHC_", 4) != 0 && strncmp(name, "SHCPP_", 6) != 0 &&
        strcmp(name, "SHCPU") != 0) {
        return 0;
    }
    key_len = strlen(name);
    for (entry = environ; *entry != 0; entry++) {
        if (strncasecmp(*entry, name, key_len) == 0 &&
            (*entry)[key_len] == '=') {
            if (value != 0) {
                return 0;
            }
            value = *entry + key_len + 1;
        }
    }
    return value;
}

#endif
#endif // SHC_DOS_ENV_H
