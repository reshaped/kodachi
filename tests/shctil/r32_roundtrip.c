// Write a request's .cmn body to memory and read it back, then move the
// .iop and .dwi files to their final names.
#include "shctil_demangle.h"
#include "shctil_driver.h"
#include "shctil_io.h"
#include "shctil_listing.h"
#include "shctil_request.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static shc_cmn_info input;
static shc_cmn_info decoded;
shc_cmn_info *g_cmn_info = &input;
shc_cmn_info *g_til_info = &decoded;
short g_cpp_info_size;
short g_cmn_version_mismatch;
char g_str_version[] = "version";
char g_str_copyright[] = "copyright";
char *g_fatal_file_path;
int g_fatal_reported;

static unsigned char data[1024];
static size_t pos, end;
static int renamed;

int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *p, int n)
{
    (void)fp;
    assert(n >= 0 && end + (size_t)n <= sizeof(data));
    memcpy(data + end, p, (size_t)n);
    end += (size_t)n;
    return n;
}

int SHC_CDECL read_cmn_bytes(shc_file *fp, void *p, unsigned int n)
{
    (void)fp;
    assert(pos <= end && (size_t)n <= end - pos);
    memcpy(p, data + pos, (size_t)n);
    pos += (size_t)n;
    return (int)n;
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

void SHC_CDECL report_error_and_exit(int code)
{
    (void)code;
    abort();
}

SHC_NORETURN void SHC_CDECL stock_exit(int code)
{
    (void)code;
    abort();
}

void *SHC_CDECL stock_malloc(int n)
{
    return malloc((size_t)n);
}
void *SHC_CDECL alloc_zeroed_or_fatal(int n)
{
    return calloc((size_t)n, 1);
}
void SHC_CDECL stock_free(void *p)
{
    free(p);
}
int SHC_CDECL stock_remove(const char *path)
{
    (void)path;
    return 0;
}
char *SHC_CDECL stock_strncpy(char *dst, const char *s, shc_size_t n)
{
    return strncpy(dst, s, n);
}

char *SHC_CDECL file_name_of(const char *path)
{
    return (char *)strrchr(path, '/') + 1;
}

int SHC_CDECL stock_access(const char *path, int mode)
{
    assert(mode == 0);
    return strstr(path, ".tmp") != 0 ? 0 : -1;
}

int SHC_CDECL stock_rename(const char *src, const char *dst)
{
    assert(strcmp(src, renamed ? "debug/b.tmp" : "output/a.tmp") == 0);
    assert(strcmp(dst, renamed ? "debug/unit.dwi" : "output/unit.iop") == 0);
    ++renamed;
    return 0;
}

static void roundtrip(int text, int browser, int mismatch)
{
    struct shc_cmn_cpp_info ext;

    memset(&ext, 0, sizeof(ext));
    ext.preprocessor = (unsigned char)text;
    ext.browser = (unsigned char)browser;
    input.cpp_info = &ext;
    g_cpp_info_size = (short)sizeof(ext);
    pos = end = 0;
    write_cmn_body(&input, 0, 0);
    read_cmn_body(&decoded, 0);
    assert(pos == end && g_cmn_version_mismatch == mismatch);
    assert(strcmp(decoded.iop_path, input.iop_path) == 0);
    assert(strcmp(decoded.dwi_path, input.dwi_path) == 0);
    decoded.driver_flags = 4;
    finalize_iop_file();
    finalize_dwi_file();
    assert(renamed == 0);
    decoded.driver_flags = 0;
    finalize_iop_file();
    finalize_dwi_file();
    assert(renamed == 2);
    renamed = 0;
    free(decoded.output_path);
    free(decoded.banner_title);
    free(decoded.banner_copyright);
    free(decoded.iop_path);
    free(decoded.dwi_path);
#if SHC_RELEASE >= 5032
    assert(strcmp(decoded.temp_id, "suffix") == 0);
    free(decoded.temp_id);
#endif
    free(decoded.cpp_info);
}

int main(void)
{
    input.output_path = "src/unit.c";
    input.banner_title = g_str_version;
    input.banner_copyright = g_str_copyright;
    input.iop_path = "output/a.tmp";
    input.dwi_path = "debug/b.tmp";
#if SHC_RELEASE >= 5032
    input.temp_id = "suffix";
#endif
    roundtrip(0, 0, 0);
#if SHC_RELEASE >= 5101
    // Ignore directory dots, then trim the basename at its first dot.
    input.output_path = "src.with.dots/unit.release.cpp";
    roundtrip(0, 0, 0);
#endif
    input.banner_title = "older";
    roundtrip(0, 0, 1);
    roundtrip(1, 0, 0);
    assert(demangle_is_decimal((const unsigned char *)"0123456789"));
    assert(!demangle_is_decimal((const unsigned char *)""));
    assert(!demangle_is_decimal((const unsigned char *)"4a"));
    assert(!demangle_is_decimal((const unsigned char *)"+4"));
    return 0;
}
