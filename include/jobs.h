/* jobs.h - 작업 관리 함수 선언 [B] (F08, F10~F12) */
#ifndef JOBS_H
#define JOBS_H

#include <sys/types.h>
#include "shell.h"

#define MAX_JOBS 32

typedef enum { JOB_RUNNING, JOB_STOPPED, JOB_DONE } JobState;

typedef struct {
    int      id;               /* [1], [2], ... (0이면 빈 칸) */
    pid_t    pid;              /* 파이프라인 마지막 명령의 pid */
    JobState state;
    char     cmdline[MAX_LINE]; /* 화면에 보여 줄 명령 */
} Job;

/* 백그라운드 작업 등록. 작업 번호 반환, 실패 시 -1 */
int  add_job(pid_t pid, Pipeline *p);

/* 종료된 백그라운드 작업 회수: waitpid(-1, &st, WNOHANG) 반복 후 "Done" 출력 */
void reap_jobs(void);

/* 작업 목록 출력 (jobs 내장 명령어) */
void print_jobs(void);

#endif
