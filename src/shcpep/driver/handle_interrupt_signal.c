// An interrupt deletes SHCPEP's temporary files and ends the run.
#include "shcpep_io.h"

void SHC_CDECL handle_interrupt_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
    stock_exit(SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERRUPT));
}
