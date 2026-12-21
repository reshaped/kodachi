// Copy strings, allocate zeroed memory and write a long in decimal. A failed
// malloc ends the run.
#include "shc_driver.h"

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
        report_fatal_error(DRIVER_MSG_BAD_LENGTH);
    }
    dst = (char *)stock_malloc(alloc_len);
    if (dst == 0) {
        report_fatal_error(SHC_MSG_MEMORY_OVERFLOW);
    }
    if (len > 0) {
        stock_strncpy(dst, src, (unsigned int)len);
    } else {
        strcpy(dst, src);
    }
    return dst;
}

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

int SHC_CDECL format_long_decimal(const long *val, char *buf)
{
    return stock_sprintf(buf, g_fmt_ld, *val) != -1;
}
