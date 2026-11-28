/* jobs.c - 작업 목록 관리 [B] (F08, F10~F12) */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "shell.h"
#include "process.h"
#include "signal_handler.h"
#include "jobs.h"
#include "status.h"

static Job jobs[MAX_JOBS];

static void print_stopped(const Job *j)
{
    printf("\n[%d] Stopped  %s\n", j->id, j->cmdline);   /* 앞의 줄바꿈: 터미널에 찍힌 ^Z 다음 줄 */
}

int add_job(pid_t pgid, Pipeline *p, JobState state)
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
        jobs[i].state = state;
        if (state == JOB_STOPPED)
            print_stopped(&jobs[i]);
        return jobs[i].id;
    }
    return -1;
}

/* 시그널 핸들러에서도 불리므로 async-signal-safe 함수(waitpid)만 쓴다.
 * waitpid(-1)이 아니라 작업의 프로세스 그룹만 기다려서 전경 작업의 종료 상태를 가로채지 않는다. */
void check_jobs(void)
{
    for (int i = 0; i < MAX_JOBS; i++) {
        int   st;
        pid_t r;

        if (jobs[i].id == 0 || jobs[i].state == JOB_DONE || jobs[i].state == JOB_FOREGROUND)
            continue;
        while ((r = waitpid(-jobs[i].pgid, &st, WNOHANG | WUNTRACED | WCONTINUED)) > 0) {
            if (WIFSTOPPED(st))
                jobs[i].state = JOB_STOPPED;
            else if (WIFCONTINUED(st))
                jobs[i].state = JOB_RUNNING;
        }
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
        if (jobs[i].id != 0 && jobs[i].state != JOB_FOREGROUND)
            printf("[%d] %s  %s\n", jobs[i].id,
                   jobs[i].state == JOB_STOPPED ? "Stopped" : "Running", jobs[i].cmdline);
}

static int exit_warned;   /* 직전 명령이 경고만 하고 끝난 exit였으면 1 */

int jobs_confirm_exit(void)
{
    int left = 0;

    if (!job_control)          /* 스크립트처럼 터미널이 아니면 bash처럼 그냥 종료 */
        return 1;
    reap_jobs();
    for (int i = 0; i < MAX_JOBS; i++)
        if (jobs[i].id != 0)
            left++;
    if (left == 0)
        return 1;

    if (!exit_warned) {
        exit_warned = 1;
        printf("%s: 아직 끝나지 않은 작업이 %d개 있습니다.\n", SHELL_NAME, left);
        print_jobs();
        printf("그래도 종료하려면 exit를 한 번 더 입력하세요. (남은 작업은 SIGHUP으로 종료됩니다)\n");
        return 0;
    }

    /* 두 번째 exit: 남은 작업에 SIGHUP. 멈춘 작업은 SIGCONT로 깨워야 SIGHUP을 처리한다 (lecture8) */
    for (int i = 0; i < MAX_JOBS; i++)
        if (jobs[i].id != 0) {
            kill(-jobs[i].pgid, SIGHUP);
            kill(-jobs[i].pgid, SIGCONT);
        }
    return 1;
}

void jobs_cancel_exit(void)
{
    exit_warned = 0;
}

/* "%2" 또는 "2"로 지정한 작업, 없으면 번호가 가장 큰 작업. SIGCHLD를 막은 상태에서 호출한다.
 * shortcut: bash의 "현재 작업(+)" 대신 번호가 가장 큰 작업을 고른다, 필요하면 최근 사용 순서를 기록한다. */
static Job *pick_job(char **argv, const char *name)
{
    if (argv[1]) {
        int id = atoi(argv[1][0] == '%' ? argv[1] + 1 : argv[1]);
        if (id >= 1 && id <= MAX_JOBS && jobs[id - 1].id != 0 && jobs[id - 1].state != JOB_DONE)
            return &jobs[id - 1];
        shell_error("%s: %s: no such job", name, argv[1]);
        return NULL;
    }
    for (int i = MAX_JOBS - 1; i >= 0; i--)
        if (jobs[i].id != 0 && jobs[i].state != JOB_DONE)
            return &jobs[i];
    shell_error("%s: no current job", name);
    return NULL;
}

int fg_job(char **argv)
{
    sigset_t old;
    int      status, stopped, raw;
    Job     *j;

    block_sigchld(&old);
    if ((j = pick_job(argv, "fg")) == NULL) {
        sigprocmask(SIG_SETMASK, &old, NULL);
        return 1;
    }
    j->state = JOB_FOREGROUND;   /* 이제 쉘이 직접 기다리므로 SIGCHLD 핸들러는 건드리지 않는다 */
    sigprocmask(SIG_SETMASK, &old, NULL);

    printf("%s\n", j->cmdline);
    fflush(stdout);
    kill(-j->pgid, SIGCONT);     /* 멈춰 있으면 다시 실행 */
    status = wait_children(j->pgid, NULL, 1, &raw, &stopped);

    block_sigchld(&old);
    if (stopped) {
        j->state = JOB_STOPPED;
        print_stopped(j);
    } else {
        explain_signal(j->cmdline, raw);
        j->id = 0;
    }
    sigprocmask(SIG_SETMASK, &old, NULL);
    return status;
}

int bg_job(char **argv)
{
    sigset_t old;
    Job     *j;
    int      status = 1;

    block_sigchld(&old);
    if ((j = pick_job(argv, "bg")) != NULL) {
        if (kill(-j->pgid, SIGCONT) < 0) {
            shell_perror("bg");
        } else {
            j->state = JOB_RUNNING;
            printf("[%d] %s &\n", j->id, j->cmdline);
            status = 0;
        }
    }
    sigprocmask(SIG_SETMASK, &old, NULL);
    return status;
}
