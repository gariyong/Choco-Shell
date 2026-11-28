/* parser.h - 파싱 함수 선언 [A] (F03, F20) */
#ifndef PARSER_H
#define PARSER_H

#include "shell.h"

/*
 * line을 분석해 p를 채운다.
 *   파이프라인 하나를 분석한다. (; && || 가 있으면 문법 오류 → parse_list 사용)
 *   단어 분리, 연산자 | < > >> 2> & 인식, 따옴표와 $VAR 치환, 와일드카드 확장
 * 반환값: 0 = 성공 (빈 줄이면 command_count == 0)
 *        -1 = 문법 오류 (메시지는 parse_line이 출력)
 */
int parse_line(char *line, Pipeline *p);

/*
 * 명령 목록 (;, &&, ||, & 로 이어 쓴 여러 파이프라인)
 *
 *   "make && ./chocoShell || echo fail; ls *.txt"
 *     items[0] = { "make",             RUN_ALWAYS     }
 *     items[1] = { "./chocoShell",      RUN_IF_SUCCESS }   ← && : 앞 명령이 성공($? == 0)했을 때만
 *     items[2] = { "echo fail",        RUN_IF_FAILURE }   ← || : 앞 명령이 실패했을 때만
 *     items[3] = { "ls *.txt",         RUN_ALWAYS     }   ← ;  : 항상
 *
 * 각 파이프라인은 실행 직전에 parse_line()으로 다시 분석한다.
 * 그래야 "false; echo $?" 에서 $?가 바로 앞 명령의 결과(1)로 치환된다.
 * 공통 구조체(Command, Pipeline)와 B, C의 함수는 그대로 쓴다.
 */
#define MAX_PIPELINES 32

typedef enum {
    RUN_ALWAYS,     /* 첫 명령, 또는 ; & 다음 */
    RUN_IF_SUCCESS, /* && 다음 */
    RUN_IF_FAILURE  /* || 다음 */
} RunCondition;

typedef struct {
    char         text[MAX_LINE]; /* 파이프라인 하나의 원문 (& 포함) */
    RunCondition cond;
} ListItem;

typedef struct {
    ListItem items[MAX_PIPELINES];
    int      count;
} CommandList;

/* line 전체의 문법을 검사하고 파이프라인 단위로 나눈다. 0 = 성공, -1 = 문법 오류 */
int parse_list(char *line, CommandList *list);

/* parse_line이 strdup한 문자열을 모두 해제하고 p를 다시 0으로 만든다. */
void free_pipeline(Pipeline *p);

/* 디버깅/테스트용: 파싱 결과 출력 (MINISHELL_DEBUG=1 이면 main이 매번 호출) */
void print_pipeline(const Pipeline *p);

#endif
