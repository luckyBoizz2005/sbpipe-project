
CROSS_COMPILE ?= aarch64-linux-gnu-
CC := $(CROSS_COMPILE)gcc

CFLAGS := -Wall -Wextra -Werror -O2
LDFLAGS := -static -pthread

BIN_DIR := bin

SOURCES := $(wildcard test_*.c)
TARGETS := $(patsubst %.c,$(BIN_DIR)/%,$(SOURCES))

.PHONY: all clean

all: $(TARGETS)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

$(BIN_DIR)/%: %.c | $(BIN_DIR)
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS)

clean:
	rm -f $(TARGETS)
