/* parser.c - 명령어 분석 [A] (F03, F20) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shell.h"
#include "parser.h"

/*
 * 임시 구현: 공백으로만 나눠 commands[0] 하나를 만든다.
 * B와 C가 첫날부터 테스트할 수 있도록 넣은 것이고, A가 아래 계획대로 교체한다.
 *
 * TODO(A, F03)
 *   1) 토큰화: 공백으로 나누되 | < > >> 2> & 는 붙어 있어도 별도 토큰 ("ls>out" → ls, >, out)
 *   2) 토큰 처리
 *        일반 단어          → 현재 Command의 argv[argc++]
 *        < > >> 2>          → 다음 토큰을 input_file/output_file(+append)/error_file로
 *        |                  → 다음 Command로 (command_count++)
 *        &                  → 마지막 토큰일 때만 background = 1
 *   3) 문법 오류 검출 → shell_error() 후 free_pipeline(), -1 반환
 *        "| ls", "ls |", "ls | | wc", "ls >", "cat <", "ls & pwd", 인자/명령 개수 초과
 * TODO(A, F20): '...' 안은 그대로, "..." 안과 바깥의 $HOME, $? 치환
 */
int parse_line(char *line, Pipeline *p)
{
    char     buf[MAX_LINE];
    char    *tok;
    Command *cmd;

    memset(p, 0, sizeof(*p));
    strncpy(buf, line, MAX_LINE - 1);
    buf[MAX_LINE - 1] = '\0';

    cmd = &p->commands[0];
    for (tok = strtok(buf, " \t"); tok != NULL; tok = strtok(NULL, " \t")) {
        if (cmd->argc >= MAX_ARGS) {
            shell_error("too many arguments (max %d)", MAX_ARGS);
            free_pipeline(p);
            return -1;
        }
        cmd->argv[cmd->argc++] = strdup(tok);
    }
    cmd->argv[cmd->argc] = NULL;

    if (cmd->argc > 0)
        p->command_count = 1;
    return 0;
}

void free_pipeline(Pipeline *p)
{
    for (int i = 0; i < p->command_count; i++) {
        Command *cmd = &p->commands[i];
        for (int j = 0; j < cmd->argc; j++)
            free(cmd->argv[j]);
        free(cmd->input_file);
        free(cmd->output_file);
        free(cmd->error_file);
    }
    memset(p, 0, sizeof(*p));
}

void print_pipeline(const Pipeline *p)
{
    printf("command_count=%d background=%d\n", p->command_count, p->background);
    for (int i = 0; i < p->command_count; i++) {
        const Command *cmd = &p->commands[i];
        printf("  [%d] argc=%d argv=", i, cmd->argc);
        for (int j = 0; j < cmd->argc; j++)
            printf("%s\"%s\"", j ? "," : "", cmd->argv[j]);
        if (cmd->input_file)  printf(" <%s",  cmd->input_file);
        if (cmd->output_file) printf(" %s%s", cmd->append ? ">>" : ">", cmd->output_file);
        if (cmd->error_file)  printf(" 2>%s", cmd->error_file);
        printf("\n");
    }
}
