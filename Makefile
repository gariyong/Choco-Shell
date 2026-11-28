# MiniShell Makefile (UNIX/Linux, macOS)
#   make              빌드 → ./minishell
#   make run          실행
#   make debug        파싱 결과를 출력하며 실행 (MINISHELL_DEBUG=1)
#   make test         파서·자동 완성 단위 테스트 + 쉘 통합 테스트
#   make clean        빌드 결과 삭제

CC      ?= gcc
CFLAGS  := -Wall -Wextra -g -std=c11 -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L -Iinclude
TARGET  := minishell

SRCS    := $(wildcard src/*.c)
OBJS    := $(SRCS:src/%.c=build/%.o)
DEPS    := $(OBJS:.o=.d)

.PHONY: all run debug test clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

build/%.o: src/%.c | build
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

build:
	mkdir -p build

# 파서 단위 테스트는 parser.c만 링크한다 (main.c 없이)
build/test_parser: tests/test_parser.c build/parser.o
	$(CC) $(CFLAGS) -o $@ $^

build/test_complete: tests/test_complete.c build/complete.o
	$(CC) $(CFLAGS) -o $@ $^

run: $(TARGET)
	./$(TARGET)

debug: $(TARGET)
	MINISHELL_DEBUG=1 ./$(TARGET)

test: $(TARGET) build/test_parser build/test_complete
	-./build/test_parser
	-./build/test_complete
	-sh tests/test_all.sh

clean:
	rm -rf build $(TARGET)

-include $(DEPS)
