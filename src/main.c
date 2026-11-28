/*
 * main.c - 전체 실행 흐름 [A]
 *
 *   초기화 → [ 작업 회수 → 프롬프트 → 입력 → 기록 → 파싱 → 실행 → 해제 ] 반복
 */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "shell.h"
#include "prompt.h"
#include "parser.h"
#include "executor.h"
#include "signal_handler.h"
#include "jobs.h"
#include "history.h"

int g_last_status = 0;

void shell_perror(const char *what)
{
    fprintf(stderr, "%s: %s: %s\n", SHELL_NAME, what, strerror(errno));
}

void shell_error(const char *fmt, ...)
{
    va_list ap;

    fprintf(stderr, "%s: ", SHELL_NAME);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

int main(void)
{
    char     line[MAX_LINE];
    Pipeline p;
    int      interactive = isatty(STDIN_FILENO);
    int      debug = getenv("MINISHELL_DEBUG") != NULL;

    init_signals();          /* [B] */
    load_history();          /* [C] */
    atexit(save_history);    /* [C] exit 내장 명령어로 끝나도 저장되도록 (atexit, lecture6) */

    for (;;) {
        reap_jobs();                         /* [B] 끝난 백그라운드 작업 회수 */
        if (interactive)
            print_prompt();                  /* [A] F01 */

        if (read_line(line, sizeof(line)) < 0) { /* [A] F02: Ctrl+D */
            if (interactive)
                printf("exit\n");
            break;
        }

        add_history(line);                   /* [C] F18 원본 그대로 기록 */

        if (parse_line(line, &p) < 0) {      /* [A] F03 문법 오류 */
            g_last_status = 2;
            continue;
        }
        if (debug)
            print_pipeline(&p);

        if (p.command_count > 0)
            g_last_status = execute_pipeline(&p); /* [B] */

        free_pipeline(&p);
    }
    return g_last_status;
}
