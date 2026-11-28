# chocoShell Makefile (UNIX/Linux, macOS)
#   make              빌드 → ./chocoShell
#   make run          실행
#   make debug        파싱 결과를 출력하며 실행 (MINISHELL_DEBUG=1)
#   make test         파서·자동 완성 단위 테스트 + 쉘 통합 테스트
#   make clean        빌드 결과 삭제

# make에는 기본값 CC=cc가 있어서 ?=로는 바뀌지 않는다. 명령줄로 주지 않았으면 gcc를 쓴다.
ifeq ($(origin CC),default)
CC      := gcc
endif

# Solaris(SunOS, 학교 서버): 200809L·700 같은 값을 모르는 버전이 있어서 기능 매크로 대신 __EXTENSIONS__를 쓴다.
# Solaris에서는 gmake로 빌드한다.
UNAME_S := $(shell uname -s 2>/dev/null)
ifeq ($(UNAME_S),SunOS)
CFLAGS  := -Wall -Wextra -g -std=gnu99 -D__EXTENSIONS__ -Iinclude
else
CFLAGS  := -Wall -Wextra -g -std=c11 -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L -Iinclude
endif
TARGET  := chocoShell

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
