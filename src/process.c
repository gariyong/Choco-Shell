/* process.c - 프로세스 관리 [B] (F06, F07, F10)
 * fork()와 waitpid()는 이 파일에서만 호출한다. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "shell.h"
#include "process.h"
#include "builtin.h"
#include "redirect.h"
#include "pipeline.h"
#include "signal_handler.h"

pid_t spawn_command(Pipeline *p, int pipes[][2], int index)
{
    /*
     * TODO(B)
     *   Command *cmd = &p->commands[index];
     *   pid_t pid = fork();
     *   if (pid < 0) { shell_perror("fork"); return -1; }
     *   if (pid == 0) {                                    자식
     *       reset_signals();                               [B]
     *       if (connect_pipes(pipes, index, p->command_count) < 0) _exit(1);  [C]
     *       if (apply_redirection(cmd) < 0) _exit(1);      [C]
     *       if (is_builtin(cmd)) _exit(execute_builtin(cmd));
     *       execvp(cmd->argv[0], cmd->argv);
     *       shell_perror(cmd->argv[0]);                    exec 실패
     *       _exit(127);
     *   }
     *   return pid;                                        부모
     */
    (void)p; (void)pipes; (void)index;
    return -1;
}

int wait_children(pid_t *pids, int count)
{
    /* TODO(B): for 각 pid: waitpid(pid, &status, 0)
     *          마지막 명령이 WIFEXITED면 WEXITSTATUS, WIFSIGNALED면 128 + WTERMSIG */
    (void)pids; (void)count;
    return 0;
}
