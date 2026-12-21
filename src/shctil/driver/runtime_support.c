// Allocate zeroed memory or a string's copy. Convert a long to and from text,
// and report a fatal message.
#include "shctil_driver.h"
#include "shctil_io.h"
#include "shctil_msg.h"

// The bytes format_long_hex writes as digits.
#define SHCTIL_HEX_BYTES 4

void *SHC_CDECL alloc_zeroed_or_fatal(int size)
{
    char *ptr;
    int i;

    ptr = (char *)stock_malloc(size);
    if (ptr == 0) {
        report_fatal_error(SHC_MSG_MEMORY_OVERFLOW);
    }
    for (i = 0; i < size; i++) {
        ptr[i] = 0;
    }
    return ptr;
}

char *SHC_CDECL dup_string_n(const char *src, int len)
{
    int alloc_len;
    char *dst;

    if (len != 0) {
        alloc_len = len + 1;
    } else {
        alloc_len = (int)strlen(src) + 1;
    }
    if (alloc_len < 0) {
        report_fatal_error(SHCTIL_MSG_BAD_ALLOC_SIZE);
    }
    dst = (char *)stock_malloc(alloc_len);
    if (dst == 0) {
        report_fatal_error(SHC_MSG_MEMORY_OVERFLOW);
    }
    if (len > 0) {
        stock_strncpy(dst, src, (shc_size_t)len);
    } else {
        strcpy(dst, src);
    }
    return dst;
}

int SHC_CDECL format_long_decimal(const long *val, char *buf)
{
    return stock_sprintf(buf, g_fmt_ld, *val) != -1;
}

int SHC_CDECL parse_long_decimal(const char *str, long *out)
{
    return stock_sscanf(str, g_fmt_ld, out) != 0;
}

int SHC_CDECL format_long_hex(const char *val, char *buf)
{
    int i;
    char c;

    for (i = 0; i < SHCTIL_HEX_BYTES; i++) {
        c = val[SHCTIL_HEX_BYTES - 1 - i];
        buf[i * 2] = g_hex_digits[(c >> 4) & 0x0f];
        buf[i * 2 + 1] = g_hex_digits[c & 0x0f];
    }
    buf[i * 2] = '\0';
    return 1;
}

void SHC_CDECL report_fatal_error(int code)
{
    report_error_and_exit(code);
}

short SHC_CDECL report_fatal_message(const char *file, int line, int code,
                                     const char *arg)
{
    (void)file;
    (void)line;
    (void)arg;
    report_error_and_exit(code);
    return 0;
}
