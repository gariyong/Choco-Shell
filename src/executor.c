/* executor.c - 명령어 실행 [B] (F06~F08) */
#include <signal.h>
#include <stdio.h>
#include <string.h>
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
#include "status.h"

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
    int      raw[MAX_COMMANDS];
    pid_t    pgid = 0;
    int      n = 0, status, stopped;
    sigset_t old;
    Command *first = &p->commands[0];
    int      is_exit = p->command_count == 1 && !p->background && first->argv[0]
                       && strcmp(first->argv[0], "exit") == 0;

    /* 끝나지 않은 작업이 있으면 exit를 한 번 막고 알려 준다 (추가 기능: 종료 전 확인) */
    if (is_exit && !jobs_confirm_exit())
        return g_last_status;   /* $?를 바꾸지 않아야 이어서 친 exit가 원래 종료 코드로 끝난다 */
    if (!is_exit)
        jobs_cancel_exit();

    if (p->command_count == 1 && !p->background && first->argv[0]) {
        /* fg, bg는 쉘의 작업 목록을 다루므로 여기서 처리한다 (A의 내장 명령어 표에는 없음) */
        if (strcmp(first->argv[0], "fg") == 0)
            return fg_job(first->argv);
        if (strcmp(first->argv[0], "bg") == 0)
            return bg_job(first->argv);
        if (strcmp(first->argv[0], "why") == 0)   /* 종료 코드 설명 (추가 기능) */
            return why_builtin(first->argv);
        /* 단독 내장 명령어: fork 없이 쉘에서 직접 실행 (cd, export가 쉘 상태를 바꿔야 하므로) */
        if (is_builtin(first))
            return run_builtin_here(first);
    }

    jobs_at_prompt = 0;              /* 명령 실행 중: 완료 알림 때 프롬프트 줄을 건드리지 않는다 */
    if (setup_pipes(p, pipes) < 0)   /* [C] fork 이전 */
        return 1;

    fflush(NULL);          /* 출력 버퍼가 자식에게 복사되어 두 번 출력되는 것을 막는다 */
    block_sigchld(&old);   /* add_job 전에 작업이 끝나 회수를 놓치지 않게 한다 */
    for (; n < p->command_count; n++) {
        pid_t pid = spawn_command(p, pipes, n, pgid);
        if (pid < 0)
            break;
        pids[n] = pid;
        if (pgid == 0)
            pgid = pid;    /* 첫 명령이 작업의 프로세스 그룹 리더 */
    }
    close_pipes(pipes, p->command_count);   /* [C] */

    if (n == 0) {
        sigprocmask(SIG_SETMASK, &old, NULL);
        return 1;
    }
    if (p->background) {
        int id = add_job(pgid, pids[n - 1], p, JOB_RUNNING);
        sigprocmask(SIG_SETMASK, &old, NULL);
        if (id > 0) {
            printf("[%d] %d\n", id, (int)pgid);
            return 0;
        }
        /* shortcut: 작업 목록이 가득 차면 전경으로 실행한다, 필요하면 MAX_JOBS를 늘린다 */
        shell_error("too many jobs (max %d), running in foreground", MAX_JOBS);
    } else {
        sigprocmask(SIG_SETMASK, &old, NULL);
    }

    for (;;) {
        status = wait_children(pgid, pids, n, raw, &stopped);
        if (!stopped) {
            for (int i = 0; i < n; i++)   /* 시그널로 끝난 명령은 이유를 알려 준다 */
                explain_signal(p->commands[i].argv[0], raw[i]);
            explain_pipeline(p, raw, n);  /* 파이프 중간 단계 실패 알림 */
            break;
        }
        block_sigchld(&old);   /* Ctrl+Z로 멈춤: 작업 목록에 Stopped로 등록 */
        int id = add_job(pgid, pids[n - 1], p, JOB_STOPPED);
        sigprocmask(SIG_SETMASK, &old, NULL);
        if (id > 0)
            break;
        shell_error("too many jobs (max %d), continuing", MAX_JOBS);
        kill(-pgid, SIGCONT);
    }
    return n < p->command_count ? 1 : status;
}
