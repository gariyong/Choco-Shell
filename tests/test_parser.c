/*
 * test_parser.c - 파싱 단위 테스트 [A]
 *   make test_parser && ./build/test_parser
 *
 * parse_line()의 결과 구조체를 기대값과 비교한다.
 * 아직 구현하지 않은 기능의 테스트는 실패하는 것이 정상이며, 하나씩 통과시키는 것이 목표다.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "shell.h"
#include "parser.h"

/* main.c 대신 테스트에서 제공하는 공통 함수 */
int  g_last_status = 0;
void shell_perror(const char *what) { (void)what; }
void shell_error(const char *fmt, ...) { (void)fmt; }

static int passed, failed;

#define CHECK(cond) do {                                                    \
        if (cond) { passed++; }                                             \
        else { failed++; printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

#define STREQ(a, b) ((a) != NULL && (b) != NULL && strcmp((a), (b)) == 0)

static void test_simple(void)
{
    char line[] = "ls -l /tmp";
    Pipeline p;

    printf("[simple] %s\n", line);
    CHECK(parse_line(line, &p) == 0);
    CHECK(p.command_count == 1);
    CHECK(p.background == 0);
    CHECK(p.commands[0].argc == 3);
    CHECK(STREQ(p.commands[0].argv[0], "ls"));
    CHECK(STREQ(p.commands[0].argv[2], "/tmp"));
    CHECK(p.commands[0].argv[3] == NULL);
    free_pipeline(&p);
}

static void test_empty(void)
{
    char line[] = "   ";
    Pipeline p;

    printf("[empty]\n");
    CHECK(parse_line(line, &p) == 0);
    CHECK(p.command_count == 0);
    free_pipeline(&p);
}

/* 명세 A-2 예시 */
static void test_spec_example(void)
{
    char line[] = "ls -l | grep txt > result.txt &";
    Pipeline p;

    printf("[spec example] %s\n", line);
    CHECK(parse_line(line, &p) == 0);
    CHECK(p.command_count == 2);
    CHECK(p.background == 1);
    CHECK(STREQ(p.commands[0].argv[0], "ls") && STREQ(p.commands[0].argv[1], "-l"));
    CHECK(p.commands[0].argv[2] == NULL);
    CHECK(STREQ(p.commands[1].argv[0], "grep") && STREQ(p.commands[1].argv[1], "txt"));
    CHECK(p.commands[1].argv[2] == NULL);
    CHECK(STREQ(p.commands[1].output_file, "result.txt"));
    CHECK(p.commands[1].append == 0);
    free_pipeline(&p);
}

static void test_redirections(void)
{
    char line[] = "sort < in.txt >> out.txt 2> err.txt";
    Pipeline p;

    printf("[redirections] %s\n", line);
    CHECK(parse_line(line, &p) == 0);
    CHECK(p.command_count == 1);
    CHECK(p.commands[0].argc == 1);
    CHECK(STREQ(p.commands[0].input_file, "in.txt"));
    CHECK(STREQ(p.commands[0].output_file, "out.txt"));
    CHECK(p.commands[0].append == 1);
    CHECK(STREQ(p.commands[0].error_file, "err.txt"));
    free_pipeline(&p);
}

static void test_no_spaces(void)
{
    char line[] = "echo hi>out.txt";
    Pipeline p;

    printf("[no spaces] %s\n", line);
    CHECK(parse_line(line, &p) == 0);
    CHECK(p.commands[0].argc == 2);
    CHECK(STREQ(p.commands[0].output_file, "out.txt"));
    free_pipeline(&p);
}

static void test_syntax_errors(void)
{
    const char *bad[] = { "| ls", "ls |", "ls | | wc", "ls >", "cat <", "ls & pwd" };

    printf("[syntax errors]\n");
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        char line[MAX_LINE];
        Pipeline p;
        int ret;

        strcpy(line, bad[i]);
        ret = parse_line(line, &p);
        if (ret != -1)
            printf("  expected syntax error: \"%s\"\n", bad[i]);
        CHECK(ret == -1);
        if (ret == 0)
            free_pipeline(&p);
    }
}

int main(void)
{
    test_simple();
    test_empty();
    test_spec_example();
    test_redirections();
    test_no_spaces();
    test_syntax_errors();

    printf("\nparser: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
