#ifndef JOBS_H
#define JOBS_H

#include <sys/types.h>

#define MAX_JOBS 32

// 후경 작업을 등록하고 작업 번호를 돌려준다. 목록이 가득 차면 -1. SIGCHLD를 막은 상태에서 호출한다.
int add_job(pid_t pgid, const char *cmd);

// 끝난 후경 작업을 회수해 done으로 표시한다. 시그널 핸들러에서도 호출된다.
void check_jobs(void);

#endif
