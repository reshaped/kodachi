// Unit tests for SHCFRT's byte-order and overlap primitives, 64-bit decimal
// rounding arithmetic, Shift-JIS and EUC-JP character classification, IEEE-754
// and integer constant folding, and fixed-capacity AST node pool.
#include "shcfrt_ast.h"
#include "shcfrt_crt.h"
#include "shcfrt_fp.h"
#include "shcfrt_lexer.h"
#include "shcfrt_request.h"

#include <assert.h>
#include <string.h>

static int s_oom_calls;

static void SHC_CDECL count_ast_oom(void)
{
    ++s_oom_calls;
}

// c_memmove must handle overlap in either direction, whereas copy_dwords takes
// src first and always copies forward one byte at a time.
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

// Unaligned in-place byte swaps must reverse two or four bytes without
// disturbing either neighboring byte.
static void check_byte_order(void)
{
    unsigned char data[] = {1, 0x80, 2, 3, 0xff, 4};
    static const unsigned char expected[] = {1, 0xff, 3, 0x80, 2, 4};

    assert(bswap32_to_ptr(data + 1, data + 1) == 0);
    assert(bswap16_to_ptr(data + 3, data + 3) == 0);
    assert(memcmp(data, expected, sizeof(data)) == 0);
}

// (2^64 - 1)^2 propagates a carry through every interior byte, and a rounding
// point at bit 8 exercises every tie-to-even and carry out of byte 0.
static void check_product_and_rounding(void)
{
    unsigned char operand[8];
    unsigned char result[16];
    unsigned char value[2];
    static const unsigned char expected[] = {
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xfe, 0, 0, 0, 0, 0, 0, 0, 1};
    int whole;
    int fraction;
    int nearest;
    int carry;

    memset(operand, 0xff, sizeof(operand));
    bigint_mul8x8(operand, operand, result);
    assert(memcmp(result, expected, sizeof(result)) == 0);

    for (whole = 0; whole < 256; ++whole) {
        for (fraction = 0; fraction < 256; ++fraction) {
            nearest = whole;
            if (fraction > 128 || (fraction == 128 && (whole & 1))) {
                ++nearest;
            }
            value[0] = (unsigned char)whole;
            value[1] = (unsigned char)fraction;
            fp_set_sticky_bit(value, 2, 10);
            carry = bigint_round_even(value, 8);
            assert(value[0] == (nearest & 0xff));
            assert(carry == (nearest >> 8));
        }
    }
}

// Half-width katakana and selected Shift-JIS and EUC-JP lead bytes take a
// single listing column; Shift-JIS kanji converts to two EUC-JP high bytes.
static void check_encoding(void)
{
    unsigned char sjis_kanji[] = {0x88, 0x9f, 0};
    unsigned char euc_out[4];

    g_cmn_info->input_encoding = SHCFRT_ENCODING_SJIS;
    assert(is_mb_lead_char(0xa0) == 0x80);
    assert(get_mb_char_bytes(0xa0) == 1);
    assert(get_mb_char_bytes(0xdf) == 1);
    assert(get_mb_char_bytes(0xe0) == 2);
    assert(get_mb_char_bytes(0x85) == 2);
    assert(get_mb_char_columns("\x85\x40") == 1);
    assert(get_mb_char_columns("\x86\x9e") == 1);
    assert(get_mb_char_columns("\x86\x9f") == 2);
    assert(convert_sjis_to_euc(euc_out, sjis_kanji, 2, 1, 1) == 2);
    assert(euc_out[0] == 0xb0 && euc_out[1] == 0xa1);

    g_cmn_info->input_encoding = SHCFRT_ENCODING_EUC;
    assert(is_mb_lead_char(0xa0) == 1);
    assert(get_mb_char_bytes(0x8e) == 2);
    assert(get_mb_char_columns("\x8e\xa1") == 1);
    assert(get_mb_char_bytes(0x8f) == 3);
    assert(get_mb_char_columns("\x8f\xa1\xa1") == 2);
}

// Exercise IEEE-754 single and double constant folders, canonical NaN output,
// denormal rounding carry flush in pack_round_float, and integer fold edge
// cases (division by zero and negative shift counts).
static void check_constant_folding(void)
{
    unsigned int f_a = 0x3fc00000U; // 1.5f
    unsigned int f_b = 0x40100000U; // 2.25f
    unsigned int f_zero = 0x00000000U;
    unsigned int f_neg_zero = 0x80000000U;
    unsigned int f_out = 0;
    unsigned int d_a[2] = {0x3ff80000U, 0x00000000U}; // 1.5
    unsigned int d_b[2] = {0xc0040000U, 0x00000000U}; // -2.5
    unsigned int d_out[2] = {0, 0};
    int denorm_mant[2] = {0x00ffffff, 0};
    int lhs = -16;
    int zero = 0;
    int neg_shift = -1;
    int i_out = 99;

    g_cmn_info->cpu = SHCFRT_CPU_SH2;
    g_cmn_info->fpu_flags = 0;

    assert(fold_add_float(&f_a, &f_b, &f_out) == SHCFRT_FP_STATUS_OK);
    assert(f_out == 0x40700000U); // 3.75f

    assert(fold_mul_double(d_a, d_b, d_out) == SHCFRT_FP_STATUS_OK);
    assert(d_out[0] == 0xc00e0000U && d_out[1] == 0x00000000U); // -3.75

    assert(fold_div_float(&f_a, &f_zero, &f_out) == SHCFRT_FP_STATUS_DIV_ZERO);
    assert(f_out == 0x7f800000U);

    assert(fold_div_float(&f_zero, &f_zero, &f_out) ==
           SHCFRT_FP_STATUS_INVALID);
    assert(f_out == 0x7f800001U);

    assert(compare_float_constants(&f_zero, &f_neg_zero) ==
           SHCFRT_FP_CMP_EQUAL);
    assert(compare_float_constants(&f_out, &f_zero) == SHCFRT_FP_CMP_NAN);

    // A normalized mantissa at exp == 0 (halfway between the largest denormal
    // and FLT_MIN) shifts to 0x007fffff:0x80000000, rounds to 0x00800000
    // without raising exp, and masks bit 23 to +0.0 with status OK.
    assert(pack_round_float(0, 0, denorm_mant, &f_out) == SHCFRT_FP_STATUS_OK);
    assert(f_out == 0x00000000U);

    assert(fold_int_div(&lhs, &zero, &i_out) == SHCFRT_FP_STATUS_INT_DIV_ZERO);
    assert(i_out == 0);

    assert(fold_shr_signed(&lhs, &neg_shift, &i_out) == SHCFRT_FP_STATUS_OK);
    assert(i_out == -1);
}

// A 3-node AST pool reserves its third node as a permanent tail sentinel, so
// two allocations succeed and the third triggers the OOM callback.
static void check_ast_pool(void)
{
    shcfrt_expr *root;
    shcfrt_expr *child;

    s_oom_calls = 0;
    assert(ast_pool_init((short)sizeof(shcfrt_expr), 3) == 0);
    assert(ast_set_oom_handler(count_ast_oom) == 0);

    root = ast_pool_alloc_node(AST_BLOCK);
    child = ast_pool_alloc_node(AST_RETURN);
    assert(root != 0 && child != 0);
    assert(s_oom_calls == 0);
    assert(ast_pool_alloc_node(AST_EMPTY_STMT) == 0);
    assert(s_oom_calls == 1);

    assert(ast_append_child(root, child) == 0);
    assert(ast_count_children(root) == 1);
    assert(ast_child_index(child) == 1);
    assert(ast_last_child(root) == child);
    assert(ast_prev_sibling(child) == 0);

    ast_delete_subtree(root);
    assert(ast_pool_term() == 0);
}

int main(void)
{
    shc_cmn_info request;

    memset(&request, 0, sizeof(request));
    g_cmn_info = &request;
    g_installed_cmn_info = &request;
    g_debug_flags = 0;

    check_overlap();
    check_byte_order();
    check_product_and_rounding();
    check_encoding();
    check_constant_folding();
    check_ast_pool();
    return 0;
}
