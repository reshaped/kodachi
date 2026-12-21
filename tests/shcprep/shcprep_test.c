// Byte operations shared by token scans, record writers and the decimal
// converters. The column tests need only the request's encoding byte.
#include "shc_cmn_options.h"
#include "shcprep_driver.h"
#include "shcprep_fp.h"
#include "shcprep_memory.h"
#include "shcprep_source.h"

#include <assert.h>
#include <string.h>

static shc_cmn_info request;
shc_cmn_info *g_cmn_info = &request;

// The scanner needs a move in either direction. The four-byte copy
// always goes forward, even into the still unread part of its source.
static void check_overlap(void)
{
    char data[] = "0123456789";
    static const char cleared[10] = {'0', 0, 0, 0, 0, 0, 0, 0, 0, '1'};

    assert(c_memmove(data + 2, data, 8) == data + 2);
    assert(strcmp(data, "0101234567") == 0);
    c_memmove(data, data + 2, 8);
    assert(strcmp(data, "0123456767") == 0);
    copy_dwords(data, data + 2, 2);
    assert(strcmp(data, "0101010101") == 0);
    zero_dwords(data + 1, 2);
    assert(memcmp(data, cleared, sizeof(cleared)) == 0);
}

// Some byte swaps in a product start at odd offsets. The temporary
// short used for one pair must not disturb either neighbor.
static void check_byte_order(void)
{
    unsigned char data[] = {1, 0x80, 2, 3, 0xff, 4};
    static const unsigned char expected[] = {1, 0xff, 3, 0x80, 2, 4};

    assert(bswap32_to_ptr(data + 1, data + 1) == 0);
    assert(bswap16_to_ptr(data + 3, data + 3) == 0);
    assert(memcmp(data, expected, sizeof(data)) == 0);
}

// (2^64 - 1)^2 has a carry through every interior byte.
static void check_product(void)
{
    unsigned char operand[8];
    unsigned char result[16];
    static const unsigned char expected[] = {
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xfe, 0, 0, 0, 0, 0, 0, 0, 1};

    memset(operand, 0xff, sizeof(operand));
    bigint_mul8x8(operand, operand, result);
    assert(memcmp(result, expected, sizeof(result)) == 0);
}

// With the rounding point between two bytes the second byte gives
// the exact fraction in 256ths. Test every tie and every carry.
static void check_rounding(void)
{
    unsigned char value[2];
    int whole;
    int fraction;
    int nearest;
    int carry;

    for (whole = 0; whole < 256; ++whole) {
        for (fraction = 0; fraction < 256; ++fraction) {
            nearest = whole;
            if (fraction > 128 || (fraction == 128 && (whole & 1))) {
                ++nearest;
            }
            value[0] = (unsigned char)whole;
            value[1] = (unsigned char)fraction;
            bigint_set_sticky_bit(value, 2, 10);
            carry = bigint_round_even(value, 8);
            assert(value[0] == (nearest & 0xff));
            assert(carry == (nearest >> 8));
        }
    }
}

// The lead-byte test can be true for a one-byte character. The listing
// also gives selected two-byte characters a single column.
static void check_encoding(void)
{
    request.input_encoding = SHC_ENCODING_SHIFT_JIS;
    assert(is_mb_lead_char(0xa0) == 0x80);
    assert(get_mb_char_bytes(0xa0) == 1);
    assert(get_mb_char_bytes(0xdf) == 1);
    assert(get_mb_char_bytes(0xe0) == 2);
    assert(get_mb_char_bytes(0x85) == 2);
    assert(get_mb_char_columns("\x85\x40") == 1);
    assert(get_mb_char_columns("\x86\x9e") == 1);
    assert(get_mb_char_columns("\x86\x9f") == 2);

    request.input_encoding = SHC_ENCODING_EUC;
    assert(is_mb_lead_char(0xa0) == 1);
    assert(get_mb_char_bytes(0x8e) == 2);
    assert(get_mb_char_columns("\x8e\xa1") == 1);
    assert(get_mb_char_bytes(0x8f) == 3);
    assert(get_mb_char_columns("\x8f\xa1\xa1") == 2);
}

int main(void)
{
    check_overlap();
    check_byte_order();
    check_product();
    check_rounding();
    check_encoding();
    return 0;
}
