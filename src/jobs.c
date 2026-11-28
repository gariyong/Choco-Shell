/* jobs.c - 작업 목록 관리 [B] (F08, F10~F12) */
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "shell.h"
#include "jobs.h"

static Job jobs[MAX_JOBS];

int add_job(pid_t pid, Pipeline *p)
{
    /* TODO(B): 빈 칸(id == 0)을 찾아 채운다. cmdline은 argv를 이어 붙여 만든다. */
    (void)pid; (void)p; (void)jobs;
    return -1;
}

void reap_jobs(void)
{
    /* TODO(B, F10): while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
     *                   해당 작업을 찾아 "[1]+  Done    sleep 5" 출력 후 칸 비우기 */
}

void print_jobs(void)
{
    /* TODO(B, F11): "[1]  Running    sleep 10 &" 형식 */
    printf("jobs: not implemented yet\n");
}
