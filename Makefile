CC = gcc
CFLAGS = -g -Wall -Wextra -O0 -std=gnu99 # remember to add Werror

SRC_DIR = src
BUILD_DIR = build

TARGET = emulator
SRCS = $(wildcard $(SRC_DIR)/*.c)
OBJS = $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/%.o, $(SRCS))

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR):
	@mkdir -p $@

clean:
	rm -rf $(TARGET) $(BUILD_DIR)

.PHONY: all clean
