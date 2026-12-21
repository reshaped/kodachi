// The location counter, which each statement moves past its bytes.
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_statement.h"

void SHC_CDECL advance_location(void)
{
    int carry;
    asmsh_section *section;

    if (g_statement_size.high || g_statement_size.low) {
        carry = add_location(&LOCATION, &g_statement_size);
        if (carry && (signed char)g_pass == 2) {
            if (LOCATION.high != 1 || LOCATION.low) {
                report_error(ASMSH_LOCATION_COUNTER_OVERFLOW, NULL);
            } else {
                // R10's original stores g_section and loads it back. VC4.0
                // at /Od builds that only through this local.
                section = g_section;
                if (!section->base.low) {
                    report_error(ASMSH_LOCATION_COUNTER_OVERFLOW, NULL);
                }
            }
        }
    }
}

int SHC_CDECL add_location(asmsh_value *left, const asmsh_value *right)
{
    int original[4];
    int overflow[4];
    int increment[4];
    unsigned int *dst = &left->high;
    int status;
    unsigned int output[4];

#if SHC_VC4
    // The originals mask each high half after its shift, and read each low
    // word through left or right moved onto it. VC4.0 builds both only
    // from this arm, and at /O2 keeps a mask only after a signed shift.
    // From the other arm it leaves out the masks and reads the low words
    // at an offset of 4.
    original[0] = ((int)left->high >> 16) & 0xffff;
    original[1] = left->high & 0xffff;
    left = (asmsh_value *)&left->low;
    original[2] = ((int)*(unsigned int *)left >> 16) & 0xffff;
    original[3] = *(unsigned int *)left & 0xffff;
    increment[0] = ((int)right->high >> 16) & 0xffff;
    increment[1] = right->high & 0xffff;
    right = (const asmsh_value *)&right->low;
    increment[2] = ((int)*(const unsigned int *)right >> 16) & 0xffff;
    increment[3] = *(const unsigned int *)right & 0xffff;
#else
    original[0] = left->high >> 16;
    original[1] = left->high & 0xffff;
    original[2] = left->low >> 16;
    original[3] = left->low & 0xffff;
    increment[0] = right->high >> 16;
    increment[1] = right->high & 0xffff;
    increment[2] = right->low >> 16;
    increment[3] = right->low & 0xffff;
#endif
    output[3] = original[3] + increment[3];
    if (output[3] & 0xffff0000) {
        overflow[3] = 1;
    } else {
        overflow[3] = 0;
    }
    output[2] = increment[2] + original[2] + overflow[3];
    if (output[2] & 0xffff0000) {
        overflow[2] = 1;
    } else {
        overflow[2] = 0;
    }
    output[1] = increment[1] + original[1] + overflow[2];
    if (output[1] & 0xffff0000) {
        overflow[1] = 1;
    } else {
        overflow[1] = 0;
    }
    output[0] = increment[0] + original[0] + (unsigned int)overflow[1];
    // Nothing reads overflow[0], but the originals compute it.
    if (output[0] & 0xffff0000) {
        overflow[0] = 1;
    } else {
        overflow[0] = 0;
    }
    if (*dst || overflow[2]) {
        status = 1;
    } else {
        status = 0;
    }
    *dst = output[0] << 16;
    *dst |= output[1] & 0xffff;
    dst = &((asmsh_value *)dst)->low;
    *dst = output[2] << 16;
    *dst |= output[3] & 0xffff;
    return status;
}
