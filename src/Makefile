<<<<<<< HEAD
CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Werror -pedantic
AR      = ar
ARFLAGS = rcs

# Все файлы в текущей директории
SRC_FILES  = $(wildcard *.c)
OBJ_FILES  = $(SRC_FILES:.c=.o)
LIB_NAME   = s21_decimal.a

# Если есть tests
TEST_DIR   = tests
TEST_FILES = $(wildcard $(TEST_DIR)/*.c)
TEST_BIN   = test_runner

# Check libs
CHECK_LIBS = -lcheck -lsubunit -lm -lrt -lpthread

.PHONY: all clean test gcov_report rebuild

all: $(LIB_NAME)

# --------- Library ---------
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(LIB_NAME): $(OBJ_FILES)
	$(AR) $(ARFLAGS) $@ $^

# --------- Tests ---------
test: $(LIB_NAME)
ifneq ($(wildcard $(TEST_DIR)/*.c),)
	$(CC) $(CFLAGS) $(TEST_FILES) $(LIB_NAME) -I. $(CHECK_LIBS) -o $(TEST_BIN)
	./$(TEST_BIN)
	@echo "Tests executed"
else
	@echo "No test files found in $(TEST_DIR)"
endif

# --------- Coverage ---------
gcov_report: clean
ifneq ($(wildcard $(TEST_DIR)/*.c),)
	$(CC) $(CFLAGS) --coverage -I. $(SRC_FILES) $(TEST_FILES) $(CHECK_LIBS) -o $(TEST_BIN)
	./$(TEST_BIN) || true
	gcovr -r . --html --html-details -o gcov_report.html
	@echo "Open: gcov_report.html"
else
	@echo "No test files found for coverage"
endif

# --------- Utility ---------
clean:
	rm -f *.o $(LIB_NAME) $(TEST_BIN) *.gcda *.gcno *.gcov gcov_report.html
	find . -name "*.gcda" -delete
	find . -name "*.gcno" -delete
	find . -name "*.gcov" -delete

rebuild: clean all
=======
CC = gcc
CFLAGS = -Wall -Werror -Wextra -std=c11

SRC = transformations.c main.c others.c s21_decimal_tests.c
OBJ = $(SRC:.c=.o)
TARGET = fucking_fuck

.PHONY: all clean rebuild

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(OBJ) -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET)

rebuild: clean all
>>>>>>> origin/ROMAN
