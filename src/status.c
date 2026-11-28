/* status.c - 종료 상태 설명 [B] (추가 기능: 종료 이유 설명)
 *
 * bash는 종료 코드 137, 139, 130의 뜻을 외우고 있어야 알 수 있다.
 * 이 쉘은 시그널로 끝난 명령의 이유를 한국어로 알려 주고, why로 종료 코드의 뜻을 설명한다.
 * (WIFEXITED, WIFSIGNALED, WTERMSIG: lecture7, 시그널 종류: lecture8)
 */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>

#ifndef WCOREDUMP          /* POSIX 표준이 아니라 없는 시스템도 있다 */
#define WCOREDUMP(s) 0
#endif

#include "shell.h"
#include "status.h"

static const struct {
    int         sig;
    const char *name;
    const char *desc;
} signals[] = {
    { SIGHUP,  "SIGHUP",  "터미널 연결이 끊김" },
    { SIGINT,  "SIGINT",  "사용자가 중단함 (Ctrl+C)" },
    { SIGQUIT, "SIGQUIT", "사용자가 강제 중단함 (Ctrl+\\)" },
    { SIGILL,  "SIGILL",  "CPU가 실행할 수 없는 명령" },
    { SIGTRAP, "SIGTRAP", "디버거 중단점" },
    { SIGABRT, "SIGABRT", "프로그램이 스스로 중단함 (abort)" },
    { SIGBUS,  "SIGBUS",  "잘못된 메모리 주소 (버스 오류)" },
    { SIGFPE,  "SIGFPE",  "산술 오류 (0으로 나누기 등)" },
    { SIGKILL, "SIGKILL", "강제 종료됨 (kill -9 또는 메모리 부족)" },
    { SIGUSR1, "SIGUSR1", "사용자 정의 시그널 1" },
    { SIGSEGV, "SIGSEGV", "잘못된 메모리 접근" },
    { SIGUSR2, "SIGUSR2", "사용자 정의 시그널 2" },
    { SIGPIPE, "SIGPIPE", "읽는 쪽이 없는 파이프에 씀" },
    { SIGALRM, "SIGALRM", "타이머 만료 (alarm)" },
    { SIGTERM, "SIGTERM", "종료 요청을 받음 (kill)" },
    { SIGXCPU, "SIGXCPU", "CPU 시간 제한 초과" },
    { SIGXFSZ, "SIGXFSZ", "파일 크기 제한 초과" },
    { SIGSYS,  "SIGSYS",  "잘못된 시스템 콜" },
};
#define NSIGNALS ((int)(sizeof(signals) / sizeof(signals[0])))

const char *signal_name(int sig)
{
    for (int i = 0; i < NSIGNALS; i++)
        if (signals[i].sig == sig)
            return signals[i].name;
    return "알 수 없는 시그널";
}

const char *signal_desc(int sig)
{
    for (int i = 0; i < NSIGNALS; i++)
        if (signals[i].sig == sig)
            return signals[i].desc;
    return "시그널을 받아 종료됨";
}

int exit_code(int raw)
{
    return WIFEXITED(raw) ? WEXITSTATUS(raw) : 128 + WTERMSIG(raw);
}

void explain_signal(const char *who, int raw)
{
    int sig;

    if (raw < 0 || !WIFSIGNALED(raw))
        return;
    sig = WTERMSIG(raw);
    if (sig == SIGINT || sig == SIGPIPE)
        return;
    fprintf(stderr, "%s: %s: %s [%s%s] → 종료 코드 %d\n", SHELL_NAME, who ? who : "?",
            signal_desc(sig), signal_name(sig), WCOREDUMP(raw) ? ", 코어 덤프" : "", 128 + sig);
}

/* 실패한 단계인가: 0이 아닌 종료 코드, 또는 SIGPIPE가 아닌 시그널 */
static int stage_failed(int raw)
{
    if (raw < 0)
        return 0;
    if (WIFEXITED(raw))
        return WEXITSTATUS(raw) != 0;
    return WTERMSIG(raw) != SIGPIPE;
}

void explain_pipeline(const Pipeline *p, const int *raw, int n)
{
    int failed = 0;

    for (int i = 0; i < n; i++) {
        if (raw[i] >= 0 && WIFSIGNALED(raw[i]) && WTERMSIG(raw[i]) == SIGINT)
            return;                          /* Ctrl+C로 사용자가 멈춘 것이면 알리지 않는다 */
        if (i < n - 1 && stage_failed(raw[i]))
            failed = 1;                      /* 마지막 단계의 실패는 $?로 이미 보인다 */
    }
    if (n < 2 || !failed)
        return;

    fprintf(stderr, "%s: 파이프 결과:", SHELL_NAME);
    for (int i = 0; i < n; i++) {
        int r = raw[i];

        fprintf(stderr, "%s %d단계 %s ", i ? " |" : "", i + 1, p->commands[i].argv[0]);
        if (r < 0)
            fprintf(stderr, "확인 못 함");
        else if (WIFEXITED(r))
            fprintf(stderr, WEXITSTATUS(r) ? "실패(%d)" : "성공(%d)", WEXITSTATUS(r));
        else if (WTERMSIG(r) == SIGPIPE)
            fprintf(stderr, "정리됨(SIGPIPE)");
        else
            fprintf(stderr, "%s(%d)", signal_name(WTERMSIG(r)), 128 + WTERMSIG(r));
    }
    fputc('\n', stderr);
}

int why_builtin(char **argv)
{
    int   code = g_last_status;
    char *end;

    if (argv[1]) {
        long v = strtol(argv[1], &end, 10);
        if (*argv[1] == '\0' || *end != '\0' || v < 0 || v > 255) {
            shell_error("why: %s: 0~255 사이의 종료 코드를 주세요", argv[1]);
            return 2;
        }
        code = (int)v;
    }

    if (code == 0)
        printf("0: 성공\n");
    else if (code == 2)
        printf("2: 잘못된 사용법이나 문법 오류 (명령마다 뜻이 조금씩 다름)\n");
    else if (code == 126)
        printf("126: 찾았지만 실행할 수 없음 (실행 권한이 없거나 실행 파일이 아님)\n");
    else if (code == 127)
        printf("127: 명령을 찾을 수 없음 (이름 오타이거나 PATH에 없음)\n");
    else if (code > 128 && code < 128 + 65)
        printf("%d = 128 + %d → %s: %s\n", code, code - 128,
               signal_name(code - 128), signal_desc(code - 128));
    else
        printf("%d: 명령이 실패를 알림 (뜻은 명령마다 다름, 예: grep은 1이면 찾지 못함)\n", code);
    return 0;
}
