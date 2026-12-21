// Exercise temporary-file names and listing title formatting.
#include "shctil_listing.h"
#include "shctil_msg.h"
#include "shctil_request.h"
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int SHC_CDECL stock_getpid(void)
{
    return 19;
}
#if SHC_RELEASE == 5031
char *SHC_CDECL stock_tmpnam(char *buf)
{
    assert(!buf);
    return "stub.tmp";
}
#endif
void *SHC_CDECL stock_malloc(int n)
{
    return malloc((size_t)n);
}
int SHC_CDECL stock_sprintf(char *dst, const char *fmt, ...)
{
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vsprintf(dst, fmt, ap);
    va_end(ap);
    return n;
}
SHC_NORETURN void SHC_CDECL stock_exit(int code)
{
    (void)code;
    abort();
}

short SHC_CDECL report_fatal_message(const char *file, int line, int code,
                                     const char *arg)
{
    (void)file;
    (void)line;
    (void)code;
    (void)arg;
    abort();
}

char *SHC_CDECL get_env_dir(const char *name, int *valid)
{
    assert(strcmp(name, "SHC_TMP") == 0);
    *valid = 1;
    return "out/";
}

int main(void)
{
    shc_cmn_info info;
    struct shc_cmn_cpp_info ext;
    char title[256];
    char version[32];
    char *name;

    memset(&info, 0, sizeof(info));
    memset(&ext, 0, sizeof(ext));

    name = make_temp_name(0);
    assert(strcmp(name, "out/19.0") == 0);
    free(name);
    g_cmn_info = &info;
#if SHC_RELEASE >= 5032
    info.temp_id = "-cmn";
    name = make_temp_name(0);
    assert(strcmp(name, "out/19-cmn.1") == 0);
#else
    name = make_temp_name(0);
    assert(strcmp(name, "out/19.1") == 0);
#endif
    free(name);

    strcpy(info.timestamp, "day");
    assert(format_listing_title(title, 17) > 0);
    assert(strstr(title, g_c_title_str) == title);
    snprintf(version, sizeof version, "5.%d(Release%02d)",
             SHC_RELEASE / 100 % 10, SHC_RELEASE % 100);
    assert(strstr(title, version) != 0);
    assert(strstr(title, "day") != 0);
    assert(strstr(title, "PAGE   17") != 0);
    // From R31 on, a request is C++ only when cpp_mode is 1, whatever cpp_info
    // holds.
    info.cpp_info = &ext;
    assert(!SHC_CMN_IS_CPP(&info));
    info.cpp_info = 0;
    info.cpp_mode = 1;
    assert(SHC_CMN_IS_CPP(&info));
    info.cpp_mode = 2;
    assert(!SHC_CMN_IS_CPP(&info));
    return 0;
}
