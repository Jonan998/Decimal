#ifndef TRANSFORMATIONS_H
#define TRANSFORMATIONS_H

#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "s21_decimal.h"

void calculate_mantissa(s21_decimal src, int scale, uint32_t *w);

int s21_from_int_to_decimal(int src, s21_decimal *dst); 

int s21_from_float_to_decimal(float src, s21_decimal *dst);

int s21_from_decimal_to_int(s21_decimal src, int *dst); 

int s21_from_decimal_to_float(s21_decimal src, float *dst); 

#endif