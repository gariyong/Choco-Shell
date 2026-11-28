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
#include "status.h"

pid_t spawn_command(Pipeline *p, int pipes[][2], int index, pid_t pgid)
{
    Command *cmd = &p->commands[index];
    pid_t    pid = fork();

    if (pid < 0) {
        shell_perror("fork");
        return -1;
    }
    /* 작업마다 프로세스 그룹을 따로 둔다. 터미널은 전경 그룹에만 Ctrl+C, Ctrl+Z를 보내므로
     * 후경 작업과 쉘은 영향을 받지 않는다. 부모와 자식 중 누가 먼저 실행될지 모르므로 양쪽에서 정한다. */
    if (pid > 0) {
        setpgid(pid, pgid ? pgid : pid);
        return pid;
    }

    /* 자식 */
    setpgid(0, pgid);
    if (job_control && !p->background)   /* SIGTTOU를 기본값으로 되돌리기 전에 해야 멈추지 않는다 */
        tcsetpgrp(STDIN_FILENO, getpgrp());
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

int wait_children(pid_t pgid, const pid_t *pids, int n, int *raw, int *stopped)
{
    int   status = 0;
    int   interrupted = 0;
    int   st;
    pid_t r;

    *stopped = 0;
    for (int i = 0; i < n; i++)
        raw[i] = -1;
    if (job_control)
        tcsetpgrp(STDIN_FILENO, pgid);
    /* 그룹의 프로세스가 모두 회수되면(ECHILD) 끝난다 */
    while ((r = waitpid(-pgid, &st, WUNTRACED)) > 0 || (r < 0 && errno == EINTR)) {
        if (r < 0)
            continue;
        if (WIFSTOPPED(st)) {   /* Ctrl+Z: 나머지 프로세스도 같은 그룹이라 함께 멈춘다 */
            *stopped = 1;
            status = 128 + WSTOPSIG(st);
            break;
        }
        if (WIFSIGNALED(st) && WTERMSIG(st) == SIGINT)
            interrupted = 1;
        if (pids == NULL) {          /* 어느 단계인지 모르면 마지막으로 회수된 것 */
            raw[0] = st;
            status = exit_code(st);
        }
        for (int i = 0; pids && i < n; i++)
            if (pids[i] == r) {
                raw[i] = st;
                if (i == n - 1)
                    status = exit_code(st);
            }
    }
    if (job_control) {
        tcsetpgrp(STDIN_FILENO, getpgrp());   /* 쉘이 터미널을 다시 가져온다 */
        if (interrupted)
            write(STDOUT_FILENO, "\n", 1);    /* ^C 뒤 줄바꿈 (이때 쉘은 SIGINT를 받지 않는다) */
    }
    return status;
}
