/*
 * main.c - 쉘 메인 루프 [A]
 *
 *   초기화 → [ 프롬프트 → 입력 → 기록 → 파싱 → 실행 → 해제 ] 반복 → 종료 처리
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "shell.h"
#include "prompt.h"
#include "parser.h"
#include "executor.h"
#include "signals.h"
#include "jobs.h"
#include "history.h"

shell_t g_shell;

static void shell_init(void)
{
    g_shell.running     = 1;
    g_shell.last_status = 0;
    g_shell.shell_pgid  = getpgrp();
    g_shell.interactive = isatty(STDIN_FILENO);

    signals_init_shell(); /* [B] */
    history_init();       /* [C] */
}

static void shell_cleanup(void)
{
    history_save();       /* [C] */
}

int main(void)
{
    char       line[MAX_LINE];
    pipeline_t pl;
    int        debug = getenv("CHOCO_DEBUG") != NULL;

    shell_init();

    while (g_shell.running) {
        jobs_notify_done();              /* [B] 끝난 후경 작업 알림 */
        if (g_shell.interactive)
            print_prompt();              /* [A] F01 */

        if (read_line(line, sizeof(line)) < 0) { /* [A] F02: EOF(Ctrl+D) */
            if (g_shell.interactive)
                printf("exit\n");
            break;
        }

        history_add(line);               /* [C] F18 */

        if (parse_line(line, &pl) < 0) { /* [A] F03: 문법 오류 */
            g_shell.last_status = 2;
            continue;
        }
        if (debug)
            print_pipeline(&pl);

        if (pl.ncmds > 0)
            g_shell.last_status = execute_pipeline(&pl); /* [B] F06~ */

        free_pipeline(&pl);
    }

    shell_cleanup();
    return g_shell.last_status;
}
