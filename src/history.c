/* history.c - 실행 기록 [C] (F18) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

#include "shell.h"
#include "history.h"

static char *history[HISTORY_MAX];
static int   history_count;

void add_history(const char *line)
{
    /* TODO(C): 빈 줄은 건너뛰고 strdup해서 저장. 가득 차면 가장 오래된 것 free 후 당기기 */
    (void)line; (void)history; (void)history_count;
}

void print_history(void)
{
    /* TODO(C): printf("%5d  %s\n", i + 1, history[i]) */
    printf("history: not implemented yet\n");
}

void load_history(void)
{
    /* TODO(C): $HOME/.minishell_history 를 open(O_RDONLY) → read → 줄마다 add_history */
}

void save_history(void)
{
    /* TODO(C): open(O_WRONLY|O_CREAT|O_TRUNC, 0600) → 한 줄씩 write → close */
}
