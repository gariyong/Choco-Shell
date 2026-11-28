/* pipeline.c - 파이프 [C] (F16, F17) */
#include <unistd.h>

#include "shell.h"
#include "pipeline.h"

int setup_pipes(Pipeline *p, int pipes[][2])
{
    /* TODO(C): for (i = 0; i < p->command_count - 1; i++) pipe(pipes[i]) (lecture9)
     *          실패 시 이미 만든 파이프를 닫고 -1 */
    (void)p; (void)pipes;
    return 0;
}

int connect_pipes(int pipes[][2], int index, int count)
{
    /* TODO(C): pipeline.h 주석대로 dup2 후 close_pipes(pipes, count) */
    (void)pipes; (void)index; (void)count;
    return 0;
}

void close_pipes(int pipes[][2], int count)
{
    /* TODO(C): for (i = 0; i < count - 1; i++) close(pipes[i][0]), close(pipes[i][1]) */
    (void)pipes; (void)count;
}
