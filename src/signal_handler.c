/* signal_handler.c - 시그널 처리 [B] (F09, F10) */
#include <errno.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#include "shell.h"
#include "signal_handler.h"
#include "jobs.h"
#include "prompt.h"

int job_control = 0;

/* 프롬프트에서 Ctrl+C: 쉘은 줄만 바꾸고 계속 실행된다.
 * 명령 실행 중에는 터미널이 그 작업의 프로세스 그룹에 있으므로 Ctrl+C는 작업에만 간다. */
static void on_sigint(int sig)
{
    (void)sig;
    prompt_on_sigint();   /* [A] 줄 바꿈, 입력 대기 중이면 프롬프트 다시 출력 */
}

/* 끝난 백그라운드 작업을 바로 회수해 좀비 프로세스가 남지 않게 하고, 끝났다고 바로 알린다. */
static void on_sigchld(int sig)
{
    int saved = errno;

    (void)sig;
    check_jobs();
    notify_jobs();
    errno = saved;
}

/* 터미널이 닫히면(SIGHUP) bash처럼 남은 작업에도 SIGHUP을 보내고, 원래 동작대로 SIGHUP으로 끝난다.
 * 그냥 죽으면 백그라운드 작업이 주인 없이 계속 남는다. (kill, signal, raise는 핸들러에서 안전) */
static void on_sighup(int sig)
{
    jobs_hangup_all();
    signal(sig, SIG_DFL);
    raise(sig);                 /* 핸들러가 끝나는 순간 기본 동작(종료)이 일어난다 */
}

void init_signals(void)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sigemptyset(&sa.sa_mask);

    sa.sa_handler = on_sigint;
    sa.sa_flags = SA_RESTART;   /* 입력 대기(fgets)나 waitpid가 시그널로 끊기지 않게 */
    sigaction(SIGINT, &sa, NULL);

    sa.sa_handler = on_sigchld;
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &sa, NULL);

    sa.sa_handler = on_sighup;
    sa.sa_flags = 0;
    sigaction(SIGHUP, &sa, NULL);

    /* 쉘 자신은 Ctrl+Z로 멈추지 않는다. SIGTTOU를 무시해야 쉘이 터미널을 다시 가져올 수 있다(tcsetpgrp). */
    signal(SIGQUIT, SIG_IGN);
    signal(SIGTSTP, SIG_IGN);
    signal(SIGTTIN, SIG_IGN);
    signal(SIGTTOU, SIG_IGN);

    job_control = isatty(STDIN_FILENO);
}

void reset_signals(void)
{
    sigset_t set;

    signal(SIGINT, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);
    signal(SIGCHLD, SIG_DFL);
    signal(SIGHUP, SIG_DFL);
    signal(SIGTSTP, SIG_DFL);
    signal(SIGTTIN, SIG_DFL);
    signal(SIGTTOU, SIG_DFL);
    /* 부모가 fork 전에 막아 둔 SIGCHLD를 푼다 (시그널 마스크는 exec 뒤에도 유지됨) */
    sigemptyset(&set);
    sigaddset(&set, SIGCHLD);
    sigprocmask(SIG_UNBLOCK, &set, NULL);
}

void block_sigchld(sigset_t *old)
{
    sigset_t set;

    sigemptyset(&set);
    sigaddset(&set, SIGCHLD);
    sigprocmask(SIG_BLOCK, &set, old);
}
