/* signal_handler.c - 시그널 처리 [B] (F09, F10) */
#include <errno.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#include "shell.h"
#include "signal_handler.h"
#include "jobs.h"

/* Ctrl+C: 전경 자식은 기본 동작으로 종료되고, 쉘은 줄만 바꾸고 계속 실행된다. */
static void on_sigint(int sig)
{
    (void)sig;
    write(STDOUT_FILENO, "\n", 1);
}

/* 끝난 백그라운드 작업을 바로 회수해 좀비 프로세스가 남지 않게 한다. */
static void on_sigchld(int sig)
{
    int saved = errno;

    (void)sig;
    check_jobs();
    errno = saved;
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

    signal(SIGQUIT, SIG_IGN);
    /* 작업 제어(fg/bg, F12)를 하지 않으므로 Ctrl+Z로 쉘과 전경 명령이 멈추지 않게 무시한다.
     * SIG_IGN은 exec 뒤에도 유지되므로 자식도 Ctrl+Z에 멈추지 않는다. */
    signal(SIGTSTP, SIG_IGN);
}

void reset_signals(void)
{
    sigset_t set;

    signal(SIGINT, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);
    signal(SIGCHLD, SIG_DFL);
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
