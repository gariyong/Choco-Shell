/* parser.h - 파싱 함수 선언 [A] (F03, F20) */
#ifndef PARSER_H
#define PARSER_H

#include "shell.h"

/*
 * line을 분석해 p를 채운다.
 *   단어 분리, 연산자 | < > >> 2> & 인식, (추가) 따옴표와 $VAR 치환
 * 반환값: 0 = 성공 (빈 줄이면 command_count == 0)
 *        -1 = 문법 오류 (메시지는 parse_line이 출력)
 */
int parse_line(char *line, Pipeline *p);

/* parse_line이 strdup한 문자열을 모두 해제하고 p를 다시 0으로 만든다. */
void free_pipeline(Pipeline *p);

/* 디버깅/테스트용: 파싱 결과 출력 (MINISHELL_DEBUG=1 이면 main이 매번 호출) */
void print_pipeline(const Pipeline *p);

#endif
