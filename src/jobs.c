#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include "shell.h"
#include "signal_handler.h"
#include "jobs.h"

typedef struct {
    int used;
    int done;
    pid_t pgid;
    char cmd[MAX_LINE];
} Job;

static Job jobs[MAX_JOBS];

int add_job(pid_t pgid, const char *cmd)
{
    for (int i = 0; i < MAX_JOBS; i++)
        if (!jobs[i].used) {
            jobs[i].used = 1;
            jobs[i].done = 0;
            jobs[i].pgid = pgid;
            snprintf(jobs[i].cmd, sizeof jobs[i].cmd, "%s", cmd);
            return i + 1;
        }
    return -1;
}

// 시그널 핸들러에서 호출되므로 waitpid 외의 함수는 쓰지 않는다.
// 작업의 프로세스 그룹만 기다리므로 전경 자식의 종료 상태를 가로채지 않는다.
void check_jobs(void)
{
    for (int i = 0; i < MAX_JOBS; i++) {
        if (!jobs[i].used || jobs[i].done)
            continue;
        int st;
        pid_t r;
        while ((r = waitpid(-jobs[i].pgid, &st, WNOHANG)) > 0)
            ;
        if (r < 0 && errno == ECHILD)
            jobs[i].done = 1;
    }
}

void reap_jobs(void)
{
    sigset_t old;

    block_sigchld(&old);
    check_jobs();
    for (int i = 0; i < MAX_JOBS; i++)
        if (jobs[i].used && jobs[i].done) {
            printf("[%d] Done  %s\n", i + 1, jobs[i].cmd);
            jobs[i].used = 0;
        }
    sigprocmask(SIG_SETMASK, &old, NULL);
}

void print_jobs(void)
{
    reap_jobs();
    for (int i = 0; i < MAX_JOBS; i++)
        if (jobs[i].used)
            printf("[%d] Running  %s\n", i + 1, jobs[i].cmd);
}
