/* executor.c - 명령어 실행 [B] (F06~F08) */
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>

#include "shell.h"
#include "executor.h"
#include "process.h"
#include "builtin.h"
#include "redirect.h"
#include "pipeline.h"
#include "signal_handler.h"
#include "jobs.h"

/* 단독 내장 명령어를 쉘에서 실행한다. 리다이렉션이 있으면(pwd > out.txt) 표준 입출력을 저장했다가 되돌린다. */
static int run_builtin_here(Command *cmd)
{
    int saved[3];
    int status;

    if (!cmd->input_file && !cmd->output_file && !cmd->error_file)
        return execute_builtin(cmd);

    fflush(stdout);
    for (int fd = 0; fd < 3; fd++)
        if ((saved[fd] = dup(fd)) < 0) {
            shell_perror("dup");
            while (fd-- > 0)
                close(saved[fd]);
            return 1;
        }
    status = apply_redirection(cmd) < 0 ? 1 : execute_builtin(cmd);
    fflush(stdout);
    fflush(stderr);
    for (int fd = 0; fd < 3; fd++) {
        dup2(saved[fd], fd);
        close(saved[fd]);
    }
    return status;
}

int execute_pipeline(Pipeline *p)
{
    int      pipes[MAX_COMMANDS - 1][2];
    pid_t    pids[MAX_COMMANDS];
    pid_t    pgid = 0;
    int      n = 0;
    sigset_t old;

    /* 단독 내장 명령어: fork 없이 쉘에서 직접 실행 (cd, export가 쉘 상태를 바꿔야 하므로) */
    if (p->command_count == 1 && !p->background && is_builtin(&p->commands[0]))
        return run_builtin_here(&p->commands[0]);

    if (setup_pipes(p, pipes) < 0)   /* [C] fork 이전 */
        return 1;

    fflush(NULL);          /* 출력 버퍼가 자식에게 복사되어 두 번 출력되는 것을 막는다 */
    block_sigchld(&old);   /* add_job 전에 작업이 끝나 회수를 놓치지 않게 한다 */
    for (; n < p->command_count; n++) {
        pids[n] = spawn_command(p, pipes, n, pgid);
        if (pids[n] < 0)
            break;
        if (p->background && pgid == 0)
            pgid = pids[n];
    }
    close_pipes(pipes, p->command_count);   /* [C] */

    if (p->background && n > 0) {
        int id = add_job(pgid, p);
        sigprocmask(SIG_SETMASK, &old, NULL);
        if (id > 0) {
            printf("[%d] %d\n", id, (int)pgid);
            return 0;
        }
        /* shortcut: 작업 목록이 가득 차면 끝날 때까지 기다린다(Ctrl+C는 닿지 않음), 필요하면 MAX_JOBS를 늘린다 */
        shell_error("too many jobs (max %d), waiting", MAX_JOBS);
    } else {
        sigprocmask(SIG_SETMASK, &old, NULL);
    }
    int status = wait_children(pids, n);   /* fork가 중간에 실패해도 이미 만든 자식은 회수 */
    return n < p->command_count ? 1 : status;
}
