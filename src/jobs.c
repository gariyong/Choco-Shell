/* jobs.c - 작업 목록 관리 [B] (F08, F10~F12) */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "shell.h"
#include "process.h"
#include "signal_handler.h"
#include "jobs.h"
#include "status.h"
#include "explorer.h"

static Job jobs[MAX_JOBS];
static int tty_out = -1;   /* 표준 출력이 터미널이면 1 (add_job에서 한 번 확인) */

static void print_stopped(const Job *j)
{
    printf("\n[%d] Stopped  %s\n", j->id, j->cmdline);   /* 앞의 줄바꿈: 터미널에 찍힌 ^Z 다음 줄 */
}

int add_job(pid_t pgid, pid_t last, Pipeline *p, JobState state)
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
        jobs[i].last = last;
        jobs[i].raw = -1;
        jobs[i].notified = 0;
        clock_gettime(CLOCK_MONOTONIC, &jobs[i].start);
        if (tty_out < 0)
            tty_out = isatty(STDOUT_FILENO);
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
            else if (r == jobs[i].last)
                jobs[i].raw = st;       /* 알림에 쓸 마지막 명령의 종료 상태 */
        }
        if (r < 0 && errno == ECHILD)   /* 그룹의 프로세스가 모두 회수됨 */
            jobs[i].state = JOB_DONE;
    }
}

/* ---------- 완료 즉시 알림 (추가 기능) ----------
 * bash는 백그라운드 작업이 끝나도 Enter를 쳐야 알려 준다(set -b를 켜야 바로 알림).
 * 이 쉘은 SIGCHLD 핸들러에서 바로 알린다. 핸들러 안에서는 printf를 쓸 수 없으므로
 * 문자열을 직접 이어 붙여 write()로 출력한다 (async-signal-safe, lecture8). */

void (*volatile jobs_notify_hook)(void);
volatile sig_atomic_t jobs_at_prompt = 1;   /* 입력을 기다리는 중이면 1 */

typedef struct {
    char   b[MAX_LINE + 256];
    size_t n;
} Msg;

static void m_str(Msg *m, const char *s)
{
    while (*s && m->n < sizeof(m->b) - 1)
        m->b[m->n++] = *s++;
}

static void m_int(Msg *m, long v)
{
    char t[24];
    int  k = 0;

    do
        t[k++] = (char)('0' + v % 10);
    while ((v /= 10) > 0 && k < (int)sizeof(t));
    while (k > 0 && m->n < sizeof(m->b) - 1)
        m->b[m->n++] = t[--k];
}

/* "[1] 완료  sleep 5  (5.0초)\n" */
static void format_done(Msg *m, const Job *j, const struct timespec *now)
{
    long long ns = (long long)(now->tv_sec - j->start.tv_sec) * 1000000000LL
                 + (now->tv_nsec - j->start.tv_nsec);
    long      ds = ns > 0 ? (long)(ns / 100000000LL) : 0;   /* 0.1초 단위 */

    m_str(m, "[");
    m_int(m, j->id);
    m_str(m, "] ");
    if (j->raw < 0 || (WIFEXITED(j->raw) && WEXITSTATUS(j->raw) == 0)) {
        m_str(m, "완료");
    } else if (WIFEXITED(j->raw)) {
        m_str(m, "실패(종료 코드 ");
        m_int(m, WEXITSTATUS(j->raw));
        m_str(m, ")");
    } else {
        m_str(m, "종료됨: ");
        m_str(m, signal_desc(WTERMSIG(j->raw)));
        m_str(m, " [");
        m_str(m, signal_name(WTERMSIG(j->raw)));
        m_str(m, "]");
    }
    m_str(m, "  ");
    m_str(m, j->cmdline);
    m_str(m, "  (");
    m_int(m, ds / 10);
    m_str(m, ".");
    m_int(m, ds % 10);
    m_str(m, "초)\n");
}

void notify_jobs(void)
{
    struct timespec now;
    int             shown = 0;

    clock_gettime(CLOCK_MONOTONIC, &now);
    for (int i = 0; i < MAX_JOBS; i++) {
        Msg m = { .n = 0 };

        if (jobs[i].id == 0 || jobs[i].state != JOB_DONE || jobs[i].notified)
            continue;
        if (!shown && jobs_at_prompt && tty_out == 1)   /* 프롬프트 줄은 비우거나 다음 줄로 */
            m_str(&m, jobs_notify_hook ? "\r\x1b[K" : "\n");
        format_done(&m, &jobs[i], &now);
        /* 입력 중 비동기 알림은 일반 출력처럼 접고, 프롬프트 재출력은 기존 방식 유지. */
        int editing = jobs_at_prompt && jobs_notify_hook;
        if(editing) explorer_word_wrap(1);
        ssize_t written = write(STDOUT_FILENO, m.b, m.n);
        if(editing) explorer_word_wrap(0);
        if(written < 0) return;
        jobs[i].notified = 1;
        shown = 1;
    }
    if (shown && jobs_at_prompt && jobs_notify_hook)
        jobs_notify_hook();                             /* A: 프롬프트와 입력 중이던 글자 다시 그리기 */
}

void reap_jobs(void)
{
    sigset_t old;

    block_sigchld(&old);
    check_jobs();
    fflush(stdout);            /* 먼저 버퍼에 있던 출력이 알림보다 앞에 나오도록 */
    jobs_at_prompt = 0;        /* 이제 프롬프트를 새로 출력하므로 줄을 비울 필요가 없다 */
    notify_jobs();             /* SIGCHLD를 막아 둔 동안 끝난 작업 */
    for (int i = 0; i < MAX_JOBS; i++)
        if (jobs[i].id != 0 && jobs[i].state == JOB_DONE)
            jobs[i].id = 0;
    jobs_at_prompt = 1;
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
        printf("그래도 종료하려면 한 번 더 exit를 입력하거나 Ctrl+D를 누르세요. (남은 작업은 SIGHUP으로 종료됩니다)\n");
        return 0;
    }

    jobs_hangup_all();         /* 두 번째 exit: 남은 작업 정리 */
    return 1;
}

/* 시그널 핸들러에서도 불리므로 kill()만 쓴다.
 * 멈춘 작업은 SIGCONT로 깨워야 SIGHUP을 처리한다 (lecture8) */
void jobs_hangup_all(void)
{
    for (int i = 0; i < MAX_JOBS; i++)
        if (jobs[i].id != 0 && jobs[i].state != JOB_DONE && jobs[i].pgid > 0) { /* pgid 0이면 kill(0)이 쉘 자신의 그룹에 간다 */
            kill(-jobs[i].pgid, SIGHUP);
            kill(-jobs[i].pgid, SIGCONT);
        }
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
