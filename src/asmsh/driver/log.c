// The -LOG file's lines after the banner.
#include "asmsh_diagnostic.h"
#include "asmsh_file.h"

#if defined(_MSC_VER) && SHC_RELEASE != 5010
// R26 shares the format string across writers. Each Windows object
// names its own copy.
#undef g_log_line_format
extern const char g_log_line_format[];
#endif

void SHC_CDECL write_log_line(const char *text)
{
    int status;

    if (FILE_FLAGS & FILE_LOG) {
        status = fprintf(g_log_file, g_log_line_format, text);
        if (status < 0) {
            FILE_FLAGS &= ~FILE_LOG;
            report_error(ASMSH_LOG_FILE_OUTPUT_ERROR, NULL);
        }
    }
}

void SHC_CDECL close_log(int code)
{
    int status;

    if (FILE_FLAGS & FILE_LOG) {
        FILE_FLAGS &= ~FILE_LOG;
        status = fprintf(g_log_file, g_status_format, code);
        if (status < 0) {
            report_error(ASMSH_LOG_FILE_OUTPUT_ERROR, NULL);
        }
        status = fclose(g_log_file);
        if (status < 0) {
            report_error(ASMSH_LOG_FILE_OUTPUT_ERROR, NULL);
        }
    }
}
