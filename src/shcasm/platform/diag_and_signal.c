// SHCASM's signal setup, its two handlers and, before R01, its progress
// banner.
#include "shcasm_crt.h"
#include "shcasm_platform.h"
#include "shcasm_request.h"

void SHC_CDECL configure_signal_handlers(int disable)
{
    if (disable != 1) {
        stock_signal(SHC_SIGINT, handle_interrupt_signal);
        stock_signal(SHC_SIGBREAK, handle_fault_signal);
        stock_signal(SHC_SIGILL, handle_fault_signal);
        stock_signal(SHC_SIGABRT, handle_fault_signal);
        stock_signal(SHC_SIGSEGV, handle_fault_signal);
    }
}

void SHC_CDECL handle_interrupt_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
    stock_exit(SHCASM_EXIT_INTERRUPT);
}

void SHC_CDECL handle_fault_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
#if SHC_RELEASE >= 5026
    if (g_common_info != 0 && SHC_CMN_IS_CPP(g_common_info) &&
        g_common_info->phase_mode == SHC_CMN_FRT &&
        g_common_info->err_count > 0 &&
        (g_common_info->driver_flags & SHC_CMN_STAGE_TIMES) == 0) {
        store_request_record_file(SHC_CMN_FRT, g_cmn_file_path);
        stock_exit(SHCASM_EXIT_ERROR);
    }
#endif
    stock_exit(SHCASM_EXIT_FATAL_SIGNAL);
}

#if SHC_RELEASE < 5101
void SHC_CDECL emit_progress_banner(short phase_id)
{
    stock_fputs(g_phase_banner_table[phase_id], &g_stderr_file);
    // VC4.1 in R10 to R32 keeps cmp si,7. The two paths print the same
    // newline.
    if (phase_id == SHC_CMN_TIL) {
        stock_fputc('\n', &g_stderr_file);
    } else {
        stock_fputc('\n', &g_stderr_file);
    }
    stock_fflush(&g_stderr_file);
}
#endif
