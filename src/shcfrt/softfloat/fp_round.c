// Round a big-endian integer to nearest even at any bit.
#include "shcfrt_fp.h"

int SHC_CDECL bigint_round_even(unsigned char *buf, int bit_pos)
{
    unsigned char *round_byte;
    unsigned char *lsb_byte;
    unsigned char round_mask;
    unsigned char guard_mask;
    unsigned char sticky_mask;
    unsigned char lsb_mask;
    int round_up;
    int pos;

    round_up = 0;
    pos = bit_pos;
    round_byte = buf + pos / 8;
    round_mask = (unsigned char)(0x80 >> (pos % 8));
    guard_mask = (unsigned char)(round_mask >> 1);
    sticky_mask = (unsigned char)(guard_mask >> 1);
    pos--;
    lsb_byte = buf + pos / 8;
    lsb_mask = (unsigned char)(0x80 >> (pos % 8));
    if ((*round_byte & round_mask) != 0) {
        if ((*round_byte & guard_mask) != 0 ||
            (*round_byte & sticky_mask) != 0 || (*lsb_byte & lsb_mask) != 0) {
            round_up = 1;
        }
    }
    if (round_up == 1) {
#if !defined(_MSC_VER)
        while (lsb_byte >= buf && (*lsb_byte & lsb_mask) != 0) {
#else
        // On carry out of buf[0], Windows reads buf[-1] in the loop test
        // before breaking on lsb_byte < buf.
        while ((*lsb_byte & lsb_mask) != 0) {
            if (lsb_byte < buf) {
                break;
            }
#endif
            *lsb_byte &= (unsigned char)~lsb_mask;
            lsb_mask <<= 1;
            if (lsb_mask == 0) {
                lsb_byte--;
                lsb_mask = 1;
            }
        }
        if (lsb_byte >= buf) {
            *lsb_byte |= lsb_mask;
        } else {
            return 1;
        }
    }
    return 0;
}
