#include "others.h"

#include "transformations.h"

int s21_negate(s21_decimal value, s21_decimal *result) {
  int problem = 0;

  if (!result) problem = 1;

  if (!problem) {
    *result = value;                 // копируем всё, включая scale
    result->bits[3] ^= 0x80000000u;  // инвертируем знак

    // если мантисса 0, то знак сбросить (чтобы не было -0)
    if (result->bits[0] == 0 && result->bits[1] == 0 && result->bits[2] == 0) {
      result->bits[3] &= 0x7FFFFFFFu;
    }
  }

  return problem;
}

int s21_truncate(s21_decimal value, s21_decimal *result) {
  int problem = 0;

  if (!result) problem = 1;

  if (value.bits[3] & 0xFFFF) problem = 1;

  if ((value.bits[3] >> 24) & 0x7F) problem = 1;

  if (!problem) {
    int start_scale = (value.bits[3] >> 16) & 0xFF;
    uint32_t w[3] = {0};
    if (start_scale > 28) problem = 1;
    if (!problem) {
      calculate_mantissa(value, start_scale, w);

      // если мантисса 0, то знак сбросить (чтобы не было -0)
      if (w[0] == 0 && w[1] == 0 && w[2] == 0) {
        result->bits[0] = 0;
        result->bits[1] = 0;
        result->bits[2] = 0;
        result->bits[3] = 0;
      } else {
        result->bits[0] = w[0];
        result->bits[1] = w[1];
        result->bits[2] = w[2];
        result->bits[3] = value.bits[3] & 0x80000000u;
      }
    }
  }

  return problem;
}