// Remove the temporary files the driver still has open.
#include "shc_io.h"

void SHC_CDECL close_and_delete_temp_files(void)
{
    int i;

    if (g_temp_file_count > 0) {
        for (i = 0; i < g_temp_file_count; i++) {
            if (stock_fclose(g_temp_files[i].fp) != 0) {
                report_cmn_message(0, 0, SHC_MSG_CLOSE_FAILED, 0);
                stock_exit(STAGE_EXIT_FATAL);
            }
            if (stock_remove(g_temp_files[i].path) != 0) {
                report_cmn_message(0, 0, SHC_MSG_DELETE_FAILED, 0);
                stock_exit(STAGE_EXIT_FATAL);
            }
            if (g_temp_files[i].path != 0) {
                stock_free(g_temp_files[i].path);
            }
            g_temp_files[i].fp = 0;
        }
        g_temp_file_count = 0;
    }
}
