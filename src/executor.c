/* executor.c - [B] 프로세스 실행 (F06, F07, F08) */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "shell.h"
#include "executor.h"
#include "builtin.h"
#include "redirect.h"
#include "signals.h"
#include "jobs.h"

int execute_pipeline(pipeline_t *pl)
{
    /* 단독 내장 명령어는 fork 없이 쉘에서 실행 (cd, export, exit가 쉘 상태를 바꿔야 하므로) */
    if (pl->ncmds == 1 && is_builtin(&pl->cmds[0])) {
        /* TODO(B/C): 리다이렉션이 있으면 dup()으로 0/1/2 저장 → apply_redirections()
         *            → run_builtin() → dup2()로 복원 */
        return run_builtin(&pl->cmds[0]);
    }

    /*
     * TODO(B, F06~F08)
     *   int pipes[MAX_CMDS - 1][2];
     *   pid_t pids[MAX_CMDS];
     *   create_pipes(pipes, pl->ncmds);                       [C]
     *   for i in 0..ncmds-1:
     *       pids[i] = fork();
     *       if (pids[i] == 0) {                               자식
     *           signals_reset_child();                        [B]
     *           connect_pipes(pipes, pl->ncmds, i);           [C]
     *           if (apply_redirections(&pl->cmds[i]) < 0) _exit(1);   [C]
     *           if (is_builtin(...)) _exit(run_builtin(...));
     *           execvp(argv[0], argv);
     *           shell_perror(argv[0]); _exit(127);            exec 실패
     *       }
     *   close_pipes(pipes, pl->ncmds);                        [C]
     *   if (pl->background) { jobs_add(...); printf("[%d] %d\n", ...); return 0; }
     *   else waitpid()로 모두 기다리고 마지막 명령의 상태를 WEXITSTATUS로 반환
     */
    shell_error("%s: external commands not implemented yet", pl->cmds[0].argv[0]);
    return 127;
}
