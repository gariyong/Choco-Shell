/* jobs.h - 작업 관리 함수 선언 [B] (F08, F10~F12) */
#ifndef JOBS_H
#define JOBS_H

#include <sys/types.h>
#include "shell.h"

#define MAX_JOBS 32

/* JOB_FOREGROUND: fg로 전경에서 실행 중. 쉘이 직접 기다리므로 SIGCHLD 핸들러는 건드리지 않는다. */
typedef enum { JOB_RUNNING, JOB_STOPPED, JOB_DONE, JOB_FOREGROUND } JobState;

typedef struct {
    int      id;               /* [1], [2], ... (0이면 빈 칸) */
    pid_t    pgid;             /* 작업의 프로세스 그룹 (첫 명령의 pid) */
    JobState state;
    char     cmdline[MAX_LINE]; /* 화면에 보여 줄 명령 */
} Job;

/* 작업 등록(후경 실행은 JOB_RUNNING, Ctrl+Z로 멈춘 전경 작업은 JOB_STOPPED).
 * 작업 번호 반환, 실패 시 -1. SIGCHLD를 막은 상태에서 호출한다. */
int  add_job(pid_t pgid, Pipeline *p, JobState state);

/* 끝난 작업의 프로세스를 회수해 JOB_DONE으로 표시한다. SIGCHLD 핸들러에서도 호출된다. */
void check_jobs(void);

/* 매 프롬프트 전에 호출: 끝난 작업을 회수하고 "[1] Done  sleep 5" 출력 후 칸 비우기 */
void reap_jobs(void);

/* 작업 목록 출력 (jobs 내장 명령어) */
void print_jobs(void);

/* fg [%n], bg [%n] (F12). 번호가 없으면 가장 최근 작업. 종료 상태를 반환한다. */
int  fg_job(char **argv);
int  bg_job(char **argv);

#endif
