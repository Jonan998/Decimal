#include "s21_decimal.h"
#include <string.h>

enum {
  S21_ARITH_OK = 0,
  S21_ARITH_POS_INF = 1,
  S21_ARITH_NEG_INF = 2,
  S21_ARITH_DIV_BY_ZERO = 3
};

enum { S21_OTHER_OK = 0, S21_OTHER_ERR = 1 };

static inline void dec_zero(s21_decimal *d) {
  if (d) memset(d, 0, sizeof(*d));
}

static inline int dec_get_sign(s21_decimal d) {
  return (uint32_t)d.bits[3] >> 31;
}

static inline void dec_set_sign(s21_decimal *d, int sign) {
  if (!d) return;
  uint32_t w = (uint32_t)d->bits[3];
  if (sign)
    w |= 0x80000000u;
  else
    w &= 0x7FFFFFFFu;
  d->bits[3] = (int)w;
}

static inline int dec_get_scale(s21_decimal d) {
  return (int)(((uint32_t)d.bits[3] >> 16) & 0xFFu);
}

static inline void dec_set_scale(s21_decimal *d, int scale) {
  if (!d) return;
  uint32_t w = (uint32_t)d->bits[3];
  w &= ~0x00FF0000u;
  w |= ((uint32_t)(scale & 0xFF) << 16);
  d->bits[3] = (int)w;
}

static inline int dec_is_zero(s21_decimal d) {
  return d.bits[0] == 0 && d.bits[1] == 0 && d.bits[2] == 0;
}

static inline void dec_normalize_zero(s21_decimal *d) {
  if (!d) return;
  if (d->bits[0] == 0 && d->bits[1] == 0 && d->bits[2] == 0) {
    d->bits[3] = 0;
  }
}

typedef struct {
  uint32_t w[6];
} big192;

static inline void big_zero(big192 *b) { memset(b, 0, sizeof(*b)); }

static inline int big_is_zero(const big192 *b) {
  return (b->w[0] | b->w[1] | b->w[2] | b->w[3] | b->w[4] | b->w[5]) == 0;
}

static inline void big_from_dec96(big192 *b, s21_decimal d) {
  big_zero(b);
  b->w[0] = (uint32_t)d.bits[0];
  b->w[1] = (uint32_t)d.bits[1];
  b->w[2] = (uint32_t)d.bits[2];
}

static inline void dec96_from_big(s21_decimal *d, const big192 *b) {
  d->bits[0] = (int)b->w[0];
  d->bits[1] = (int)b->w[1];
  d->bits[2] = (int)b->w[2];
}

static inline int big_fits_dec96(const big192 *b) {
  return b->w[3] == 0 && b->w[4] == 0 && b->w[5] == 0;
}

static int big_cmp(const big192 *a, const big192 *b) {
  for (int i = 5; i >= 0; --i) {
    if (a->w[i] < b->w[i]) return -1;
    if (a->w[i] > b->w[i]) return 1;
  }
  return 0;
}

static void big_add(big192 *res, const big192 *a, const big192 *b) {
  uint64_t carry = 0;
  for (int i = 0; i < 6; ++i) {
    uint64_t sum = (uint64_t)a->w[i] + b->w[i] + carry;
    res->w[i] = (uint32_t)sum;
    carry = sum >> 32;
  }
}

static void big_sub(big192 *res, const big192 *a, const big192 *b) {
  uint64_t borrow = 0;
  for (int i = 0; i < 6; ++i) {
    uint64_t av = (uint64_t)a->w[i];
    uint64_t bv = (uint64_t)b->w[i];
    uint64_t diff = av - bv - borrow;
    res->w[i] = (uint32_t)diff;
    borrow = (diff >> 63) & 1u;
  }
}

static uint32_t big_get_bit(const big192 *a, int bit) {
  int idx = bit / 32;
  int off = bit % 32;
  if (idx < 0 || idx >= 6) return 0;
  return (a->w[idx] >> off) & 1u;
}

static void big_set_bit(big192 *a, int bit, uint32_t v) {
  int idx = bit / 32;
  int off = bit % 32;
  if (idx < 0 || idx >= 6) return;
  uint32_t mask = 1u << off;
  if (v)
    a->w[idx] |= mask;
  else
    a->w[idx] &= ~mask;
}

static void big_shl1(big192 *a) {
  uint32_t carry = 0;
  for (int i = 0; i < 6; ++i) {
    uint32_t new_carry = a->w[i] >> 31;
    a->w[i] = (a->w[i] << 1) | carry;
    carry = new_carry;
  }
}

static void big_mul10(big192 *a) {
  big192 x2 = *a;
  big192 x8 = *a;
  big_shl1(&x2);
  big_shl1(&x8);
  big_shl1(&x8);
  big_shl1(&x8);
  big192 sum;
  big_add(&sum, &x2, &x8);
  *a = sum;
}

static uint32_t big_div10(big192 *a) {
  uint64_t rem = 0;
  for (int i = 5; i >= 0; --i) {
    uint64_t cur = (rem << 32) | a->w[i];
    a->w[i] = (uint32_t)(cur / 10u);
    rem = cur % 10u;
  }
  return (uint32_t)rem;
}
static int big_is_odd(const big192 *a) { return (a->w[0] & 1u) != 0u; }

static int bankers_should_round_up(uint32_t last_digit, int has_more,
                                   int q_is_odd) {
  if (last_digit > 5) return 1;
  if (last_digit < 5) return 0;
  if (has_more) return 1;
  return q_is_odd ? 1 : 0;
}

static void big_div10_pow_bankers(big192 *mant, int k) {
  if (k <= 0) return;

  int has_more = 0;
  uint32_t last = 0;

  for (int i = 0; i < k; ++i) {
    uint32_t r = big_div10(mant);
    if (i < k - 1) {
      if (r != 0) has_more = 1;
    } else {
      last = r;
    }
  }

  if (bankers_should_round_up(last, has_more, big_is_odd(mant))) {
    big192 one;
    big_zero(&one);
    one.w[0] = 1u;
    big192 sum;
    big_add(&sum, mant, &one);
    *mant = sum;
  }
}

static void big_div10_pow_half_up(big192 *mant, int k) {
  if (k <= 0) return;

  uint32_t last = 0;
  for (int i = 0; i < k; ++i) {
    uint32_t r = big_div10(mant);
    if (i == k - 1) last = r;
  }

  if (last >= 5) {
    big192 one;
    big_zero(&one);
    one.w[0] = 1u;
    big192 sum;
    big_add(&sum, mant, &one);
    *mant = sum;
  }
}

static int dec_validate(s21_decimal d) {
  uint32_t w = (uint32_t)d.bits[3];
  uint32_t low16 = w & 0xFFFFu;
  uint32_t mid7 = (w >> 24) & 0x7Fu;
  int scale = (int)((w >> 16) & 0xFFu);
  if (low16 != 0) return 0;
  if (mid7 != 0) return 0;
  if (scale < 0 || scale > 28) return 0;
  return 1;
}

static int align_scales(big192 *m1, int *s1, big192 *m2, int *s2) {
  while (*s1 != *s2) {
    if (*s1 < *s2) {
      big_mul10(m1);
      (*s1)++;
    } else {
      big_mul10(m2);
      (*s2)++;
    }
    if (*s1 > 28 || *s2 > 28) return 0;
  }
  return 1;
}

static int fit_to_dec96_with_scale(big192 *mant, int *scale) {
  while (!big_fits_dec96(mant) && *scale > 0) {
    big_div10_pow_bankers(mant, 1);
    (*scale)--;
  }
  return big_fits_dec96(mant);
}

static int smart_align_for_addsub(big192 *m1, int *s1, big192 *m2, int *s2) {
  if (!align_scales(m1, s1, m2, s2)) return 0;

  return 1;
}

static int dec_cmp_abs(s21_decimal a, s21_decimal b) {
  big192 m1, m2;
  big_from_dec96(&m1, a);
  big_from_dec96(&m2, b);
  int s1 = dec_get_scale(a);
  int s2 = dec_get_scale(b);

  while (s1 < s2) {
    big_mul10(&m1);
    s1++;
  }
  while (s2 < s1) {
    big_mul10(&m2);
    s2++;
  }

  return big_cmp(&m1, &m2);
}

static int add_abs(s21_decimal a, s21_decimal b, int sign, s21_decimal *out) {
  big192 m1, m2;
  big_from_dec96(&m1, a);
  big_from_dec96(&m2, b);
  int s1 = dec_get_scale(a);
  int s2 = dec_get_scale(b);

  if (!smart_align_for_addsub(&m1, &s1, &m2, &s2))
    return sign ? S21_ARITH_NEG_INF : S21_ARITH_POS_INF;

  big192 sum;
  big_add(&sum, &m1, &m2);

  int scale = s1;
  if (!fit_to_dec96_with_scale(&sum, &scale)) {
    return sign ? S21_ARITH_NEG_INF : S21_ARITH_POS_INF;
  }

  dec_zero(out);
  dec96_from_big(out, &sum);
  dec_set_scale(out, scale);
  dec_set_sign(out, sign);
  dec_normalize_zero(out);
  return S21_ARITH_OK;
}

static int sub_abs_big_small(s21_decimal big, s21_decimal small, int sign,
                             s21_decimal *out) {
  big192 m1, m2;
  big_from_dec96(&m1, big);
  big_from_dec96(&m2, small);
  int s1 = dec_get_scale(big);
  int s2 = dec_get_scale(small);

  while (s1 < s2) {
    big_mul10(&m1);
    s1++;
  }
  while (s2 < s1) {
    big_mul10(&m2);
    s2++;
  }

  big192 diff;
  big_sub(&diff, &m1, &m2);

  int scale = s1;

  if (!fit_to_dec96_with_scale(&diff, &scale)) {
    return sign ? S21_ARITH_NEG_INF : S21_ARITH_POS_INF;
  }

  dec_zero(out);
  dec96_from_big(out, &diff);
  dec_set_scale(out, scale);
  dec_set_sign(out, sign);
  dec_normalize_zero(out);
  return S21_ARITH_OK;
}

int s21_add(s21_decimal v1, s21_decimal v2, s21_decimal *result) {
  if (!result) return S21_ARITH_POS_INF;
  dec_zero(result);

  if (!dec_validate(v1) || !dec_validate(v2)) return S21_ARITH_POS_INF;

  int s1 = dec_get_sign(v1);
  int s2 = dec_get_sign(v2);

  if (dec_is_zero(v1)) {
    *result = v2;
    dec_normalize_zero(result);
    return S21_ARITH_OK;
  }
  if (dec_is_zero(v2)) {
    *result = v1;
    dec_normalize_zero(result);
    return S21_ARITH_OK;
  }

  if (s1 == s2) {
    return add_abs(v1, v2, s1, result);
  } else {
    int cmp = dec_cmp_abs(v1, v2);

    if (cmp == 0) {
      dec_zero(result);
      return S21_ARITH_OK;
    } else if (cmp > 0) {
      return sub_abs_big_small(v1, v2, s1, result);
    } else {
      return sub_abs_big_small(v2, v1, s2, result);
    }
  }
}

int s21_sub(s21_decimal v1, s21_decimal v2, s21_decimal *result) {
  if (!result) return S21_ARITH_POS_INF;
  s21_decimal neg = v2;
  dec_set_sign(&neg, !dec_get_sign(v2));
  return s21_add(v1, neg, result);
}

static int mul_core(s21_decimal a, s21_decimal b, big192 *prod, int *scale) {
  uint32_t x[3] = {(uint32_t)a.bits[0], (uint32_t)a.bits[1],
                   (uint32_t)a.bits[2]};
  uint32_t y[3] = {(uint32_t)b.bits[0], (uint32_t)b.bits[1],
                   (uint32_t)b.bits[2]};
  big_zero(prod);

  for (int i = 0; i < 3; ++i) {
    uint64_t carry = 0;
    for (int j = 0; j < 3; ++j) {
      int k = i + j;
      uint64_t cur = (uint64_t)prod->w[k] + (uint64_t)x[i] * y[j] + carry;
      prod->w[k] = (uint32_t)cur;
      carry = cur >> 32;
    }
    prod->w[i + 3] += (uint32_t)carry;
  }

  while (*scale > 28) {
    big_div10_pow_bankers(prod, 1);
    (*scale)--;
  }
  return 0;
}

int s21_mul(s21_decimal v1, s21_decimal v2, s21_decimal *result) {
  int code = S21_ARITH_OK;
  if (!result) return S21_ARITH_POS_INF;  // check
  dec_zero(result);

  do {
    if (!dec_validate(v1) || !dec_validate(v2)) {
      code = S21_ARITH_POS_INF;
      break;
    }
    if (dec_is_zero(v1) || dec_is_zero(v2)) break;

    int sign = dec_get_sign(v1) ^ dec_get_sign(v2);
    int scale = dec_get_scale(v1) + dec_get_scale(v2);
    big192 prod;

    mul_core(v1, v2, &prod, &scale);
    if (!fit_to_dec96_with_scale(&prod, &scale)) {
      code = sign ? S21_ARITH_NEG_INF : S21_ARITH_POS_INF;
      break;
    }

    dec96_from_big(result, &prod);
    dec_set_scale(result, scale);
    dec_set_sign(result, sign);
    dec_normalize_zero(result);
  } while (0);

  return code;
}

static void big_div_mod_192_by_96(const big192 *num, const big192 *div,
                                  big192 *quot, big192 *rem) {
  big_zero(quot);
  big_zero(rem);

  for (int bit = 191; bit >= 0; --bit) {
    big_shl1(rem);
    rem->w[0] |= big_get_bit(num, bit);

    if (big_cmp(rem, div) >= 0) {
      big192 tmp;
      big_sub(&tmp, rem, div);
      *rem = tmp;
      big_set_bit(quot, bit, 1u);
    }
  }
}

static void div_fraction(big192 *q, big192 *r, big192 *den, int *scale) {
  while (!big_is_zero(r) && *scale < 28) {
    big_mul10(q);
    big_mul10(r);

    big192 dq, dr, qn;
    big_div_mod_192_by_96(r, den, &dq, &dr);
    big_add(&qn, q, &dq);
    *q = qn;
    *r = dr;
    (*scale)++;
  }
}

static void div_round_last(big192 *q, big192 *r, big192 *den) {
  if (big_is_zero(r)) return;

  big192 r10, dq, dr;
  r10 = *r;
  big_mul10(&r10);
  big_div_mod_192_by_96(&r10, den, &dq, &dr);

  if (bankers_should_round_up(dq.w[0], !big_is_zero(&dr), (q->w[0] & 1u))) {
    big192 one, qn;
    big_zero(&one);
    one.w[0] = 1u;
    big_add(&qn, q, &one);
    *q = qn;
  }
}

int s21_div(s21_decimal v1, s21_decimal v2, s21_decimal *result) {
  if (!result) return S21_ARITH_POS_INF;  // check
  if (dec_is_zero(v2)) return S21_ARITH_DIV_BY_ZERO;

  int code = S21_ARITH_OK;
  dec_zero(result);

  do {
    if (!dec_validate(v1) || !dec_validate(v2)) {
      code = S21_ARITH_POS_INF;
      break;
    }
    if (dec_is_zero(v1)) break;

    int sign = dec_get_sign(v1) ^ dec_get_sign(v2);
    int scale = dec_get_scale(v1) - dec_get_scale(v2);
    big192 num, den, q, r;

    big_from_dec96(&num, v1);
    big_from_dec96(&den, v2);
    while (scale < 0) {
      big_mul10(&num);
      scale++;
    }

    big_div_mod_192_by_96(&num, &den, &q, &r);
    div_fraction(&q, &r, &den, &scale);
    if (scale == 28) div_round_last(&q, &r, &den);

    if (!fit_to_dec96_with_scale(&q, &scale)) {
      code = sign ? S21_ARITH_NEG_INF : S21_ARITH_POS_INF;
      break;
    }

    dec96_from_big(result, &q);
    dec_set_scale(result, scale);
    dec_set_sign(result, sign);
    dec_normalize_zero(result);
  } while (0);

  return code;
}

static int dec_truncate_internal(s21_decimal v, s21_decimal *out,
                                 int *had_frac) {
  if (!out) return S21_OTHER_ERR;
  dec_zero(out);
  if (!dec_validate(v)) return S21_OTHER_ERR;

  int scale = dec_get_scale(v);
  int sign = dec_get_sign(v);

  big192 m;
  big_from_dec96(&m, v);

  int frac = 0;
  for (int i = 0; i < scale; ++i) {
    uint32_t r = big_div10(&m);
    if (r != 0) frac = 1;
  }

  if (!big_fits_dec96(&m)) return S21_OTHER_ERR;

  dec96_from_big(out, &m);
  dec_set_scale(out, 0);
  dec_set_sign(out, sign);
  dec_normalize_zero(out);

  if (had_frac) *had_frac = frac;
  return S21_OTHER_OK;
}

int s21_floor(s21_decimal value, s21_decimal *result) {
  if (!result) return S21_OTHER_ERR;
  dec_zero(result);
  if (!dec_validate(value)) return S21_OTHER_ERR;

  int sign = dec_get_sign(value);
  int had_frac = 0;
  s21_decimal trunc;
  if (dec_truncate_internal(value, &trunc, &had_frac) != S21_OTHER_OK)
    return S21_OTHER_ERR;

  if (sign && had_frac && !dec_is_zero(trunc)) {
    big192 m;
    big_from_dec96(&m, trunc);
    big192 one;
    big_zero(&one);
    one.w[0] = 1u;
    big192 sum;
    big_add(&sum, &m, &one);

    if (!big_fits_dec96(&sum)) return S21_OTHER_ERR;

    dec_zero(result);
    dec96_from_big(result, &sum);
    dec_set_scale(result, 0);
    dec_set_sign(result, 1);
    dec_normalize_zero(result);
  } else if (sign && had_frac && dec_is_zero(trunc)) {
    s21_decimal minus_one;
    dec_zero(&minus_one);
    minus_one.bits[0] = 1;
    dec_set_sign(&minus_one, 1);
    dec_set_scale(&minus_one, 0);
    *result = minus_one;
  } else {
    *result = trunc;
  }
  return S21_OTHER_OK;
}

int s21_round(s21_decimal value, s21_decimal *result) {
  if (!result) return S21_OTHER_ERR;
  dec_zero(result);
  if (!dec_validate(value)) return S21_OTHER_ERR;

  int sign = dec_get_sign(value);
  int scale = dec_get_scale(value);

  if (scale == 0) {
    *result = value;
    dec_normalize_zero(result);
    return S21_OTHER_OK;
  }

  big192 m;
  big_from_dec96(&m, value);

  big_div10_pow_half_up(&m, scale);

  if (!big_fits_dec96(&m)) return S21_OTHER_ERR;

  dec_zero(result);
  dec96_from_big(result, &m);
  dec_set_scale(result, 0);
  dec_set_sign(result, sign);
  dec_normalize_zero(result);
  return S21_OTHER_OK;
}

int get_bit(s21_decimal d, int index) {
    int mask = 1 << (index % 32);
    return (d.bits[index / 32] & mask) != 0;
}

int get_sign(s21_decimal d) {
    return (d.bits[3] >> 31) & 1;
}

int get_scale(s21_decimal d) {
    return (d.bits[3] >> 16) & 0xFF;
}

int mul_by_10(s21_decimal *d) {
    unsigned long long overflow = 0;
    for (int i = 0; i < 3; i++) {
        unsigned long long buffer = (unsigned int)d->bits[i];
        unsigned long long result = buffer * 10 + overflow;
        d->bits[i] = (int)(result & 0xFFFFFFFF);
        overflow = result >> 32;
    }
    return (overflow > 0);
}

void normalize(s21_decimal *d1, s21_decimal *d2) {
    int scale1 = get_scale(*d1);
    int scale2 = get_scale(*d2);
    
    if (scale1 == scale2) return;

    if (scale1 < scale2) {
        while (scale1 < scale2) {
            s21_decimal buffer = *d1;
            if (mul_by_10(d1)) {
                *d1 = buffer;
                break; 
            }
            scale1++;
        }
        d1->bits[3] = (scale1 << 16) | (get_sign(*d1) << 31);
    } else {
        while (scale2 < scale1) {
            s21_decimal buffer = *d2;
            if (mul_by_10(d2)) {
                *d2 = buffer;
                break; 
            }
            scale2++;
        }
        d2->bits[3] = (scale2 << 16) | (get_sign(*d2) << 31);
    }
}

int compare_mantissa(s21_decimal val1, s21_decimal val2) {
    for (int i = 95; i >= 0; i--) {
        int bit1 = get_bit(val1, i);
        int bit2 = get_bit(val2, i);
        if (bit1 > bit2) return 1;
        if (bit1 < bit2) return -1;
    }
    return 0;
}

int s21_is_equal(s21_decimal val1, s21_decimal val2) {
    int sum1 = val1.bits[0] + val1.bits[1] + val1.bits[2];
    int sum2 = val2.bits[0] + val2.bits[1] + val2.bits[2];
    if (sum1 == 0 && sum2 == 0) return 1;

    if (get_sign(val1) != get_sign(val2)) return 0;

    s21_decimal temp1 = val1;
    s21_decimal temp2 = val2;
    normalize(&temp1, &temp2);

    if (get_scale(temp1) != get_scale(temp2)) {
        return 0;
    }

    return compare_mantissa(temp1, temp2) == 0;
}

int s21_is_less(s21_decimal val1, s21_decimal val2) {
    int sum1 = val1.bits[0] + val1.bits[1] + val1.bits[2];
    int sum2 = val2.bits[0] + val2.bits[1] + val2.bits[2];
    if (sum1 == 0 && sum2 == 0) return 0;

    int sign1 = get_sign(val1);
    int sign2 = get_sign(val2);

    if (sign1 == 0 && sign2 == 1) return 0; 
    if (sign1 == 1 && sign2 == 0) return 1; 

    s21_decimal temp1 = val1;
    s21_decimal temp2 = val2;
    normalize(&temp1, &temp2);
    int scale1 = get_scale(temp1);
    int scale2 = get_scale(temp2);

    if (scale1 != scale2) {
        if (sign1 == 0) {
            return (scale1 > scale2);
        } else {
            return (scale1 < scale2);
        }
    }

    int res = compare_mantissa(temp1, temp2);

    if (sign1 == 0) return (res == -1);
    else return (res == 1);
}

int s21_is_less_or_equal(s21_decimal val1, s21_decimal val2) {
    return s21_is_less(val1, val2) || s21_is_equal(val1, val2);
}

int s21_is_greater(s21_decimal val1, s21_decimal val2) {
    return !s21_is_less_or_equal(val1, val2);
}

int s21_is_greater_or_equal(s21_decimal val1, s21_decimal val2) {
    return !s21_is_less(val1, val2);
}

int s21_is_not_equal(s21_decimal val1, s21_decimal val2) {
    return !s21_is_equal(val1, val2);
}