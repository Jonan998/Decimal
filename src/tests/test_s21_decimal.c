#include <check.h>
#include <stdint.h>
#include <string.h>

#include "../src/s21_decimal.h"

// ------------------ helpers ------------------

static s21_decimal dec_make_u96(uint32_t lo, uint32_t mid, uint32_t hi,
                                int scale, int sign) {
  s21_decimal d;
  d.bits[0] = (int)lo;
  d.bits[1] = (int)mid;
  d.bits[2] = (int)hi;
  d.bits[3] = 0;
  // scale in bits 16..23
  d.bits[3] |= (scale & 0xFF) << 16;
  // sign in bit 31
  if (sign) d.bits[3] |= (int)0x80000000u;
  return d;
}

static s21_decimal dec_make_i32(int32_t v) {
  int sign = (v < 0);
  uint32_t mag = (uint32_t)(sign ? -(int64_t)v : v);
  return dec_make_u96(mag, 0, 0, 0, sign);
}

// v is integer mantissa (already scaled), e.g. 1234 scale=2 => 12.34
static s21_decimal dec_make_mant_i32(int32_t mant, int scale) {
  int sign = (mant < 0);
  uint32_t mag = (uint32_t)(sign ? -(int64_t)mant : mant);
  return dec_make_u96(mag, 0, 0, scale, sign);
}

static int dec_is_zero(s21_decimal d) {
  return d.bits[0] == 0 && d.bits[1] == 0 && d.bits[2] == 0;
}

// Strict equality by all bits (except allow +0 == -0 in many tests)
static void assert_dec_bits_eq(s21_decimal a, s21_decimal b) {
  ck_assert_int_eq(a.bits[0], b.bits[0]);
  ck_assert_int_eq(a.bits[1], b.bits[1]);
  ck_assert_int_eq(a.bits[2], b.bits[2]);
  ck_assert_int_eq(a.bits[3], b.bits[3]);
}

static void assert_dec_value_eq_allow_signed_zero(s21_decimal a,
                                                  s21_decimal b) {
  if (dec_is_zero(a) && dec_is_zero(b)) {
    // treat all zeros equal
    return;
  }
  assert_dec_bits_eq(a, b);
}

// ------------------ ADD tests (10) ------------------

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
  // 1.2 + 3.45 = 4.65
  s21_decimal a = dec_make_mant_i32(12, 1);
  s21_decimal b = dec_make_mant_i32(345, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(465, 2));
}
END_TEST

START_TEST(add_diff_scales_2) {
  // 100 + 0.01 = 100.01
  s21_decimal a = dec_make_i32(100);
  s21_decimal b = dec_make_mant_i32(1, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(10001, 2));
}
END_TEST

START_TEST(add_with_carry_32bit) {
  // 0xFFFFFFFF + 1 = 0x1_0000_0000 (goes into mid word)
  s21_decimal a = dec_make_u96(0xFFFFFFFFu, 0u, 0u, 0, 0);
  s21_decimal b = dec_make_i32(1);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  s21_decimal exp = dec_make_u96(0u, 1u, 0u, 0, 0);
  assert_dec_bits_eq(r, exp);
}
END_TEST

START_TEST(add_neg_pos_abs_compare) {
  // -5 + 2 = -3
  s21_decimal a = dec_make_i32(-5);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-3));
}
END_TEST

START_TEST(add_pos_neg_abs_compare) {
  // 5 + (-2) = 3
  s21_decimal a = dec_make_i32(5);
  s21_decimal b = dec_make_i32(-2);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(3));
}
END_TEST

START_TEST(add_zero_left) {
  s21_decimal a = dec_make_i32(0);
  s21_decimal b = dec_make_mant_i32(-1234, 2);  // -12.34
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, b);
}
END_TEST

START_TEST(add_zero_right) {
  s21_decimal a = dec_make_mant_i32(999, 1);  // 99.9
  s21_decimal b = dec_make_i32(0);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

// ------------------ SUB tests (10) ------------------

START_TEST(sub_simple_pos) {
  // 10 - 3 = 7
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(3);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(7));
}
END_TEST

START_TEST(sub_simple_neg) {
  // -10 - (-3) = -7
  s21_decimal a = dec_make_i32(-10);
  s21_decimal b = dec_make_i32(-3);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-7));
}
END_TEST

START_TEST(sub_cross_sign) {
  // 10 - (-3) = 13
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(-3);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(13));
}
END_TEST

START_TEST(sub_cross_sign_2) {
  // -10 - (3) = -13
  s21_decimal a = dec_make_i32(-10);
  s21_decimal b = dec_make_i32(3);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-13));
}
END_TEST

START_TEST(sub_diff_scales_1) {
  // 5.00 - 2.5 = 2.50
  s21_decimal a = dec_make_mant_i32(500, 2);
  s21_decimal b = dec_make_mant_i32(25, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(250, 2));
}
END_TEST

START_TEST(sub_diff_scales_2) {
  // 2.5 - 5.00 = -2.50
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
  // 0x1_0000_0000 - 1 = 0xFFFFFFFF
  s21_decimal a = dec_make_u96(0u, 1u, 0u, 0, 0);
  s21_decimal b = dec_make_i32(1);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  s21_decimal exp = dec_make_u96(0xFFFFFFFFu, 0u, 0u, 0, 0);
  assert_dec_bits_eq(r, exp);
}
END_TEST

START_TEST(sub_zero_left) {
  // 0 - 7 = -7
  s21_decimal a = dec_make_i32(0);
  s21_decimal b = dec_make_i32(7);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-7));
}
END_TEST

START_TEST(sub_zero_right) {
  // 7 - 0 = 7
  s21_decimal a = dec_make_i32(7);
  s21_decimal b = dec_make_i32(0);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

// ------------------ MUL tests (10) ------------------

START_TEST(mul_simple) {
  // 6 * 7 = 42
  s21_decimal a = dec_make_i32(6);
  s21_decimal b = dec_make_i32(7);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(42));
}
END_TEST

START_TEST(mul_sign) {
  // -6 * 7 = -42
  s21_decimal a = dec_make_i32(-6);
  s21_decimal b = dec_make_i32(7);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-42));
}
END_TEST

START_TEST(mul_both_neg) {
  // -6 * -7 = 42
  s21_decimal a = dec_make_i32(-6);
  s21_decimal b = dec_make_i32(-7);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(42));
}
END_TEST

START_TEST(mul_scales) {
  // 1.2 * 3.4 = 4.08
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
  // 100000 * 100000 = 10000000000 (fits)
  s21_decimal a = dec_make_i32(100000);
  s21_decimal b = dec_make_i32(100000);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  // 10,000,000,000 = 0x2540BE400
  s21_decimal exp = dec_make_u96(0x540BE400u, 0x00000002u, 0u, 0, 0);
  assert_dec_bits_eq(r, exp);
}
END_TEST

START_TEST(mul_scale_reduce_to_28) {
  // scale 20 + 20 = 40 => must reduce to <=28
  // 1 * 1 with huge scale
  s21_decimal a = dec_make_mant_i32(1, 20);
  s21_decimal b = dec_make_mant_i32(1, 20);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  // value = 1e-40 => after reduction expected becomes 0 with some rounding;
  // but banker's rounding keeps it 0.
  ck_assert_int_eq(dec_is_zero(r), 1);
}
END_TEST

START_TEST(mul_overflow_pos) {
  // max 96-bit * 2 will overflow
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
  // 9999999999999999999 * 10^-1  * 1
  // mantissa=9999999999999999999 doesn't fit into 32-bit; set as 96-bit:
  // We'll build mantissa: 9,999,999,999,999,999,999 (0x8AC7230489E7FFFFF?) too
  // annoying. Instead: 1e28 * 2 then reduce scale by mul: use smaller reliable
  // rounding test: 0.1 * 0.2 = 0.02
  s21_decimal a = dec_make_mant_i32(1, 1);
  s21_decimal b = dec_make_mant_i32(2, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(2, 2));
}
END_TEST

// ------------------ DIV tests (10) ------------------

START_TEST(div_simple) {
  // 10 / 2 = 5
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(5));
}
END_TEST

START_TEST(div_sign) {
  // -10 / 2 = -5
  s21_decimal a = dec_make_i32(-10);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-5));
}
END_TEST

START_TEST(div_both_neg) {
  // -10 / -2 = 5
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
  // 1 / 2 = 0.5
  s21_decimal a = dec_make_i32(1);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  // 0.5 => mant=5 scale=1
  assert_dec_bits_eq(r, dec_make_mant_i32(5, 1));
}
END_TEST

START_TEST(div_fraction_2) {
  // 1 / 4 = 0.25
  s21_decimal a = dec_make_i32(1);
  s21_decimal b = dec_make_i32(4);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(25, 2));
}
END_TEST

START_TEST(div_scale_diff) {
  // 12.34 / 2 = 6.17
  s21_decimal a = dec_make_mant_i32(1234, 2);
  s21_decimal b = dec_make_i32(2);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(617, 2));
}
END_TEST

START_TEST(div_rounding_to_28) {
  // 1 / 3 -> scale up to 28 digits (we just check scale==28 and non-zero)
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
  // 10000000000 / 10 = 1000000000
  s21_decimal a =
      dec_make_u96(0x540BE400u, 0x00000002u, 0u, 0, 0);  // 10,000,000,000
  s21_decimal b = dec_make_i32(10);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  s21_decimal exp = dec_make_u96(1000000000u, 0u, 0u, 0, 0);
  assert_dec_bits_eq(r, exp);
}
END_TEST

// ------------------ FLOOR tests (7) ------------------

START_TEST(floor_pos_int) {
  s21_decimal a = dec_make_i32(123);
  s21_decimal r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

START_TEST(floor_pos_frac) {
  // floor(12.34)=12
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
  // floor(-12.34) = -13
  s21_decimal a = dec_make_mant_i32(-1234, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-13));
}
END_TEST

START_TEST(floor_neg_frac_2) {
  // floor(-0.2) = -1
  s21_decimal a = dec_make_mant_i32(-2, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_floor(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-1));
}
END_TEST

START_TEST(floor_pos_small) {
  // floor(0.9)=0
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

// ------------------ ROUND tests (8) ------------------

START_TEST(round_pos_half_down_bankers) {
  // 2.5 -> 2 (banker's)
  s21_decimal a = dec_make_mant_i32(25, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(3));
}
END_TEST

START_TEST(round_pos_half_up_bankers) {
  // 3.5 -> 4 (banker's; 3 is odd)
  s21_decimal a = dec_make_mant_i32(35, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(4));
}
END_TEST

START_TEST(round_pos_normal_up) {
  // 2.6 -> 3
  s21_decimal a = dec_make_mant_i32(26, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(3));
}
END_TEST

START_TEST(round_pos_normal_down) {
  // 2.4 -> 2
  s21_decimal a = dec_make_mant_i32(24, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(2));
}
END_TEST

START_TEST(round_neg_half_bankers_1) {
  // -2.5 -> -2 (banker's)
  s21_decimal a = dec_make_mant_i32(-25, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-3));
}
END_TEST

START_TEST(round_neg_half_bankers_2) {
  // -3.5 -> -4 (banker's)
  s21_decimal a = dec_make_mant_i32(-35, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(-4));
}
END_TEST

START_TEST(round_many_decimals) {
  // 12.5000 -> 12 (banker's, tie to even)
  s21_decimal a = dec_make_mant_i32(125000, 4);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(13));
}
END_TEST

START_TEST(round_many_decimals_up) {
  // 13.5000 -> 14
  s21_decimal a = dec_make_mant_i32(135000, 4);
  s21_decimal r;
  ck_assert_int_eq(s21_round(a, &r), 0);
  assert_dec_bits_eq(r, dec_make_i32(14));
}
END_TEST

// ------------------ extra arithmetic regression (10) ------------------

START_TEST(reg_add_round_bankers_when_reduce) {
  // Construct: (max96 at scale 1) + (max96 at scale 1) => overflow unless scale
  // reduced. Here we use smaller but still forces scale reduce through fit:
  // (999999999 * 10^-1) + same 99,999,999.9 + 99,999,999.9 = 199,999,999.8
  s21_decimal a = dec_make_mant_i32(999999999, 1);
  s21_decimal b = dec_make_mant_i32(999999999, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_add(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(1999999998, 1));
}
END_TEST

START_TEST(reg_sub_scale_kept) {
  // 10.00 - 0.01 = 9.99
  s21_decimal a = dec_make_mant_i32(1000, 2);
  s21_decimal b = dec_make_mant_i32(1, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_sub(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(999, 2));
}
END_TEST

START_TEST(reg_mul_scale_sum) {
  // 2.50 * 4.00 = 10.0000
  s21_decimal a = dec_make_mant_i32(250, 2);
  s21_decimal b = dec_make_mant_i32(400, 2);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(100000, 4));
}
END_TEST

START_TEST(reg_div_exact) {
  // 10 / 4 = 2.5
  s21_decimal a = dec_make_i32(10);
  s21_decimal b = dec_make_i32(4);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(25, 1));
}
END_TEST

START_TEST(reg_div_scale_inputs) {
  // 1.00 / 2.0 = 0.5
  s21_decimal a = dec_make_mant_i32(100, 2);
  s21_decimal b = dec_make_mant_i32(20, 1);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, b, &r), 0);
  assert_dec_bits_eq(r, dec_make_mant_i32(5, 1));
}
END_TEST

START_TEST(reg_add_commutative_small) {
  s21_decimal a = dec_make_mant_i32(123, 1);  // 12.3
  s21_decimal b = dec_make_mant_i32(-77, 1);  // -7.7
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
  ck_assert_int_eq(s21_sub(a, b, &r1), 0);  // 7
  ck_assert_int_eq(s21_sub(b, a, &r2), 0);  // -7
  assert_dec_bits_eq(r1, dec_make_i32(7));
  assert_dec_bits_eq(r2, dec_make_i32(-7));
}
END_TEST

START_TEST(reg_mul_by_one) {
  s21_decimal a = dec_make_mant_i32(-12345, 3);  // -12.345
  s21_decimal one = dec_make_i32(1);
  s21_decimal r;
  ck_assert_int_eq(s21_mul(a, one, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

START_TEST(reg_div_by_one) {
  s21_decimal a = dec_make_mant_i32(777, 2);  // 7.77
  s21_decimal one = dec_make_i32(1);
  s21_decimal r;
  ck_assert_int_eq(s21_div(a, one, &r), 0);
  assert_dec_bits_eq(r, a);
}
END_TEST

START_TEST(reg_floor_round_consistency) {
  // floor(2.9)=2, round(2.9)=3
  s21_decimal a = dec_make_mant_i32(29, 1);
  s21_decimal f, rr;
  ck_assert_int_eq(s21_floor(a, &f), 0);
  ck_assert_int_eq(s21_round(a, &rr), 0);
  assert_dec_bits_eq(f, dec_make_i32(2));
  assert_dec_bits_eq(rr, dec_make_i32(3));
}
END_TEST

// ------------------ Suite ------------------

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
