// strlen that takes a null pointer as the empty string.
#include "shcpep_io.h"

int SHC_CDECL string_length(const char *s)
{
    int len;

    len = 0;
    if (s != 0) {
        while (s[len] != '\0') {
            len++;
        }
    }
    return len;
}
