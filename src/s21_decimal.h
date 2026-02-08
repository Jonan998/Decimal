#ifndef DECIMAL_H
#define DECIMAL_H

/*
MY TASKS:

ПРЕОБРАЗОВАНИЯ:
Из int	int s21_from_int_to_decimal(int src, s21_decimal *dst)
Из float	int s21_from_float_to_decimal(float src, s21_decimal *dst)
В int	int s21_from_decimal_to_int(s21_decimal src, int *dst)
В float	int s21_from_decimal_to_float(s21_decimal src, float *dst)

ДРУГИЕ ФУНКЦИИ:
Возвращает целые цифры указанного Decimal числа; любые дробные цифры
отбрасываются, включая конечные нули.	int s21_truncate(s21_decimal value,
s21_decimal *result) Возвращает результат умножения указанного Decimal на -1.
int s21_negate(s21_decimal value, s21_decimal *result)
*/

/*
Само число хранится так:
VALUE = (-1)^sign * mantissa * 10^-scale
*/
typedef struct {
  int bits[4];  // bits[0 - 2] - это мантисса, по 32 бита каждый.
                // bits[0], bits[1], и bits[2] содержат младшие, средние и
                // старшие 32 бита 96-разрядного целого числа соответственно
                // bits[3] - знак + смещение (sign + scale):
                // биты 0-15 должны быть 0
                // биты 16-23 - scale (от 0 до 28)
                // биты 24-30 должны быть 0
                // бит 31 - sign (0 - плюс, 1 - минус).
} s21_decimal;

#endif