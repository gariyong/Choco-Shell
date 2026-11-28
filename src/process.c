#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "process.h"

void run_child(Pipeline *p, int i, int pipes[][2], int n_pipes)
{
    Command *cmd = &p->commands[i];

    if (n_pipes > 0) {
        if (connect_pipes(pipes, i, n_pipes) < 0)
            _exit(1);
        close_pipes(pipes, n_pipes);
    }
    if (apply_redirection(cmd) < 0)
        _exit(1);

    // 파이프나 리다이렉션과 함께 쓴 내장 명령어(help | cat 등)는 자식에서 실행한다.
    // shortcut: jobs는 부모의 작업 목록이 필요해 단독 실행만 지원, 필요하면 출력 방향을 바꿔 부모에서 실행한다.
    int r = execute_builtin(cmd);
    if (r != -1) {
        fflush(stdout);
        _exit(r);
    }

    execvp(cmd->argv[0], cmd->argv);
    int err = errno;
    fprintf(stderr, "minishell: %s: %s\n", cmd->argv[0],
            err == ENOENT ? "command not found" : strerror(err));
    _exit(err == ENOENT ? 127 : 126);
}

int wait_foreground(pid_t *pids, int n)
{
    int status = 0;

    for (int i = 0; i < n; i++) {
        int st;
        pid_t r;
        do
            r = waitpid(pids[i], &st, 0);
        while (r < 0 && errno == EINTR);
        if (r < 0) {
            perror("minishell: waitpid");
            continue;
        }
        status = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
    }
    return status;
}
