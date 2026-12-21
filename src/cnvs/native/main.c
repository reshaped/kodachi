// The native entry, with the two C runtime calls the tests replace. A
// '/' starts an option, so the input and outputs lie in the current
// directory. An error in convert_elf or convert_sysrof removes every
// output the command names, even one this run never wrote. An error
// before them removes none. Run it on trusted input in a scratch
// directory.
#include "cnvs_driver.h"
#include <stdarg.h>
#include <stdlib.h>

int SHC_CDECL stock_printf(const char *format, ...)
{
    va_list args;
    int result;

    va_start(args, format);
    result = vprintf(format, args);
    va_end(args);
    return result;
}

void SHC_CDECL stock_exit(int status)
{
    exit(status);
}

int main(int argc, char **argv)
{
    cnvs_main(argc, argv);
    // The return is never reached, since cnvs_main ends in stock_exit.
    return 1;
}
