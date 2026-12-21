// Catch the signals that end a run, and delete the temporary files
// before it ends.
#include "shctil_request.h"

void SHC_CDECL install_signal_handlers(int skip)
{
    if (skip != 1) {
        stock_signal(SHC_SIGINT, handle_interrupt_signal);
        stock_signal(SHC_SIGBREAK, handle_fatal_signal);
        stock_signal(SHC_SIGILL, handle_fatal_signal);
        stock_signal(SHC_SIGABRT, handle_fatal_signal);
        stock_signal(SHC_SIGSEGV, handle_fatal_signal);
    }
}

void SHC_CDECL handle_interrupt_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
    stock_exit(SHCTIL_EXIT_INTERRUPT);
}

void SHC_CDECL handle_fatal_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
    if (SHC_RELEASE >= 5026 && g_cmn_info != 0 && SHC_CMN_IS_CPP(g_cmn_info) &&
        g_cmn_info->phase_mode == SHC_CMN_FRT && g_cmn_info->err_count > 0 &&
        (g_cmn_info->driver_flags & SHC_CMN_STAGE_TIMES) == 0) {
        write_cmn_file(SHC_CMN_FRT, g_cmn_output_path);
        stock_exit(SHCTIL_EXIT_ERROR);
    }
    stock_exit(SHCTIL_EXIT_FATAL_SIGNAL);
}
