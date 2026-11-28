/* redirect.c - [C] 입출력 리다이렉션과 파이프 (F13~F17, F19) */
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "shell.h"
#include "redirect.h"

int apply_redirections(const command_t *cmd)
{
    /* TODO(C, F13/F14/F15/F19): redirect.h 주석의 open 플래그대로 열고
     *   dup2(fd, 대상) → close(fd). 실패 시 shell_perror(파일이름) 후 -1 */
    (void)cmd;
    return 0;
}

int create_pipes(int pipes[][2], int ncmds)
{
    /* TODO(C, F16/F17): for i in 0..ncmds-2: pipe(pipes[i]) */
    (void)pipes; (void)ncmds;
    return 0;
}

void connect_pipes(int pipes[][2], int ncmds, int idx)
{
    /* TODO(C):
     *   idx > 0         → dup2(pipes[idx-1][0], STDIN_FILENO)
     *   idx < ncmds - 1 → dup2(pipes[idx][1],   STDOUT_FILENO)
     *   그다음 close_pipes(pipes, ncmds) */
    (void)pipes; (void)ncmds; (void)idx;
}

void close_pipes(int pipes[][2], int ncmds)
{
    /* TODO(C): 모든 pipes[i][0], pipes[i][1] close */
    (void)pipes; (void)ncmds;
}
