// The run: the command line, the two passes, and the exit status.
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_option.h"

// The status of a run that reported an error, or under ABORT=WARNING a
// warning.
#define FAILED_STATUS 2

void SHC_CDECL asmsh_driver(int argc, char **argv)
{
    int status;

    reset_include_paths();
    parse_arguments(argc, argv);
    initialize_pass();
    run_first_pass();
    begin_second_pass();
    run_second_pass();
    finish_assembly();
    if (g_error_count) {
        status = FAILED_STATUS;
    } else if (g_warning_count) {
        status = g_abort_level == ABORT_WARNING ? FAILED_STATUS : 0;
    } else {
        status = 0;
    }
    close_log(status);
    stock_exit(status);
}

void SHC_CDECL reset_include_paths(void)
{
    g_include_head = NULL;
    g_include_tail = NULL;
    g_include_count = 0;
}
