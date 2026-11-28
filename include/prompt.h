/* prompt.h - 프롬프트 함수 선언 [A] (F01, F02) */
#ifndef PROMPT_H
#define PROMPT_H

#include <stddef.h>

/* 탐색 패널 안이면 "chocoShell $ ", 아니면 "chocoShell:/현재/경로$ " 형식으로 출력한다. */
void print_prompt(void);

/* 한 줄을 읽어 끝의 '\n'을 지운다. 0 = 성공, -1 = EOF(Ctrl+D)/오류 (fgets, lecture4) */
int read_line(char *buf, size_t size);

/* SIGINT 핸들러(B)에서 호출한다. 비동기 시그널 안전 함수(write)만 사용한다.
 * 입력 대기 중이면 줄을 바꾸고 프롬프트를 다시 출력하며, $?를 130으로 만든다. */
void prompt_on_sigint(void);

#endif
