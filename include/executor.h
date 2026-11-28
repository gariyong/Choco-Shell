/* executor.h - [B] 프로세스 실행 (F06, F07, F08) */
#ifndef EXECUTOR_H
#define EXECUTOR_H

#include "command.h"

/*
 * 파이프라인 전체를 실행하고 종료 상태를 반환한다.
 *
 * 흐름 (명령 i 마다):
 *   fork()
 *   ├─ 자식: signals_reset_child()            [B]
 *   │        connect_pipes(pipes, n, i)         [C]  파이프 연결
 *   │        apply_redirections(&cmds[i])       [C]  <, >, >>, 2>
 *   │        내장 명령이면 run_builtin() 후 exit, 아니면 execvp()
 *   └─ 부모: 다음 명령으로
 *   부모: close_pipes() [C] → 전경이면 waitpid(), 후경이면 jobs_add() 후 바로 복귀
 */
int execute_pipeline(pipeline_t *pl);

#endif
