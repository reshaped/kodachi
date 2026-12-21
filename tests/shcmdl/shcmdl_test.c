// Unit tests for SHCMDL's IEEE-754 single and double soft-float packers,
// constant folders and conversions, signed and unsigned integer folders,
// power-of-two helpers, dataflow bitset primitives, and constant arithmetic
// overflow checks.
#include <assert.h>
#include <limits.h>
#include <string.h>

#include "shcmdl_dataflow.h"
#include "shcmdl_fp.h"
#include "shcmdl_loop.h"
#include "shcmdl_request.h"
#include "shcmdl_tree.h"

// Exercise pack_round_float, pack_round_double, fold_add_float,
// fold_mul_double, convert_float_to_int, and convert_uint_to_double, including
// signed-zero normalization, the max-subnormal carry-to-zero defect, and the
// R26+ SH-4 double flush-to-zero gate.
static void check_soft_float(void)
{
    int mant_f[2];
    int mant_d[3];
    unsigned int f_a;
    unsigned int f_b;
    unsigned int f_out;
    unsigned int d_a[2];
    unsigned int d_b[2];
    unsigned int d_out[2];
    unsigned int u_val;
    unsigned int i_bits;

    g_cmn_info->cpu = SHCMDL_CPU_SH2;
    g_cmn_info->fpu_flags = 0;

    // Zero significand words normalize to +0.0 regardless of the sign bit.
    mant_f[0] = 0;
    mant_f[1] = 0;
    f_out = 0xffffffffU;
    assert(pack_round_float(0x80000000U, 0, mant_f, &f_out) == 0);
    assert(f_out == 0x00000000U);

    mant_d[0] = 0;
    mant_d[1] = 0;
    mant_d[2] = 0;
    d_out[0] = 0xffffffffU;
    d_out[1] = 0xffffffffU;
    assert(pack_round_double(0x80000000U, 0, mant_d, d_out) == 0);
    assert(d_out[0] == 0x00000000U && d_out[1] == 0x00000000U);

    // Round-to-nearest-even carries out of bit 23 and increments exp.
    mant_f[0] = 0x00ffffff;
    mant_f[1] = (int)0x80000000U;
    assert(pack_round_float(0, SINGLE_BIAS, mant_f, &f_out) == 0);
    assert(f_out == 0x40000000U);

    // Overflow to SINGLE_EXP_MAX returns status 2 and packs signed infinity.
    mant_f[0] = SINGLE_LEADING_BIT;
    mant_f[1] = 0;
    assert(pack_round_float(0x80000000U, SINGLE_EXP_MAX, mant_f, &f_out) == 2);
    assert(f_out == 0xff800000U);

    // Subnormal values whose rounding carries into the hidden normal bit keep
    // exp == 0 and mask away the carried bit, producing signed zero.
    mant_f[0] = 0x00ffffff;
    mant_f[1] = 0;
    assert(pack_round_float(0, 0, mant_f, &f_out) == 0);
    assert(f_out == 0x00000000U);

    mant_f[0] = 0x00ffffff;
    mant_f[1] = 0;
    assert(pack_round_float(0x80000000U, 0, mant_f, &f_out) == 0);
    assert(f_out == 0x80000000U);

    mant_d[0] = 0x001fffff;
    mant_d[1] = -1;
    mant_d[2] = 0;
    assert(pack_round_double(0x80000000U, 0, mant_d, d_out) == 0);
    assert(d_out[0] == 0x80000000U && d_out[1] == 0x00000000U);

    // A non-carrying subnormal double stays nonzero on SH-2, and on SH-4 in
    // R10, while R26+ flushes SH-4 subnormal doubles when
    // SHC_FPU_FLUSH_DENORMALS is set.
    g_cmn_info->cpu = SHCMDL_CPU_SH4;
    g_cmn_info->fpu_flags = SHC_FPU_FLUSH_DENORMALS;
    mant_d[0] = DOUBLE_LEADING_BIT;
    mant_d[1] = 0;
    mant_d[2] = 0;
    assert(pack_round_double(0x80000000U, 0, mant_d, d_out) == 0);
#if SHC_RELEASE == 5010
    assert(d_out[0] == 0x80080000U && d_out[1] == 0x00000000U);
#else
    assert(d_out[0] == 0x80000000U && d_out[1] == 0x00000000U);
#endif
    g_cmn_info->cpu = SHCMDL_CPU_SH2;
    g_cmn_info->fpu_flags = 0;

    // fold_add_float: normal sum, mixed-sign zero sum, both-negative zero sum,
    // and exact finite cancellation normalizing to +0.0f.
    f_a = 0x3fc00000U; // 1.5f
    f_b = 0x40100000U; // 2.25f
    assert(fold_add_float(&f_a, &f_b, &f_out) == 0);
    assert(f_out == 0x40700000U); // 3.75f

    f_a = 0x80000000U; // -0.0f
    f_b = 0x00000000U; // +0.0f
    assert(fold_add_float(&f_a, &f_b, &f_out) == 0);
    assert(f_out == 0x00000000U);

    f_b = 0x80000000U; // -0.0f
    assert(fold_add_float(&f_a, &f_b, &f_out) == 0);
    assert(f_out == 0x80000000U);

    f_a = 0xbfc00000U; // -1.5f
    f_b = 0x3fc00000U; // +1.5f
    assert(fold_add_float(&f_a, &f_b, &f_out) == 0);
    assert(f_out == 0x00000000U);

    // fold_mul_double: finite product, signed zero, and infinity * 0 -> NaN.
    d_a[0] = 0x3ff80000U;
    d_a[1] = 0x00000000U; // 1.5
    d_b[0] = 0xc0040000U;
    d_b[1] = 0x00000000U; // -2.5
    assert(fold_mul_double(d_a, d_b, d_out) == 0);
    assert(d_out[0] == 0xc00e0000U && d_out[1] == 0x00000000U);

    d_a[0] = 0x00000000U;
    d_a[1] = 0x00000000U;
    assert(fold_mul_double(d_a, d_b, d_out) == 0);
    assert(d_out[0] == 0x80000000U && d_out[1] == 0x00000000U);

    d_b[0] = DOUBLE_INFINITY_HI;
    d_b[1] = 0x00000000U;
    assert(fold_mul_double(d_a, d_b, d_out) == 1);
    assert(d_out[0] == DOUBLE_NAN_HI && d_out[1] == DOUBLE_NAN_LO);

    // convert_float_to_int and convert_uint_to_double.
    f_a = 0xc22b0000U; // -42.75f
    assert(convert_float_to_int(&f_a, &i_bits) == 0);
    assert((int)i_bits == -42);

    f_a = 0x3f400000U; // 0.75f
    assert(convert_float_to_int(&f_a, &i_bits) == 0);
    assert(i_bits == 0U);

    f_a = SINGLE_INFINITY;
    assert(convert_float_to_int(&f_a, &i_bits) == 1);
    assert(i_bits == 0U);

    u_val = 0U;
    assert(convert_uint_to_double(&u_val, d_out) == 0);
    assert(d_out[0] == 0x00000000U && d_out[1] == 0x00000000U);

    u_val = 0xffffffffU;
    assert(convert_uint_to_double(&u_val, d_out) == 0);
    assert(d_out[0] == 0x41efffffU && d_out[1] == 0xffe00000U);
}

// Exercise fold_int_add, fold_shr_signed, fold_shl_signed, and
// fold_div_unsigned, including 32-bit wraparound, zero divisors, and negative
// shift counts caught by the unsigned >= 32 guard.
static void check_int_folding(void)
{
    int a;
    int b;
    int out;
    unsigned int ua;
    unsigned int ub;
    unsigned int uout;

    a = INT_MAX;
    b = 1;
    assert(fold_int_add(&a, &b, &out) == 0);
    assert(out == INT_MIN);

    a = -16;
    b = 2;
    assert(fold_shr_signed(&a, &b, &out) == 0);
    assert(out == -4);

    b = 32;
    assert(fold_shr_signed(&a, &b, &out) == 0);
    assert(out == -1);

    // Negative shifts satisfy (unsigned int)shift >= 32U before shift < 0.
    b = -1;
    assert(fold_shr_signed(&a, &b, &out) == 0);
    assert(out == -1);

    a = 16;
    assert(fold_shr_signed(&a, &b, &out) == 0);
    assert(out == 0);

    a = 3;
    b = 4;
    assert(fold_shl_signed(&a, &b, &out) == 0);
    assert(out == 48);

    b = -1;
    assert(fold_shl_signed(&a, &b, &out) == 0);
    assert(out == 0);

    b = 32;
    assert(fold_shl_signed(&a, &b, &out) == 0);
    assert(out == 0);

    ua = 0x80000000U;
    ub = 2U;
    assert(fold_div_unsigned(&ua, &ub, &uout) == 0);
    assert(uout == 0x40000000U);

    ub = 0U;
    uout = 99U;
    assert(fold_div_unsigned(&ua, &ub, &uout) == 6);
    assert(uout == 0U);
}

// Exercise power_of_two_index, shift_to_power_of_two, bitset_and, bitset_or,
// bitsets_differ, and check_arith_overflow (including 0 - 0 returning
// FOLD_UNDERFLOW, 0 - INT_MIN returning FOLD_OK, unsigned x + 0 returning
// FOLD_OVERFLOW, and signed 0 << 31 returning FOLD_OVERFLOW).
static void check_bitsets_and_overflow(void)
{
    unsigned int left[REACH_DEF_WORDS];
    unsigned int right[REACH_DEF_WORDS];
    unsigned int out[REACH_DEF_WORDS];
    il_node expr;
    il_node lhs;
    il_node rhs;
    int i;

    assert(shift_to_power_of_two(-1) == 0);
    assert(shift_to_power_of_two(0) == 1);
    assert(shift_to_power_of_two(15) == 32768);
    assert(shift_to_power_of_two(31) == INT_MIN);
    assert(shift_to_power_of_two(32) == 0);

    assert(power_of_two_index(0, 0) == 0);
    assert(power_of_two_index(1, 0) == 1);
    assert(power_of_two_index(8, 1) == 4);
    assert(power_of_two_index(12, 0) == 0);
    assert(power_of_two_index(INT_MIN, 0) == 32);
    assert(power_of_two_index(INT_MIN, 1) == 0);
    assert(power_of_two_index((int)0xc0000000U, 0) == 0);

    for (i = 0; i < REACH_DEF_WORDS; i++) {
        left[i] = 0xf0f0f0f0U;
        right[i] = 0xff00ff00U;
    }
    bitset_and(out, left, right, REACH_DEF_WORDS);
    assert(out[0] == 0xf000f000U && out[REACH_DEF_WORDS - 1] == 0xf000f000U);
    assert(bitsets_differ(out, left, REACH_DEF_WORDS) == 1);

    bitset_or(out, left, right, REACH_DEF_WORDS);
    assert(out[0] == 0xfff0fff0U && out[REACH_DEF_WORDS - 1] == 0xfff0fff0U);
    assert(bitsets_differ(out, out, REACH_DEF_WORDS) == 0);

    right[REACH_DEF_WORDS - 1] = out[REACH_DEF_WORDS - 1] ^ 1U;
    for (i = 0; i < REACH_DEF_WORDS - 1; i++) {
        right[i] = out[i];
    }
    assert(bitsets_differ(out, right, REACH_DEF_WORDS) == 1);
    assert(bitsets_differ(out, right, REACH_DEF_WORDS - 1) == 0);

    memset(&expr, 0, sizeof(expr));
    memset(&lhs, 0, sizeof(lhs));
    memset(&rhs, 0, sizeof(rhs));
    lhs.op = IL_CONST;
    rhs.op = IL_CONST;
    lhs.parent = &expr;
    rhs.parent = &expr;
    lhs.next = &rhs;
    expr.child = &lhs;

    expr.op = IL_ADD;
    expr.type = TY_INT;
    lhs.val = 10;
    rhs.val = 20;
    assert(check_arith_overflow(&expr, 30) == FOLD_OK);

    lhs.val = INT_MAX;
    rhs.val = 1;
    assert(check_arith_overflow(&expr, INT_MIN) == FOLD_OVERFLOW);

    lhs.val = INT_MIN;
    rhs.val = -1;
    assert(check_arith_overflow(&expr, INT_MAX) == FOLD_UNDERFLOW);

    // Signed 0 - 0 classifies s1 == 0 under LEFT_NONPOSITIVE and reports
    // FOLD_UNDERFLOW because result >= 0, whereas 0 - INT_MIN wraps to negative
    // INT_MIN and reports FOLD_OK.
    expr.op = IL_SUB;
    expr.type = TY_INT;
    lhs.val = 0;
    rhs.val = 0;
    assert(check_arith_overflow(&expr, 0) == FOLD_UNDERFLOW);

    lhs.val = 0;
    rhs.val = INT_MIN;
    assert(check_arith_overflow(&expr, INT_MIN) == FOLD_OK);

    // Unsigned x + 0 fails the strict sum > max(u1, u2) test.
    expr.op = IL_ADD;
    expr.type = TY_UINT;
    lhs.val = 5;
    rhs.val = 0;
    assert(check_arith_overflow(&expr, 5) == FOLD_OVERFLOW);

    rhs.val = 3;
    assert(check_arith_overflow(&expr, 8) == FOLD_OK);

    // Signed 0 << 31 rejects shift >= 31 as FOLD_OVERFLOW.
    expr.op = IL_SL;
    expr.type = TY_INT;
    lhs.val = 0;
    rhs.val = 31;
    assert(check_arith_overflow(&expr, 0) == FOLD_OVERFLOW);
}

int main(void)
{
    shc_cmn_info request;

    memset(&request, 0, sizeof(request));
    g_cmn_info = &request;
    g_installed_cmn_info = &request;
    g_debug_flags = 0;

    check_soft_float();
    check_int_folding();
    check_bitsets_and_overflow();
    return 0;
}
