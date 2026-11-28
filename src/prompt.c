/* prompt.c - 프롬프트 출력 [A] (F01, F02) */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "shell.h"
#include "prompt.h"
#include "lineedit.h"
#include "explorer.h"

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

/* 마지막으로 출력한 프롬프트. Ctrl+C 때 시그널 핸들러가 write()로 다시 출력한다. */
static char                  prompt_buf[PATH_MAX + 32];
static volatile size_t       prompt_len;
static volatile sig_atomic_t at_prompt;   /* fgets로 입력을 기다리는 중이면 1 */
static volatile sig_atomic_t interrupted; /* 입력 대기 중 Ctrl+C가 눌렸으면 1 */

/* 탐색 패널이 있으면 경로는 패널에 보이므로 "chocoShell $ "로 짧게,
 * 패널이 없으면(--plain, 작은 화면) "chocoShell:/home/user$ "로 현재 경로를 보여 준다 (F01, getcwd: lecture3) */
void print_prompt(void)
{
    char cwd[PATH_MAX];
    int  n;

    if (explorer_active())
        n = snprintf(prompt_buf, sizeof(prompt_buf), "%s $ ", SHELL_NAME);
    else if (getcwd(cwd, sizeof(cwd)) != NULL)
        n = snprintf(prompt_buf, sizeof(prompt_buf), "%s:%s$ ", SHELL_NAME, cwd);
    else
        n = snprintf(prompt_buf, sizeof(prompt_buf), "%s$ ", SHELL_NAME); /* 현재 디렉터리가 삭제된 경우 등 */
    if (n < 0)
        n = 0;
    prompt_len = (size_t)n < sizeof(prompt_buf) ? (size_t)n : sizeof(prompt_buf) - 1;

    fputs(prompt_buf, stdout);
    fflush(stdout); /* 줄바꿈이 없으므로 직접 flush해야 바로 보인다 (lecture4 버퍼링) */
}

void prompt_on_sigint(void)
{
    /* 핸들러 안에서는 printf 같은 stdio 함수를 쓰면 안 되므로 write()만 사용한다 (lecture8) */
    if (write(STDOUT_FILENO, "\n", 1) < 0)
        return;
    if (at_prompt) {
        interrupted = 1;
        if (write(STDOUT_FILENO, prompt_buf, prompt_len) < 0)
            return;
    }
}

/*
 * 한 줄을 읽어 끝의 '\n'을 지운다. (fgets: lecture4)
 * 반환값: 0 = 성공, -1 = EOF(Ctrl+D) 또는 읽기 오류
 * 줄이 버퍼보다 길면 나머지를 버리고 오류를 출력한 뒤 빈 줄로 돌려준다.
 */
int read_line(char *buf, size_t size)
{
    size_t len;

    /* 터미널에서 직접 입력할 때는 줄 편집기(Tab 자동 완성)를 쓰고,
     * 파이프나 파일로 입력이 들어오면(테스트 스크립트 등) 지금처럼 fgets로 읽는다 */
    if (isatty(STDIN_FILENO) && isatty(STDOUT_FILENO))
        return line_edit(buf, size, prompt_buf);

    at_prompt = 1;
    char *r = fgets(buf, (int)size, stdin);
    at_prompt = 0;

    if (interrupted) {              /* 입력 중 Ctrl+C: bash처럼 $?는 130 */
        interrupted = 0;
        g_last_status = 130;
    }
    if (r == NULL)
        return -1;

    len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[--len] = '\0';
        if (len > 0 && buf[len - 1] == '\r')  /* Windows 줄바꿈(CRLF)으로 저장된 입력 */
            buf[--len] = '\0';
    } else if (len == size - 1) {
        int c;
        while ((c = getchar()) != '\n' && c != EOF)
            ;                                 /* 남은 입력 버리기 */
        shell_error("input line too long (max %zu characters)", size - 2);
        buf[0] = '\0';
    }
    return 0;
}
