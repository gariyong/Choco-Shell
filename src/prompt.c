/* prompt.c - 프롬프트 출력 [A] (F01, F02) */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "shell.h"
#include "prompt.h"

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

/* "MiniShell:/home/user$ " (getcwd: lecture3) */
void print_prompt(void)
{
    char cwd[PATH_MAX];

    if (getcwd(cwd, sizeof(cwd)) != NULL)
        printf("%s:%s$ ", SHELL_NAME, cwd);
    else
        printf("%s$ ", SHELL_NAME);   /* 현재 디렉터리가 삭제된 경우 등 */

    fflush(stdout); /* 줄바꿈이 없으므로 직접 flush해야 바로 보인다 (lecture4 버퍼링) */
}

/*
 * 한 줄을 읽어 끝의 '\n'을 지운다. (fgets: lecture4)
 * 반환값: 0 = 성공, -1 = EOF(Ctrl+D) 또는 읽기 오류
 * 줄이 버퍼보다 길면 나머지를 버리고 오류를 출력한 뒤 빈 줄로 돌려준다.
 */
int read_line(char *buf, size_t size)
{
    size_t len;

    if (fgets(buf, (int)size, stdin) == NULL)
        return -1;

    len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else if (len == size - 1) {
        int c;
        while ((c = getchar()) != '\n' && c != EOF)
            ;                                 /* 남은 입력 버리기 */
        shell_error("input line too long (max %zu characters)", size - 2);
        buf[0] = '\0';
    }
    return 0;
}
