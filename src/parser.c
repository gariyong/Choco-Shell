/* parser.c - [A] 명령어 파싱 (F03, F20) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shell.h"
#include "parser.h"

/*
 * 임시 구현: 공백으로만 나눠서 명령 하나(cmds[0])를 만든다.
 * B와 C가 첫날부터 테스트할 수 있도록 넣어 둔 것이고, A가 아래 TODO대로 교체한다.
 *
 * TODO(A, F03) 진짜 파서 계획
 *   1) 토큰화: 공백으로 나누되 |, <, >, >>, 2>, & 는 붙어 있어도 별도 토큰으로
 *        "ls>out" → "ls", ">", "out"
 *   2) 토큰을 차례로 보며 채우기
 *        일반 단어 → 현재 cmd->argv[argc++]
 *        "<" "> " ">>" "2>" → 다음 토큰을 파일 이름으로 (없으면 문법 오류)
 *        "|" → 다음 command_t로 (앞이나 뒤 명령이 비어 있으면 문법 오류)
 *        "&" → 마지막 토큰일 때만 background = 1
 *   3) TODO(A, F20): '...' 안은 그대로, "..." 안은 $VAR 치환, 바깥의 $HOME/$?도 치환
 */
int parse_line(const char *line, pipeline_t *pl)
{
    char  buf[MAX_LINE];
    char *tok;
    command_t *cmd;

    init_pipeline(pl);
    strncpy(pl->line, line, MAX_LINE - 1);
    strncpy(buf, line, MAX_LINE - 1);
    buf[MAX_LINE - 1] = '\0';

    cmd = &pl->cmds[0];
    for (tok = strtok(buf, " \t"); tok != NULL; tok = strtok(NULL, " \t")) {
        if (cmd->argc >= MAX_ARGS) {
            shell_error("too many arguments (max %d)", MAX_ARGS);
            free_pipeline(pl);
            return -1;
        }
        cmd->argv[cmd->argc++] = strdup(tok);
    }
    cmd->argv[cmd->argc] = NULL;

    if (cmd->argc > 0)
        pl->ncmds = 1;
    return 0;
}
