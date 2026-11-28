/* redirect.c - 리다이렉션 [C] (F13~F15, F19) */
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "shell.h"
#include "redirect.h"

int apply_redirection(Command *cmd)
{
    /* TODO(C): redirect.h 주석의 플래그대로 open → dup2(fd, 대상) → close(fd)
     *          실패 시 shell_perror(파일이름), -1 */
    (void)cmd;
    return 0;
}
