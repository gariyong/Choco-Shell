/* builtin.h - [A] 내장 명령어 (F04, F05) */
#ifndef BUILTIN_H
#define BUILTIN_H

#include "command.h"

/* argv[0]이 내장 명령어(cd, pwd, exit, help, env, export, unset, history, jobs, fg, bg)이면 1 */
int is_builtin(const command_t *cmd);

/*
 * 내장 명령어를 실행하고 종료 상태(0 = 성공)를 반환한다.
 *
 * 호출하는 쪽(B의 executor)이 지켜야 할 것:
 *   - 파이프 없이 단독으로 쓰인 내장 명령어는 fork하지 않고 쉘 프로세스에서 직접 실행한다.
 *     (cd, export 같은 명령은 쉘 자신의 상태를 바꿔야 하기 때문)
 *     리다이렉션이 있으면 dup()으로 표준 입출력을 저장 → apply_redirections() →
 *     run_builtin() → dup2()로 복원.
 *   - 파이프 안의 내장 명령어(예: "help | grep cd")는 자식 프로세스에서 실행하고 exit한다.
 */
int run_builtin(command_t *cmd);

#endif
