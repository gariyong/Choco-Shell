/* builtin.h - 내장 명령어 함수 선언 [A] (F04, F05) */
#ifndef BUILTIN_H
#define BUILTIN_H

#include "shell.h"

/* cmd->argv[0]이 내장 명령어이면 1, 아니면 0 (B의 executor가 분기에 사용) */
int is_builtin(Command *cmd);

/*
 * 내장 명령어를 실행하고 종료 상태를 반환한다. (0 = 성공)
 * cd, pwd, exit, help, env, export, unset, history[C], jobs[B]
 *
 * B가 지킬 것: 파이프 없이 단독으로 쓰인 내장 명령어는 fork하지 않고
 * 쉘(부모)에서 직접 호출한다. (cd, export는 쉘 자신의 상태를 바꿔야 하므로)
 */
int execute_builtin(Command *cmd);

/* i번째 내장 명령어 이름 (fg, bg 포함). 범위를 넘으면 NULL. Tab 자동 완성에서 사용 */
const char *builtin_name(int i);

#endif
