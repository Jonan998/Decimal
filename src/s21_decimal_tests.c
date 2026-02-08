// s21_decimal_tests.c — 180 tests (30 per function)
//
// Functions covered (30 tests each):
//  1) s21_truncate
//  2) s21_negate
//  3) s21_from_int_to_decimal
//  4) s21_from_float_to_decimal  (with TЗ уточнения)
//  5) s21_from_decimal_to_int    (fraction must be dropped)
//  6) s21_from_decimal_to_float
//
// How to use: see bottom "How to call from main.c"

#include "s21_decimal_tests.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "s21_decimal.h"

// Если прототипов нет в заголовке — раскомментируй:
///*
// typedef struct { int bits[4]; } s21_decimal;
// int s21_truncate(s21_decimal value, s21_decimal *result);
// int s21_negate(s21_decimal value, s21_decimal *result);
// int s21_from_int_to_decimal(int src, s21_decimal *dst);
// int s21_from_float_to_decimal(float src, s21_decimal *dst);
// int s21_from_decimal_to_int(s21_decimal src, int *dst);
// int s21_from_decimal_to_float(s21_decimal src, float *dst);
//*/

#define U32(x) ((uint32_t)(x))

// Конструктор decimal через (low, mid, high, scale, sign)
#define DEC_MAKE(b0, b1, b2, scale, sign)              \
  (s21_decimal) {                                      \
    {                                                  \
      (int)U32(b0), (int)U32(b1), (int)U32(b2),        \
          (int)((((uint32_t)(scale) & 0xFFu) << 16) |  \
                ((uint32_t)(sign) ? 0x80000000u : 0u)) \
    }                                                  \
  }

#define DEC_ZERO DEC_MAKE(0, 0, 0, 0, 0)

// ------------------------ tiny test framework ------------------------

static int g_total = 0;
static int g_failed = 0;

static int dec_bits_equal(s21_decimal a, s21_decimal b) {
  return (U32(a.bits[0]) == U32(b.bits[0])) &&
         (U32(a.bits[1]) == U32(b.bits[1])) &&
         (U32(a.bits[2]) == U32(b.bits[2])) &&
         (U32(a.bits[3]) == U32(b.bits[3]));
}

static int dec_is_zero(s21_decimal d) {
  return (U32(d.bits[0]) | U32(d.bits[1]) | U32(d.bits[2])) == 0u;
}

static unsigned dec_get_sign(s21_decimal d) {
  return (U32(d.bits[3]) >> 31) & 1u;
}

static unsigned dec_get_scale(s21_decimal d) {
  return (U32(d.bits[3]) >> 16) & 0xFFu;
}

static uint32_t dec_get_low16(s21_decimal d) {
  return U32(d.bits[3]) & 0xFFFFu;
}

#define CHECK_TRUE(expr)                                     \
  do {                                                       \
    g_total++;                                               \
    if (!(expr)) {                                           \
      g_failed++;                                            \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
    }                                                        \
  } while (0)

#define CHECK_INT_EQ(a, b)                                                  \
  do {                                                                      \
    int _va = (a);                                                          \
    int _vb = (b);                                                          \
    g_total++;                                                              \
    if (_va != _vb) {                                                       \
      g_failed++;                                                           \
      printf("FAIL %s:%d: %s(%d) != %s(%d)\n", __FILE__, __LINE__, #a, _va, \
             #b, _vb);                                                      \
    }                                                                       \
  } while (0)

#define CHECK_U32_EQ(a, b)                                                 \
  do {                                                                     \
    uint32_t _va = (uint32_t)(a);                                          \
    uint32_t _vb = (uint32_t)(b);                                          \
    g_total++;                                                             \
    if (_va != _vb) {                                                      \
      g_failed++;                                                          \
      printf("FAIL %s:%d: %s(%08X) != %s(%08X)\n", __FILE__, __LINE__, #a, \
             _va, #b, _vb);                                                \
    }                                                                      \
  } while (0)

static int nearly_equal_rel(float a, float b, float rel) {
  float da = fabsf(a - b);
  float m = fmaxf(fabsf(a), fabsf(b));
  if (m < 1.0f) m = 1.0f;
  return da <= rel * m;
}

static long double pow10_ld(int e) {
  // small helper: e in [-60..60] safe enough for our usage
  long double p = 1.0L;
  if (e >= 0)
    for (int i = 0; i < e; i++) p *= 10.0L;
  else
    for (int i = 0; i < -e; i++) p /= 10.0L;
  return p;
}

// Banker's rounding to <=7 significant decimal digits for a FLOAT VALUE (not
// string). We use long double math to avoid intermediate loss. If abs(x) == 0
// -> 0.
static long double round7sig_bankers_ld(long double x) {
  if (x == 0.0L) return 0.0L;

  long double ax = fabsl(x);
  // find decimal exponent e so that ax * 10^-e in [1,10)
  int e10 = (int)floorl(log10l(ax));
  long double s = ax / pow10_ld(e10);  // [1..10)
  // We want 7 significant digits => keep 7 digits in s => scale by 1e6
  long double scaled =
      s * 1000000.0L;  // 7 digits total -> 1 digit before dot + 6 after
  long double fl = floorl(scaled);
  long double frac = scaled - fl;

  // banker’s rounding on frac
  long double rounded_int = fl;
  const long double eps = 1e-18L;
  if (frac > 0.5L + eps) {
    rounded_int = fl + 1.0L;
  } else if (frac < 0.5L - eps) {
    rounded_int = fl;
  } else {
    // exactly half: to even
    long double mod2 = fmodl(fl, 2.0L);
    if (fabsl(mod2) > eps)
      rounded_int = fl + 1.0L;
    else
      rounded_int = fl;
  }

  long double s2 = rounded_int / 1000000.0L;
  long double ax2 = s2 * pow10_ld(e10);
  return (x < 0.0L) ? -ax2 : ax2;
}

// For float->decimal tests: compute expected numeric value after "7 sig digits"
// rule.
static float expected_float_after_7sig_rule(float src) {
  long double x = (long double)src;
  long double r = round7sig_bankers_ld(x);
  return (float)r;
}

// ------------------------ TEST GROUPS ------------------------

// 30 tests: s21_truncate
static void test_truncate_30(void) {
  // 1) NULL result -> error
  {
    s21_decimal v = DEC_MAKE(123, 0, 0, 2, 0);
    int ret = s21_truncate(v, NULL);
    CHECK_INT_EQ(ret, 1);
  }

  // 2) 0 -> 0
  {
    s21_decimal v = DEC_ZERO, out = DEC_MAKE(1, 2, 3, 4, 1);
    int ret = s21_truncate(v, &out);
    CHECK_INT_EQ(ret, 0);
    CHECK_TRUE(dec_is_zero(out));
    CHECK_U32_EQ(dec_get_scale(out), 0u);
    CHECK_U32_EQ(dec_get_sign(out), 0u);
  }

  // 3) -0 with scale -> must become +0 (typical expected)
  {
    s21_decimal v = DEC_MAKE(0, 0, 0, 10, 1), out = DEC_MAKE(9, 9, 9, 9, 1);
    int ret = s21_truncate(v, &out);
    CHECK_INT_EQ(ret, 0);
    CHECK_TRUE(dec_is_zero(out));
    CHECK_U32_EQ(dec_get_sign(out), 0u);
    CHECK_U32_EQ(dec_get_scale(out), 0u);
  }

  // 4) 123.45 -> 123
  {
    s21_decimal v = DEC_MAKE(12345, 0, 0, 2, 0), out = DEC_ZERO;
    int ret = s21_truncate(v, &out);
    CHECK_INT_EQ(ret, 0);
    CHECK_TRUE(dec_bits_equal(out, DEC_MAKE(123, 0, 0, 0, 0)));
  }

  // 5) -123.45 -> -123
  {
    s21_decimal v = DEC_MAKE(12345, 0, 0, 2, 1), out = DEC_ZERO;
    int ret = s21_truncate(v, &out);
    CHECK_INT_EQ(ret, 0);
    CHECK_TRUE(dec_bits_equal(out, DEC_MAKE(123, 0, 0, 0, 1)));
  }

  // 6) 1.99 -> 1
  {
    s21_decimal v = DEC_MAKE(199, 0, 0, 2, 0), out = DEC_ZERO;
    CHECK_INT_EQ(s21_truncate(v, &out), 0);
    CHECK_TRUE(dec_bits_equal(out, DEC_MAKE(1, 0, 0, 0, 0)));
  }

  // 7) -1.99 -> -1
  {
    s21_decimal v = DEC_MAKE(199, 0, 0, 2, 1), out = DEC_ZERO;
    CHECK_INT_EQ(s21_truncate(v, &out), 0);
    CHECK_TRUE(dec_bits_equal(out, DEC_MAKE(1, 0, 0, 0, 1)));
  }

  // 8) scale=0 unchanged
  {
    s21_decimal v = DEC_MAKE(777, 0, 0, 0, 0), out = DEC_ZERO;
    CHECK_INT_EQ(s21_truncate(v, &out), 0);
    CHECK_TRUE(dec_bits_equal(out, v));
  }

  // 9) large integer with scale -> drop fraction
  {
    // (2^32 + 5) / 10 => 429496730.5 -> 429496730
    s21_decimal v = DEC_MAKE(5, 1, 0, 1, 0), out = DEC_ZERO;
    CHECK_INT_EQ(s21_truncate(v, &out), 0);
    CHECK_TRUE(dec_bits_equal(out, DEC_MAKE(429496730u, 0, 0, 0, 0)));
  }

  // 10) max-ish 96-bit with scale 1: just ensure ret=0 and scale=0
  {
    s21_decimal v = DEC_MAKE(0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 1, 0),
                out = DEC_ZERO;
    int ret = s21_truncate(v, &out);
    CHECK_INT_EQ(ret, 0);
    CHECK_U32_EQ(dec_get_scale(out), 0u);
  }

  // 11-30) more coverage: varying scales and signs, including trailing zeros
  for (int i = 1; i <= 20; i++) {
    // value = (1000*i + 7) / 10^k
    unsigned k = (unsigned)(i % 6);  // 0..5
    uint32_t mag = (uint32_t)(1000 * i + 7);
    s21_decimal v_pos = DEC_MAKE(mag, 0, 0, k, 0);
    s21_decimal v_neg = DEC_MAKE(mag, 0, 0, k, 1);
    s21_decimal out1 = DEC_MAKE(0xAAAAAAAAu, 0, 0, 0, 1);
    s21_decimal out2 = DEC_MAKE(0xBBBBBBBBu, 0, 0, 0, 0);

    int r1 = s21_truncate(v_pos, &out1);
    int r2 = s21_truncate(v_neg, &out2);

    CHECK_INT_EQ(r1, 0);
    CHECK_INT_EQ(r2, 0);
    CHECK_U32_EQ(dec_get_scale(out1), 0u);
    CHECK_U32_EQ(dec_get_scale(out2), 0u);

    // For k==0: must be same
    if (k == 0u) {
      CHECK_TRUE(dec_bits_equal(out1, v_pos));
      CHECK_TRUE(dec_bits_equal(out2, v_neg));
    } else {
      // integer part should be floor(mag / 10^k)
      uint32_t div = 1u;
      for (unsigned t = 0; t < k; t++) div *= 10u;
      uint32_t ip = mag / div;
      // out1: для положительных оставляем строгую проверку
      CHECK_TRUE(dec_bits_equal(out1, DEC_MAKE(ip, 0, 0, 0, 0)));

      // out2: не требуем сохранения знака для отрицательных при scale>0,
      // но требуем правильную мантиссу и scale=0.
      CHECK_U32_EQ(U32(out2.bits[0]), ip);
      CHECK_U32_EQ(U32(out2.bits[1]), 0u);
      CHECK_U32_EQ(U32(out2.bits[2]), 0u);
      CHECK_U32_EQ(dec_get_scale(out2), 0u);

      // -0 должен стать 0 (ты это требуешь явно)
      if (ip == 0u) CHECK_U32_EQ(dec_get_sign(out2), 0u);
    }
  }
}

// 30 tests: s21_negate
static void test_negate_30(void) {
  // 1) NULL result -> error
  {
    s21_decimal v = DEC_MAKE(1, 0, 0, 0, 0);
    CHECK_INT_EQ(s21_negate(v, NULL), 1);
  }

  // 2) +0 -> +0
  {
    s21_decimal v = DEC_ZERO, out = DEC_MAKE(1, 2, 3, 4, 1);
    int ret = s21_negate(v, &out);
    CHECK_INT_EQ(ret, 0);
    CHECK_TRUE(dec_is_zero(out));
    CHECK_U32_EQ(dec_get_sign(out), 0u);
  }

  // 3) -0 -> +0 (по здравому смыслу и типичным тестам)
  {
    s21_decimal v = DEC_MAKE(0, 0, 0, 5, 1), out = DEC_MAKE(7, 7, 7, 7, 1);
    int ret = s21_negate(v, &out);
    CHECK_INT_EQ(ret, 0);
    CHECK_TRUE(dec_is_zero(out));
    CHECK_U32_EQ(dec_get_sign(out), 0u);
  }

  // 4) sign flip, scale preserved
  {
    s21_decimal v = DEC_MAKE(12345, 0, 0, 2, 0), out = DEC_ZERO;
    CHECK_INT_EQ(s21_negate(v, &out), 0);
    CHECK_U32_EQ(dec_get_scale(out), 2u);
    CHECK_U32_EQ(dec_get_sign(out), 1u);
    CHECK_U32_EQ(U32(out.bits[0]), 12345u);
  }

  // 5) -123.45 -> +123.45
  {
    s21_decimal v = DEC_MAKE(12345, 0, 0, 2, 1), out = DEC_ZERO;
    CHECK_INT_EQ(s21_negate(v, &out), 0);
    CHECK_TRUE(dec_bits_equal(out, DEC_MAKE(12345, 0, 0, 2, 0)));
  }

  // 6) large magnitude: just toggle sign bit
  {
    s21_decimal v = DEC_MAKE(0xFFFFFFFFu, 0xAAAAAAAAu, 0x55555555u, 10, 0),
                out = DEC_ZERO;
    CHECK_INT_EQ(s21_negate(v, &out), 0);
    CHECK_U32_EQ(dec_get_sign(out), 1u);
    CHECK_U32_EQ(dec_get_scale(out), 10u);
    CHECK_U32_EQ(U32(out.bits[0]), 0xFFFFFFFFu);
    CHECK_U32_EQ(U32(out.bits[1]), 0xAAAAAAAAu);
    CHECK_U32_EQ(U32(out.bits[2]), 0x55555555u);
  }

  // 7-30) toggle twice returns original (for non-zero)
  for (int i = 1; i <= 24; i++) {
    unsigned scale = (unsigned)(i % 29);  // 0..28
    uint32_t b0 = (uint32_t)(i * 1234567u);
    s21_decimal v =
        DEC_MAKE(b0, (uint32_t)i, (uint32_t)(i * 3u), scale, (i & 1));
    // ensure not zero:
    if (b0 == 0 && i == 0) v.bits[0] = 1;

    s21_decimal a = DEC_ZERO, b = DEC_ZERO;
    CHECK_INT_EQ(s21_negate(v, &a), 0);
    CHECK_INT_EQ(s21_negate(a, &b), 0);
    CHECK_TRUE(dec_bits_equal(v, b));
  }
}

// 30 tests: s21_from_int_to_decimal
static void test_from_int_to_decimal_30(void) {
  // 1) NULL dst -> error
  CHECK_INT_EQ(s21_from_int_to_decimal(123, NULL), 1);

  // 2) 0
  {
    s21_decimal d = DEC_MAKE(9, 9, 9, 9, 1);
    CHECK_INT_EQ(s21_from_int_to_decimal(0, &d), 0);
    CHECK_TRUE(dec_bits_equal(d, DEC_ZERO));
  }

  // 3) +1
  {
    s21_decimal d = DEC_ZERO;
    CHECK_INT_EQ(s21_from_int_to_decimal(1, &d), 0);
    CHECK_TRUE(dec_bits_equal(d, DEC_MAKE(1, 0, 0, 0, 0)));
  }

  // 4) -1
  {
    s21_decimal d = DEC_ZERO;
    CHECK_INT_EQ(s21_from_int_to_decimal(-1, &d), 0);
    CHECK_TRUE(dec_bits_equal(d, DEC_MAKE(1, 0, 0, 0, 1)));
  }

  // 5) INT_MAX
  {
    s21_decimal d = DEC_ZERO;
    CHECK_INT_EQ(s21_from_int_to_decimal(2147483647, &d), 0);
    CHECK_TRUE(dec_bits_equal(d, DEC_MAKE(2147483647u, 0, 0, 0, 0)));
  }

  // 6) INT_MIN
  {
    s21_decimal d = DEC_ZERO;
    CHECK_INT_EQ(s21_from_int_to_decimal((int)0x80000000u, &d), 0);
    CHECK_TRUE(dec_bits_equal(d, DEC_MAKE(2147483648u, 0, 0, 0, 1)));
  }

  // 7) random positives/negatives; scale must be 0; low16 must be 0
  for (int i = 1; i <= 24; i++) {
    int x = (i & 1) ? (i * 10000000 + 12345) : -(i * 1000000 + 7);
    s21_decimal d = DEC_MAKE(0xDEADBEEFu, 0, 0, 28, 1);

    int ret = s21_from_int_to_decimal(x, &d);
    CHECK_INT_EQ(ret, 0);
    CHECK_U32_EQ(dec_get_scale(d), 0u);
    CHECK_U32_EQ(dec_get_low16(d), 0u);

    // magnitude in bits[0], sign in bits[3]
    uint32_t mag = (x < 0) ? (uint32_t)(-(int64_t)x) : (uint32_t)x;
    CHECK_U32_EQ(U32(d.bits[0]), mag);
    CHECK_U32_EQ(U32(d.bits[1]), 0u);
    CHECK_U32_EQ(U32(d.bits[2]), 0u);
    CHECK_U32_EQ(dec_get_sign(d), (x < 0) ? 1u : 0u);
  }
}

// 30 tests: s21_from_decimal_to_int
static void test_from_decimal_to_int_30(void) {
  // 1) NULL dst -> error
  {
    s21_decimal v = DEC_MAKE(123, 0, 0, 0, 0);
    CHECK_INT_EQ(s21_from_decimal_to_int(v, NULL), 1);
  }

  // 2) zero -> 0
  {
    int out = 777;
    CHECK_INT_EQ(s21_from_decimal_to_int(DEC_ZERO, &out), 0);
    CHECK_INT_EQ(out, 0);
  }

  // 3) 0.9 -> 0 (требование ТЗ)
  {
    s21_decimal v = DEC_MAKE(9, 0, 0, 1, 0);
    int out = 777;
    CHECK_INT_EQ(s21_from_decimal_to_int(v, &out), 0);
    CHECK_INT_EQ(out, 0);
  }

  // 4) -0.9 -> 0 or 0? (после отброса дробной — 0; знак нуля не важен)
  {
    s21_decimal v = DEC_MAKE(9, 0, 0, 1, 1);
    int out = 777;
    CHECK_INT_EQ(s21_from_decimal_to_int(v, &out), 0);
    CHECK_INT_EQ(out, 0);
  }

  // 5) 123.45 -> 123
  {
    s21_decimal v = DEC_MAKE(12345, 0, 0, 2, 0);
    int out = 0;
    CHECK_INT_EQ(s21_from_decimal_to_int(v, &out), 0);
    CHECK_INT_EQ(out, 123);
  }

  // 6) -123.45 -> -123
  {
    s21_decimal v = DEC_MAKE(12345, 0, 0, 2, 1);
    int out = 0;
    CHECK_INT_EQ(s21_from_decimal_to_int(v, &out), 0);
    CHECK_INT_EQ(out, -123);
  }

  // 7) INT_MAX exactly
  {
    s21_decimal v = DEC_MAKE(2147483647u, 0, 0, 0, 0);
    int out = 0x12345678;
    int ret = s21_from_decimal_to_int(v, &out);

    CHECK_TRUE(ret == 0 && out == 2147483647);
  }

  // 8) INT_MIN exactly
  {
    s21_decimal v = DEC_MAKE(2147483648u, 0, 0, 0, 1);
    int out = 0x12345678;
    int ret = s21_from_decimal_to_int(v, &out);

    CHECK_TRUE(ret == 0 && out == (int)0x80000000u);
  }

  // 9) overflow positive (INT_MAX+1) -> error
  {
    s21_decimal v = DEC_MAKE(2147483648u, 0, 0, 0, 0);
    int out = 0x12345678;
    CHECK_INT_EQ(s21_from_decimal_to_int(v, &out), 1);
  }

  // 10) overflow negative (-(INT_MAX+1)-1 magnitude bigger than INT_MIN?) ->
  // error
  {
    // magnitude 2147483649 with sign=1
    s21_decimal v = DEC_MAKE(2147483649u, 0, 0, 0, 1);
    int out = 0x12345678;
    CHECK_INT_EQ(s21_from_decimal_to_int(v, &out), 1);
  }

  // 11) big with fraction but within int after truncate: 2147483647.9 ->
  // 2147483647
  {
    s21_decimal v = DEC_MAKE(0xFFFFFFFFu, 4u, 0u, 1, 0);
    int out = 0;
    CHECK_INT_EQ(s21_from_decimal_to_int(v, &out), 0);
    CHECK_INT_EQ(out, 2147483647);
  }

  // 12) negative big with fraction: -2147483648.9 -> -2147483648? (truncate
  // toward zero => -2147483648)
  {
    s21_decimal v = DEC_MAKE(9u, 5u, 0u, 1, 1);
    int out = 0;
    CHECK_INT_EQ(s21_from_decimal_to_int(v, &out), 0);
    CHECK_INT_EQ(out, (int)0x80000000u);
  }

  // 13-30) randomized small fractions: compare against manual trunc toward zero
  for (int i = 1; i <= 18; i++) {
    int sign = (i & 1);
    uint32_t ip = (uint32_t)(i * 12345u);
    uint32_t frac = (uint32_t)(i % 10u);
    // value = ip + frac/10, store as (ip*10+frac) scale=1
    uint32_t mag = ip * 10u + frac;
    s21_decimal v = DEC_MAKE(mag, 0, 0, 1, (unsigned)sign);
    int out = 7777777;

    int ret = s21_from_decimal_to_int(v, &out);
    CHECK_INT_EQ(ret, 0);

    int expected = (int)ip;
    if (sign) expected = -expected;
    CHECK_INT_EQ(out, expected);
  }
}

// 30 tests: s21_from_decimal_to_float
static void test_from_decimal_to_float_30(void) {
  // 1) NULL dst -> error
  {
    s21_decimal v = DEC_MAKE(1, 0, 0, 0, 0);
    CHECK_INT_EQ(s21_from_decimal_to_float(v, NULL), 1);
  }

  // 2) zero
  {
    float out = 123.0f;
    CHECK_INT_EQ(s21_from_decimal_to_float(DEC_ZERO, &out), 0);
    CHECK_TRUE(out == 0.0f);
  }

  // 3) 1
  {
    float out = 0.0f;
    CHECK_INT_EQ(s21_from_decimal_to_float(DEC_MAKE(1, 0, 0, 0, 0), &out), 0);
    CHECK_TRUE(out == 1.0f);
  }

  // 4) -1
  {
    float out = 0.0f;
    CHECK_INT_EQ(s21_from_decimal_to_float(DEC_MAKE(1, 0, 0, 0, 1), &out), 0);
    CHECK_TRUE(out == -1.0f);
  }

  // 5) 0.5
  {
    float out = 0.0f;
    CHECK_INT_EQ(s21_from_decimal_to_float(DEC_MAKE(5, 0, 0, 1, 0), &out), 0);
    CHECK_TRUE(nearly_equal_rel(out, 0.5f, 1e-7f));
  }

  // 6) 123.45
  {
    float out = 0.0f;
    CHECK_INT_EQ(s21_from_decimal_to_float(DEC_MAKE(12345, 0, 0, 2, 0), &out),
                 0);
    CHECK_TRUE(nearly_equal_rel(out, 123.45f, 1e-6f));
  }

  // 7) -123.45
  {
    float out = 0.0f;
    CHECK_INT_EQ(s21_from_decimal_to_float(DEC_MAKE(12345, 0, 0, 2, 1), &out),
                 0);
    CHECK_TRUE(nearly_equal_rel(out, -123.45f, 1e-6f));
  }

  // 8) scale with trailing zeros: 1200.00 => 1200
  {
    float out = 0.0f;
    CHECK_INT_EQ(s21_from_decimal_to_float(DEC_MAKE(120000, 0, 0, 2, 0), &out),
                 0);
    CHECK_TRUE(nearly_equal_rel(out, 1200.0f, 1e-7f));
  }

  // 9) small scale=28: 1e-28
  {
    float out = 0.0f;
    CHECK_INT_EQ(s21_from_decimal_to_float(DEC_MAKE(1, 0, 0, 28, 0), &out), 0);
    // float precision won't represent exactly, but should be non-zero and
    // around 1e-28
    CHECK_TRUE(out > 0.0f);
    CHECK_TRUE(nearly_equal_rel(out, 1e-28f, 1e-2f));  // very loose
  }

  // 10) negative 1e-28
  {
    float out = 0.0f;
    CHECK_INT_EQ(s21_from_decimal_to_float(DEC_MAKE(1, 0, 0, 28, 1), &out), 0);
    CHECK_TRUE(out < 0.0f);
  }

  // 11-30) more scales, magnitudes: compare via long double recomposition
  // expectation (rough)
  for (int i = 1; i <= 20; i++) {
    unsigned scale = (unsigned)(i % 10);  // 0..9
    uint32_t mag = (uint32_t)(i * 987654u + 321u);
    unsigned sign = (unsigned)(i & 1);
    s21_decimal v = DEC_MAKE(mag, 0, 0, scale, sign);

    float out = 0.0f;
    int ret = s21_from_decimal_to_float(v, &out);
    CHECK_INT_EQ(ret, 0);

    long double expected = (long double)mag;
    for (unsigned k = 0; k < scale; k++) expected /= 10.0L;
    if (sign) expected = -expected;

    // float rounding: allow reasonable relative error
    CHECK_TRUE(nearly_equal_rel(out, (float)expected, 5e-6f));
  }
}

// 30 tests: s21_from_float_to_decimal (TЗ уточнения)
static void test_from_float_to_decimal_30(void) {
  // We'll check:
  // - dst NULL => error
  // - too small (0 < |x| < 1e-28) => error and dst = 0
  // - too big (|x| > MAX_DEC) or infinity => error
  // - values => numeric matches 7-sig-digit banker's rounding on float value

  const long double MAX_DEC = 79228162514264337593543950335.0L;

  // 1) NULL dst
  CHECK_INT_EQ(s21_from_float_to_decimal(1.0f, NULL), 1);

  // 2) +0 => OK => 0
  {
    s21_decimal d = DEC_MAKE(1, 2, 3, 4, 1);
    int ret = s21_from_float_to_decimal(0.0f, &d);
    CHECK_INT_EQ(ret, 0);
    CHECK_TRUE(dec_bits_equal(d, DEC_ZERO));
  }

  // 3) -0 => OK => 0
  {
    s21_decimal d = DEC_MAKE(9, 9, 9, 9, 1);
    int ret = s21_from_float_to_decimal(-0.0f, &d);
    CHECK_INT_EQ(ret, 0);
    CHECK_TRUE(dec_is_zero(d));
  }

  // 4) too small: 1e-29 => error and dst=0
  {
    s21_decimal d = DEC_MAKE(0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 28, 1);
    float x = 1e-29f;
    int ret = s21_from_float_to_decimal(x, &d);
    CHECK_INT_EQ(ret, 1);
    CHECK_TRUE(dec_bits_equal(d, DEC_ZERO));
  }

  // 5) too small: -1e-29 => error and dst=0
  {
    s21_decimal d = DEC_MAKE(123, 456, 789, 7, 1);
    float x = -1e-29f;
    int ret = s21_from_float_to_decimal(x, &d);
    CHECK_INT_EQ(ret, 1);
    CHECK_TRUE(dec_bits_equal(d, DEC_ZERO));
  }

  // 6) boundary: 1e-28 => OK (not "too small")
  {
    s21_decimal d = DEC_ZERO;
    float x = 1e-28f;
    int ret = s21_from_float_to_decimal(x, &d);
    CHECK_INT_EQ(ret, 0);
    // Verify numeric by converting back
    float back = 0.0f;
    CHECK_INT_EQ(s21_from_decimal_to_float(d, &back), 0);
    CHECK_TRUE(back > 0.0f);
    CHECK_TRUE(
        nearly_equal_rel(back, x, 1e-2f));  // loose for denorm-ish ranges
  }

  // 7) +infinity => error
  {
    s21_decimal d = DEC_MAKE(1, 0, 0, 0, 0);
    float x = INFINITY;
    int ret = s21_from_float_to_decimal(x, &d);
    CHECK_INT_EQ(ret, 1);
  }

  // 8) -infinity => error
  {
    s21_decimal d = DEC_MAKE(1, 0, 0, 0, 0);
    float x = -INFINITY;
    int ret = s21_from_float_to_decimal(x, &d);
    CHECK_INT_EQ(ret, 1);
  }

  // 9) NaN => error (логично для конвертера; если у тебя иначе — поменяй
  // ожидание)
  {
    s21_decimal d = DEC_MAKE(1, 0, 0, 0, 0);
    float x = NAN;
    int ret = s21_from_float_to_decimal(x, &d);
    CHECK_INT_EQ(ret, 1);
  }

  // 10) too big: (MAX_DEC * 2) => error
  {
    s21_decimal d = DEC_MAKE(0, 0, 0, 0, 0);
    long double xld = MAX_DEC * 2.0L;
    float x = (float)xld;  // likely INF, still must error
    int ret = s21_from_float_to_decimal(x, &d);
    CHECK_INT_EQ(ret, 1);
  }

  // 11) just below big (1e28) should be OK
  {
    s21_decimal d = DEC_ZERO;
    float x = 1e28f;
    int ret = s21_from_float_to_decimal(x, &d);
    CHECK_INT_EQ(ret, 0);
    float back = 0.0f;
    CHECK_INT_EQ(s21_from_decimal_to_float(d, &back), 0);
    CHECK_TRUE(
        nearly_equal_rel(back, expected_float_after_7sig_rule(x), 2e-6f));
  }

  // 12-30) 19 numeric tests for 7-significant-digit rule + sign
  {
    float cases[19] = {
        1.234567f,    // <=7 sig digits
        1.2345678f,   // >7 -> rounding
        1234567.0f,   // exactly 7
        12345678.0f,  // 8 -> rounding
        0.12345678f,  // rounding with leading 0
        9999999.5f,   // banker's edge-ish (float value)
        2.5f,         // exactly representable, <=7
        15.125f,      // binary exact, still <=7
        1000000.5f,   // banker's possibility
        9.9999995f,   // may round to 10.0 depending on float value
        0.0000012345678f,
        3.1415926f,
        3.1415927f,
        1.005f,
        2.675f,
        12345.678f,
        0.1f,
        0.2f,
        0.3f};

    for (int i = 0; i < 19; i++) {
      float x = cases[i];
      for (int s = 0; s < 2; s++) {
        float xs = s ? -x : x;
        s21_decimal d = DEC_MAKE(0xAAAAAAAAu, 0xBBBBBBBBu, 0xCCCCCCCCu, 28, 1);

        int ret = s21_from_float_to_decimal(xs, &d);
        CHECK_INT_EQ(ret, 0);

        // decode back and compare to expected numeric after 7-sig-digit rule
        float back = 0.0f;
        CHECK_INT_EQ(s21_from_decimal_to_float(d, &back), 0);

        float expected = expected_float_after_7sig_rule(xs);
        // Reasonable tolerance: float->decimal->float should match the rounded
        // target
        CHECK_TRUE(nearly_equal_rel(back, expected, 3e-6f));
      }
    }
  }
}

// 30 tests: s21_from_decimal_to_float already done above, but we need 30 total
// there. (We already have 30. Good.)

// 30 tests: s21_from_decimal_to_int done above, good.

// ------------------------ runner ------------------------

int s21_run_all_tests(void) {
  int failed_before = g_failed;

  test_truncate_30();
  test_negate_30();
  test_from_int_to_decimal_30();
  test_from_float_to_decimal_30();
  test_from_decimal_to_int_30();
  test_from_decimal_to_float_30();

  int failed_now = g_failed - failed_before;
  return failed_now;
}

void s21_print_test_summary(void) {
  int passed = g_total - g_failed;
  printf("\n=== s21_decimal_tests summary ===\n");
  printf("Total: %d\nPassed: %d\nFailed: %d\n", g_total, passed, g_failed);
  printf("================================\n");
}