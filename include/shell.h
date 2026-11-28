#ifndef SHELL_H
#define SHELL_H

#define MAX_LINE 1024
#define MAX_ARGS 64
#define MAX_COMMANDS 16

// 하나의 명령어에 대한 정보
typedef struct {
    char *argv[MAX_ARGS + 1];
    int argc;

    char *input_file;
    char *output_file;
    char *error_file;

    int append;
} Command;

// 사용자가 입력한 한 줄의 명령어 정보
typedef struct {
    Command commands[MAX_COMMANDS];

    int command_count;
    int background;
} Pipeline;

/* 공통 함수 명세 (개발 명세서 5-2). 반환값: 0 성공, -1 실패 */

// A
void print_prompt(void);
int parse_line(char *line, Pipeline *p);
int execute_builtin(Command *cmd);   // 내장 명령어가 아니면 -1, 맞으면 실행 결과(0 이상)

// B
int execute_pipeline(Pipeline *p);   // 마지막 명령어의 종료 상태
void init_signals(void);             // main 시작 시 한 번 호출
void reap_jobs(void);                // 매 프롬프트 출력 전에 호출
void print_jobs(void);

// C (count는 파이프 개수 = command_count - 1)
int apply_redirection(Command *cmd);
int setup_pipes(Pipeline *p, int pipes[][2]);
int connect_pipes(int pipes[][2], int index, int count);
void close_pipes(int pipes[][2], int count);
void add_history(const char *line);
void print_history(void);

#endif
