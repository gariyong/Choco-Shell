/* process.h - 프로세스 함수 선언 [B] (F06, F07, F10)
 * fork()와 waitpid()는 B의 이 모듈에서만 호출한다. (C는 호출하지 않는다) */
#ifndef PROCESS_H
#define PROCESS_H

#include <sys/types.h>
#include "shell.h"

/*
 * commands[index]를 실행할 자식을 fork()하고 자식의 pid를 반환한다. 실패 시 -1.
 * 자식은 작업마다 하나인 프로세스 그룹 pgid에 들어간다 (0이면 자식이 새 그룹의 리더).
 * 자식 안에서: 시그널 기본값 복원 → connect_pipes() [C] → apply_redirection() [C]
 *            → 내장 명령어면 execute_builtin() 후 _exit, 아니면 execvp()
 */
pid_t spawn_command(Pipeline *p, int pipes[][2], int index, pid_t pgid);

/*
 * 전경 작업(프로세스 그룹 pgid)에 터미널을 넘기고 끝나거나 멈출 때까지 기다린다.
 * 마지막 명령(last, 0이면 마지막으로 회수된 프로세스)의 종료 상태를 반환한다.
 * Ctrl+Z로 멈추면 *stopped = 1, 반환값은 128 + 시그널 번호.
 */
int wait_children(pid_t pgid, pid_t last, int *stopped);

#endif
