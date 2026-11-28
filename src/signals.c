/* signals.c - [B] 시그널 처리 (F09, F10) */
#include <signal.h>
#include <string.h>
#include <errno.h>
#include <sys/wait.h>

#include "shell.h"
#include "signals.h"
#include "jobs.h"

void signals_init_shell(void)
{
    /*
     * TODO(B)
     *   struct sigaction sa;  (lecture8: sigaction, sigemptyset)
     *   - SIGINT, SIGQUIT, SIGTSTP, SIGTTOU → 쉘은 무시(SIG_IGN) 또는 줄바꿈만 출력
     *   - SIGCHLD → sigchld_handler: while ((pid = waitpid(-1, &st, WNOHANG|WUNTRACED)) > 0)
     *                                     jobs_update(pid, st);
     *     핸들러 안에서는 errno를 저장/복원하고 printf를 쓰지 않는다.
     *   - sa.sa_flags = SA_RESTART  (fgets가 시그널로 끊기지 않게)
     */
}

void signals_reset_child(void)
{
    /* TODO(B): SIGINT, SIGQUIT, SIGTSTP, SIGTTOU, SIGCHLD 를 SIG_DFL로 */
}
