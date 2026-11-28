/* prompt.h - [A] 프롬프트 출력과 한 줄 입력 (F01, F02) */
#ifndef PROMPT_H
#define PROMPT_H

#include <stddef.h>

/* "MiniShell:/현재/경로$ " 형식의 프롬프트를 출력한다. (getcwd 사용, lecture3) */
void print_prompt(void);

/* 한 줄을 buf에 읽고 끝의 '\n'을 지운다.
 * 반환값: 0 = 성공, -1 = EOF(Ctrl+D) 또는 읽기 실패 */
int read_line(char *buf, size_t size);

#endif
