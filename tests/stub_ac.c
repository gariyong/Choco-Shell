/*
 * 임시 대역: A(main, parse_line, execute_builtin)와 C(리다이렉션, 파이프) 코드가
 * 들어오기 전에 B 기능을 시험하기 위한 최소 구현. 실제 코드가 합쳐지면 삭제한다.
 * 따옴표, 변수 치환, 문법 오류 검사는 하지 않는다.
 */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "shell.h"

int parse_line(char *line, Pipeline *p)
{
    Command *c;

    memset(p, 0, sizeof *p);
    c = &p->commands[0];
    for (char *t = strtok(line, " \t\n"); t; t = strtok(NULL, " \t\n")) {
        if (p->command_count == 0)
            p->command_count = 1;
        if (strcmp(t, "|") == 0) {
            if (p->command_count == MAX_COMMANDS)
                return -1;
            c = &p->commands[p->command_count++];
        } else if (strcmp(t, "&") == 0) {
            p->background = 1;
        } else if (strcmp(t, "<") == 0) {
            c->input_file = strtok(NULL, " \t\n");
        } else if (strcmp(t, ">") == 0 || strcmp(t, ">>") == 0) {
            c->append = t[1] == '>';
            c->output_file = strtok(NULL, " \t\n");
        } else if (c->argc < MAX_ARGS) {
            c->argv[c->argc++] = t;
        }
    }
    return 0;
}

int execute_builtin(Command *cmd)
{
    if (strcmp(cmd->argv[0], "exit") == 0)
        exit(0);
    if (strcmp(cmd->argv[0], "cd") == 0) {
        if (chdir(cmd->argv[1] ? cmd->argv[1] : getenv("HOME")) < 0)
            perror("cd");
        return 0;
    }
    return -1;
}

int apply_redirection(Command *cmd)
{
    if (cmd->input_file) {
        int fd = open(cmd->input_file, O_RDONLY);
        if (fd < 0 || dup2(fd, 0) < 0)
            return perror(cmd->input_file), -1;
        close(fd);
    }
    if (cmd->output_file) {
        int fd = open(cmd->output_file, O_WRONLY | O_CREAT | (cmd->append ? O_APPEND : O_TRUNC), 0644);
        if (fd < 0 || dup2(fd, 1) < 0)
            return perror(cmd->output_file), -1;
        close(fd);
    }
    return 0;
}

int setup_pipes(Pipeline *p, int pipes[][2])
{
    for (int i = 0; i < p->command_count - 1; i++)
        if (pipe(pipes[i]) < 0)
            return perror("pipe"), -1;
    return 0;
}

int connect_pipes(int pipes[][2], int index, int count)
{
    if (index > 0 && dup2(pipes[index - 1][0], 0) < 0)
        return -1;
    if (index < count && dup2(pipes[index][1], 1) < 0)
        return -1;
    return 0;
}

void close_pipes(int pipes[][2], int count)
{
    for (int i = 0; i < count; i++) {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }
}

int main(void)
{
    char line[MAX_LINE];
    Pipeline p;

    init_signals();
    for (;;) {
        reap_jobs();
        printf("MiniShell$ ");
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin))
            break;
        if (parse_line(line, &p) == 0)
            execute_pipeline(&p);
    }
    return 0;
}
