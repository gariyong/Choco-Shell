/* builtin.c - 내장 명령어 [A] (F04, F05) */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "shell.h"
#include "builtin.h"
#include "jobs.h"
#include "history.h"

extern char **environ; /* 환경 변수 목록 (lecture6) */

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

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

const char *builtin_name(int i)
{
    if (i >= 0 && i < NBUILTINS)
        return builtins[i].name;
    if (i == NBUILTINS)
        return "fg";                       /* fg, bg, why는 B의 executor가 처리하지만 완성 후보에는 넣는다 */
    if (i == NBUILTINS + 1)
        return "bg";
    if (i == NBUILTINS + 2)
        return "why";
    return NULL;
}

int is_builtin(Command *cmd)
{
    return find_builtin(cmd->argv[0]) >= 0;
}

int execute_builtin(Command *cmd)
{
    int i = find_builtin(cmd->argv[0]);
    int status = i >= 0 ? builtins[i].func(cmd->argv) : 1;

    /* 표준 출력 버퍼를 비운다. B가 dup2()로 stdout을 되돌리거나
     * 자식에서 _exit()하기 전에 비워야 출력이 사라지거나 엉뚱한 곳으로 가지 않는다. (lecture4) */
    fflush(stdout);
    return status;
}

/* ---------- F04 ---------- */

/* cd [dir] : 인자가 없으면 $HOME, "-" 이면 $OLDPWD 로 이동 (chdir: lecture3) */
static int builtin_cd(char **argv)
{
    char        oldcwd[PATH_MAX];
    char        newcwd[PATH_MAX];
    const char *dir = argv[1];

    if (argv[1] != NULL && argv[2] != NULL) {
        shell_error("cd: too many arguments");
        return 1;
    }
    if (dir != NULL && dir[0] == '\0')
        return 0;                          /* cd "" : bash처럼 이동하지 않고 성공 */
    if (dir == NULL) {
        dir = getenv("HOME");
        if (dir == NULL) {
            shell_error("cd: HOME not set");
            return 1;
        }
    } else if (strcmp(dir, "-") == 0) {
        dir = getenv("OLDPWD");
        if (dir == NULL) {
            shell_error("cd: OLDPWD not set");
            return 1;
        }
        printf("%s\n", dir);
    }

    if (getcwd(oldcwd, sizeof(oldcwd)) == NULL)
        oldcwd[0] = '\0';

    if (chdir(dir) < 0) {
        fprintf(stderr, "%s: cd: %s: %s\n", SHELL_NAME, dir, strerror(errno));
        return 1;
    }

    /* 자식 프로세스(외부 명령)도 알 수 있도록 환경 변수 갱신 */
    if (oldcwd[0] != '\0')
        setenv("OLDPWD", oldcwd, 1);
    if (getcwd(newcwd, sizeof(newcwd)) != NULL)
        setenv("PWD", newcwd, 1);
    return 0;
}

/* pwd : 현재 작업 디렉터리 출력 (getcwd: lecture3) */
static int builtin_pwd(char **argv)
{
    char cwd[PATH_MAX];

    (void)argv;
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        shell_perror("pwd");
        return 1;
    }
    printf("%s\n", cwd);
    return 0;
}

/* 문자열 전체가 정수이면 1 ("+3", "-1" 허용) */
static int is_number(const char *s)
{
    if (*s == '+' || *s == '-')
        s++;
    if (*s == '\0')
        return 0;
    for (; *s; s++)
        if (!isdigit((unsigned char)*s))
            return 0;
    return 1;
}

/* exit [n] : 쉘 종료. exit()가 atexit(save_history)로 등록된 함수를 실행한다. (lecture6) */
static int builtin_exit(char **argv)
{
    int status = g_last_status;

    if (argv[1] != NULL) {
        if (!is_number(argv[1])) {
            shell_error("exit: %s: numeric argument required", argv[1]);
            status = 2;
        } else if (argv[2] != NULL) {
            shell_error("exit: too many arguments");
            return 1;                      /* bash처럼 종료하지 않음 */
        } else {
            char *end;
            long  v;

            errno = 0;
            v = strtol(argv[1], &end, 10);
            if (errno == ERANGE) {         /* long 범위를 넘는 수 */
                shell_error("exit: %s: numeric argument required", argv[1]);
                status = 2;
            } else {
                status = (int)(v & 0xFF);  /* 종료 상태는 0~255 */
            }
        }
    }
    fflush(stdout);
    if (getpid() != g_shell_pid)
        _exit(status);   /* 파이프 안(자식)에서는 atexit(save_history)를 실행하지 않는다 */
    exit(status);
}

static int builtin_help(char **argv)
{
    (void)argv;
    printf("%s 내장 명령어\n", SHELL_NAME);
    for (int i = 0; i < NBUILTINS; i++)
        printf("  %s\n", builtins[i].usage);
    /* fg, bg, why는 B의 executor가 직접 처리하므로 표에는 없고 도움말에만 보여 준다 */
    printf("  fg [%%n]       작업을 전경으로 (Ctrl+Z로 멈춘 작업 재개)\n");
    printf("  bg [%%n]       멈춘 작업을 백그라운드에서 재개\n");
    printf("  why [코드]    종료 코드의 뜻 설명 (생략하면 직전 명령의 $?)\n");
    printf("연산자: |  <  >  >>  2>  &   이어 쓰기: ;  &&  ||\n");
    printf("와일드카드: *  ?  [abc]   (예: ls *.txt)\n");
    printf("따옴표: '...' (그대로)  \"...\" ($VAR 치환)   변수: $HOME $? ~\n");
    return 0;
}

/* ---------- F05 ---------- */

/* env : 환경 변수 목록 출력 (environ: lecture6) */
static int builtin_env(char **argv)
{
    (void)argv;
    for (char **e = environ; *e != NULL; e++)
        printf("%s\n", *e);
    return 0;
}

/* 환경 변수 이름 규칙: 영문자나 _로 시작, 이후 영문자·숫자·_ */
static int is_valid_name(const char *s, size_t len)
{
    if (len == 0 || !(isalpha((unsigned char)s[0]) || s[0] == '_'))
        return 0;
    for (size_t i = 1; i < len; i++)
        if (!(isalnum((unsigned char)s[i]) || s[i] == '_'))
            return 0;
    return 1;
}

/* export K=V ... : 환경 변수 생성·수정 (setenv). 인자가 없으면 목록 출력 */
static int builtin_export(char **argv)
{
    int status = 0;

    if (argv[1] == NULL)
        return builtin_env(argv);

    for (int i = 1; argv[i] != NULL; i++) {
        char  *eq = strchr(argv[i], '=');
        size_t namelen = eq ? (size_t)(eq - argv[i]) : strlen(argv[i]);

        if (!is_valid_name(argv[i], namelen)) {
            shell_error("export: '%s': not a valid identifier", argv[i]);
            status = 1;
            continue;
        }
        if (eq == NULL)
            continue;                      /* "export K" : 값이 없으면 아무것도 안 함 */

        *eq = '\0';                        /* "K=V" → 이름 "K", 값 "V" */
        if (setenv(argv[i], eq + 1, 1) < 0) {
            shell_perror("export");
            status = 1;
        }
        *eq = '=';
    }
    return status;
}

/* unset K ... : 환경 변수 삭제 (unsetenv) */
static int builtin_unset(char **argv)
{
    int status = 0;

    for (int i = 1; argv[i] != NULL; i++) {
        if (!is_valid_name(argv[i], strlen(argv[i]))) {
            shell_error("unset: '%s': not a valid identifier", argv[i]);
            status = 1;
            continue;
        }
        if (unsetenv(argv[i]) < 0) {
            shell_perror("unset");
            status = 1;
        }
    }
    return status;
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
