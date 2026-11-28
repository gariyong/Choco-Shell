/* prompt.c - [A] 프롬프트와 입력 (F01, F02) */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "shell.h"
#include "prompt.h"

void print_prompt(void)
{
    /* TODO(A, F01): getcwd()로 현재 경로를 얻어 "MiniShell:/home/user$ " 형식으로 출력
     *   getcwd() 실패 시에는 "MiniShell$ "로 대체 */
    printf("%s$ ", SHELL_NAME);
    fflush(stdout); /* 줄바꿈이 없으니 직접 flush해야 바로 보인다 (lecture4 버퍼링) */
}

int read_line(char *buf, size_t size)
{
    if (fgets(buf, (int)size, stdin) == NULL)
        return -1; /* EOF(Ctrl+D) 또는 오류 */

    /* TODO(A, F02): 한 줄이 size보다 길면 나머지를 버리고 오류 처리 */
    buf[strcspn(buf, "\n")] = '\0';
    return 0;
}
