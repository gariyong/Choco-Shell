/* signal_handler.h - 시그널 함수 선언 [B] (F09, F10) */
#ifndef SIGNAL_HANDLER_H
#define SIGNAL_HANDLER_H

/* 쉘 시작 시 호출: SIGINT(Ctrl+C)에 쉘이 죽지 않게, SIGCHLD로 좀비 회수 (sigaction, lecture8) */
void init_signals(void);

/* fork 직후 자식에서 호출: 시그널 동작을 기본값(SIG_DFL)으로 되돌린다. */
void reset_signals(void);

#endif
