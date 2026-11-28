#ifndef PROCESS_H
#define PROCESS_H

#include <sys/types.h>
#include "shell.h"

// 자식 프로세스에서 i번째 명령어의 입출력을 연결하고 실행한다. 돌아오지 않는다.
void run_child(Pipeline *p, int i, int pipes[][2], int n_pipes);

// pids의 자식들이 모두 끝날 때까지 기다리고 마지막 명령어의 종료 상태를 돌려준다.
int wait_foreground(pid_t *pids, int n);

#endif
