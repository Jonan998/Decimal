#include <check.h>
#include <stdlib.h>

Suite *s21_decimal_suite(void);

int main(void) {
  int failed = 0;

  Suite *s = s21_decimal_suite();
  SRunner *sr = srunner_create(s);

  srunner_run_all(sr, CK_ENV);
  failed = srunner_ntests_failed(sr);

  srunner_free(sr);
  return (failed == 0) ? 0 : 1;
}
