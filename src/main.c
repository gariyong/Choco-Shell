/*
 * main.c - 전체 실행 흐름 [A]
 *
 *   초기화 → [ 작업 회수 → 프롬프트 → 입력 → 기록 → 파싱 → 실행 → 해제 ] 반복
 */
#include <errno.h>
#include <signal.h>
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
#include "explorer.h"

int   g_last_status = 0;
pid_t g_shell_pid;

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

int main(int argc, char **argv)
{
    char     line[MAX_LINE];
    Pipeline p;
    static CommandList list;   /* 크기가 커서(약 32KB) 스택 대신 정적 영역에 둔다 */
    int      interactive = isatty(STDIN_FILENO);
    int      debug = getenv("MINISHELL_DEBUG") != NULL;

    /* 일반 대화형 실행은 탐색 패널, --plain은 기존 쉘. */
    if (!(argc > 1 && strcmp(argv[1], "--plain") == 0) && !getenv("MINISHELL_PLAIN")) {
        int ui_status = explorer_start();
        if (ui_status >= 0) return ui_status;
    }
    g_shell_pid = getpid();
    init_signals();          /* [B] */
    load_history();          /* [C] */
    atexit(save_history);    /* [C] exit 내장 명령어로 끝나도 저장되도록 (atexit, lecture6) */

    for (;;) {
        explorer_refresh();                  /* 명령 실행 후 현재 디렉터리 목록 갱신 */
        reap_jobs();                         /* [B] 끝난 백그라운드 작업 회수 */
        explorer_word_wrap(0);
        if (interactive)
            print_prompt();                  /* [A] F01 */

        int input_status = read_line(line, sizeof(line));
        explorer_word_wrap(1);
        if (input_status < 0) { /* [A] F02: Ctrl+D */
            if (interactive && !jobs_confirm_exit())
                continue;                    /* [B] 끝나지 않은 작업이 있으면 한 번 막고 알려 준다 */
            if (interactive)
                printf("exit\n");
            break;
        }

        add_history(line);                   /* [C] F18 원본 그대로 기록 */

        if (parse_list(line, &list) < 0) {   /* [A] F03 문법 오류: 아무것도 실행하지 않음 */
            g_last_status = 2;
            continue;
        }

        /* ; && || 로 이어진 파이프라인을 차례로 실행한다 */
        for (int i = 0; i < list.count; i++) {
            ListItem *item = &list.items[i];

            if (item->cond == RUN_IF_SUCCESS && g_last_status != 0)
                continue;                    /* && : 앞 명령이 실패했으면 건너뜀 */
            if (item->cond == RUN_IF_FAILURE && g_last_status == 0)
                continue;                    /* || : 앞 명령이 성공했으면 건너뜀 */

            if (parse_line(item->text, &p) < 0) { /* 실행 직전에 분석해야 $?가 최신 값 */
                g_last_status = 2;
                break;
            }
            if (debug)
                print_pipeline(&p);
            if (p.command_count > 0)
                g_last_status = execute_pipeline(&p); /* [B] */
            free_pipeline(&p);

            if (g_last_status == 128 + SIGINT)
                break;                       /* Ctrl+C로 중단하면 나머지 명령도 실행하지 않음 */
        }
    }
    return g_last_status;
}
