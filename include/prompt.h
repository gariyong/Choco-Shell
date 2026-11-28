/* prompt.h - 프롬프트 함수 선언 [A] (F01, F02) */
#ifndef PROMPT_H
#define PROMPT_H

#include <stddef.h>

/* "MiniShell:/현재/경로$ " 형식으로 출력한다. (getcwd, lecture3) */
void print_prompt(void);

/* 한 줄을 읽어 끝의 '\n'을 지운다. 0 = 성공, -1 = EOF(Ctrl+D)/오류 (fgets, lecture4) */
int read_line(char *buf, size_t size);

#endif
