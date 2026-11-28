/* executor.c - 명령어 실행 [B] (F06~F08) */
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>

#include "shell.h"
#include "executor.h"
#include "process.h"
#include "builtin.h"
#include "redirect.h"
#include "pipeline.h"
#include "jobs.h"

int execute_pipeline(Pipeline *p)
{
    /* 단독 내장 명령어: fork 없이 쉘에서 직접 실행 (cd, export가 쉘 상태를 바꿔야 하므로) */
    if (p->command_count == 1 && is_builtin(&p->commands[0])) {
        /* TODO(B): 리다이렉션이 있으면(pwd > out.txt)
         *   saved = dup(STDOUT_FILENO) 등으로 저장 → apply_redirection() [C]
         *   → execute_builtin() → dup2(saved, STDOUT_FILENO)로 복원 */
        return execute_builtin(&p->commands[0]);
    }

    /*
     * TODO(B)
     *   int   pipes[MAX_COMMANDS - 1][2];
     *   pid_t pids[MAX_COMMANDS];
     *
     *   if (setup_pipes(p, pipes) < 0) return 1;                [C] fork 이전
     *   for (i = 0; i < p->command_count; i++)
     *       pids[i] = spawn_command(p, pipes, i);                [B] process.c
     *   close_pipes(pipes, p->command_count);                    [C]
     *
     *   if (p->background) { add_job(pids[n-1], p); printf("[%d] %d\n", ...); return 0; }
     *   return wait_children(pids, p->command_count);            [B]
     */
    shell_error("%s: external commands not implemented yet", p->commands[0].argv[0]);
    return 127;
}
