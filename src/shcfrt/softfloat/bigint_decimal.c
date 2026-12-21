// Add a literal's next decimal digit into its 8-byte significand.
#include "shcfrt_crt.h"
#include "shcfrt_fp.h"

void SHC_CDECL bigint_mul10_add(unsigned char *accum, int digit, int idx)
{
    unsigned char tmp[16];
    // VC4.1 builds R03's original only with dst_slice declared first, and the
    // others' only with it last. In the other order, it gives the two slices
    // each other's registers, and 16 of R03's 145 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5103
    unsigned char *dst_slice;
    int width;
    unsigned char *tmp_slice;
#else
    int width;
    unsigned char *tmp_slice;
    unsigned char *dst_slice;
#endif
    unsigned short carry;
    unsigned short pos;
    unsigned short sum;

    width = ((idx + 1) / 5) * 2 + 2;
    tmp_slice = &tmp[8] - width;
    dst_slice = &accum[8] - width;
    c_memmove(tmp_slice, dst_slice, (unsigned int)width);
    // Multiply the active low slice by 10 as ((slice << 2) + slice) << 1.
    bigint_shl_bits(tmp_slice, width, 2);
    bigint_add(dst_slice, tmp_slice, width);
    bigint_shl1(dst_slice, width);
    if (digit != 0) {
        carry = 0;
        pos = 7;
        do {
            sum = (unsigned short)((unsigned short)accum[pos] +
                                   (unsigned short)digit + carry);
            accum[pos] = (unsigned char)sum;
            if (sum >= 0x100) {
                carry = 1;
                digit = 0;
                pos--;
            } else {
                break;
            }
        } while (carry != 0);
    }
}
