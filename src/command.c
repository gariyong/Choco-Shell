/* command.c - 공통 구조체 도우미 함수 (공통) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "command.h"

void init_pipeline(pipeline_t *pl)
{
    memset(pl, 0, sizeof(*pl)); /* 모든 포인터 NULL, 숫자 0 */
}

void free_pipeline(pipeline_t *pl)
{
    for (int i = 0; i < pl->ncmds; i++) {
        command_t *cmd = &pl->cmds[i];
        for (int j = 0; j < cmd->argc; j++)
            free(cmd->argv[j]);
        free(cmd->infile);
        free(cmd->outfile);
        free(cmd->errfile);
    }
    init_pipeline(pl);
}

void print_pipeline(const pipeline_t *pl)
{
    fprintf(stderr, "[debug] ncmds=%d background=%d line=\"%s\"\n",
            pl->ncmds, pl->background, pl->line);
    for (int i = 0; i < pl->ncmds; i++) {
        const command_t *cmd = &pl->cmds[i];
        fprintf(stderr, "  cmds[%d] argc=%d argv={", i, cmd->argc);
        for (int j = 0; j < cmd->argc; j++)
            fprintf(stderr, "%s\"%s\"", j ? ", " : "", cmd->argv[j]);
        fprintf(stderr, "}");
        if (cmd->infile)  fprintf(stderr, " < \"%s\"", cmd->infile);
        if (cmd->outfile) fprintf(stderr, " %s \"%s\"", cmd->append ? ">>" : ">", cmd->outfile);
        if (cmd->errfile) fprintf(stderr, " 2> \"%s\"", cmd->errfile);
        fprintf(stderr, "\n");
    }
}
