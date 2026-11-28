/* process.c - 프로세스 관리 [B] (F06, F07, F10)
 * fork()와 waitpid()는 이 파일에서만 호출한다. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "shell.h"
#include "process.h"
#include "builtin.h"
#include "redirect.h"
#include "pipeline.h"
#include "signal_handler.h"

pid_t spawn_command(Pipeline *p, int pipes[][2], int index, pid_t pgid)
{
    Command *cmd = &p->commands[index];
    pid_t    pid = fork();

    if (pid < 0) {
        shell_perror("fork");
        return -1;
    }
    if (pid > 0) {
        /* 백그라운드 작업은 별도 프로세스 그룹에 두어 터미널의 Ctrl+C가 닿지 않게 한다.
         * 부모와 자식 중 누가 먼저 실행될지 모르므로 양쪽에서 setpgid를 호출한다. */
        if (p->background)
            setpgid(pid, pgid ? pgid : pid);
        return pid;
    }

    /* 자식 */
    if (p->background)
        setpgid(0, pgid);
    reset_signals();
    if (connect_pipes(pipes, index, p->command_count) < 0)   /* [C] */
        _exit(1);
    if (apply_redirection(cmd) < 0)                          /* [C] */
        _exit(1);
    if (cmd->argv[0] == NULL)   /* "> file"처럼 명령 없이 리다이렉션만 있는 경우 */
        _exit(0);
    if (is_builtin(cmd)) {      /* 파이프 안의 내장 명령어 (help | grep cd) */
        int status = execute_builtin(cmd);
        fflush(stdout);
        _exit(status);          /* exit()는 atexit(save_history)를 자식에서도 실행하므로 _exit */
    }
    execvp(cmd->argv[0], cmd->argv);
    int err = errno;
    shell_perror(cmd->argv[0]);
    _exit(err == ENOENT ? 127 : 126);
}

int wait_children(pid_t *pids, int count)
{
    int status = 0;

    for (int i = 0; i < count; i++) {
        int   st;
        pid_t r;

        do
            r = waitpid(pids[i], &st, 0);
        while (r < 0 && errno == EINTR);
        if (r < 0) {
            shell_perror("waitpid");
            continue;
        }
        status = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
    }
    return status;
}
