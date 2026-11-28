/* builtin.c - 내장 명령어 [A] (F04, F05) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "shell.h"
#include "builtin.h"
#include "jobs.h"
#include "history.h"

extern char **environ; /* 환경 변수 목록 (lecture6) */

static int builtin_cd(char **argv);
static int builtin_pwd(char **argv);
static int builtin_exit(char **argv);
static int builtin_help(char **argv);
static int builtin_env(char **argv);
static int builtin_export(char **argv);
static int builtin_unset(char **argv);
static int builtin_history(char **argv);
static int builtin_jobs(char **argv);

/* 이름 → 함수 표. 새 내장 명령어는 여기에 한 줄만 추가하면 된다. */
static const struct {
    const char *name;
    int       (*func)(char **argv);
    const char *usage;
} builtins[] = {
    { "cd",      builtin_cd,      "cd [dir]      디렉터리 이동 (인자 없으면 $HOME)" },
    { "pwd",     builtin_pwd,     "pwd           현재 디렉터리 출력" },
    { "exit",    builtin_exit,    "exit [n]      쉘 종료" },
    { "help",    builtin_help,    "help          도움말" },
    { "env",     builtin_env,     "env           환경 변수 목록" },
    { "export",  builtin_export,  "export K=V    환경 변수 설정" },
    { "unset",   builtin_unset,   "unset K       환경 변수 삭제" },
    { "history", builtin_history, "history       명령어 기록" },
    { "jobs",    builtin_jobs,    "jobs          백그라운드 작업 목록" },
};
#define NBUILTINS ((int)(sizeof(builtins) / sizeof(builtins[0])))

static int find_builtin(const char *name)
{
    if (name == NULL)
        return -1;
    for (int i = 0; i < NBUILTINS; i++)
        if (strcmp(builtins[i].name, name) == 0)
            return i;
    return -1;
}

int is_builtin(Command *cmd)
{
    return find_builtin(cmd->argv[0]) >= 0;
}

int execute_builtin(Command *cmd)
{
    int i = find_builtin(cmd->argv[0]);
    return i >= 0 ? builtins[i].func(cmd->argv) : 1;
}

/* ---------- F04 ---------- */

static int builtin_cd(char **argv)
{
    /* TODO(A): 인자 없으면 getenv("HOME"), chdir() 실패 시 shell_perror("cd") */
    (void)argv;
    shell_error("cd: not implemented yet");
    return 1;
}

static int builtin_pwd(char **argv)
{
    /* TODO(A): getcwd()로 출력 */
    (void)argv;
    shell_error("pwd: not implemented yet");
    return 1;
}

static int builtin_exit(char **argv)
{
    /* TODO(A): 인자가 숫자가 아니면 오류. exit()가 atexit(save_history)를 실행한다. */
    exit(argv[1] ? atoi(argv[1]) : g_last_status);
}

static int builtin_help(char **argv)
{
    (void)argv;
    printf("%s 내장 명령어\n", SHELL_NAME);
    for (int i = 0; i < NBUILTINS; i++)
        printf("  %s\n", builtins[i].usage);
    printf("연산자: |  <  >  >>  2>  &\n");
    return 0;
}

/* ---------- F05 ---------- */

static int builtin_env(char **argv)
{
    /* TODO(A): environ을 끝(NULL)까지 돌며 한 줄씩 출력 */
    (void)argv; (void)environ;
    shell_error("env: not implemented yet");
    return 1;
}

static int builtin_export(char **argv)
{
    /* TODO(A): "K=V"를 '='로 나눠 setenv(K, V, 1) */
    (void)argv;
    shell_error("export: not implemented yet");
    return 1;
}

static int builtin_unset(char **argv)
{
    /* TODO(A): unsetenv(argv[1]) */
    (void)argv;
    shell_error("unset: not implemented yet");
    return 1;
}

/* ---------- 다른 담당자 기능 연결 ---------- */

static int builtin_history(char **argv)
{
    (void)argv;
    print_history(); /* [C] */
    return 0;
}

static int builtin_jobs(char **argv)
{
    (void)argv;
    print_jobs();    /* [B] */
    return 0;
}
