#include <check.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/s21_decimal.h"

#define U32(x) ((uint32_t)(x))
#define CHECK_TRUE(expr) ck_assert_msg((expr), "Failed: %s", #expr)
#define CHECK_INT_EQ(a, b) ck_assert_int_eq((a), (b))
#define CHECK_U32_EQ(a, b) ck_assert_uint_eq((uint32_t)(a), (uint32_t)(b))

#define DEC_MAKE(b0, b1, b2, scale, sign)              \
  (s21_decimal) {                                      \
    {                                                  \
      (int)U32(b0), (int)U32(b1), (int)U32(b2),        \
          (int)((((uint32_t)(scale) & 0xFFu) << 16) |  \
                ((uint32_t)(sign) ? 0x80000000u : 0u)) \
    }                                                  \
  }

#define DEC_ZERO DEC_MAKE(0, 0, 0, 0, 0)

static s21_decimal dec_make_u96(uint32_t lo, uint32_t mid, uint32_t hi,
                                int scale, int sign) {
  s21_decimal d;
  d.bits[0] = (int)lo;
  d.bits[1] = (int)mid;
  d.bits[2] = (int)hi;
  d.bits[3] = (int)((((uint32_t)scale & 0xFF) << 16) |
                    ((uint32_t)sign ? 0x80000000u : 0u));
  return d;
}

static s21_decimal dec_make_i32(int32_t v) {
  int sign = (v < 0);
  uint32_t mag = (uint32_t)(sign ? -(int64_t)v : v);
  return dec_make_u96(mag, 0, 0, 0, sign);
}

static s21_decimal dec_make_mant_i32(int32_t mant, int scale) {
  int sign = (mant < 0);
  uint32_t mag = (uint32_t)(sign ? -(int64_t)mant : mant);
  return dec_make_u96(mag, 0, 0, scale, sign);
}

static int dec_is_zero(s21_decimal d) {
  return (U32(d.bits[0]) | U32(d.bits[1]) | U32(d.bits[2])) == 0u;
}

static void assert_dec_bits_eq(s21_decimal a, s21_decimal b) {
  ck_assert_uint_eq(U32(a.bits[0]), U32(b.bits[0]));
  ck_assert_uint_eq(U32(a.bits[1]), U32(b.bits[1]));
  ck_assert_uint_eq(U32(a.bits[2]), U32(b.bits[2]));
  ck_assert_uint_eq(U32(a.bits[3]), U32(b.bits[3]));
}

static void assert_dec_value_eq_allow_signed_zero(s21_decimal a,
                                                  s21_decimal b) {
  if (dec_is_zero(a) && dec_is_zero(b)) return;
  assert_dec_bits_eq(a, b);
}

static int dec_bits_equal(s21_decimal a, s21_decimal b) {
  return (U32(a.bits[0]) == U32(b.bits[0])) &&
         (U32(a.bits[1]) == U32(b.bits[1])) &&
         (U32(a.bits[2]) == U32(b.bits[2])) &&
         (U32(a.bits[3]) == U32(b.bits[3]));
}

static unsigned dec_get_sign(s21_decimal d) {
  return (U32(d.bits[3]) >> 31) & 1u;
}
static unsigned dec_get_scale(s21_decimal d) {
  return (U32(d.bits[3]) >> 16) & 0xFFu;
}

static int nearly_equal_rel(float a, float b, float rel) {
  float da = fabsf(a - b);
  float m = fmaxf(fabsf(a), fabsf(b));
  if (m < 1.0f) m = 1.0f;
  return da <= rel * m;
}

START_TEST(add_simple_pos) {
  s21_decimal a = dec_make_i32(10), b = dec_make_i32(25), r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(35));
}
END_TEST

START_TEST(add_simple_neg) {
  s21_decimal a = dec_make_i32(-10), b = dec_make_i32(-25), r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-35));
}
END_TEST

START_TEST(add_pos_neg_cancel) {
  s21_decimal a = dec_make_i32(123), b = dec_make_i32(-123), r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  ck_assert_int_eq(dec_is_zero(r), 1);
}
END_TEST

START_TEST(add_diff_scales_1) {
  s21_decimal a = dec_make_mant_i32(12, 1);
  s21_decimal b = dec_make_mant_i32(345, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(465, 2));
}
END_TEST

START_TEST(add_diff_scales_2) {
  s21_decimal a = dec_make_i32(100);
  s21_decimal b = dec_make_mant_i32(1, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(10001, 2));
}
END_TEST

START_TEST(add_with_carry_32bit) {
  s21_decimal a = dec_make_u96(0xFFFFFFFFu, 0u, 0u, 0, 0);
  s21_decimal b = dec_make_i32(1);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  s21_decimal exp = dec_make_u96(0u, 1u, 0u, 0, 0);
  assert_dec_bits_eq(r, exp);
}
END_TEST

START_TEST(add_neg_pos_abs_compare) {
  s21_decimal a = dec_make_i32(-5);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-3));
}
END_TEST

START_TEST(add_pos_neg_abs_compare) {
  s21_decimal a = dec_make_i32(5);
  s21_decimal b = dec_make_i32(-2);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(3));
}
END_TEST

START_TEST(add_zero_left) {
  s21_decimal a = dec_make_i32(0);
  s21_decimal b = dec_make_mant_i32(-1234, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, b);
}
END_TEST

START_TEST(add_zero_right) {
  s21_decimal a = dec_make_mant_i32(999, 1);
  s21_decimal b = dec_make_i32(0);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

START_TEST(sub_simple_pos) {
  s21_decimal a = dec_make_i32(10), b = dec_make_i32(3), r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(7));
}
END_TEST

START_TEST(sub_simple_neg) {
  s21_decimal a = dec_make_i32(-10), b = dec_make_i32(-3), r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-7));
}
END_TEST

START_TEST(sub_cross_sign) {
  s21_decimal a = dec_make_i32(10), b = dec_make_i32(-3), r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(13));
}
END_TEST

START_TEST(sub_cross_sign_2) {
  s21_decimal a = dec_make_i32(-10), b = dec_make_i32(3), r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-13));
}
END_TEST

START_TEST(sub_diff_scales_1) {
  s21_decimal a = dec_make_mant_i32(500, 2);
  s21_decimal b = dec_make_mant_i32(25, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(250, 2));
}
END_TEST

START_TEST(sub_diff_scales_2) {
  s21_decimal a = dec_make_mant_i32(25, 1);
  s21_decimal b = dec_make_mant_i32(500, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(-250, 2));
}
END_TEST

START_TEST(sub_to_zero) {
  s21_decimal a = dec_make_mant_i32(123456, 3);
  s21_decimal b = dec_make_mant_i32(123456, 3);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  ck_assert_int_eq(dec_is_zero(r), 1);
}
END_TEST

START_TEST(sub_borrow_32bit) {
  s21_decimal a = dec_make_u96(0u, 1u, 0u, 0, 0);
  s21_decimal b = dec_make_i32(1);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  s21_decimal exp = dec_make_u96(0xFFFFFFFFu, 0u, 0u, 0, 0);
  assert_dec_bits_eq(r, exp);
}
END_TEST

START_TEST(sub_zero_left) {
  s21_decimal a = dec_make_i32(0);
  s21_decimal b = dec_make_i32(7);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-7));
}
END_TEST

START_TEST(sub_zero_right) {
  s21_decimal a = dec_make_i32(7);
  s21_decimal b = dec_make_i32(0);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

START_TEST(mul_simple) {
  s21_decimal a = dec_make_i32(6), b = dec_make_i32(7), r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(42));
}
END_TEST

START_TEST(mul_sign) {
  s21_decimal a = dec_make_i32(-6), b = dec_make_i32(7), r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-42));
}
END_TEST

START_TEST(mul_both_neg) {
  s21_decimal a = dec_make_i32(-6), b = dec_make_i32(-7), r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(42));
}
END_TEST

START_TEST(mul_scales) {
  s21_decimal a = dec_make_mant_i32(12, 1);
  s21_decimal b = dec_make_mant_i32(34, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(408, 2));
}
END_TEST

START_TEST(mul_by_zero) {
  s21_decimal a = dec_make_mant_i32(12345, 3);
  s21_decimal b = dec_make_i32(0);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  ck_assert_int_eq(dec_is_zero(r), 1);
}
END_TEST

START_TEST(mul_large_fit) {
  s21_decimal a = dec_make_i32(100000);
  s21_decimal b = dec_make_i32(100000);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  s21_decimal exp = dec_make_u96(0x540BE400u, 0x00000002u, 0u, 0, 0);
  assert_dec_bits_eq(r, exp);
}
END_TEST

START_TEST(mul_scale_reduce_to_28) {
  s21_decimal a = dec_make_mant_i32(1, 20);
  s21_decimal b = dec_make_mant_i32(1, 20);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  ck_assert_int_eq(dec_is_zero(r), 1);
}
END_TEST

START_TEST(mul_overflow_pos) {
  s21_decimal a = dec_make_u96(0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0, 0);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 1);
}
END_TEST

START_TEST(mul_overflow_neg) {
  s21_decimal a = dec_make_u96(0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0, 1);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 2);
}
END_TEST

START_TEST(mul_rounding_when_fit) {
  s21_decimal a = dec_make_mant_i32(1, 1);
  s21_decimal b = dec_make_mant_i32(2, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(2, 2));
}
END_TEST

START_TEST(div_simple) {
  s21_decimal a = dec_make_i32(10), b = dec_make_i32(2), r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(5));
}
END_TEST

START_TEST(div_sign) {
  s21_decimal a = dec_make_i32(-10), b = dec_make_i32(2), r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-5));
}
END_TEST

START_TEST(div_both_neg) {
  s21_decimal a = dec_make_i32(-10), b = dec_make_i32(-2), r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(5));
}
END_TEST

START_TEST(div_by_zero) {
  s21_decimal a = dec_make_i32(10), b = dec_make_i32(0), r;
  ck_assert_int_eq(s21_div(a, b, &r), 3);
}
END_TEST

START_TEST(div_zero_num) {
  s21_decimal a = dec_make_i32(0), b = dec_make_i32(7), r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  ck_assert_int_eq(dec_is_zero(r), 1);
}
END_TEST

START_TEST(div_fraction_1) {
  s21_decimal a = dec_make_i32(1);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(5, 1));
}
END_TEST

START_TEST(div_fraction_2) {
  s21_decimal a = dec_make_i32(1);
  s21_decimal b = dec_make_i32(4);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(25, 2));
}
END_TEST

START_TEST(div_scale_diff) {
  s21_decimal a = dec_make_mant_i32(1234, 2);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(617, 2));
}
END_TEST

START_TEST(div_rounding_to_28) {
  s21_decimal a = dec_make_i32(1), b = dec_make_i32(3), r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  int scale = ((uint32_t)r.bits[3] >> 16) & 0xFFu;
  ck_assert_int_eq(scale, 28);
  ck_assert_int_ne(r.bits[0] | r.bits[1] | r.bits[2], 0);
}
END_TEST

START_TEST(div_large_integer) {
  s21_decimal a = dec_make_u96(0x540BE400u, 0x00000002u, 0u, 0, 0);
  s21_decimal b = dec_make_i32(10);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  s21_decimal exp = dec_make_u96(1000000000u, 0u, 0u, 0, 0);
  assert_dec_bits_eq(r, exp);
}
END_TEST

START_TEST(reg_add_round_bankers_when_reduce) {
  s21_decimal a = dec_make_mant_i32(999999999, 1);
  s21_decimal b = dec_make_mant_i32(999999999, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(1999999998, 1));
}
END_TEST

START_TEST(reg_sub_scale_kept) {
  s21_decimal a = dec_make_mant_i32(1000, 2);
  s21_decimal b = dec_make_mant_i32(1, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(999, 2));
}
END_TEST

START_TEST(reg_mul_scale_sum) {
  s21_decimal a = dec_make_mant_i32(250, 2);
  s21_decimal b = dec_make_mant_i32(400, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(100000, 4));
}
END_TEST

START_TEST(reg_div_exact) {
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(4);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(25, 1));
}
END_TEST

START_TEST(reg_div_scale_inputs) {
  s21_decimal a = dec_make_mant_i32(100, 2);
  s21_decimal b = dec_make_mant_i32(20, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(5, 1));
}
END_TEST

START_TEST(reg_add_commutative_small) {
  s21_decimal a = dec_make_mant_i32(123, 1);
  s21_decimal b = dec_make_mant_i32(-77, 1);
  s21_decimal r1, r2;
  ck_assert_int_eq(s21_add(a, b, &r1), 0);
  ck_assert_int_eq(s21_add(b, a, &r2), 0);
  assert_dec_value_eq_allow_signed_zero(r1, r2);
}
END_TEST

START_TEST(reg_sub_anti_commutative_small) {
  s21_decimal a = dec_make_i32(9);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r1, r2;
  ck_assert_int_eq(s21_sub(a, b, &r1), 0);
  ck_assert_int_eq(s21_sub(b, a, &r2), 0);
  assert_dec_bits_eq(r1, dec_make_i32(7));
  assert_dec_bits_eq(r2, dec_make_i32(-7));
}
END_TEST

START_TEST(reg_mul_by_one) {
  s21_decimal a = dec_make_mant_i32(-12345, 3);
  s21_decimal one = dec_make_i32(1);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, one, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

START_TEST(reg_div_by_one) {
  s21_decimal a = dec_make_mant_i32(777, 2);
  s21_decimal one = dec_make_i32(1);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, one, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

START_TEST(is_less_simple) {
  s21_decimal a = dec_make_i32(5), b = dec_make_i32(10);
  ck_assert_int_eq(s21_is_less(a, b), 1);
  ck_assert_int_eq(s21_is_less(b, a), 0);
}
END_TEST

START_TEST(is_less_neg) {
  s21_decimal a = dec_make_i32(-10), b = dec_make_i32(-5);
  ck_assert_int_eq(s21_is_less(a, b), 1);
}
END_TEST

START_TEST(is_less_diff_scale) {
  s21_decimal a = dec_make_mant_i32(12, 1);
  s21_decimal b = dec_make_mant_i32(13, 1);
  ck_assert_int_eq(s21_is_less(a, b), 1);
}
END_TEST

START_TEST(is_less_normalization) {
  s21_decimal a = dec_make_mant_i32(120, 2);
  s21_decimal b = dec_make_mant_i32(121, 2);
  ck_assert_int_eq(s21_is_less(a, b), 1);
}
END_TEST

START_TEST(is_less_equal_val) {
  s21_decimal a = dec_make_i32(5), b = dec_make_i32(5);
  ck_assert_int_eq(s21_is_less(a, b), 0);
}
END_TEST

START_TEST(is_less_or_equal_true) {
  s21_decimal a = dec_make_i32(5), b = dec_make_i32(10);
  ck_assert_int_eq(s21_is_less_or_equal(a, b), 1);
}
END_TEST

START_TEST(is_less_or_equal_same) {
  s21_decimal a = dec_make_i32(10), b = dec_make_i32(10);
  ck_assert_int_eq(s21_is_less_or_equal(a, b), 1);
}
END_TEST

START_TEST(is_greater_simple) {
  s21_decimal a = dec_make_i32(10), b = dec_make_i32(5);
  ck_assert_int_eq(s21_is_greater(a, b), 1);
}
END_TEST

START_TEST(is_greater_neg) {
  s21_decimal a = dec_make_i32(-5), b = dec_make_i32(-10);
  ck_assert_int_eq(s21_is_greater(a, b), 1);
}
END_TEST

START_TEST(is_greater_or_equal_true) {
  s21_decimal a = dec_make_i32(10), b = dec_make_i32(5);
  ck_assert_int_eq(s21_is_greater_or_equal(a, b), 1);
}
END_TEST

START_TEST(is_greater_or_equal_same) {
  s21_decimal a = dec_make_i32(7), b = dec_make_i32(7);
  ck_assert_int_eq(s21_is_greater_or_equal(a, b), 1);
}
END_TEST

START_TEST(is_equal_simple) {
  s21_decimal a = dec_make_i32(123), b = dec_make_i32(123);
  ck_assert_int_eq(s21_is_equal(a, b), 1);
}
END_TEST

START_TEST(is_equal_diff_scale) {
  s21_decimal a = dec_make_mant_i32(12, 1);
  s21_decimal b = dec_make_mant_i32(120, 2);
  ck_assert_int_eq(s21_is_equal(a, b), 1);
}
END_TEST

START_TEST(is_equal_zeros) {
  s21_decimal a = dec_make_i32(0), b = dec_make_i32(0);
  b.bits[3] |= 0x80000000;
  ck_assert_int_eq(s21_is_equal(a, b), 1);
}
END_TEST

START_TEST(is_not_equal_true) {
  s21_decimal a = dec_make_i32(10), b = dec_make_i32(20);
  ck_assert_int_eq(s21_is_not_equal(a, b), 1);
}
END_TEST

START_TEST(is_not_equal_false) {
  s21_decimal a = dec_make_i32(5), b = dec_make_i32(5);
  ck_assert_int_eq(s21_is_not_equal(a, b), 0);
}
END_TEST

START_TEST(floor_pos_int) {
  s21_decimal a = dec_make_i32(123), r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

START_TEST(floor_pos_frac) {
  s21_decimal a = dec_make_mant_i32(1234, 2), r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(12));
}
END_TEST

START_TEST(floor_neg_int) {
  s21_decimal a = dec_make_i32(-123), r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

START_TEST(floor_neg_frac_1) {
  s21_decimal a = dec_make_mant_i32(-1234, 2), r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-13));
}
END_TEST

START_TEST(floor_neg_frac_2) {
  s21_decimal a = dec_make_mant_i32(-2, 1), r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-1));
}
END_TEST

START_TEST(floor_pos_small) {
  s21_decimal a = dec_make_mant_i32(9, 1), r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  ck_assert_int_eq(dec_is_zero(r), 1);
}
END_TEST

START_TEST(floor_zero) {
  s21_decimal a = dec_make_i32(0), r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  ck_assert_int_eq(dec_is_zero(r), 1);
}
END_TEST

START_TEST(round_pos_half_down_bankers) {
  s21_decimal a = dec_make_mant_i32(25, 1), r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(3));
}
END_TEST

START_TEST(round_pos_half_up_bankers) {
  s21_decimal a = dec_make_mant_i32(35, 1), r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(4));
}
END_TEST

START_TEST(round_pos_normal_up) {
  s21_decimal a = dec_make_mant_i32(26, 1), r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(3));
}
END_TEST

START_TEST(round_pos_normal_down) {
  s21_decimal a = dec_make_mant_i32(24, 1), r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(2));
}
END_TEST

START_TEST(round_neg_half_bankers_1) {
  s21_decimal a = dec_make_mant_i32(-25, 1), r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-3));
}
END_TEST

START_TEST(round_neg_half_bankers_2) {
  s21_decimal a = dec_make_mant_i32(-35, 1), r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-4));
}
END_TEST

START_TEST(round_many_decimals) {
  s21_decimal a = dec_make_mant_i32(125000, 4), r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(13));
}
END_TEST

START_TEST(round_many_decimals_up) {
  s21_decimal a = dec_make_mant_i32(135000, 4), r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(14));
}
END_TEST

START_TEST(reg_floor_round_consistency) {
  s21_decimal a = dec_make_mant_i32(29, 1), f, rr;
  ck_assert_int_eq(s21_floor(a, &f), 0);
  ck_assert_int_eq(s21_round(a, &rr), 0);
  assert_dec_bits_eq(f, dec_make_i32(2));
  assert_dec_bits_eq(rr, dec_make_i32(3));
}
END_TEST

START_TEST(test_truncate_full) {
  {
    s21_decimal v = DEC_MAKE(123, 0, 0, 2, 0);
    CHECK_INT_EQ(s21_truncate(v, NULL), 1);
  }
  {
    s21_decimal v = DEC_ZERO, out = DEC_MAKE(1, 2, 3, 4, 1);
    CHECK_INT_EQ(s21_truncate(v, &out), 0);
    CHECK_TRUE(dec_is_zero(out));
  }
  {
    s21_decimal v = DEC_MAKE(12345, 0, 0, 2, 1), out = DEC_ZERO;
    CHECK_INT_EQ(s21_truncate(v, &out), 0);
    CHECK_TRUE(dec_bits_equal(out, DEC_MAKE(123, 0, 0, 0, 1)));
  }
  for (int i = 1; i <= 20; i++) {
    uint32_t mag = (uint32_t)(1000 * i + 7);
    unsigned k = (unsigned)(i % 6);
    s21_decimal v = DEC_MAKE(mag, 0, 0, k, 0), out = DEC_ZERO;
    CHECK_INT_EQ(s21_truncate(v, &out), 0);
    CHECK_U32_EQ(dec_get_scale(out), 0u);
  }
}
END_TEST

START_TEST(test_negate_full) {
  {
    s21_decimal v = DEC_MAKE(1, 0, 0, 0, 0);
    CHECK_INT_EQ(s21_negate(v, NULL), 1);
  }
  {
    s21_decimal v = DEC_ZERO, out = DEC_MAKE(1, 2, 3, 4, 1);
    CHECK_INT_EQ(s21_negate(v, &out), 0);
    CHECK_TRUE(dec_is_zero(out));
  }
  for (int i = 1; i <= 24; i++) {
    s21_decimal v = DEC_MAKE(i * 10, 0, 0, 0, 0), a = DEC_ZERO, b = DEC_ZERO;
    CHECK_INT_EQ(s21_negate(v, &a), 0);
    CHECK_INT_EQ(s21_negate(a, &b), 0);
    CHECK_TRUE(dec_bits_equal(v, b));
  }
}
END_TEST

START_TEST(test_from_int_full) {
  { CHECK_INT_EQ(s21_from_int_to_decimal(123, NULL), 1); }
  {
    s21_decimal d;
    CHECK_INT_EQ(s21_from_int_to_decimal(0, &d), 0);
    CHECK_TRUE(dec_is_zero(d));
  }
  for (int i = 1; i <= 24; i++) {
    int x = (i & 1) ? (i * 1000) : -(i * 1000);
    s21_decimal d;
    CHECK_INT_EQ(s21_from_int_to_decimal(x, &d), 0);
    CHECK_U32_EQ(dec_get_sign(d), (x < 0));
  }
}
END_TEST

START_TEST(test_from_float_full) {
  { CHECK_INT_EQ(s21_from_float_to_decimal(1.0f, NULL), 1); }
  {
    s21_decimal d;
    CHECK_INT_EQ(s21_from_float_to_decimal(0.0f, &d), 0);
    CHECK_TRUE(dec_is_zero(d));
  }
  {
    s21_decimal d;
    float x = 1e-28f;
    CHECK_INT_EQ(s21_from_float_to_decimal(x, &d), 0);
  }
}
END_TEST

START_TEST(test_to_int_full) {
  {
    s21_decimal v = DEC_MAKE(123, 0, 0, 0, 0);
    CHECK_INT_EQ(s21_from_decimal_to_int(v, NULL), 1);
  }
  {
    s21_decimal v = DEC_MAKE(12345, 0, 0, 2, 1);
    int out = 0;
    CHECK_INT_EQ(s21_from_decimal_to_int(v, &out), 0);
    CHECK_INT_EQ(out, -123);
  }
}
END_TEST

START_TEST(test_to_float_full) {
  {
    s21_decimal v = DEC_MAKE(1, 0, 0, 0, 0);
    CHECK_INT_EQ(s21_from_decimal_to_float(v, NULL), 1);
  }
  {
    s21_decimal v = DEC_MAKE(12345, 0, 0, 2, 0);
    float out;
    CHECK_INT_EQ(s21_from_decimal_to_float(v, &out), 0);
    CHECK_TRUE(nearly_equal_rel(out, 123.45f, 1e-6f));
  }
}
END_TEST

Suite *s21_decimal_suite(void) {
  Suite *s = suite_create("s21_decimal_complete");

  TCase *tc_arith = tcase_create("Arithmetic");
  tcase_add_test(tc_arith, add_simple_pos);
  tcase_add_test(tc_arith, add_simple_neg);
  tcase_add_test(tc_arith, add_pos_neg_cancel);
  tcase_add_test(tc_arith, add_diff_scales_1);
  tcase_add_test(tc_arith, add_diff_scales_2);
  tcase_add_test(tc_arith, add_with_carry_32bit);
  tcase_add_test(tc_arith, add_neg_pos_abs_compare);
  tcase_add_test(tc_arith, add_pos_neg_abs_compare);
  tcase_add_test(tc_arith, add_zero_left);
  tcase_add_test(tc_arith, add_zero_right);
  tcase_add_test(tc_arith, sub_simple_pos);
  tcase_add_test(tc_arith, sub_simple_neg);
  tcase_add_test(tc_arith, sub_cross_sign);
  tcase_add_test(tc_arith, sub_cross_sign_2);
  tcase_add_test(tc_arith, sub_diff_scales_1);
  tcase_add_test(tc_arith, sub_diff_scales_2);
  tcase_add_test(tc_arith, sub_to_zero);
  tcase_add_test(tc_arith, sub_borrow_32bit);
  tcase_add_test(tc_arith, sub_zero_left);
  tcase_add_test(tc_arith, sub_zero_right);
  tcase_add_test(tc_arith, mul_simple);
  tcase_add_test(tc_arith, mul_sign);
  tcase_add_test(tc_arith, mul_both_neg);
  tcase_add_test(tc_arith, mul_scales);
  tcase_add_test(tc_arith, mul_by_zero);
  tcase_add_test(tc_arith, mul_large_fit);
  tcase_add_test(tc_arith, mul_scale_reduce_to_28);
  tcase_add_test(tc_arith, mul_overflow_pos);
  tcase_add_test(tc_arith, mul_overflow_neg);
  tcase_add_test(tc_arith, mul_rounding_when_fit);
  tcase_add_test(tc_arith, div_simple);
  tcase_add_test(tc_arith, div_sign);
  tcase_add_test(tc_arith, div_both_neg);
  tcase_add_test(tc_arith, div_by_zero);
  tcase_add_test(tc_arith, div_zero_num);
  tcase_add_test(tc_arith, div_fraction_1);
  tcase_add_test(tc_arith, div_fraction_2);
  tcase_add_test(tc_arith, div_scale_diff);
  tcase_add_test(tc_arith, div_rounding_to_28);
  tcase_add_test(tc_arith, div_large_integer);
  tcase_add_test(tc_arith, reg_add_round_bankers_when_reduce);
  tcase_add_test(tc_arith, reg_sub_scale_kept);
  tcase_add_test(tc_arith, reg_mul_scale_sum);
  tcase_add_test(tc_arith, reg_div_exact);
  tcase_add_test(tc_arith, reg_div_scale_inputs);
  tcase_add_test(tc_arith, reg_add_commutative_small);
  tcase_add_test(tc_arith, reg_sub_anti_commutative_small);
  tcase_add_test(tc_arith, reg_mul_by_one);
  tcase_add_test(tc_arith, reg_div_by_one);
  suite_add_tcase(s, tc_arith);

  TCase *tc_cmp = tcase_create("Comparison");
  tcase_add_test(tc_cmp, is_less_simple);
  tcase_add_test(tc_cmp, is_less_neg);
  tcase_add_test(tc_cmp, is_less_diff_scale);
  tcase_add_test(tc_cmp, is_less_normalization);
  tcase_add_test(tc_cmp, is_less_equal_val);
  tcase_add_test(tc_cmp, is_less_or_equal_true);
  tcase_add_test(tc_cmp, is_less_or_equal_same);
  tcase_add_test(tc_cmp, is_greater_simple);
  tcase_add_test(tc_cmp, is_greater_neg);
  tcase_add_test(tc_cmp, is_greater_or_equal_true);
  tcase_add_test(tc_cmp, is_greater_or_equal_same);
  tcase_add_test(tc_cmp, is_equal_simple);
  tcase_add_test(tc_cmp, is_equal_diff_scale);
  tcase_add_test(tc_cmp, is_equal_zeros);
  tcase_add_test(tc_cmp, is_not_equal_true);
  tcase_add_test(tc_cmp, is_not_equal_false);
  suite_add_tcase(s, tc_cmp);

  TCase *tc_floor = tcase_create("FloorRound");
  tcase_add_test(tc_floor, floor_pos_int);
  tcase_add_test(tc_floor, floor_pos_frac);
  tcase_add_test(tc_floor, floor_neg_int);
  tcase_add_test(tc_floor, floor_neg_frac_1);
  tcase_add_test(tc_floor, floor_neg_frac_2);
  tcase_add_test(tc_floor, floor_pos_small);
  tcase_add_test(tc_floor, floor_zero);
  tcase_add_test(tc_floor, round_pos_half_down_bankers);
  tcase_add_test(tc_floor, round_pos_half_up_bankers);
  tcase_add_test(tc_floor, round_pos_normal_up);
  tcase_add_test(tc_floor, round_pos_normal_down);
  tcase_add_test(tc_floor, round_neg_half_bankers_1);
  tcase_add_test(tc_floor, round_neg_half_bankers_2);
  tcase_add_test(tc_floor, round_many_decimals);
  tcase_add_test(tc_floor, round_many_decimals_up);
  tcase_add_test(tc_floor, reg_floor_round_consistency);
  suite_add_tcase(s, tc_floor);

  TCase *tc_trans = tcase_create("Transformations");
  tcase_add_test(tc_trans, test_truncate_full);
  tcase_add_test(tc_trans, test_negate_full);
  suite_add_tcase(s, tc_trans);

  TCase *tc_conv = tcase_create("Conversions");
  tcase_add_test(tc_conv, test_from_int_full);
  tcase_add_test(tc_conv, test_from_float_full);
  tcase_add_test(tc_conv, test_to_int_full);
  tcase_add_test(tc_conv, test_to_float_full);
  suite_add_tcase(s, tc_conv);

  return s;
}