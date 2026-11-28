/* jobs.c - [B] 작업 목록과 작업 제어 (F11, F12) */
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "shell.h"
#include "jobs.h"

static job_t jobs[MAX_JOBS]; /* id == 0 이면 빈 칸 */

int jobs_add(pid_t pgid, const pid_t *pids, int npids, const char *cmdline)
{
    /* TODO(B, F08/F11): 빈 칸을 찾아 채우고 작업 번호 반환 */
    (void)pgid; (void)pids; (void)npids; (void)cmdline; (void)jobs;
    return -1;
}

void jobs_update(pid_t pid, int status)
{
    /* TODO(B, F10): pid가 속한 작업을 찾아 WIFEXITED/WIFSIGNALED → JOB_DONE,
     *               WIFSTOPPED → JOB_STOPPED, WIFCONTINUED → JOB_RUNNING */
    (void)pid; (void)status;
}

void jobs_notify_done(void)
{
    /* TODO(B, F11): JOB_DONE인 작업을 "[n]+ Done    cmd"로 출력하고 칸 비우기 */
}

int builtin_jobs(char **argv)
{
    /* TODO(B, F11): "[1]  Running   sleep 10 &" 형식 출력 */
    (void)argv;
    shell_error("jobs: not implemented yet");
    return 1;
}

int builtin_fg(char **argv)
{
    /* TODO(B, F12): tcsetpgrp()로 터미널 넘기기 → kill(-pgid, SIGCONT) → waitpid(WUNTRACED)
     *               → tcsetpgrp(g_shell.shell_pgid)로 되찾기 */
    (void)argv;
    shell_error("fg: not implemented yet");
    return 1;
}

int builtin_bg(char **argv)
{
    /* TODO(B, F12): kill(-pgid, SIGCONT), 상태를 JOB_RUNNING으로 */
    (void)argv;
    shell_error("bg: not implemented yet");
    return 1;
}
