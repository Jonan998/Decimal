#include "transformations.h"

#define INT_ABS_MIN 2147483648u

void calculate_mantissa(s21_decimal src, int scale, uint32_t *w) {
  int n = 0;
  uint64_t cur;
  w[0] = (uint32_t)src.bits[0];
  w[1] = (uint32_t)src.bits[1];
  w[2] = (uint32_t)src.bits[2];
  while (n < scale) {
    uint64_t rem = 0;
    for (int k = 2; k >= 0; k--) {
      cur = ((uint64_t)rem << 32) | (uint32_t)w[k];
      w[k] = (uint32_t)(cur / 10);
      rem = cur % 10;
    }
    n += 1;
  }
}

int s21_from_decimal_to_int(s21_decimal src, int *dst) {
  int problem = 0;

  if (dst == NULL) return 1;

  uint32_t b3 = (uint32_t)src.bits[3];
  unsigned scale = (unsigned)((b3 >> 16) & 0xFFu);
  unsigned sign = (unsigned)((b3 >> 31) & 1u);
  uint32_t w[3] = {0u, 0u, 0u};

  if (scale > 28u) problem = 1;
  if ((b3 & 0xFFFFu) != 0u) problem = 1;
  if (((b3 >> 24) & 0x7Fu) != 0u) problem = 1;

  if (!problem) calculate_mantissa(src, (int)scale, w);

  if (!problem && (w[1] != 0u || w[2] != 0u)) problem = 1;

  if (!problem) {
    uint32_t x = w[0];

    if (sign == 0u) {
      if (x > (uint32_t)INT_MAX) problem = 1;
      if (!problem) *dst = (int)x;
    } else {
      uint32_t abs_min = (uint32_t)INT_MAX + 1u;
      if (x > abs_min) problem = 1;
      if (!problem) *dst = (x == abs_min) ? INT_MIN : -(int)x;
    }
  }

  return problem;
}

int s21_from_int_to_decimal(int src, s21_decimal *dst) {
  int problem = 0;

  if (dst == NULL) {
    problem = 1;
  }

  if (!problem) {
    int sign = src >= 0 ? 0 : 1;

    dst->bits[0] = 0u;
    dst->bits[1] = 0u;
    dst->bits[2] = 0u;
    dst->bits[3] = 0u;
    if (sign == 0) {
      dst->bits[3] = 0u << 31;
      dst->bits[0] = src;
    } else {
      dst->bits[3] = 1u << 31;
      if (src == INT_MIN)
        dst->bits[0] = (1u << 31);
      else
        dst->bits[0] = -src;
    }
  }

  return problem;
}

static void reset_bits(s21_decimal *src) {
  src->bits[0] &= ~(0xFFFFFFFF);
  src->bits[1] &= ~(0xFFFFFFFF);
  src->bits[2] &= ~(0xFFFFFFFF);
  src->bits[3] &= ~(0xFFFFFFFF);
}

static int u96_is_zero(const uint32_t w[3]) {
  int ok = 0;
  if (w[0] == 0u && w[1] == 0u && w[2] == 0u) ok = 1;
  return ok;
}

static void u96_set_u64(uint32_t w[3], uint64_t v) {
  w[0] = (uint32_t)(v & 0xFFFFFFFFu);
  w[1] = (uint32_t)((v >> 32) & 0xFFFFFFFFu);
  w[2] = 0u;
}

static int u96_mul10(uint32_t w[3]) {
  int overflow = 0;
  uint64_t carry = 0ull;

  for (int i = 0; i < 3; i++) {
    uint64_t v = (uint64_t)w[i] * 10ull + carry;
    w[i] = (uint32_t)v;
    carry = v >> 32;
  }

  if (carry != 0ull) overflow = 1;
  return overflow;
}

static uint32_t u96_div10(uint32_t w[3]) {
  uint64_t rem = 0ull;

  for (int i = 2; i >= 0; i--) {
    uint64_t cur = (rem << 32) | (uint64_t)w[i];
    w[i] = (uint32_t)(cur / 10ull);
    rem = cur % 10ull;
  }

  return (uint32_t)rem;
}

static uint32_t u96_mod10(const uint32_t w[3]) {
  uint32_t tmp[3] = {w[0], w[1], w[2]};
  return u96_div10(tmp);
}

static int u96_cmp(const uint32_t a[3], const uint32_t b[3]) {
  int cmp = 0;

  for (int i = 2; i >= 0 && cmp == 0; i--) {
    if (a[i] < b[i]) cmp = -1;
    if (a[i] > b[i]) cmp = 1;
  }

  return cmp;
}

static void u96_set_max(uint32_t w[3]) {
  w[0] = 0xFFFFFFFFu;
  w[1] = 0xFFFFFFFFu;
  w[2] = 0xFFFFFFFFu;
}

static int u96_add1(uint32_t w[3]) {
  int overflow = 0;
  uint64_t s = (uint64_t)w[0] + 1ull;
  w[0] = (uint32_t)s;

  s = (s >> 32) + (uint64_t)w[1];
  w[1] = (uint32_t)s;

  s = (s >> 32) + (uint64_t)w[2];
  w[2] = (uint32_t)s;

  if ((s >> 32) != 0ull) overflow = 1;
  return overflow;
}

static int parse_sign_part(const char **pp, int *sign) {
  int err = 0;

  if (pp == NULL || *pp == NULL || sign == NULL) {
    err = 1;
  } else {
    const char *p = *pp;
    *sign = 0;

    if (*p == '-') {
      *sign = 1;
      p++;
    } else if (*p == '+') {
      p++;
    }

    *pp = p;
  }

  return err;
}

static int parse_exp_part(const char **pp, int *exp_e) {
  int err = 0;

  if (pp == NULL || *pp == NULL || exp_e == NULL) {
    err = 1;
  } else {
    const char *p = *pp;
    int has_exp = (*p == 'e' || *p == 'E');

    *exp_e = 0;

    if (has_exp) {
      int esign = 1;
      int eabs = 0;
      int have_digit = 0;

      p++;

      if (*p == '-') {
        esign = -1;
        p++;
      } else if (*p == '+') {
        p++;
      }

      while (*p != '\0' && isdigit((unsigned char)*p) && !err) {
        have_digit = 1;
        eabs = eabs * 10 + (*p - '0');
        p++;
      }

      if (!have_digit) err = 1;
      if (!err) *exp_e = esign * eabs;
    }

    *pp = p;
  }

  return err;
}

static int parse_g7_string(const char *buf, int *sign, char digits[32], int *nd,
                           int *frac, int *exp_e) {
  if (buf == NULL || sign == NULL || digits == NULL || nd == NULL ||
      frac == NULL || exp_e == NULL) {
    return 1;
  }

  int err = 0;
  const char *p = buf;
  int seen_dot = 0;

  *sign = 0;
  *nd = 0;
  *frac = 0;
  *exp_e = 0;
  digits[0] = '\0';

  err = parse_sign_part(&p, sign);

  while (!err && *p != '\0' && *p != 'e' && *p != 'E') {
    if (*p == '.') {
      seen_dot = 1;
      p++;
    } else if (isdigit((unsigned char)*p)) {
      if (*nd < 31) {
        digits[*nd] = *p;
        (*nd)++;
        if (seen_dot) (*frac)++;
        p++;
      } else {
        err = 1;
      }
    } else {
      err = 1;
    }
  }

  if (!err) {
    digits[*nd] = '\0';
    err = parse_exp_part(&p, exp_e);
  }

  if (!err && *nd == 0) err = 1;
  if (!err && *p != '\0') err = 1;

  return err;
}

static int reduce_scale_to_28(uint32_t mant[3], int *scale) {
  int err = 0;

  while (*scale > 28 && !err) {
    uint32_t rem = u96_div10(mant);
    int round_up = 0;

    if (rem > 5u) {
      round_up = 1;
    } else if (rem == 5u) {
      uint32_t last = u96_mod10(mant);
      if ((last & 1u) != 0u) round_up = 1;
    }

    if (round_up) {
      if (u96_add1(mant)) err = 1;
    }

    (*scale)--;
  }

  return err;
}

static void strip_leading_zeros(char digits[32], int *nd) {
  int lead = 0;

  while (lead < (*nd - 1) && digits[lead] == '0') lead++;

  if (lead > 0) {
    for (int i = lead; i < *nd; i++) digits[i - lead] = digits[i];
    *nd -= lead;
    digits[*nd] = '\0';
  }
}

static uint64_t digits_to_u64(const char digits[32], int nd) {
  uint64_t v = 0ull;
  for (int i = 0; i < nd; i++) v = v * 10ull + (uint64_t)(digits[i] - '0');
  return v;
}

static int apply_pow10_u96(uint32_t mant[3], int exp10) {
  int err = 0;
  for (int i = 0; i < exp10 && !err; i++) {
    if (u96_mul10(mant)) err = 1;
  }
  return err;
}

static void normalize_scale_by_10(uint32_t mant[3], int *scale) {
  while (*scale > 0 && !u96_is_zero(mant) && u96_mod10(mant) == 0u) {
    (void)u96_div10(mant);
    (*scale)--;
  }
}

static int check_u96_fits_decimal(const uint32_t mant[3]) {
  int err = 0;
  uint32_t maxv[3];
  u96_set_max(maxv);
  if (u96_cmp(mant, maxv) > 0) err = 1;
  return err;
}

static void write_decimal(s21_decimal *dst, const uint32_t mant[3], int scale,
                          int sign) {
  dst->bits[0] = (int)mant[0];
  dst->bits[1] = (int)mant[1];
  dst->bits[2] = (int)mant[2];

  dst->bits[3] = 0;
  dst->bits[3] |= ((uint32_t)(scale & 0xFF) << 16);
  if (sign) dst->bits[3] |= (1u << 31);
}

int s21_from_float_to_decimal(float src, s21_decimal *dst) {
  if (dst == NULL) return 1;

  int ret = 1;
  int err = 0;

  reset_bits(dst);

  if (!isfinite(src)) err = 1;

  float ax = fabsf(src);
  if (!err && ax > 0.0f && ax < 1e-28f) err = 1;

  if (!err && ax == 0.0f) {
    ret = 0;
  } else if (!err) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%.7g", src);

    int sign = 0, nd = 0, frac = 0, exp_e = 0;
    char digits[32];

    err = parse_g7_string(buf, &sign, digits, &nd, &frac, &exp_e);

    if (!err) {
      strip_leading_zeros(digits, &nd);

      uint64_t dig = digits_to_u64(digits, nd);
      uint32_t mant[3] = {0u, 0u, 0u};
      u96_set_u64(mant, dig);

      int exp10 = exp_e - frac;
      int scale = 0;

      if (exp10 >= 0) {
        scale = 0;
        err = apply_pow10_u96(mant, exp10);
      } else {
        scale = -exp10;
      }

      if (!err) err = reduce_scale_to_28(mant, &scale);
      if (!err) normalize_scale_by_10(mant, &scale);
      if (!err) err = check_u96_fits_decimal(mant);

      if (!err) {
        write_decimal(dst, mant, scale, sign);
        ret = 0;
      }
    }
  }

  if (ret != 0) reset_bits(dst);
  return ret;
}

int s21_from_decimal_to_float(s21_decimal src, float *dst) {
  int problem = 0;

  if (!dst) problem = 1;

  uint32_t b3 = (uint32_t)src.bits[3];
  if (b3 & 0xFFFFu) problem = 1;
  if ((b3 >> 24) & 0x7Fu) problem = 1;

  if (!problem) {
    int scale = (b3 >> 16) & 0xFF;

    if (scale > 28) problem = 1;

    if (!problem) {
      long double acc = (long double)(uint32_t)src.bits[2];
      acc = acc * 4294967296.0L + (long double)(uint32_t)src.bits[1];
      acc = acc * 4294967296.0L + (long double)(uint32_t)src.bits[0];

      acc /= powl(10.0L, scale);

      int sign = (b3 >> 31) & 1;
      if (sign) acc = -acc;

      float out = (float)acc;

      if (!isfinite(out)) problem = 1;

      if (!problem) {
        *dst = out;
      }
    }
  }

  return problem;
}