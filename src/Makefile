CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Werror -pedantic
AR      = ar
ARFLAGS = rcs

SRC_FILES  = $(wildcard *.c)
OBJ_FILES  = $(SRC_FILES:.c=.o)
LIB_NAME   = s21_decimal.a

TEST_DIR   = tests
TEST_FILES = $(wildcard $(TEST_DIR)/*.c)
TEST_BIN   = test_runner

CHECK_LIBS = -lcheck -lsubunit -lm -lrt -lpthread

.PHONY: all clean test gcov_report rebuild

all: $(LIB_NAME)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(LIB_NAME): $(OBJ_FILES)
	$(AR) $(ARFLAGS) $@ $^

test: $(LIB_NAME)
ifneq ($(wildcard $(TEST_DIR)/*.c),)
	$(CC) $(CFLAGS) $(TEST_FILES) $(LIB_NAME) -I. $(CHECK_LIBS) -o $(TEST_BIN)
	./$(TEST_BIN)
	@echo "Tests executed"
else
	@echo "No test files found in $(TEST_DIR)"
endif

gcov_report: clean
ifneq ($(wildcard $(TEST_DIR)/*.c),)
	$(CC) $(CFLAGS) --coverage -I. $(SRC_FILES) $(TEST_FILES) $(CHECK_LIBS) -o $(TEST_BIN)
	./$(TEST_BIN) || true
	gcovr -r . --html --html-details -o gcov_report.html
	@echo "Open: gcov_report.html"
else
	@echo "No test files found for coverage"
endif

clean:
	rm -f *.o $(LIB_NAME) $(TEST_BIN) *.gcda *.gcno *.gcov gcov_report.html
	find . -name "*.gcda" -delete
	find . -name "*.gcno" -delete
	find . -name "*.gcov" -delete

rebuild: clean all
