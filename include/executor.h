/* executor.h - 실행 함수 선언 [B] (F06~F08) */
#ifndef EXECUTOR_H
#define EXECUTOR_H

#include "shell.h"

/* 전체 명령어 실행 관리. 마지막 명령의 종료 상태를 반환한다. */
int execute_pipeline(Pipeline *p);

#endif
