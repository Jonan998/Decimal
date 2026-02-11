#include <check.h>
#include <stdint.h>
#include <string.h>

#include "../src/s21_decimal.h"

static s21_decimal dec_make_u96(uint32_t lo, uint32_t mid, uint32_t hi,
                                int scale, int sign) {
  s21_decimal d;
  d.bits[0] = (int)lo;
  d.bits[1] = (int)mid;
  d.bits[2] = (int)hi;
  d.bits[3] = 0;
  d.bits[3] |= (scale & 0xFF) << 16;
  if (sign) d.bits[3] |= (int)0x80000000u;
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
  return d.bits[0] == 0 && d.bits[1] == 0 && d.bits[2] == 0;
}

static void assert_dec_bits_eq(s21_decimal a, s21_decimal b) {
  ck_assert_int_eq(a.bits[0], b.bits[0]);
  ck_assert_int_eq(a.bits[1], b.bits[1]);
  ck_assert_int_eq(a.bits[2], b.bits[2]);
  ck_assert_int_eq(a.bits[3], b.bits[3]);
}

static void assert_dec_value_eq_allow_signed_zero(s21_decimal a,
                                                  s21_decimal b) {
  if (dec_is_zero(a) && dec_is_zero(b)) {
    return;
  }
  assert_dec_bits_eq(a, b);
}

START_TEST(add_simple_pos) {
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(25);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(35));
}
END_TEST

START_TEST(add_simple_neg) {
  s21_decimal a = dec_make_i32(-10);
  s21_decimal b = dec_make_i32(-25);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-35));
}
END_TEST

START_TEST(add_pos_neg_cancel) {
  s21_decimal a = dec_make_i32(123);
  s21_decimal b = dec_make_i32(-123);
  s21_decimal r;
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
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(3);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(7));
}
END_TEST

START_TEST(sub_simple_neg) {
  s21_decimal a = dec_make_i32(-10);
  s21_decimal b = dec_make_i32(-3);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-7));
}
END_TEST

START_TEST(sub_cross_sign) {
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(-3);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(13));
}
END_TEST

START_TEST(sub_cross_sign_2) {
  s21_decimal a = dec_make_i32(-10);
  s21_decimal b = dec_make_i32(3);
  s21_decimal r;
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
  s21_decimal a = dec_make_i32(6);
  s21_decimal b = dec_make_i32(7);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(42));
}
END_TEST

START_TEST(mul_sign) {
  s21_decimal a = dec_make_i32(-6);
  s21_decimal b = dec_make_i32(7);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-42));
}
END_TEST

START_TEST(mul_both_neg) {
  s21_decimal a = dec_make_i32(-6);
  s21_decimal b = dec_make_i32(-7);
  s21_decimal r;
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
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(5));
}
END_TEST

START_TEST(div_sign) {
  s21_decimal a = dec_make_i32(-10);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-5));
}
END_TEST

START_TEST(div_both_neg) {
  s21_decimal a = dec_make_i32(-10);
  s21_decimal b = dec_make_i32(-2);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(5));
}
END_TEST

START_TEST(div_by_zero) {
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(0);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 3);
}
END_TEST

START_TEST(div_zero_num) {
  s21_decimal a = dec_make_i32(0);
  s21_decimal b = dec_make_i32(7);
  s21_decimal r;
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
  s21_decimal a = dec_make_i32(1);
  s21_decimal b = dec_make_i32(3);
  s21_decimal r;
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

START_TEST(floor_pos_int) {
  s21_decimal a = dec_make_i32(123);
  s21_decimal r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

START_TEST(floor_pos_frac) {
  s21_decimal a = dec_make_mant_i32(1234, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(12));
}
END_TEST

START_TEST(floor_neg_int) {
  s21_decimal a = dec_make_i32(-123);
  s21_decimal r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

START_TEST(floor_neg_frac_1) {
  s21_decimal a = dec_make_mant_i32(-1234, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-13));
}
END_TEST

START_TEST(floor_neg_frac_2) {
  s21_decimal a = dec_make_mant_i32(-2, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-1));
}
END_TEST

START_TEST(floor_pos_small) {
  s21_decimal a = dec_make_mant_i32(9, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  ck_assert_int_eq(dec_is_zero(r), 1);
}
END_TEST

START_TEST(floor_zero) {
  s21_decimal a = dec_make_i32(0);
  s21_decimal r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  ck_assert_int_eq(dec_is_zero(r), 1);
}
END_TEST

START_TEST(round_pos_half_down_bankers) {
  s21_decimal a = dec_make_mant_i32(25, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(3));
}
END_TEST

START_TEST(round_pos_half_up_bankers) {
  s21_decimal a = dec_make_mant_i32(35, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(4));
}
END_TEST

START_TEST(round_pos_normal_up) {
  s21_decimal a = dec_make_mant_i32(26, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(3));
}
END_TEST

START_TEST(round_pos_normal_down) {
  s21_decimal a = dec_make_mant_i32(24, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(2));
}
END_TEST

START_TEST(round_neg_half_bankers_1) {
  s21_decimal a = dec_make_mant_i32(-25, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-3));
}
END_TEST

START_TEST(round_neg_half_bankers_2) {
  s21_decimal a = dec_make_mant_i32(-35, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-4));
}
END_TEST

START_TEST(round_many_decimals) {
  s21_decimal a = dec_make_mant_i32(125000, 4);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(13));
}
END_TEST

START_TEST(round_many_decimals_up) {
  s21_decimal a = dec_make_mant_i32(135000, 4);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(14));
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

START_TEST(reg_floor_round_consistency) {
  s21_decimal a = dec_make_mant_i32(29, 1);
  s21_decimal f, rr;
  ck_assert_int_eq(s21_floor(a, &f), 0);
  ck_assert_int_eq(s21_round(a, &rr), 0);
  assert_dec_bits_eq(f, dec_make_i32(2));
  assert_dec_bits_eq(rr, dec_make_i32(3));
}
END_TEST

START_TEST(is_less_simple) {
  s21_decimal a = dec_make_i32(5);
  s21_decimal b = dec_make_i32(10);
  ck_assert_int_eq(s21_is_less(a, b), 1);
  ck_assert_int_eq(s21_is_less(b, a), 0);
}
END_TEST

START_TEST(is_less_neg) {
  s21_decimal a = dec_make_i32(-10);
  s21_decimal b = dec_make_i32(-5);
  ck_assert_int_eq(s21_is_less(a, b), 1);
}
END_TEST

START_TEST(is_less_diff_scale) {
  // 1.2 < 1.3
  s21_decimal a = dec_make_mant_i32(12, 1);
  s21_decimal b = dec_make_mant_i32(13, 1);
  ck_assert_int_eq(s21_is_less(a, b), 1);
}
END_TEST

START_TEST(is_less_normalization) {
  // 1.20 < 1.21 -> 1.2 < 1.21
  s21_decimal a = dec_make_mant_i32(120, 2);
  s21_decimal b = dec_make_mant_i32(121, 2);
  ck_assert_int_eq(s21_is_less(a, b), 1);
}
END_TEST

START_TEST(is_less_equal_val) {
  s21_decimal a = dec_make_i32(5);
  s21_decimal b = dec_make_i32(5);
  ck_assert_int_eq(s21_is_less(a, b), 0);
}
END_TEST

START_TEST(is_less_or_equal_true) {
  s21_decimal a = dec_make_i32(5);
  s21_decimal b = dec_make_i32(10);
  ck_assert_int_eq(s21_is_less_or_equal(a, b), 1);
}
END_TEST

START_TEST(is_less_or_equal_same) {
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(10);
  ck_assert_int_eq(s21_is_less_or_equal(a, b), 1);
}
END_TEST

START_TEST(is_greater_simple) {
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(5);
  ck_assert_int_eq(s21_is_greater(a, b), 1);
}
END_TEST

START_TEST(is_greater_neg) {
  // -5 > -10
  s21_decimal a = dec_make_i32(-5);
  s21_decimal b = dec_make_i32(-10);
  ck_assert_int_eq(s21_is_greater(a, b), 1);
}
END_TEST

START_TEST(is_greater_or_equal_true) {
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(5);
  ck_assert_int_eq(s21_is_greater_or_equal(a, b), 1);
}
END_TEST

START_TEST(is_greater_or_equal_same) {
  s21_decimal a = dec_make_i32(7);
  s21_decimal b = dec_make_i32(7);
  ck_assert_int_eq(s21_is_greater_or_equal(a, b), 1);
}
END_TEST

START_TEST(is_equal_simple) {
  s21_decimal a = dec_make_i32(123);
  s21_decimal b = dec_make_i32(123);
  ck_assert_int_eq(s21_is_equal(a, b), 1);
}
END_TEST

START_TEST(is_equal_diff_scale) {
  // 1.2 == 1.20
  s21_decimal a = dec_make_mant_i32(12, 1);
  s21_decimal b = dec_make_mant_i32(120, 2);
  ck_assert_int_eq(s21_is_equal(a, b), 1);
}
END_TEST

START_TEST(is_equal_zeros) {
  // +0 == -0
  s21_decimal a = dec_make_i32(0);
  s21_decimal b = dec_make_i32(0);
  b.bits[3] |= 0x80000000; // Set negative sign
  ck_assert_int_eq(s21_is_equal(a, b), 1);
}
END_TEST

START_TEST(is_not_equal_true) {
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(20);
  ck_assert_int_eq(s21_is_not_equal(a, b), 1);
}
END_TEST

START_TEST(is_not_equal_false) {
  s21_decimal a = dec_make_i32(5);
  s21_decimal b = dec_make_i32(5);
  ck_assert_int_eq(s21_is_not_equal(a, b), 0);
}
END_TEST

Suite *s21_decimal_suite(void) {
  Suite *s = suite_create("s21_decimal");

  TCase *tc_add = tcase_create("add");
  tcase_add_test(tc_add, add_simple_pos);
  tcase_add_test(tc_add, add_simple_neg);
  tcase_add_test(tc_add, add_pos_neg_cancel);
  tcase_add_test(tc_add, add_diff_scales_1);
  tcase_add_test(tc_add, add_diff_scales_2);
  tcase_add_test(tc_add, add_with_carry_32bit);
  tcase_add_test(tc_add, add_neg_pos_abs_compare);
  tcase_add_test(tc_add, add_pos_neg_abs_compare);
  tcase_add_test(tc_add, add_zero_left);
  tcase_add_test(tc_add, add_zero_right);
  suite_add_tcase(s, tc_add);

  TCase *tc_sub = tcase_create("sub");
  tcase_add_test(tc_sub, sub_simple_pos);
  tcase_add_test(tc_sub, sub_simple_neg);
  tcase_add_test(tc_sub, sub_cross_sign);
  tcase_add_test(tc_sub, sub_cross_sign_2);
  tcase_add_test(tc_sub, sub_diff_scales_1);
  tcase_add_test(tc_sub, sub_diff_scales_2);
  tcase_add_test(tc_sub, sub_to_zero);
  tcase_add_test(tc_sub, sub_borrow_32bit);
  tcase_add_test(tc_sub, sub_zero_left);
  tcase_add_test(tc_sub, sub_zero_right);
  suite_add_tcase(s, tc_sub);

  TCase *tc_mul = tcase_create("mul");
  tcase_add_test(tc_mul, mul_simple);
  tcase_add_test(tc_mul, mul_sign);
  tcase_add_test(tc_mul, mul_both_neg);
  tcase_add_test(tc_mul, mul_scales);
  tcase_add_test(tc_mul, mul_by_zero);
  tcase_add_test(tc_mul, mul_large_fit);
  tcase_add_test(tc_mul, mul_scale_reduce_to_28);
  tcase_add_test(tc_mul, mul_overflow_pos);
  tcase_add_test(tc_mul, mul_overflow_neg);
  tcase_add_test(tc_mul, mul_rounding_when_fit);
  suite_add_tcase(s, tc_mul);

  TCase *tc_div = tcase_create("div");
  tcase_add_test(tc_div, div_simple);
  tcase_add_test(tc_div, div_sign);
  tcase_add_test(tc_div, div_both_neg);
  tcase_add_test(tc_div, div_by_zero);
  tcase_add_test(tc_div, div_zero_num);
  tcase_add_test(tc_div, div_fraction_1);
  tcase_add_test(tc_div, div_fraction_2);
  tcase_add_test(tc_div, div_scale_diff);
  tcase_add_test(tc_div, div_rounding_to_28);
  tcase_add_test(tc_div, div_large_integer);
  suite_add_tcase(s, tc_div);

  // --- COMPARISON ---
  TCase *tc_cmp = tcase_create("comparison");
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

  TCase *tc_floor = tcase_create("floor");
  tcase_add_test(tc_floor, floor_pos_int);
  tcase_add_test(tc_floor, floor_pos_frac);
  tcase_add_test(tc_floor, floor_neg_int);
  tcase_add_test(tc_floor, floor_neg_frac_1);
  tcase_add_test(tc_floor, floor_neg_frac_2);
  tcase_add_test(tc_floor, floor_pos_small);
  tcase_add_test(tc_floor, floor_zero);
  suite_add_tcase(s, tc_floor);

  TCase *tc_round = tcase_create("round");
  tcase_add_test(tc_round, round_pos_half_down_bankers);
  tcase_add_test(tc_round, round_pos_half_up_bankers);
  tcase_add_test(tc_round, round_pos_normal_up);
  tcase_add_test(tc_round, round_pos_normal_down);
  tcase_add_test(tc_round, round_neg_half_bankers_1);
  tcase_add_test(tc_round, round_neg_half_bankers_2);
  tcase_add_test(tc_round, round_many_decimals);
  tcase_add_test(tc_round, round_many_decimals_up);
  suite_add_tcase(s, tc_round);

  TCase *tc_reg = tcase_create("regression");
  tcase_add_test(tc_reg, reg_add_round_bankers_when_reduce);
  tcase_add_test(tc_reg, reg_sub_scale_kept);
  tcase_add_test(tc_reg, reg_mul_scale_sum);
  tcase_add_test(tc_reg, reg_div_exact);
  tcase_add_test(tc_reg, reg_div_scale_inputs);
  tcase_add_test(tc_reg, reg_add_commutative_small);
  tcase_add_test(tc_reg, reg_sub_anti_commutative_small);
  tcase_add_test(tc_reg, reg_mul_by_one);
  tcase_add_test(tc_reg, reg_div_by_one);
  tcase_add_test(tc_reg, reg_floor_round_consistency);
  suite_add_tcase(s, tc_reg);

  return s;
}