/* parser.h - [A] 명령어 파싱 (F03, F20) */
#ifndef PARSER_H
#define PARSER_H

#include "command.h"

/*
 * line을 분석해 pl을 채운다.
 *   - 공백으로 단어를 나눈다.
 *   - 연산자 |, <, >, >>, 2>, & 를 인식한다.
 *   - (추가 F20) 따옴표 '...', "..." 와 $HOME 같은 변수 치환.
 *
 * 반환값: 0 = 성공 (빈 줄이면 pl->ncmds == 0)
 *        -1 = 문법 오류 (오류 메시지는 parse_line이 직접 출력)
 *
 * 문법 오류 예: "| ls", "ls |", "ls >", "ls & ls"
 */
int parse_line(const char *line, pipeline_t *pl);

#endif
