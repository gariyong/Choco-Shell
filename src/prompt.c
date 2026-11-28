/* prompt.c - 프롬프트 출력 [A] (F01, F02) */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "shell.h"
#include "prompt.h"

void print_prompt(void)
{
    /* TODO(A, F01): getcwd()로 현재 경로를 얻어 "MiniShell:/home/user$ " 출력.
     *               getcwd() 실패 시 "MiniShell$ " */
    printf("%s$ ", SHELL_NAME);
    fflush(stdout); /* 줄바꿈이 없으므로 직접 flush해야 바로 보인다 (lecture4 버퍼링) */
}

int read_line(char *buf, size_t size)
{
    if (fgets(buf, (int)size, stdin) == NULL)
        return -1;

    /* TODO(A, F02): MAX_LINE보다 긴 줄은 나머지를 버리고 오류 처리 */
    buf[strcspn(buf, "\n")] = '\0';
    return 0;
}
