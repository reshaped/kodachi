// Close and delete SHCPEP's temporary files.
#include "shcpep_io.h"

void SHC_CDECL close_and_delete_temp_files(void)
{
    int i;

    // The if repeats the loop's first test, as in the originals. Without
    // it VC4.1's function is a byte shorter, and 138 of VC6's 153 bytes
    // differ.
    if (g_temp_file_count > 0) {
        for (i = 0; i < g_temp_file_count; i++) {
            if (stock_fclose(g_temp_files[i].fp) != 0) {
                report_message_by_code(0, 0, SHC_MSG_CLOSE_FAILED, 0);
                stock_exit(SHCPEP_EXIT_FATAL);
            }
            if (stock_unlink(g_temp_files[i].path) != 0) {
                report_message_by_code(0, 0, SHC_MSG_DELETE_FAILED, 0);
                stock_exit(SHCPEP_EXIT_FATAL);
            }
            if (g_temp_files[i].path != 0) {
                stock_free(g_temp_files[i].path);
            }
            g_temp_files[i].fp = 0;
        }
        g_temp_file_count = 0;
    }
}
