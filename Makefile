CC = gcc
CFLAGS = -Wall -Wextra -g -Iinclude

B_SRC = src/executor.c src/process.c src/signal_handler.c src/jobs.c

# 전체 쉘 (A의 main.c 등이 들어와야 빌드된다)
minishell: $(wildcard src/*.c)
	$(CC) $(CFLAGS) -o $@ $^

# B 기능 단독 시험용: A·C 부분은 tests/stub_ac.c의 임시 구현을 쓴다
tests/minishell_b: $(B_SRC) tests/stub_ac.c
	$(CC) $(CFLAGS) -o $@ $^

test_process: tests/minishell_b
	sh tests/test_process.sh tests/minishell_b

clean:
	rm -f minishell tests/minishell_b

.PHONY: test_process clean
