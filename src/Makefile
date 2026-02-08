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