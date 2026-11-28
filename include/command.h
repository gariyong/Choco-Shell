/*
 * command.h - 파서(A)가 만들고, 실행기(B)와 입출력(C)이 사용하는 공통 구조체
 *
 * 입력 한 줄은 아래처럼 3단계로 표현된다.
 *
 *   "cat < in.txt | grep foo > out.txt &"
 *
 *   pipeline_t                       ← 입력 한 줄 전체
 *   ├── cmds[0] : command_t          ← 파이프로 나뉜 명령 하나
 *   │     argv   = {"cat", NULL}
 *   │     infile = "in.txt"
 *   ├── cmds[1] : command_t
 *   │     argv    = {"grep", "foo", NULL}
 *   │     outfile = "out.txt", append = 0
 *   ├── ncmds      = 2
 *   └── background = 1
 *
 * 규칙
 *  - argv는 execvp()에 그대로 넘길 수 있도록 항상 NULL로 끝난다.
 *  - 문자열(argv, 파일 이름)은 parse_line()이 strdup()으로 만들고,
 *    free_pipeline()이 한 번에 해제한다. 다른 모듈은 free하지 않는다.
 *  - 같은 종류의 리다이렉션이 여러 번 나오면 마지막 것이 적용된다(bash와 동일).
 */
#ifndef COMMAND_H
#define COMMAND_H

#define MAX_ARGS 64   /* 명령 하나의 최대 인자 수 */
#define MAX_CMDS 16   /* 한 줄에 연결할 수 있는 최대 명령 수 (파이프 개수 + 1) */
#define MAX_LINE 1024 /* 입력 한 줄의 최대 길이 */

/* 파이프로 나뉜 명령 하나 (simple command) */
typedef struct command {
    char *argv[MAX_ARGS + 1]; /* 명령과 인자, NULL로 끝남      (F03, B: execvp) */
    int   argc;               /* argv에 들어 있는 인자 수                       */

    char *infile;             /* "<"  입력 리다이렉션 파일, 없으면 NULL  (F15) */
    char *outfile;            /* ">" 또는 ">>" 출력 파일, 없으면 NULL  (F13/14) */
    int   append;             /* 1이면 ">>"(이어쓰기), 0이면 ">"(덮어쓰기)      */
    char *errfile;            /* "2>" 표준 오류 파일, 없으면 NULL        (F19) */
} command_t;

/* 입력 한 줄 전체 (파이프라인) */
typedef struct pipeline {
    command_t cmds[MAX_CMDS]; /* 파이프 순서대로 저장된 명령들   (F16/F17)     */
    int       ncmds;          /* 명령 수. 0이면 빈 줄                          */
    int       background;     /* 1이면 줄 끝에 '&' → 백그라운드 실행    (F08)  */
    char      line[MAX_LINE]; /* 원래 입력 문자열 (jobs 출력, history용)       */
} pipeline_t;

/* 구조체를 빈 상태로 초기화한다. parse_line()이 처음에 호출한다. */
void init_pipeline(pipeline_t *pl);

/* parse_line()이 할당한 문자열을 모두 해제하고 다시 빈 상태로 만든다. */
void free_pipeline(pipeline_t *pl);

/* 디버깅용: 파싱 결과를 사람이 읽기 좋게 출력한다. (CHOCO_DEBUG=1 일 때 main이 호출) */
void print_pipeline(const pipeline_t *pl);

#endif
