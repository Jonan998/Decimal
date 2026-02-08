#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "s21_decimal.h"
#include "s21_decimal_tests.h"
#include "transformations.h"

int main(void) {
  int failed = s21_run_all_tests();
  s21_print_test_summary();
  return failed ? 1 : 0;
}