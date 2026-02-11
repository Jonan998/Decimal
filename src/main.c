#include <stdio.h>
#include "s21_decimal.h"

int main() {
    printf("--- ТЕСТЫ СРАВНЕНИЯ ---\n");

    // Тест 1: 2.0 < 5.0
    s21_decimal val2 = {{2,0,0,0}};
    s21_decimal val5 = {{5,0,0,0}};
    
    if (s21_is_less(val2, val5)) printf("SUCCESS: 2 < 5\n");
    else printf("FAIL: 2 is not less than 5\n");

    // Тест 2: -5.0 < -2.0 (Проверка логики отрицательных)
    // Ставим минус (бит 31 в bits[3])
    val2.bits[3] = 1 << 31; 
    val5.bits[3] = 1 << 31;
    
    if (s21_is_less(val5, val2)) printf("SUCCESS: -5 < -2\n");
    else printf("FAIL: -5 is not less than -2\n");

    // Тест 3: 1.2 <= 1.20 (Проверка derived функции)
    s21_decimal a = {{12, 0, 0, 0}}; // 1.2
    a.bits[3] = (1 << 16); 
    s21_decimal b = {{120, 0, 0, 0}}; // 1.20
    b.bits[3] = (2 << 16);

    if (s21_is_less_or_equal(a, b)) printf("SUCCESS: 1.2 <= 1.20\n");
    else printf("FAIL: 1.2 > 1.20\n");

    return 0;
}