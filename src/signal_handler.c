/* signal_handler.c - 시그널 처리 [B] (F09, F10) */
#include <signal.h>
#include <string.h>

#include "shell.h"
#include "signal_handler.h"

void init_signals(void)
{
    /*
     * TODO(B)  (sigaction, sigemptyset: lecture8)
     *   struct sigaction sa;
     *   memset(&sa, 0, sizeof(sa));
     *   sigemptyset(&sa.sa_mask);
     *   sa.sa_flags = SA_RESTART;           fgets가 시그널로 끊기지 않게
     *   - SIGINT  : 쉘은 죽지 않고 줄바꿈만 (핸들러 또는 SIG_IGN)
     *   - SIGQUIT : SIG_IGN
     *   - SIGCHLD : 핸들러에서 플래그만 세우고, 회수는 reap_jobs()에서
     */
}

void reset_signals(void)
{
    /* TODO(B): SIGINT, SIGQUIT, SIGCHLD 를 SIG_DFL로 (자식에서 Ctrl+C가 동작하도록) */
}
