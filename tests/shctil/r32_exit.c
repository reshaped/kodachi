// Exercise the listing parameter dump and fatal exit path in memory.
#include "shctil_demangle.h"
#include "shctil_driver.h"
#include "shctil_io.h"
#include "shctil_listing.h"
#include "shctil_msg.h"
#include "shctil_request.h"
#include <assert.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

shc_file g_stdout_file;

static shc_file listing;
static jmp_buf exit_jmp;
static int lines, removals, closes, exits, cleaned;
static const char *last_stdout_line;

int SHC_CDECL stock_fputs(const char *line, shc_file *fp)
{
    if (fp == &g_stdout_file) {
        last_stdout_line = line;
        return 0;
    }
    assert(fp == &listing);
    assert(strcmp(line, lines ? "-cpu=sh4 -debug \n\n" : g_str_cmd_param_hdr) ==
           0);
    lines++;
    return 0;
}

shc_file *SHC_CDECL stock_fopen(const char *path, const char *mode)
{
    assert(strcmp(path, "diagnostic.log") == 0 && strcmp(mode, "a") == 0);
    return 0;
}

int SHC_CDECL stock_fclose(shc_file *fp)
{
    (void)fp;
    closes++;
    return 0;
}

int SHC_CDECL stock_access(const char *path, int mode)
{
    (void)path;
    (void)mode;
    abort();
}

int SHC_CDECL stock_remove(const char *path)
{
    assert(strcmp(path, removals ? "output.dwi" : "output.iop") == 0);
    removals++;
    return 0;
}

void SHC_CDECL cleanup_demangler(void)
{
    cleaned++;
}

SHC_NORETURN void SHC_CDECL stock_exit(int status)
{
    assert(status == 9);
    exits++;
    longjmp(exit_jmp, 1);
}

int SHC_CDECL format_long_decimal(const long *value, char *dst)
{
    assert(*value == 0xce4);
    strcpy(dst, "3300");
    return 1;
}

int main(void)
{
    shc_cmn_info info;
    char *argv[] = {"0", "1", "2", "3", "4", "-cpu=sh4", "-debug", 0};

    memset(&info, 0, sizeof(info));
    g_til_info = &info;
    g_saved_argv = argv;
    g_listing_fp = &listing;
    emit_command_parameters();
    assert(lines == 2);

    info.driver_flags = 4;
    info.cpp_mode = 1;
    info.logo = 1;
    info.iop_enabled = info.dwi_enabled = 1;
    info.iop_path = "output.iop";
    info.dwi_path = "output.dwi";
    info.err_file = "diagnostic.log";
    if (setjmp(exit_jmp) == 0) {
        report_error_and_exit(-1);
    }
    assert(!closes && !removals && exits == 1 && cleaned == 1);
    assert(last_stdout_line == g_str_obj_not_created);
    last_stdout_line = 0;

    info.err_file = 0;
    if (setjmp(exit_jmp) == 0) {
        report_error_and_exit(-1);
    }
    assert(!closes && removals == 2 && exits == 2 && cleaned == 2);
    assert(last_stdout_line == g_str_obj_not_created);
    return 0;
}
