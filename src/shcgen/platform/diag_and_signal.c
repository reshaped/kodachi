// SHCGEN's signal handlers, and the banner releases before R01 print.
#include "shcgen_crt.h"
#include "shcgen_request.h"

#include "shc_cmn_wire.h"

void SHC_CDECL install_signal_handlers(int disable)
{
    if (disable != 1) {
        stock_signal(SHC_SIGINT, handle_interrupt_signal);
        stock_signal(SHC_SIGBREAK, handle_crash_signal);
        stock_signal(SHC_SIGILL, handle_crash_signal);
        stock_signal(SHC_SIGABRT, handle_crash_signal);
        stock_signal(SHC_SIGSEGV, handle_crash_signal);
    }
}

void SHC_CDECL handle_interrupt_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
    stock_exit(SHCGEN_EXIT_INTERRUPT);
}

void SHC_CDECL handle_crash_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
#if SHC_RELEASE != 5010
    if (g_installed_cmn_info != 0 && SHC_CMN_IS_CPP(g_installed_cmn_info) &&
        g_installed_cmn_info->phase_mode == SHC_CMN_FRT &&
        g_installed_cmn_info->err_count > 0 &&
        (g_installed_cmn_info->driver_flags & SHC_CMN_STAGE_TIMES) == 0) {
        store_request_record_file(SHC_CMN_FRT, g_cmn_path);
        stock_exit(SHCGEN_EXIT_ERROR);
    }
#endif
    stock_exit(SHCGEN_EXIT_FAULT);
}

#if SHC_RELEASE < 5101
void SHC_CDECL print_banner(short phase_id)
{
    stock_fputs(g_phase_banners[phase_id], &g_stderr_file);
    // The original tests the phase, and writes a newline either way.
    if (phase_id == SHC_CMN_TIL) {
        stock_fputc('\n', &g_stderr_file);
    } else {
        stock_fputc('\n', &g_stderr_file);
    }
    stock_fflush(&g_stderr_file);
}
#endif
