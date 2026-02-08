// s21_decimal_tests.h
#ifndef S21_DECIMAL_TESTS_H
#define S21_DECIMAL_TESTS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "others.h"
#include "transformations.h"

// Запускает все тесты и возвращает количество упавших (failed in this run).
int s21_run_all_tests(void);

// Печатает суммарную статистику (Total/Passed/Failed) по всем запускам в
// процессе.
void s21_print_test_summary(void);

#ifdef __cplusplus
}
#endif

#endif  // S21_DECIMAL_TESTS_H