#include <errno.h>
#include <string.h>
#include <unistd.h>
#include "shell.h"
#include "signal_handler.h"
#include "jobs.h"

// Ctrl+C: 전경 자식은 기본 동작으로 종료되고, 쉘은 줄만 바꾸고 계속 실행된다.
static void on_sigint(int sig)
{
    (void)sig;
    write(STDOUT_FILENO, "\n", 1);
}

// 끝난 후경 작업을 바로 회수해 좀비 프로세스가 남지 않게 한다.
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

    memset(&sa, 0, sizeof sa);
    sigemptyset(&sa.sa_mask);

    sa.sa_handler = on_sigint;
    sa.sa_flags = SA_RESTART; // 입력 대기(fgets)나 waitpid가 중단되지 않게 한다.
    sigaction(SIGINT, &sa, NULL);

    sa.sa_handler = on_sigchld;
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &sa, NULL);

    // 작업 제어(fg/bg)는 범위 밖이라 Ctrl+Z로 쉘과 전경 명령이 멈춰 버리지 않게 무시한다.
    signal(SIGTSTP, SIG_IGN);
}

void block_sigchld(sigset_t *old)
{
    sigset_t set;

    sigemptyset(&set);
    sigaddset(&set, SIGCHLD);
    sigprocmask(SIG_BLOCK, &set, old);
}
