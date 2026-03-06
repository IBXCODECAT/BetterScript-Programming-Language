CC      = gcc
CFLAGS  = -Wall -Wextra -g -fsanitize=address -Wno-format-truncation
LDFLAGS = -lm
TARGET  = bs
SRC     = src/main.c src/lexer.c src/parser.c src/eval.c

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) $(LDFLAGS)

clean:
	rm -f $(TARGET)

.PHONY: clean
