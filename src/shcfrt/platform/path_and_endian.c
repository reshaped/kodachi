// Parser single-token pushback, 16-bit and 32-bit byte-order swaps, 16-bit
// indexed path copying, #include basename validation, and substring search.
#include "shcfrt_io.h"
#include "shcfrt_lexer.h"

void SHC_CDECL unget_parser_tok(void)
{
    shcfrt_token *tmp;

    tmp = g_cur_tok;
    g_cur_tok = g_peek_tok;
    g_peek_tok = tmp;
    g_unget_tok_flag = 1;
}

short SHC_CDECL bswap32_to_ptr(const void *src, void *dst)
{
#if SHC_VC4 || SHC_VC6
    // VC6 builds the originals of R04 and later only with src read at each
    // term. From one load into v, it masks ECX and shifts EAX, where the
    // original masks EAX and shifts ECX. It takes the high bytes through DH
    // and AL, where the original has DL and AH, and has 52 bytes for 51.
    // VC4.1 builds its originals from either.
    unsigned int r;

    r = (*(const int *)src & 0xffU) << 24;
    r |= (*(const int *)src & 0xff00) << 8;
    r |= (*(const int *)src & 0xff0000) >> 8;
    r |= (*(const int *)src >> 24) & 0xff;
    *(int *)dst = (int)r;
#else
    // Native builds copy through memcpy, so an unaligned buffer and the
    // unsigned shifts stay defined.
    unsigned int v;
    unsigned int r;

    memcpy(&v, src, sizeof(v));
    r = (v & 0xffU) << 24;
    r |= (v & 0xff00U) << 8;
    r |= (v & 0xff0000U) >> 8;
    r |= (v >> 24) & 0xffU;
    memcpy(dst, &r, sizeof(r));
#endif
    return 0;
}

short SHC_CDECL bswap16_to_ptr(const void *src, void *dst)
{
#if SHC_VC4 || SHC_VC6
    short v;
    short r;

    v = *(const short *)src;
    r = (short)(((v >> 8) & 0xff) | ((v & 0xff) << 8));
    *(short *)dst = r;
#else
    unsigned short v;
    unsigned short r;

    memcpy(&v, src, sizeof(v));
    r = (unsigned short)(((v >> 8) & 0xffU) | ((v & 0xffU) << 8));
    memcpy(dst, &r, sizeof(r));
#endif
    return 0;
}

int SHC_CDECL copy_path_string(char *dst, const char *src)
{
    short i;

    i = 0;
    while ((dst[i] = src[i]) != '\0') {
        i++;
    }
    // The loop has copied the NUL. The originals store it again. Without the
    // store, VC4.1 emits 41 bytes instead of 48, and 21 of VC6's 46 bytes
    // differ.
    dst[i] = '\0';
    return 0;
}

#if SHC_VC4 && SHC_RELEASE == 5028
// VC4.1 builds R28's original only with the two bounds in one struct and the
// second loop's test written length first. With the plain locals below, it
// keeps trail in DX and valid in CX, where the original has CX and DX. It
// enters the second loop on CMP EAX,EDI and JGE, where the original has
// CMP EDI,EAX and JLE. No count of names settles it.
int SHC_CDECL validate_basename_chars(const char *path, int len)
{
    int i;
    struct {
        int last_backslash;
        int length;
    } scan;
    short trail = 0;
    short valid = 1;

    scan.length = len;
    scan.last_backslash = 0;
    for (i = 0; i < scan.length; i++) {
        if (trail == 1) {
            trail = 0;
        } else if ((g_mbctype_table[(unsigned char)path[i] + 1] &
                    SHCFRT_MBCTYPE_LEAD) != 0) {
            trail = 1;
        } else if (path[i] == '\\') {
            scan.last_backslash = i;
        }
    }
    for (i = scan.last_backslash; scan.length > i; i++) {
        if ((unsigned char)path[i] > 0x80 || path[i] == ' ' || path[i] == '-') {
            valid = 0;
        }
    }
    return (int)valid;
}
#else
#if SHC_RELEASE >= 5031
int SHC_CDECL validate_basename_chars(char *path, int len, char **invalid)
#else
int SHC_CDECL validate_basename_chars(const char *path, int len)
#endif
{
    int i;
    int last_backslash;
    short valid;
    short trail;

    trail = 0;
    last_backslash = 0;
    valid = 1;
    for (i = 0; i < len; i++) {
        if (trail == 1) {
            trail = 0;
        } else if ((g_mbctype_table[(unsigned char)path[i] + 1] &
                    SHCFRT_MBCTYPE_LEAD) != 0) {
            trail = 1;
        } else if (path[i] == '\\') {
            last_backslash = i;
        }
    }
#if SHC_RELEASE >= 5031
    for (i = last_backslash; i < len && valid != 0; i++) {
#else
    for (i = last_backslash; i < len; i++) {
#endif
        if ((unsigned char)path[i] > 0x80 || path[i] == ' ' || path[i] == '-') {
            valid = 0;
#if SHC_RELEASE >= 5031
            if (invalid != 0) {
                *invalid = &path[i];
            }
#endif
        }
    }
    return (int)valid;
}
#endif

const char *SHC_CDECL find_substring(const char *haystack, const char *needle)
{
    int hlen;
    int nlen;
    int limit;
    int i;

    nlen = (int)strlen(needle);
    hlen = (int)strlen(haystack);
    limit = hlen - nlen + 1;
    // VC6 builds the originals of R04 and later only from the unsigned test,
    // which gives JBE. From nlen != 0 it gives JE. VC4.1 builds its
    // originals from either.
    if (limit > 0 && (unsigned int)nlen > 0U) {
        for (i = 0; i < limit; i++) {
            if (memcmp(haystack + i, needle, (unsigned int)nlen) == 0) {
                return haystack + i;
            }
        }
    }
    return 0;
}
