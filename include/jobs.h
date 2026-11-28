/* jobs.h - 작업 관리 함수 선언 [B] (F08, F10~F12) */
#ifndef JOBS_H
#define JOBS_H

#include <sys/types.h>
#include <signal.h>
#include <time.h>
#include "shell.h"

#define MAX_JOBS 32

/* JOB_FOREGROUND: fg로 전경에서 실행 중. 쉘이 직접 기다리므로 SIGCHLD 핸들러는 건드리지 않는다. */
typedef enum { JOB_RUNNING, JOB_STOPPED, JOB_DONE, JOB_FOREGROUND } JobState;

typedef struct {
    int      id;               /* [1], [2], ... (0이면 빈 칸) */
    pid_t    pgid;             /* 작업의 프로세스 그룹 (첫 명령의 pid) */
    JobState state;
    char     cmdline[MAX_LINE]; /* 화면에 보여 줄 명령 */
    pid_t    last;             /* 파이프라인 마지막 명령의 pid (종료 상태를 알릴 대상) */
    int      raw;              /* last의 waitpid 상태값, 아직 모르면 -1 */
    int      notified;         /* 끝났다고 이미 알렸으면 1 */
    struct timespec start;     /* 시작 시각 (걸린 시간 표시용) */
} Job;

/* 작업 등록(후경 실행은 JOB_RUNNING, Ctrl+Z로 멈춘 전경 작업은 JOB_STOPPED).
 * last는 파이프라인 마지막 명령의 pid. 작업 번호 반환, 실패 시 -1. SIGCHLD를 막은 상태에서 호출한다. */
int  add_job(pid_t pgid, pid_t last, Pipeline *p, JobState state);

/* 끝난 작업의 프로세스를 회수해 JOB_DONE으로 표시한다. SIGCHLD 핸들러에서도 호출된다. */
void check_jobs(void);

/*
 * 끝난 백그라운드 작업을 바로 알린다 (추가 기능: 완료 즉시 알림). SIGCHLD 핸들러에서 호출한다.
 *   [1] 완료  sleep 5  (5.0초)
 *   [2] 실패(종료 코드 2)  grep x a.txt  (0.1초)
 *   [3] 종료됨: 잘못된 메모리 접근 [SIGSEGV]  ./crash  (1.2초)
 */
void notify_jobs(void);

/* 입력을 기다리는 중에 알림을 출력한 뒤 부를 함수. A의 줄 편집기가 입력 중에 등록해서
 * 프롬프트와 입력 중이던 글자를 다시 그린다. 시그널 핸들러에서 불리므로 write()만 써야 한다. */
extern void (*volatile jobs_notify_hook)(void);

/* 입력을 기다리는 중이면 1. reap_jobs()가 1로, 실행 관리(executor)가 명령 실행 전에 0으로 만든다. */
extern volatile sig_atomic_t jobs_at_prompt;

/* 매 프롬프트 전에 호출: 끝난 작업을 회수하고, 아직 알리지 않았으면 알림 출력 후 칸 비우기 */
void reap_jobs(void);

/* 작업 목록 출력 (jobs 내장 명령어) */
void print_jobs(void);

/* fg [%n], bg [%n] (F12). 번호가 없으면 가장 최근 작업. 종료 상태를 반환한다. */
int  fg_job(char **argv);
int  bg_job(char **argv);

/*
 * 쉘을 끝내도 되는지 확인한다 (추가 기능: 종료 전 확인). 1 = 종료, 0 = 경고만 하고 계속.
 * 터미널에서 끝나지 않은 작업이 있으면 처음에는 목록을 보여 주고 0,
 * 바로 다음에 다시 부르면 남은 작업에 SIGHUP을 보내고 1. 터미널이 아니면 항상 1.
 */
int  jobs_confirm_exit(void);

/* exit가 아닌 명령을 실행하면 호출: 다음 exit에서 다시 경고한다 */
void jobs_cancel_exit(void);

/* 끝나지 않은 모든 작업의 프로세스 그룹에 SIGHUP(+SIGCONT)을 보낸다.
 * 두 번째 exit와, 터미널이 닫혀 쉘이 SIGHUP을 받았을 때 쓴다. 시그널 핸들러에서 불러도 안전하다. */
void jobs_hangup_all(void);

#endif
