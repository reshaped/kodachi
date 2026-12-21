// Tell whether a string is a decimal number, for demangle_function_args
// from R31 on.
#include "shctil_demangle.h"

int SHC_CDECL demangle_is_decimal(const unsigned char *str)
{
    int i;
    int result;

    if (str[0] == '\0') {
        return 0;
    }
    result = 1;
    for (i = 0; str[i] != '\0'; i++) {
        if (str[i] < '0' || str[i] > '9') {
            result = 0;
            break;
        }
    }
    return result;
}
