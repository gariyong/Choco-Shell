/* builtin.c - [A] 내장 명령어 (F04, F05) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "shell.h"
#include "builtin.h"
#include "jobs.h"
#include "history.h"

static int builtin_cd(char **argv);
static int builtin_pwd(char **argv);
static int builtin_exit(char **argv);
static int builtin_help(char **argv);
static int builtin_env(char **argv);
static int builtin_export(char **argv);
static int builtin_unset(char **argv);

/* 이름 → 함수 표. 새 내장 명령어는 여기에 한 줄만 추가하면 된다. */
typedef struct builtin {
    const char *name;
    int       (*func)(char **argv);
    const char *help;
} builtin_t;

static const builtin_t builtins[] = {
    { "cd",      builtin_cd,      "cd [dir]        디렉터리 이동 (인자 없으면 $HOME)" },
    { "pwd",     builtin_pwd,     "pwd             현재 디렉터리 출력" },
    { "exit",    builtin_exit,    "exit [n]        쉘 종료" },
    { "help",    builtin_help,    "help            이 도움말" },
    { "env",     builtin_env,     "env             환경 변수 목록" },
    { "export",  builtin_export,  "export K=V      환경 변수 설정" },
    { "unset",   builtin_unset,   "unset K         환경 변수 삭제" },
    { "history", builtin_history, "history         명령어 기록 [C]" },
    { "jobs",    builtin_jobs,    "jobs            작업 목록 [B]" },
    { "fg",      builtin_fg,      "fg [%n]         작업을 전경으로 [B]" },
    { "bg",      builtin_bg,      "bg [%n]         멈춘 작업을 후경에서 재개 [B]" },
};
#define NBUILTINS ((int)(sizeof(builtins) / sizeof(builtins[0])))

static const builtin_t *find_builtin(const char *name)
{
    if (name == NULL)
        return NULL;
    for (int i = 0; i < NBUILTINS; i++)
        if (strcmp(builtins[i].name, name) == 0)
            return &builtins[i];
    return NULL;
}

int is_builtin(const command_t *cmd)
{
    return find_builtin(cmd->argv[0]) != NULL;
}

int run_builtin(command_t *cmd)
{
    const builtin_t *b = find_builtin(cmd->argv[0]);
    return b ? b->func(cmd->argv) : 1;
}

/* ---------- F04 ---------- */

static int builtin_cd(char **argv)
{
    /* TODO(A): argv[1]이 없으면 getenv("HOME"), chdir() 실패 시 shell_perror("cd"),
     *          성공하면 setenv("PWD", ...) 갱신 */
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
    /* TODO(A): argv[1]이 숫자가 아니면 오류 처리 */
    g_shell.running = 0;
    return argv[1] ? atoi(argv[1]) : g_shell.last_status;
}

static int builtin_help(char **argv)
{
    (void)argv;
    printf("Choco Shell 내장 명령어\n");
    for (int i = 0; i < NBUILTINS; i++)
        printf("  %s\n", builtins[i].help);
    return 0;
}

/* ---------- F05 ---------- */

static int builtin_env(char **argv)
{
    /* TODO(A): extern char **environ; 을 돌며 출력 (lecture6) */
    (void)argv;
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
