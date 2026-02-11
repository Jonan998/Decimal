#include <check.h>
#include "s21_decimal.h"

// --- ПОМОЩНИК ДЛЯ ЗАПОЛНЕНИЯ DECIMAL ---
// Чтобы не писать каждый раз {{...}}, сделаем функцию
s21_decimal get_decimal(int b0, int b1, int b2, int sign, int scale) {
    s21_decimal res;
    res.bits[0] = b0;
    res.bits[1] = b1;
    res.bits[2] = b2;
    res.bits[3] = (scale << 16) | (sign << 31);
    return res;
}

// =========================================================================
//                                ТЕСТЫ LESS (<)
// =========================================================================
START_TEST(test_is_less_basic) {
    // 1 < 2 -> TRUE
    s21_decimal val1 = get_decimal(1, 0, 0, 0, 0);
    s21_decimal val2 = get_decimal(2, 0, 0, 0, 0);
    ck_assert_int_eq(s21_is_less(val1, val2), 1);
}
END_TEST

START_TEST(test_is_less_negative) {
    // -2 < -1 -> TRUE
    s21_decimal val1 = get_decimal(2, 0, 0, 1, 0); // -2
    s21_decimal val2 = get_decimal(1, 0, 0, 1, 0); // -1
    ck_assert_int_eq(s21_is_less(val1, val2), 1);
}
END_TEST

START_TEST(test_is_less_scale) {
    // 1.2 < 1.3 -> TRUE
    // 1.2 = 12 * 10^-1
    // 1.3 = 13 * 10^-1
    s21_decimal val1 = get_decimal(12, 0, 0, 0, 1);
    s21_decimal val2 = get_decimal(13, 0, 0, 0, 1);
    ck_assert_int_eq(s21_is_less(val1, val2), 1);
}
END_TEST

START_TEST(test_is_less_normalization) {
    // 1.20 < 1.21 -> TRUE
    // 1.20 = 120 * 10^-2
    // 1.21 = 121 * 10^-2
    // Сравним 1.2 (12 * 10^-1) и 1.21 (121 * 10^-2)
    s21_decimal val1 = get_decimal(12, 0, 0, 0, 1);
    s21_decimal val2 = get_decimal(121, 0, 0, 0, 2);
    ck_assert_int_eq(s21_is_less(val1, val2), 1);
}
END_TEST

// =========================================================================
//                                ТЕСТЫ EQUAL (==)
// =========================================================================
START_TEST(test_is_equal_basic) {
    // 5 == 5 -> TRUE
    s21_decimal val1 = get_decimal(5, 0, 0, 0, 0);
    s21_decimal val2 = get_decimal(5, 0, 0, 0, 0);
    ck_assert_int_eq(s21_is_equal(val1, val2), 1);
}
END_TEST

START_TEST(test_is_equal_zero) {
    // +0 == -0 -> TRUE
    s21_decimal val1 = get_decimal(0, 0, 0, 0, 0);
    s21_decimal val2 = get_decimal(0, 0, 0, 1, 5); // -0.00000
    ck_assert_int_eq(s21_is_equal(val1, val2), 1);
}
END_TEST

START_TEST(test_is_equal_normalization) {
    // 1.2 == 1.20 -> TRUE
    s21_decimal val1 = get_decimal(12, 0, 0, 0, 1);   // 1.2
    s21_decimal val2 = get_decimal(120, 0, 0, 0, 2);  // 1.20
    ck_assert_int_eq(s21_is_equal(val1, val2), 1);
}
END_TEST

// =========================================================================
//                                ТЕСТЫ GREATER (>)
// =========================================================================
START_TEST(test_is_greater_basic) {
    // 10 > 5 -> TRUE
    s21_decimal val1 = get_decimal(10, 0, 0, 0, 0);
    s21_decimal val2 = get_decimal(5, 0, 0, 0, 0);
    ck_assert_int_eq(s21_is_greater(val1, val2), 1);
}
END_TEST

START_TEST(test_is_greater_negative) {
    // -5 > -10 -> TRUE
    s21_decimal val1 = get_decimal(5, 0, 0, 1, 0);
    s21_decimal val2 = get_decimal(10, 0, 0, 1, 0);
    ck_assert_int_eq(s21_is_greater(val1, val2), 1);
}
END_TEST

// =========================================================================
//                         ТЕСТЫ ГРАНИЧНЫХ СЛУЧАЕВ (BIG NUMBERS)
// =========================================================================
START_TEST(test_overflow_comparison) {
    // ТЕСТ НА ПЕРЕПОЛНЕНИЕ ПРИ НОРМАЛИЗАЦИИ
    // Число A: Максимальное число (все биты 1), степень 0.
    // Число B: Максимальное число (все биты 1), степень 1.
    // Логика: При попытке привести A к степени 1 (умножить на 10), произойдет переполнение.
    // Но A (scale 0) явно больше B (scale 1), так как B меньше в 10 раз.
    
    s21_decimal max_dec;
    max_dec.bits[0] = 0xFFFFFFFF;
    max_dec.bits[1] = 0xFFFFFFFF;
    max_dec.bits[2] = 0xFFFFFFFF;
    max_dec.bits[3] = 0; // Scale 0
    
    s21_decimal max_dec_small_scale = max_dec;
    max_dec_small_scale.bits[3] = 1 << 16; // Scale 1

    // max_dec > max_dec_small_scale
    ck_assert_int_eq(s21_is_greater(max_dec, max_dec_small_scale), 1);
}
END_TEST

// =========================================================================
//                                ЗАПУСК ТЕСТОВ
// =========================================================================

Suite *s21_decimal_suite(void) {
    Suite *s;
    TCase *tc_core;

    s = suite_create("s21_decimal_comparison");
    tc_core = tcase_create("Core");

    // Добавляем тесты в кейс
    tcase_add_test(tc_core, test_is_less_basic);
    tcase_add_test(tc_core, test_is_less_negative);
    tcase_add_test(tc_core, test_is_less_scale);
    tcase_add_test(tc_core, test_is_less_normalization);
    
    tcase_add_test(tc_core, test_is_equal_basic);
    tcase_add_test(tc_core, test_is_equal_zero);
    tcase_add_test(tc_core, test_is_equal_normalization);
    
    tcase_add_test(tc_core, test_is_greater_basic);
    tcase_add_test(tc_core, test_is_greater_negative);
    
    tcase_add_test(tc_core, test_overflow_comparison);

    suite_add_tcase(s, tc_core);
    return s;
}

int main(void) {
    int number_failed;
    Suite *s;
    SRunner *sr;

    s = s21_decimal_suite();
    sr = srunner_create(s);

    srunner_run_all(sr, CK_NORMAL);
    number_failed = srunner_ntests_failed(sr);
    srunner_free(sr);

    return (number_failed == 0) ? 0 : 1;
}