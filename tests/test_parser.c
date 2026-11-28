/*
 * test_parser.c - 파싱 단위 테스트 [A]
 *   make test_parser && ./build/test_parser
 *
 * parse_line()의 결과 구조체를 기대값과 비교한다.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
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

static void test_multi_pipe(void)
{
    char line[] = "cat a.txt | sort | uniq -c | head -n 3";
    Pipeline p;

    printf("[multi pipe] %s\n", line);
    CHECK(parse_line(line, &p) == 0);
    CHECK(p.command_count == 4);
    CHECK(STREQ(p.commands[2].argv[0], "uniq") && STREQ(p.commands[2].argv[1], "-c"));
    CHECK(p.commands[3].argc == 3);
    free_pipeline(&p);
}

static void test_redir_per_command(void)
{
    char line[] = "cat < in.txt | sort > out.txt";
    Pipeline p;

    printf("[redir per command] %s\n", line);
    CHECK(parse_line(line, &p) == 0);
    CHECK(STREQ(p.commands[0].input_file, "in.txt"));
    CHECK(p.commands[0].output_file == NULL);
    CHECK(p.commands[1].input_file == NULL);
    CHECK(STREQ(p.commands[1].output_file, "out.txt"));
    free_pipeline(&p);
}

static void test_redir_first_and_last_wins(void)
{
    char line[] = "> a.txt echo hi > b.txt";
    Pipeline p;

    printf("[redir first, last wins] %s\n", line);
    CHECK(parse_line(line, &p) == 0);
    CHECK(p.commands[0].argc == 2);
    CHECK(STREQ(p.commands[0].argv[0], "echo"));
    CHECK(STREQ(p.commands[0].output_file, "b.txt"));
    free_pipeline(&p);
}

static void test_background_no_space(void)
{
    char line[] = "sleep 5&";
    Pipeline p;

    printf("[background no space] %s\n", line);
    CHECK(parse_line(line, &p) == 0);
    CHECK(p.background == 1);
    CHECK(p.commands[0].argc == 2);
    free_pipeline(&p);
}

static void test_stderr_vs_arg2(void)
{
    char line[] = "echo 2 a2>x 2>err.txt";
    Pipeline p;

    printf("[2> vs argument 2] %s\n", line);
    CHECK(parse_line(line, &p) == 0);
    CHECK(p.commands[0].argc == 3);              /* echo, 2, a2 */
    CHECK(STREQ(p.commands[0].argv[1], "2"));
    CHECK(STREQ(p.commands[0].argv[2], "a2"));
    CHECK(STREQ(p.commands[0].output_file, "x"));
    CHECK(STREQ(p.commands[0].error_file, "err.txt"));
    free_pipeline(&p);
}

static void test_quotes(void)
{
    char line[] = "echo 'a | b' \"c > d\" e'f g'h \"\"";
    Pipeline p;

    printf("[quotes] %s\n", line);
    CHECK(parse_line(line, &p) == 0);
    CHECK(p.command_count == 1);
    CHECK(p.commands[0].output_file == NULL);
    CHECK(p.commands[0].argc == 5);
    CHECK(STREQ(p.commands[0].argv[1], "a | b"));
    CHECK(STREQ(p.commands[0].argv[2], "c > d"));
    CHECK(STREQ(p.commands[0].argv[3], "ef gh"));
    CHECK(STREQ(p.commands[0].argv[4], ""));    /* "" 는 빈 인자 하나 */
    free_pipeline(&p);
}

static void test_variables(void)
{
    char line[] = "echo $MS_TEST \"[$MS_TEST]\" '$MS_TEST' $? $MS_NONE x$ ~/dir";
    Pipeline p;

    setenv("MS_TEST", "hello", 1);
    setenv("HOME", "/home/test", 1);
    unsetenv("MS_NONE");
    g_last_status = 7;

    printf("[variables] %s\n", line);
    CHECK(parse_line(line, &p) == 0);
    CHECK(p.commands[0].argc == 7);              /* $MS_NONE 은 사라진다 */
    CHECK(STREQ(p.commands[0].argv[1], "hello"));
    CHECK(STREQ(p.commands[0].argv[2], "[hello]"));
    CHECK(STREQ(p.commands[0].argv[3], "$MS_TEST"));
    CHECK(STREQ(p.commands[0].argv[4], "7"));
    CHECK(STREQ(p.commands[0].argv[5], "x$"));
    CHECK(STREQ(p.commands[0].argv[6], "/home/test/dir"));
    free_pipeline(&p);
    g_last_status = 0;
}

static void test_limits(void)
{
    char line[MAX_LINE];
    Pipeline p;
    int ret;

    printf("[limits]\n");
    strcpy(line, "echo");
    for (int i = 0; i < MAX_ARGS; i++)
        strcat(line, " a");                      /* 인자 MAX_ARGS + 1개 */
    ret = parse_line(line, &p);
    CHECK(ret == -1);

    strcpy(line, "ls");
    for (int i = 0; i < MAX_COMMANDS; i++)
        strcat(line, " | ls");                   /* 명령 MAX_COMMANDS + 1개 */
    ret = parse_line(line, &p);
    CHECK(ret == -1);

    strcpy(line, "ls");
    for (int i = 0; i < MAX_COMMANDS - 1; i++)
        strcat(line, " | ls");                   /* 정확히 MAX_COMMANDS개는 허용 */
    ret = parse_line(line, &p);
    CHECK(ret == 0 && p.command_count == MAX_COMMANDS);
    if (ret == 0)
        free_pipeline(&p);
}

static void test_syntax_errors(void)
{
    const char *bad[] = { "| ls", "ls |", "ls | | wc", "ls >", "cat <", "ls & pwd",
                          "&", "ls &&", "ls > | wc", "echo 'abc", "echo \"abc", "ls 2>" };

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
    test_multi_pipe();
    test_redir_per_command();
    test_redir_first_and_last_wins();
    test_background_no_space();
    test_stderr_vs_arg2();
    test_quotes();
    test_variables();
    test_limits();
    test_syntax_errors();

    printf("\nparser: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
