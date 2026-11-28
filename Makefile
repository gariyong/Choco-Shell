# Choco Shell Makefile
#   make         빌드 (./chocoshell 생성)
#   make run     빌드 후 실행
#   make debug   파싱 결과를 출력하며 실행 (CHOCO_DEBUG=1)
#   make clean   빌드 결과 삭제

CC      := gcc
CFLAGS  := -Wall -Wextra -g -std=gnu11 -Iinclude
TARGET  := chocoshell

SRC_DIR := src
OBJ_DIR := build
SRCS    := $(wildcard $(SRC_DIR)/*.c)
OBJS    := $(SRCS:$(SRC_DIR)/%.c=$(OBJ_DIR)/%.o)
DEPS    := $(OBJS:.o=.d)

.PHONY: all run debug clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(OBJ_DIR):
	mkdir -p $@

run: $(TARGET)
	./$(TARGET)

debug: $(TARGET)
	CHOCO_DEBUG=1 ./$(TARGET)

clean:
	rm -rf $(OBJ_DIR) $(TARGET)

-include $(DEPS)
