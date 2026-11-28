#ifndef SIGNAL_HANDLER_H
#define SIGNAL_HANDLER_H

#include <signal.h>

// SIGCHLD를 막고 이전 마스크를 old에 저장한다. 복원: sigprocmask(SIG_SETMASK, old, NULL)
void block_sigchld(sigset_t *old);

#endif
