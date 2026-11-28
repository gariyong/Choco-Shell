/* history.c - [C] 명령어 기록 (F18) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

#include "shell.h"
#include "history.h"

static char *history[HISTORY_MAX];
static int   history_count;

void history_init(void)
{
    /* TODO(C): getenv("HOME") + "/" HISTORY_FILE 을 open(O_RDONLY) → read → 줄 단위로 history_add */
    (void)history; (void)history_count;
}

void history_add(const char *line)
{
    /* TODO(C): 빈 줄은 건너뛰고 strdup해서 저장, 가득 차면 가장 오래된 것 free 후 앞으로 당기기 */
    (void)line;
}

int builtin_history(char **argv)
{
    /* TODO(C): "%5d  %s\n" 형식 출력 */
    (void)argv;
    shell_error("history: not implemented yet");
    return 1;
}

void history_save(void)
{
    /* TODO(C): open(O_WRONLY|O_CREAT|O_TRUNC, 0600) → 한 줄씩 write → close */
}
