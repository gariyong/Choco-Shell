#include "pipeline.h"
#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <errno.h>

/* count는 파이프 개수이다. 닫은 번호는 -1로 표시한다. */
static void close_pipe_fds(int pipes[][2], int count)
{
    for (int i = 0; i < count; i++) {
        for (int j = 0; j < 2; j++) {
            if (pipes[i][j] >= 0) {
                if (close(pipes[i][j]) < 0) shell_perror("close pipe");
                pipes[i][j] = -1;
            }
        }
    }
}

int setup_pipes(Pipeline *p, int pipes[][2])
{
    if (!p || !pipes || p->command_count < 1 || p->command_count > MAX_COMMANDS) {
        errno = EINVAL; shell_perror("setup_pipes"); return -1;
    }
    int count = p->command_count - 1;
    for (int i = 0; i < count; i++) pipes[i][0] = pipes[i][1] = -1;
    for (int i = 0; i < count; i++) {
        if (pipe(pipes[i]) < 0) {
            shell_perror("pipe"); close_pipe_fds(pipes, i); return -1;
        }
        /* 표준 FD가 닫혀 있어도 파이프 번호가 0~2와 충돌하지 않게 한다. */
        for (int j = 0; j < 2; j++) {
            if (pipes[i][j] <= STDERR_FILENO) {
                int fd = fcntl(pipes[i][j], F_DUPFD, 3);
                if (fd < 0) { shell_perror("fcntl"); close_pipe_fds(pipes, i+1); return -1; }
                int old = pipes[i][j];
                pipes[i][j] = fd;
                if (close(old) < 0) { shell_perror("close"); close_pipe_fds(pipes, i+1); return -1; }
            }
        }
    }
    return 0;
}

/* count는 명령어 개수이다. 자식에서 연결 후 원본 파이프를 모두 닫는다. */
int connect_pipes(int pipes[][2], int index, int count)
{
    if (!pipes || count < 1 || count > MAX_COMMANDS || index < 0 || index >= count) {
        errno = EINVAL; shell_perror("connect_pipes"); return -1;
    }
    /* 첫 명령어가 아니면 이전 파이프의 읽기 끝을 stdin으로 사용. */
    if (index > 0 && dup2(pipes[index-1][0], STDIN_FILENO) < 0) {
        shell_perror("dup2 stdin"); close_pipe_fds(pipes, count-1); return -1;
    }
    /* 마지막 명령어가 아니면 다음 파이프의 쓰기 끝을 stdout으로 사용. */
    if (index < count-1 && dup2(pipes[index][1], STDOUT_FILENO) < 0) {
        shell_perror("dup2 stdout"); close_pipe_fds(pipes, count-1); return -1;
    }
    close_pipe_fds(pipes, count-1);
    return 0;
}

/* 기존 B 모듈과의 계약: count는 명령어 개수이다.
 * 내부 함수는 명세대로 실제 파이프 개수를 사용한다. */
void close_pipes(int pipes[][2], int count)
{
    if (!pipes || count < 1 || count > MAX_COMMANDS) {
        errno = EINVAL; shell_perror("close_pipes"); return;
    }
    close_pipe_fds(pipes, count - 1);
}
