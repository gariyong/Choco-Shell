/* status.h - 종료 상태 설명 [B] (추가 기능: 종료 이유 설명) */
#ifndef STATUS_H
#define STATUS_H

#include "shell.h"

/* 시그널 이름("SIGSEGV")과 한국어 설명. 정적 문자열만 돌려주므로 시그널 핸들러에서도 쓸 수 있다. */
const char *signal_name(int sig);
const char *signal_desc(int sig);

/* waitpid()의 상태값 → 쉘 종료 상태 (정상 종료면 0~255, 시그널로 끝나면 128 + 번호) */
int exit_code(int raw);

/* 명령이 시그널로 끝났으면 이유를 표준 오류에 설명한다. raw < 0(회수 못 함),
 * 정상 종료, Ctrl+C(SIGINT), 파이프 정리(SIGPIPE)는 bash처럼 조용히 넘어간다. */
void explain_signal(const char *who, int raw);

/* why [코드]: 종료 상태의 뜻을 설명한다. 코드를 생략하면 직전 명령의 $? */
int why_builtin(char **argv);

/* 파이프 중간 단계가 실패했으면 단계별 결과를 한 줄로 알려 준다.
 * ($?는 마지막 명령의 결과뿐이라 bash에서는 중간 실패를 놓치기 쉽다) raw: wait_children 결과 */
void explain_pipeline(const Pipeline *p, const int *raw, int n);

#endif
