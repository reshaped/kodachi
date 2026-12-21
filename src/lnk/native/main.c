// The native build's entry point, which hands the command line to
// run_linker.
#include "lnk_command.h"
#include "lnk_driver.h"
#include <stdio.h>

// run_linker copies each argument pointer into g_link_argv and does not check
// the count. main refuses more than g_link_argv holds.
int main(int argc, char **argv)
{
    const char *args[LINK_ARGUMENTS + 1];
    int i;

    if (argc > LINK_ARGUMENTS) {
        fputs("LNK: too many arguments\n", stderr);
        return 1;
    }
    for (i = 0; i < argc; ++i) {
        args[i] = argv[i];
    }
    args[argc] = NULL;
    run_linker(argc, args);
    return 0;
}
