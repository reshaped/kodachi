// Run a stage under the dbx debugger when the driver's flags ask for it.
#include "shc_io.h"
#include "shc_stage.h"

// The size of a line read from .dbxfile or .dbxsource, its NUL included.
#define DBX_LINE_SIZE 512
// The size of the buffer that takes tmpnam's name.
#define DBX_TMPNAM_SIZE 512

int SHC_CDECL run_stage_in_dbx(const char *exe_path, char **argv)
{
    char cmd_buf[DBX_COMMAND_SIZE];
    char tmp_path[DBX_TMPNAM_SIZE];
    char args_buf[DBX_COMMAND_SIZE];
    char line[DBX_LINE_SIZE];
    char reply;
    shc_file *out_fp;
    shc_file *in_fp;
    char **argp;
    int i;

    stock_tmpnam(tmp_path);
    out_fp = stock_fopen(tmp_path, g_mode_w);
    in_fp = stock_fopen(g_str_dbxfile, g_mode_r);
    if (in_fp != 0) {
        while (stock_fgets(line, DBX_LINE_SIZE, in_fp) != 0) {
            stock_fputs(line, out_fp);
        }
        stock_fclose(in_fp);
    }
    args_buf[0] = '\0';
    for (argp = argv + 1; *argp != 0; argp++) {
        strcat(args_buf, *argp);
        strcat(args_buf, g_str_space_dbx);
    }
    stock_fprintf(out_fp, g_str_stop_in_main);
    stock_fflush(out_fp);
    stock_fprintf(out_fp, g_str_run_fmt, args_buf);
    stock_fclose(out_fp);
    args_buf[0] = '\0';
    in_fp = stock_fopen(g_str_dbxsource, g_mode_r);
    if (in_fp != 0) {
        while (stock_fgets(line, DBX_LINE_SIZE, in_fp) != 0) {
            for (i = 0; line[i] != '\n' && line[i] != '\0'; i++) {
            }
            if (line[i] == '\n') {
                line[i] = ' ';
            }
            strcat(args_buf, line);
        }
        stock_fclose(in_fp);
    }
    stock_sprintf(cmd_buf, g_str_dbx_cmd,
                  (g_driver_flags & DRIVER_DBXTOOL) ? g_str_tool : g_empty_str,
                  args_buf, tmp_path, exe_path);
    stock_system(cmd_buf);
    stock_fprintf(&g_stderr_file, g_str_continue_prompt);
    stock_scanf(g_str_fmt_c, &reply);
    return (reply == 'y') ? DBX_RESULT(1) : DBX_RESULT(SHC_STAGE_STATUS_ERROR);
}
