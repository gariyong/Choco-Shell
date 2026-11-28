/*
 * shell.h - 쉘 전체가 공유하는 상태와 공통 매크로
 */
#ifndef SHELL_H
#define SHELL_H

#include <sys/types.h>
#include "command.h"

#define SHELL_NAME "MiniShell"

/* 쉘 전체 상태. main.c에 정의되어 있다. */
typedef struct shell {
    int   running;     /* 0이 되면 메인 루프 종료 (exit 내장 명령)          */
    int   last_status; /* 마지막으로 실행한 명령의 종료 상태 ($? 용)        */
    pid_t shell_pgid;  /* 쉘 자신의 프로세스 그룹 ID (작업 제어 F12 용)     */
    int   interactive; /* 표준 입력이 터미널이면 1 (isatty)                 */
} shell_t;

extern shell_t g_shell;

/* 시스템 콜 실패를 "MiniShell: 함수이름: 오류내용" 형식으로 출력한다. (F21) */
void shell_perror(const char *what);

/* 사용자 입력 오류 같은 일반 오류 메시지를 출력한다. (F21) */
void shell_error(const char *fmt, ...);

#endif
