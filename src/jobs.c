/* jobs.c - 작업 목록 관리 [B] (F08, F10~F12) */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "shell.h"
#include "signal_handler.h"
#include "jobs.h"

static Job jobs[MAX_JOBS];

int add_job(pid_t pgid, Pipeline *p)
{
    for (int i = 0; i < MAX_JOBS; i++) {
        if (jobs[i].id != 0)
            continue;

        /* 화면에 보여 줄 명령: argv를 이어 붙인다 ("sleep 1 | sleep 2") */
        char  *buf = jobs[i].cmdline;
        size_t len = 0;
        buf[0] = '\0';
        for (int c = 0; c < p->command_count; c++)
            for (int a = 0; p->commands[c].argv[a] && len < sizeof(jobs[i].cmdline); a++)
                len += snprintf(buf + len, sizeof(jobs[i].cmdline) - len, "%s%s",
                                a ? " " : (c ? " | " : ""), p->commands[c].argv[a]);

        jobs[i].id = i + 1;
        jobs[i].pgid = pgid;
        jobs[i].state = JOB_RUNNING;
        return jobs[i].id;
    }
    return -1;
}

/* 시그널 핸들러에서도 불리므로 async-signal-safe 함수(waitpid)만 쓴다.
 * waitpid(-1)이 아니라 작업의 프로세스 그룹만 기다려서 전경 자식의 종료 상태를 가로채지 않는다. */
void check_jobs(void)
{
    for (int i = 0; i < MAX_JOBS; i++) {
        int   st;
        pid_t r;

        if (jobs[i].id == 0 || jobs[i].state == JOB_DONE)
            continue;
        while ((r = waitpid(-jobs[i].pgid, &st, WNOHANG)) > 0)
            ;
        if (r < 0 && errno == ECHILD)   /* 그룹의 프로세스가 모두 회수됨 */
            jobs[i].state = JOB_DONE;
    }
}

void reap_jobs(void)
{
    sigset_t old;

    block_sigchld(&old);
    check_jobs();
    for (int i = 0; i < MAX_JOBS; i++)
        if (jobs[i].id != 0 && jobs[i].state == JOB_DONE) {
            printf("[%d] Done  %s\n", jobs[i].id, jobs[i].cmdline);
            jobs[i].id = 0;
        }
    sigprocmask(SIG_SETMASK, &old, NULL);
}

void print_jobs(void)
{
    reap_jobs();
    for (int i = 0; i < MAX_JOBS; i++)
        if (jobs[i].id != 0)
            printf("[%d] Running  %s\n", jobs[i].id, jobs[i].cmdline);
}
