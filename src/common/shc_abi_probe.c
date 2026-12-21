#include "shc_abi.h"

unsigned int SHC_CDECL shc_abi_fingerprint(void)
{
    unsigned int bits;
    const unsigned int endian_word = 0x01020304U;
    const unsigned char *endian_bytes = (const unsigned char *)&endian_word;

    bits = 0U;
    if ((char)0xffU < 0) {
        bits |= 1U << 0;
    }
    if (sizeof(void *) == SHC_PTR_WIDTH) {
        bits |= 1U << 1;
    }
    if (sizeof(int) == 4U) {
        bits |= 1U << 2;
    }
    if (sizeof(short) == 2U) {
        bits |= 1U << 3;
    }
    if (sizeof(shc_abi_enum_probe) == 4U) {
        bits |= 1U << 4;
    }
    if (sizeof(struct shc_abi_pack_probe_a) == 8U &&
        sizeof(struct shc_abi_pack_probe_b) == 16U) {
        bits |= 1U << 5;
    }
    if (endian_bytes[0] == 0x04U) {
        bits |= 1U << 6;
    }
    return bits;
}

const char *SHC_CDECL shc_abi_identifier(void)
{
    return SHC_ABI_IDENTIFIER;
}
