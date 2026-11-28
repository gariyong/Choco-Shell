/* signals.h - [B] 시그널 처리 (F09, F10) */
#ifndef SIGNALS_H
#define SIGNALS_H

/* 쉘 프로세스용 설정: SIGINT(Ctrl+C)/SIGTSTP(Ctrl+Z)에 쉘이 죽지 않게 하고,
 * SIGCHLD 핸들러로 끝난 후경 자식을 waitpid(-1, ..., WNOHANG)로 회수한다. */
void signals_init_shell(void);

/* fork 직후 자식에서 호출: 시그널 동작을 기본값(SIG_DFL)으로 되돌린다.
 * 그래야 Ctrl+C로 전경 명령만 종료된다. */
void signals_reset_child(void);

#endif
