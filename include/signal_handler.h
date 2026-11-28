/* signal_handler.h - 시그널 함수 선언 [B] (F09, F10) */
#ifndef SIGNAL_HANDLER_H
#define SIGNAL_HANDLER_H

#include <signal.h>

/* 표준 입력이 터미널이면 1: 전경 작업에 터미널을 넘긴다(tcsetpgrp). init_signals()가 정한다. */
extern int job_control;

/* 쉘 시작 시 호출: SIGINT(Ctrl+C)에 쉘이 죽지 않게, SIGCHLD로 좀비 회수 (sigaction, lecture8) */
void init_signals(void);

/* fork 직후 자식에서 호출: 시그널 동작을 기본값(SIG_DFL)으로 되돌린다. */
void reset_signals(void);

/* SIGCHLD를 막고 이전 마스크를 old에 저장한다. 복원: sigprocmask(SIG_SETMASK, old, NULL) */
void block_sigchld(sigset_t *old);

#endif
