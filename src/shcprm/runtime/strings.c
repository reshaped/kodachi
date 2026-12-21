// Format the time, copy a string and allocate zeroed memory. Convert a long
// to and from decimal, read a hex number and test a character.
#include "shcprm_io.h"

// stock_ctime's text is "Www Mmm dd hh:mm:ss yyyy\n". These are the offsets
// of its month, its day, the space before its clock, and its year.
#define SHCPRM_CTIME_MONTH 4
#define SHCPRM_CTIME_DAY 8
#define SHCPRM_CTIME_CLOCK 10
#define SHCPRM_CTIME_YEAR 20

char *SHC_CDECL format_current_timestamp(void)
{
    long now;
    char *text;

    memset(g_timestamp_buf, 0, sizeof(g_timestamp_buf));
    now = stock_time(0);
    text = stock_ctime(&now);
    stock_strncpy(g_timestamp_buf, text + SHCPRM_CTIME_DAY, 2U);
    strcat(g_timestamp_buf, g_str_dash);
    stock_strncat(g_timestamp_buf, text + SHCPRM_CTIME_MONTH, 3U);
    strcat(g_timestamp_buf, g_str_dash);
    stock_strncat(g_timestamp_buf, text + SHCPRM_CTIME_YEAR, 4U);
    stock_strncat(g_timestamp_buf, text + SHCPRM_CTIME_CLOCK, 9U);
    return g_timestamp_buf;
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
        report_message(SHCPRM_MSG_BAD_LENGTH);
    }
    dst = (char *)stock_malloc(alloc_len);
    if (dst == 0) {
        report_message(SHC_MSG_MEMORY_OVERFLOW);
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
        report_message(SHC_MSG_MEMORY_OVERFLOW);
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

int SHC_CDECL parse_long_decimal(const char *str, long *out)
{
    return stock_sscanf(str, g_fmt_ld, out) != 0;
}

int SHC_CDECL parse_hex_ulong(const char *str, unsigned long *out)
{
    // In R04 and later, VC6 builds the original only while value is signed.
    // For a decimal digit, VC6 adds -3 to value before the shift by 4, which
    // subtracts the '0'. With value unsigned, it adds 0x0FFFFFFD instead.
    // VC4.1 builds either. The bits stored through out are the same.
    long value;
    char upper;
    char ch;

    value = 0;
    while (*str != '\0') {
        ch = *str++;
        upper = (char)(SHCPRM_ISALPHA(ch) && SHCPRM_ISLOWER(ch)
                           ? stock_toupper((int)ch)
                           : ch);
        if (upper <= '9' && upper >= '0') {
            value = (long)((unsigned long)value * 16U +
                           (unsigned long)(upper - '0'));
        } else if (upper <= 'F' && upper >= 'A') {
            value = (long)((unsigned long)value * 16U +
                           (unsigned long)(upper - 'A' + 10));
        } else {
            return 0;
        }
    }
    *out = (unsigned long)value;
    return 1;
}

int SHC_CDECL is_alnum_char(char c)
{
    return SHCPRM_ISALNUM(c) != 0;
}
