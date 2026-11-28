#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "shell.h"
#include "process.h"
#include "signal_handler.h"
#include "jobs.h"

// jobs 목록에 보여줄 명령어 문자열을 argv로 다시 만든다.
static void join_cmd(Pipeline *p, char *buf, size_t size)
{
    size_t len = 0;

    buf[0] = '\0';
    for (int i = 0; i < p->command_count; i++)
        for (int j = 0; p->commands[i].argv[j]; j++) {
            if (len >= size)
                return;
            len += snprintf(buf + len, size - len, "%s%s",
                            j ? " " : (i ? " | " : ""), p->commands[i].argv[j]);
        }
}

int execute_pipeline(Pipeline *p)
{
    int pipes[MAX_COMMANDS][2];
    pid_t pids[MAX_COMMANDS];
    pid_t pgid = 0;
    int n = p->command_count;
    int n_pipes = n - 1;
    sigset_t old;
    Command *first = &p->commands[0];

    if (n <= 0)
        return 0;
    for (int i = 0; i < n; i++)
        if (p->commands[i].argv[0] == NULL) {
            fprintf(stderr, "minishell: syntax error\n");
            return -1;
        }

    // 쉘 상태를 바꾸는 내장 명령어(cd 등)는 단독 실행일 때 부모에서 직접 수행한다.
    if (n == 1 && !p->background && !first->input_file && !first->output_file && !first->error_file) {
        if (strcmp(first->argv[0], "jobs") == 0) {
            print_jobs();
            return 0;
        }
        int r = execute_builtin(first);
        if (r != -1)
            return r;
    }

    if (n_pipes > 0 && setup_pipes(p, pipes) < 0)
        return -1;

    fflush(NULL); // 자식에게 출력 버퍼가 복사되어 두 번 출력되는 것을 막는다.
    block_sigchld(&old); // add_job 전에 작업이 끝나 회수를 놓치지 않도록 막아 둔다.
    for (int i = 0; i < n; i++) {
        pids[i] = fork();
        if (pids[i] < 0) {
            perror("minishell: fork");
            n = i;
            break;
        }
        if (pids[i] == 0) {
            // 후경 작업은 별도 프로세스 그룹에 두어 터미널의 Ctrl+C가 닿지 않게 한다.
            if (p->background)
                setpgid(0, pgid);
            sigprocmask(SIG_SETMASK, &old, NULL);
            signal(SIGINT, SIG_DFL);
            run_child(p, i, pipes, n_pipes);
        }
        if (p->background) {
            if (pgid == 0)
                pgid = pids[i];
            setpgid(pids[i], pgid); // 자식과 부모 중 먼저 실행되는 쪽이 그룹을 정한다.
        }
    }
    if (n_pipes > 0)
        close_pipes(pipes, n_pipes);

    if (p->background && n > 0) {
        char cmd[MAX_LINE];
        join_cmd(p, cmd, sizeof cmd);
        int id = add_job(pgid, cmd);
        sigprocmask(SIG_SETMASK, &old, NULL);
        if (id > 0) {
            printf("[%d] %d\n", id, (int)pgid);
            return 0;
        }
        // shortcut: 작업 목록이 가득 차면 전경처럼 기다린다(Ctrl+C는 닿지 않음), 필요하면 MAX_JOBS를 늘린다.
        fprintf(stderr, "minishell: 작업 목록이 가득 차서 끝날 때까지 기다립니다\n");
        return wait_foreground(pids, n);
    }
    sigprocmask(SIG_SETMASK, &old, NULL);
    return wait_foreground(pids, n);
}
