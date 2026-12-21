// Resolve the "$$nnn" that demangle_function_args writes in a function
// type's place.
#include "shcasm_demangle.h"

// The bytes of a tag's "$$", and of its index.
#define SHCASM_DM_SAVED_MARK_LEN 2
#define SHCASM_DM_SAVED_DIGITS 3

short SHC_CDECL resolve_saved_type(const char *src, char *dst,
                                   int *consumed_out)
{
    unsigned char digits[SHCASM_DM_INDEX_SIZE];
    int digit_len;
    int idx;
    unsigned int width;

    // width never changes, so neither the memcpy's bound nor the test of width
    // against sizeof(digits) acts. VC6, R04 to R13, builds the original only
    // with the bound and with src stepped. With either dropped, it stores the
    // first two digits before it reads the third. VC4.1, R26 to R03, builds the
    // original only with the test. Without it, VC4.1 pushes parse_decimal_len's
    // arguments from ECX, EDX and EAX, not EAX, ECX and EDX.
    src += SHCASM_DM_SAVED_MARK_LEN;
    width = SHCASM_DM_SAVED_DIGITS;
    memcpy(digits, src, width < sizeof(digits) ? width : sizeof(digits));
    if (width >= sizeof(digits)) {
        return -1;
    }
    digits[width] = '\0';
    parse_decimal_len(digits, &idx, &digit_len);
    if (g_saved_types[idx].kind == 0) {
        return -1;
    }
    strcpy(dst, g_saved_types[idx].text);
    *consumed_out = (int)width + SHCASM_DM_SAVED_MARK_LEN;
    return 0;
}
