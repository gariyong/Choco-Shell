/* Solaris 11.3은 200809L을 모르고 C99에서 #error를 낸다. Solaris는 Makefile의 __EXTENSIONS__로 충분하다. */
#if !defined(__sun) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "history.h"
#include "shell.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

/* 시작 시 HOME 경로를 고정한다. cd/export 이후에도 동일한 파일을 사용한다. */
static char *history_path;
static int initialized;
void load_history(void)
{
    if (initialized) return;
    initialized = 1;
    const char *home = getenv("HOME");
    if (!home || home[0] != '/') { shell_error("history: absolute HOME required"); return; }
    size_t size = strlen(home) + sizeof("/" HISTORY_FILE);
    history_path = malloc(size);
    if (!history_path) { shell_perror("history malloc"); return; }
    snprintf(history_path, size, "%s/%s", home, HISTORY_FILE);
}
/* 매 입력 시 즉시 추가 저장하므로 종료 시 덮어쓰지 않는다. */
void save_history(void)
{
    free(history_path);
    history_path = NULL;
}
static FILE *history_open(int writing)
{
    load_history();
    if (!history_path) return NULL;
    /* 심볼릭 링크 및 FIFO 등 특수 파일을 통한 잘못된 접근을 방지한다. */
    int flags = writing ? O_WRONLY | O_CREAT | O_APPEND : O_RDONLY;
    int fd = open(history_path, flags | O_NOFOLLOW | O_NONBLOCK, 0600);
    int saved = errno;
    if (fd < 0) {
        if (!writing && saved == ENOENT) return NULL;
        errno = saved; shell_perror("history open"); return NULL;
    }
    struct stat st;
    if (fstat(fd, &st) < 0) { shell_perror("history fstat"); goto fail; }
    if (!S_ISREG(st.st_mode) || st.st_uid != geteuid() || st.st_nlink != 1) {
        fprintf(stderr, "history: unsafe file\n"); goto fail;
    }
    /* 기존 파일도 소유자만 읽고 쓸 수 있도록 제한한다. */
    if ((st.st_mode & 07777) != 0600 && fchmod(fd, 0600) < 0) {
        shell_perror("history fchmod"); goto fail;
    }
    FILE *fp = fdopen(fd, writing ? "a" : "r");
    if (!fp) { shell_perror("history fdopen"); goto fail; }
    return fp;
fail:
    if (close(fd) < 0) shell_perror("history close");
    return NULL;
}

void add_history(const char *line)
{
    if (!line) return;
    const unsigned char *p = (const unsigned char *)line;
    while (*p && isspace(*p)) p++;
    if (!*p) return; /* 공백만 입력된 경우 기록하지 않는다. */
    size_t len = strlen(line);
    while (len && (line[len-1] == '\n' || line[len-1] == '\r')) len--;
    /* 한 명령어는 한 줄이라는 공통 입력 계약을 확인한다. */
    if (len >= MAX_LINE || memchr(line, '\n', len) || memchr(line, '\r', len)) {
        fprintf(stderr, "history: invalid command line\n"); return;
    }
    time_t now = time(NULL);
    if (now == (time_t)-1) { shell_perror("history time"); return; }
    struct tm *tm = localtime(&now);
    char stamp[32];
    if (!tm || !strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", tm)) {
        fprintf(stderr, "history: time format failed\n"); return;
    }
    FILE *fp = history_open(1);
    if (!fp) return;
    /* 입력 원문을 보존하고 마지막 줄바꿈만 정규화한다. */
    if (fprintf(fp, "%s  %.*s\n", stamp, (int)len, line) < 0) shell_perror("history write");
    if (fclose(fp) == EOF) shell_perror("history fclose");
}

void print_history(void)
{
    FILE *fp = history_open(0);
    if (!fp) return;
    char buf[MAX_LINE + 64];
    unsigned long number = 1;
    while (fgets(buf, sizeof buf, fp)) {
        /* 외부에서 삽입한 긴 줄도 동일한 번호로 출력한다. */
        if (printf("%lu  %s", number++, buf) < 0) { shell_perror("history print"); break; }
        while (!strchr(buf, '\n') && fgets(buf, sizeof buf, fp)) {
            if (fputs(buf, stdout) == EOF) { shell_perror("history print"); goto done; }
        }
        if (!strchr(buf, '\n') && putchar('\n') == EOF) { shell_perror("history print"); break; }
    }
done:
    if (ferror(fp)) shell_perror("history read");
    if (fclose(fp) == EOF) shell_perror("history fclose");
}
