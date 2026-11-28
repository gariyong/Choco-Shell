/*
 * shell.h - 공통 구조체 및 상수 (공통)
 *
 * 입력 한 줄은 Pipeline 하나, 파이프(|)로 나뉜 명령 하나는 Command 하나다.
 *
 *   "ls -l | grep txt > result.txt &"
 *
 *   Pipeline
 *   ├── commands[0]  argv = {"ls", "-l", NULL}
 *   ├── commands[1]  argv = {"grep", "txt", NULL}, output_file = "result.txt", append = 0
 *   ├── command_count = 2
 *   └── background    = 1
 *
 * 합의 사항
 *  - 반환값: 성공 0, 실패 -1 (명령의 종료 상태를 돌려주는 함수는 0~255)
 *  - 초기화: parse_line()이 시작할 때 memset으로 Pipeline 전체를 0/NULL로 만든다.
 *  - argv는 execvp()에 그대로 넘길 수 있도록 항상 NULL로 끝난다.
 *  - 메모리 소유권: argv와 파일 이름 문자열은 parse_line()이 strdup()으로 만들고
 *    free_pipeline()이 한 번에 해제한다. 따라서 입력 버퍼(line)는 parse_line() 뒤에
 *    재사용해도 된다. B와 C는 문자열을 free하지 않는다.
 *  - 같은 종류의 리다이렉션이 여러 번 나오면 마지막 것이 적용된다(bash와 동일).
 */
#ifndef SHELL_H
#define SHELL_H

#define MAX_LINE     1024
#define MAX_ARGS     64
#define MAX_COMMANDS 16

#define SHELL_NAME   "chocoShell"

/* 하나의 명령어에 대한 정보 */
typedef struct {
    char *argv[MAX_ARGS + 1]; /* 명령어 및 인자 배열, NULL로 끝남 */
    int   argc;               /* 인자의 개수                     */

    char *input_file;         /* <   입력 리다이렉션 대상, 없으면 NULL */
    char *output_file;        /* > / >> 출력 리다이렉션 대상           */
    char *error_file;         /* 2>  표준 오류 출력 대상               */

    int   append;             /* 0: > 덮어쓰기, 1: >> 추가 쓰기        */
} Command;

/* 사용자가 입력한 한 줄의 명령어 정보 */
typedef struct {
    Command commands[MAX_COMMANDS]; /* 파이프로 연결된 명령어 배열 */

    int command_count;              /* 연결된 명령어 개수 (0이면 빈 줄) */
    int background;                 /* 1이면 & 백그라운드 실행          */
} Pipeline;

/* 마지막 명령의 종료 상태 ($? 치환용). main.c에 정의 */
extern int g_last_status;

/* 쉘 프로세스 자신의 pid. 내장 명령어가 자식(파이프 안)에서 실행 중인지 구분할 때 쓴다. main.c에 정의 */
#include <sys/types.h>
extern pid_t g_shell_pid;

/* 오류 출력 (F21). main.c에 정의
 *   shell_perror("cd")      → "chocoShell: cd: No such file or directory"  (errno 기반)
 *   shell_error("syntax error near '%s'", tok) → "chocoShell: syntax error near '|'" */
void shell_perror(const char *what);
void shell_error(const char *fmt, ...);

#endif
