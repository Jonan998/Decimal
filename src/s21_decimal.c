#include "s21_decimal.h"

// --- ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ (HELPERS) ---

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
        // ИСПРАВЛЕНИЕ: приводим к unsigned int, чтобы не было проблем со знаком,
        // и используем переменную buffer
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
                *d1 = buffer; // Если переполнилось, возвращаем как было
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

// --- ОСНОВНЫЕ ФУНКЦИИ ---

int s21_is_equal(s21_decimal val1, s21_decimal val2) {
    int sum1 = val1.bits[0] + val1.bits[1] + val1.bits[2];
    int sum2 = val2.bits[0] + val2.bits[1] + val2.bits[2];
    if (sum1 == 0 && sum2 == 0) return 1;

    if (get_sign(val1) != get_sign(val2)) return 0;

    s21_decimal temp1 = val1;
    s21_decimal temp2 = val2;
    normalize(&temp1, &temp2);

    // Если после попытки нормализации степени разные — значит было переполнение.
    // Если степени разные, числа точно не равны.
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

    // Логика для переполненных чисел (когда степени не выровнялись)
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