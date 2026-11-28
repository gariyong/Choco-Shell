/* jobs.h - [B] 작업 목록과 작업 제어 (F11, F12) */
#ifndef JOBS_H
#define JOBS_H

#include <sys/types.h>
#include "command.h"

#define MAX_JOBS 32

typedef enum job_state {
    JOB_RUNNING, /* 실행 중  */
    JOB_STOPPED, /* Ctrl+Z로 멈춤 */
    JOB_DONE     /* 종료됨 (다음 프롬프트 전에 "Done" 출력 후 목록에서 제거) */
} job_state_t;

typedef struct job {
    int         id;             /* 작업 번호 [1], [2], ...           */
    pid_t       pgid;           /* 작업의 프로세스 그룹 ID           */
    pid_t       pids[MAX_CMDS];      /* 파이프라인을 이루는 자식들의 pid  */
    int         npids;
    job_state_t state;
    char        cmdline[MAX_LINE]; /* 화면에 보여 줄 원래 명령          */
} job_t;

/* 후경 작업을 등록하고 작업 번호를 반환한다. 실패하면 -1 */
int  jobs_add(pid_t pgid, const pid_t *pids, int npids, const char *cmdline);

/* SIGCHLD 핸들러/waitpid 결과로 상태를 갱신한다. */
void jobs_update(pid_t pid, int status);

/* 끝난 작업을 "[1]+ Done  sleep 5" 형식으로 알리고 목록에서 지운다. 프롬프트 직전에 호출. */
void jobs_notify_done(void);

/* 내장 명령어 jobs / fg / bg 의 실제 구현 (builtin.c가 호출) */
int  builtin_jobs(char **argv);
int  builtin_fg(char **argv);
int  builtin_bg(char **argv);

#endif
