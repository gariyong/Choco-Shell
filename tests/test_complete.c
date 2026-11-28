/*
 * test_complete.c - Tab 자동 완성 후보 테스트 [A]
 *   make build/test_complete && ./build/test_complete
 */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#include "shell.h"
#include "complete.h"

/* builtin.c 대신 테스트용 내장 명령어 목록 */
const char *builtin_name(int i)
{
    static const char *names[] = { "cd", "pwd", "exit", "help", "export", NULL };
    return i >= 0 && i < 5 ? names[i] : NULL;
}

static int passed, failed;

#define CHECK(cond) do {                                                    \
        if (cond) { passed++; }                                             \
        else { failed++; printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

static int has(char **c, int n, const char *s)
{
    for (int i = 0; i < n; i++)
        if (strcmp(c[i], s) == 0)
            return 1;
    return 0;
}

static void touch(const char *name)
{
    int fd = open(name, O_WRONLY | O_CREAT, 0755);
    if (fd >= 0)
        close(fd);
}

int main(void)
{
    char   tmpl[] = "/tmp/ms_comp_XXXXXX";
    char **c;
    size_t start;
    int    n;

    if (mkdtemp(tmpl) == NULL || chdir(tmpl) < 0)
        return 1;
    mkdir("src", 0755);
    mkdir("bin", 0755);
    touch("src/main.c"); touch("src/parser.c"); touch("Makefile"); touch("my file.txt");
    touch(".hidden"); touch("bin/mytool"); touch("bin/mytest"); chmod("bin/mytest", 0644);
    setenv("PATH", "bin", 1);                     /* 테스트용 PATH: bin/mytool 만 실행 가능 */

    printf("[command position: builtins + PATH]\n");
    n = complete_find("ex", 2, &start, &c);
    CHECK(start == 0 && n == 2 && has(c, n, "exit") && has(c, n, "export"));
    CHECK(complete_common_len(c, n) == 2);        /* "ex" 까지만 공통 */
    complete_free(c, n);

    n = complete_find("myt", 3, &start, &c);      /* mytest 는 실행 권한이 없어 제외 */
    CHECK(n == 1 && strcmp(c[0], "mytool") == 0);
    complete_free(c, n);

    n = complete_find("ls | he", 7, &start, &c);  /* 파이프 뒤도 명령 위치 */
    CHECK(start == 5 && n == 1 && strcmp(c[0], "help") == 0);
    complete_free(c, n);

    n = complete_find("true && p", 9, &start, &c);
    CHECK(start == 8 && n == 1 && strcmp(c[0], "pwd") == 0);
    complete_free(c, n);

    printf("[file position]\n");
    n = complete_find("cat sr", 6, &start, &c);
    CHECK(start == 4 && n == 1 && strcmp(c[0], "src/") == 0); /* 디렉터리는 '/' */
    complete_free(c, n);

    n = complete_find("cat src/", 8, &start, &c);
    CHECK(start == 4 && n == 2 && has(c, n, "src/main.c") && has(c, n, "src/parser.c"));
    complete_free(c, n);

    n = complete_find("cat src/p", 9, &start, &c);
    CHECK(n == 1 && strcmp(c[0], "src/parser.c") == 0);
    complete_free(c, n);

    n = complete_find("ls ", 3, &start, &c);      /* 빈 단어: 숨김 파일 제외 전체 */
    CHECK(start == 3 && n == 4 && !has(c, n, ".hidden"));
    complete_free(c, n);

    n = complete_find("ls .h", 5, &start, &c);    /* '.'을 입력하면 숨김 파일도 */
    CHECK(n == 1 && strcmp(c[0], ".hidden") == 0);
    complete_free(c, n);

    n = complete_find("echo hi > Ma", 12, &start, &c); /* 리다이렉션 뒤는 파일 */
    CHECK(start == 10 && n == 1 && strcmp(c[0], "Makefile") == 0);
    complete_free(c, n);

    n = complete_find("cat my\\ f", 9, &start, &c); /* \로 막은 공백은 단어의 일부 */
    CHECK(start == 4 && n == 1 && strcmp(c[0], "my file.txt") == 0);
    complete_free(c, n);

    n = complete_find("cat zzz", 7, &start, &c);
    CHECK(n == 0 && c == NULL);

    n = complete_find("./b", 3, &start, &c);      /* '/'가 있으면 명령 위치라도 파일 */
    CHECK(n == 1 && strcmp(c[0], "./bin/") == 0);
    complete_free(c, n);

    char *k[] = { "\xed\x95\x9c\xea\xb8\x80" "a", "\xed\x95\x9c\xea\xb8\xb0" }; /* "한글a", "한기" */
    CHECK(complete_common_len(k, 2) == 3);        /* UTF-8 글자 중간에서 끊지 않음 */

    char cmd[64];
    snprintf(cmd, sizeof(cmd), "/bin/rm -rf %s", tmpl);
    if (chdir("/") < 0 || system(cmd) != 0)
        printf("  (cleanup failed)\n");
    printf("\ncomplete: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
