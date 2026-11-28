/*
 * lineedit.c - 터미널 줄 편집기와 Tab 자동 완성 [A]
 *
 * 터미널은 보통 "정규 모드(ICANON)"라서 Enter를 누를 때까지 커널이 줄을 모아 두고,
 * 프로그램은 Tab 같은 키를 받을 수 없다. 그래서 입력을 받는 동안만
 *
 *   tcgetattr()로 현재 설정 저장 → ICANON, ECHO, ISIG 끄기 → tcsetattr()
 *
 * 하고, 키를 read()로 한 바이트씩 받아 직접 화면에 그린다. 줄을 다 받으면 저장한 설정으로 되돌린다.
 * ISIG를 껐으므로 Ctrl+C, Ctrl+Z는 시그널이 아니라 글자(0x03, 0x1A)로 들어온다.
 */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "shell.h"
#include "lineedit.h"
#include "complete.h"
#include "jobs.h"
#include "signal_handler.h"

#define KEY_CTRL(c) ((c) & 0x1f)
#define HIST_MAX    100

static char *hist[HIST_MAX]; /* 이번 실행에서 입력한 줄 (↑ ↓ 용) */
static int   hist_n;

typedef struct {
    char       *buf;
    size_t      size;   /* buf 크기 (끝의 '\0' 포함) */
    size_t      len;    /* 글자 바이트 수 */
    size_t      pos;    /* 커서 위치 (바이트) */
    const char *prompt;
    int         crow;   /* 커서가 프롬프트 첫 줄에서 몇 줄 아래에 있는지 (줄이 화면 폭을 넘어 접힌 경우) */
} Edit;

static int read_byte(unsigned char *c);

/* ---------- 출력 도우미 (write 사용) ---------- */

static void out(const char *s, size_t n)
{
    while (n > 0) {
        ssize_t w = write(STDOUT_FILENO, s, n);
        if (w < 0) {
            if (errno == EINTR)
                continue;
            return;
        }
        s += w;
        n -= (size_t)w;
    }
}

static void outs(const char *s)
{
    out(s, strlen(s));
}

/* UTF-8 글자 하나가 화면에서 차지하는 칸 수 (한글·한자 등은 2칸) */
static int char_width(const unsigned char *s, size_t *bytes)
{
    unsigned int cp;

    if (s[0] < 0x80) { *bytes = 1; return 1; }
    if ((s[0] & 0xE0) == 0xC0) { *bytes = 2; return 1; }
    if ((s[0] & 0xF0) == 0xE0) {
        *bytes = 3;
        cp = ((s[0] & 0x0Fu) << 12) | ((s[1] & 0x3Fu) << 6) | (s[2] & 0x3Fu);
        if ((cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) ||
            (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0xF900 && cp <= 0xFAFF) ||
            (cp >= 0xFF00 && cp <= 0xFF60) || (cp >= 0xFFE0 && cp <= 0xFFE6))
            return 2;
        return 1;
    }
    *bytes = 4;
    return 2;
}

static int text_width(const char *s, size_t n)
{
    int    w = 0;
    size_t i = 0;

    while (i < n) {
        size_t b;
        w += char_width((const unsigned char *)s + i, &b);
        i += b;
    }
    return w;
}

static int term_cols(void)
{
    struct winsize ws;

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0)
        return ws.ws_col;
    return 80;
}

/* "\x1b[<n><final>" 출력 (snprintf 없이 숫자를 만든다: 시그널 핸들러에서도 불림) */
static void out_csi(int n, char final)
{
    char seq[16];
    int  k = (int)sizeof(seq);

    seq[--k] = final;
    do
        seq[--k] = (char)('0' + n % 10);
    while ((n /= 10) > 0 && k > 2);
    seq[--k] = '[';
    seq[--k] = '\x1b';
    out(seq + k, sizeof(seq) - (size_t)k);
}

/* 프롬프트 + buf[0..upto]를 폭 cols인 화면에 찍었을 때 끝나는 위치 (터미널처럼 넓은 글자는 통째로 다음 줄로) */
static void locate(const Edit *e, size_t upto, int cols, int *row, int *col)
{
    const char *parts[2] = { e->prompt, e->buf };
    size_t      lens[2] = { strlen(e->prompt), upto };
    int         r = 0, c = 0;

    for (int p = 0; p < 2; p++)
        for (size_t i = 0; i < lens[p];) {
            size_t b;
            int    w = char_width((const unsigned char *)parts[p] + i, &b);
            if (c + w > cols) {
                r++;
                c = 0;
            }
            c += w;
            i += b;
        }
    *row = r;
    *col = c;
}

/*
 * 줄 전체를 다시 그린다. 프롬프트와 입력이 화면 폭을 넘으면 여러 줄로 접히므로
 *   지난번 커서 줄에서 첫 줄로 올라감 → 프롬프트 + 내용 → 화면 끝까지 지우기 → 커서 위치로
 * 폭은 매번 TIOCGWINSZ로 다시 읽으므로 창 크기가 바뀌어도 맞는다.
 * B의 SIGCHLD 핸들러(백그라운드 완료 알림)에서도 불리므로 write()와 직접 만든 숫자 변환만 쓴다.
 * (snprintf, printf는 시그널 핸들러에서 쓰면 안 되는 함수다: lecture8)
 */
static void refresh(Edit *e)
{
    int cols = term_cols();
    int erow, ecol, prow, pcol;

    locate(e, e->len, cols, &erow, &ecol);
    locate(e, e->pos, cols, &prow, &pcol);
    if (pcol >= cols) {                            /* 줄 끝에 딱 맞으면 커서는 다음 줄 처음 */
        prow++;
        pcol = 0;
    }

    if (e->crow > 0)
        out_csi(e->crow, 'A');
    outs("\r");
    outs(e->prompt);
    out(e->buf, e->len);
    if (ecol >= cols) {                            /* 마지막 칸까지 찼으면 직접 다음 줄로 내려간다 */
        outs("\r\n");
        erow++;
    }
    outs("\x1b[J");                                /* 예전에 더 길었던 내용이 남지 않게 아래를 모두 지운다 */
    if (erow > prow)
        out_csi(erow - prow, 'A');
    outs("\r");
    if (pcol > 0)
        out_csi(pcol, 'C');
    e->crow = prow;
}

/* 입력 줄 아래에 무언가(후보 목록, 줄바꿈)를 출력하기 전에 커서를 입력 끝으로 옮긴다 */
static void move_to_end(Edit *e)
{
    size_t pos = e->pos;

    e->pos = e->len;
    refresh(e);
    e->pos = pos;
}

/* 백그라운드 작업 완료 알림(B) 뒤에 프롬프트와 입력 중이던 글자를 다시 그린다 */
static Edit *volatile cur_edit;

static void redraw_hook(void)
{
    if (cur_edit) {
        cur_edit->crow = 0;                        /* 알림 문구 뒤 새 줄에서 다시 그린다 */
        refresh(cur_edit);
    }
}

/* ---------- 편집 동작 ---------- */

static void insert(Edit *e, const char *s, size_t n)
{
    if (e->len + n >= e->size)
        return;                                    /* 버퍼가 가득 참 */
    memmove(e->buf + e->pos + n, e->buf + e->pos, e->len - e->pos);
    memcpy(e->buf + e->pos, s, n);
    e->len += n;
    e->pos += n;
    e->buf[e->len] = '\0';
}

/* UTF-8 글자 경계로 이동 */
static size_t prev_char(Edit *e, size_t p)
{
    if (p == 0)
        return 0;
    do
        p--;
    while (p > 0 && ((unsigned char)e->buf[p] & 0xC0) == 0x80);
    return p;
}

static size_t next_char(Edit *e, size_t p)
{
    if (p >= e->len)
        return e->len;
    do
        p++;
    while (p < e->len && ((unsigned char)e->buf[p] & 0xC0) == 0x80);
    return p;
}

static void delete_range(Edit *e, size_t from, size_t to)
{
    memmove(e->buf + from, e->buf + to, e->len - to);
    e->len -= to - from;
    e->buf[e->len] = '\0';
    if (e->pos > to)
        e->pos -= to - from;
    else if (e->pos > from)
        e->pos = from;
}

static void set_line(Edit *e, const char *s)
{
    snprintf(e->buf, e->size, "%s", s);
    e->len = e->pos = strlen(e->buf);
}

/* 목록에는 경로 앞부분을 빼고 마지막 이름만 보여 준다 ("src/main.c" → "main.c", "src/sub/" → "sub/") */
static const char *display_name(const char *s)
{
    size_t      n = strlen(s);
    const char *p = s + n;

    if (n > 0 && s[n - 1] == '/')
        p--;                                       /* 디렉터리 끝의 '/'는 건너뛰고 찾는다 */
    while (p > s && p[-1] != '/')
        p--;
    return p;
}

/* 후보를 여러 줄에 나눠 출력한다 (ls처럼 열 맞춤) */
static void show_candidates(char **c, int n)
{
    int maxw = 0, cols;

    for (int i = 0; i < n; i++) {
        const char *d = display_name(c[i]);
        int         w = text_width(d, strlen(d));
        if (w > maxw)
            maxw = w;
    }
    cols = term_cols() / (maxw + 2);
    if (cols < 1)
        cols = 1;

    outs("\n");
    for (int i = 0; i < n; i++) {
        const char *d = display_name(c[i]);
        outs(d);
        if ((i + 1) % cols == 0 || i == n - 1) {
            outs("\n");
        } else {
            for (int pad = text_width(d, strlen(d)); pad < maxw + 2; pad++)
                outs(" ");
        }
    }
}

/* 후보 이름을 줄에 넣을 때 공백 같은 특수 문자 앞에 \ 를 붙인다 (파서가 \ 이스케이프를 지원) */
static void insert_escaped(Edit *e, const char *s, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (strchr(" \t|<>&;'\"\\$*?[", s[i]))
            insert(e, "\\", 1);
        insert(e, s + i, 1);
    }
}

/* Tab 처리 (bash와 비슷하게 조용히)
 *   빈 단어      : 아무것도 하지 않고 삑 (홈 디렉터리 전체가 쏟아지지 않게)
 *   첫 번째 Tab  : 후보가 하나면 완성, 여럿이면 공통 부분까지만 채운다. 더 채울 게 없으면 삑
 *   연속 두 번째 : 후보 목록. TAB_ASK개보다 많으면 먼저 볼지 묻는다
 * 반환값: 후보가 여럿 남았으면 1 (다음 Tab에 목록을 보여 준다) */
#define TAB_ASK 40

static int complete(Edit *e, int again)
{
    char **c;
    size_t start;
    int    n, changed = 0;

    n = complete_find(e->buf, e->pos, &start, &c);
    if (start == e->pos || n == 0) {
        outs("\a");                                /* 빈 단어이거나 후보 없음: 삑 */
        complete_free(c, n);
        return 0;
    }

    size_t common = complete_common_len(c, n);
    char   before[MAX_LINE];
    snprintf(before, sizeof(before), "%.*s", (int)(e->pos - start), e->buf + start);

    /* 커서 앞의 단어를 지우고 후보(또는 공통 부분)로 바꾼다 */
    delete_range(e, start, e->pos);
    insert_escaped(e, c[0], common);
    if (n == 1 && (common == 0 || c[0][common - 1] != '/'))
        insert(e, " ", 1);                         /* 완성된 파일·명령 뒤에 공백 (디렉터리는 계속 입력) */
    changed = !(e->pos - start == strlen(before) && strncmp(e->buf + start, before, e->pos - start) == 0);

    if (!changed && n > 1) {
        if (again)
            move_to_end(e);
        if (!again) {
            outs("\a");                            /* 더 채울 게 없음: 한 번 더 누르면 목록 */
        } else if (n > TAB_ASK) {
            char          q[96];
            unsigned char k = 0;

            snprintf(q, sizeof(q), "\n후보 %d개를 모두 볼까요? (y/n) ", n);
            outs(q);
            while (read_byte(&k) == 1 && strchr("yYnN\x03\x1b\r\n ", k) == NULL)
                ;
            if (k == 'y' || k == 'Y' || k == ' ')
                show_candidates(c, n);
            else
                outs("\n");
        } else {
            show_candidates(c, n);
        }
        if (again)
            e->crow = 0;                           /* 목록 아래 새 줄에서 다시 그린다 */
    }
    complete_free(c, n);
    refresh(e);
    return n > 1;
}

static void hist_add(const char *line)
{
    if (line[0] == '\0' || (hist_n > 0 && strcmp(hist[hist_n - 1], line) == 0))
        return;
    if (hist_n == HIST_MAX) {
        free(hist[0]);
        memmove(hist, hist + 1, sizeof(char *) * (HIST_MAX - 1));
        hist_n--;
    }
    if ((hist[hist_n] = strdup(line)) != NULL)
        hist_n++;
}

/* ---------- 키 읽기 ---------- */

static volatile sig_atomic_t resized;            /* 입력 중에 창 크기가 바뀜 (SIGWINCH) */

static void on_winch(int sig)
{
    (void)sig;
    resized = 1;
}

/* 반환값: 1 = 글자 하나, 0 = EOF, -1 = 오류, -2 = 창 크기가 바뀌어 다시 그려야 함 */
static int read_byte(unsigned char *c)
{
    for (;;) {
        ssize_t r = read(STDIN_FILENO, c, 1);
        if (r == 1)
            return 1;
        if (r == 0)
            return 0;                              /* EOF (터미널이 닫힘) */
        if (errno != EINTR)
            return -1;
        if (resized)
            return -2;
    }
}

enum { K_NONE, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_HOME, K_END, K_DEL };

/* ESC [ A 같은 방향키 시퀀스 해석 */
static int read_escape(void)
{
    unsigned char a, b, t;

    if (read_byte(&a) != 1 || (a != '[' && a != 'O'))
        return K_NONE;
    if (read_byte(&b) != 1)
        return K_NONE;
    if (b >= '0' && b <= '9') {                    /* ESC [ 3 ~ 같은 형태 */
        if (read_byte(&t) != 1 || t != '~')
            return K_NONE;
        return b == '3' ? K_DEL : (b == '1' || b == '7') ? K_HOME : (b == '4' || b == '8') ? K_END : K_NONE;
    }
    switch (b) {
    case 'A': return K_UP;
    case 'B': return K_DOWN;
    case 'C': return K_RIGHT;
    case 'D': return K_LEFT;
    case 'H': return K_HOME;
    case 'F': return K_END;
    default:  return K_NONE;
    }
}

int line_edit(char *buf, size_t size, const char *prompt)
{
    struct termios orig, raw;
    Edit           e = { buf, size, 0, 0, prompt, 0 };
    int            hidx = hist_n;                  /* ↑ ↓ 로 보고 있는 기록 위치 */
    char           saved[MAX_LINE] = "";           /* ↑ 누르기 전에 쓰던 줄 */
    int            result = 0;

    buf[0] = '\0';
    if (tcgetattr(STDIN_FILENO, &orig) < 0)
        return -1;
    raw = orig;
    raw.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN); /* 한 글자씩, 화면 표시는 직접, Ctrl+C는 글자로 */
    raw.c_iflag &= ~(IXON);                          /* Ctrl+S/Q 흐름 제어 끄기 */
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) < 0)
        return -1;

    /*
     * 키를 처리하는 동안에는 SIGCHLD를 막고, 키를 기다리는(read) 동안에만 허용한다.
     * 그래야 B의 완료 알림 핸들러가 refresh()를 부를 때 편집 중인 버퍼가 반쯤 바뀐 상태가 아니다.
     */
    /* 창 크기가 바뀌면(SIGWINCH) read()를 깨워 새 폭으로 다시 그린다. SA_RESTART를 넣지 않아야 read()가 깨어난다 */
    struct sigaction winch, old_winch;
    memset(&winch, 0, sizeof(winch));
    winch.sa_handler = on_winch;
    sigemptyset(&winch.sa_mask);
    sigaction(SIGWINCH, &winch, &old_winch);
    resized = 0;

    sigset_t old;
    block_sigchld(&old);
    cur_edit = &e;
    jobs_notify_hook = redraw_hook;

    int last_tab = 0;
    for (;;) {
        unsigned char c;
        sigset_t      during_read = old;

        sigdelset(&during_read, SIGCHLD);
        sigprocmask(SIG_SETMASK, &during_read, NULL); /* 키를 기다리는 동안만 SIGCHLD 허용 */
        int r = read_byte(&c);
        block_sigchld(NULL);

        if (r == -2) {                             /* 창 크기 변경: 지금 폭에 맞춰 다시 그린다 */
            resized = 0;
            refresh(&e);
            continue;
        }
        if (r <= 0) {
            result = -1;
            break;
        }
        int was_tab = last_tab;                    /* 바로 앞 키가 후보를 여럿 남긴 Tab이었는지 */
        last_tab = 0;

        if (c == '\r' || c == '\n') {              /* Enter */
            move_to_end(&e);
            outs("\n");
            hist_add(buf);
            break;
        } else if (c == KEY_CTRL('c')) {           /* 입력 취소 */
            move_to_end(&e);
            outs("^C\n");
            e.crow = 0;
            g_last_status = 130;
            e.len = e.pos = 0;
            buf[0] = '\0';
            hidx = hist_n;
            refresh(&e);
        } else if (c == KEY_CTRL('d')) {
            if (e.len == 0) {                      /* 빈 줄에서 Ctrl+D = 입력 끝 */
                result = -1;
                break;
            }
            delete_range(&e, e.pos, next_char(&e, e.pos));
            refresh(&e);
        } else if (c == '\t') {
            last_tab = complete(&e, was_tab);
        } else if (c == 127 || c == KEY_CTRL('h')) { /* Backspace */
            delete_range(&e, prev_char(&e, e.pos), e.pos);
            refresh(&e);
        } else if (c == KEY_CTRL('a')) {
            e.pos = 0;
            refresh(&e);
        } else if (c == KEY_CTRL('e')) {
            e.pos = e.len;
            refresh(&e);
        } else if (c == KEY_CTRL('u')) {           /* 커서 앞을 모두 지우기 */
            delete_range(&e, 0, e.pos);
            refresh(&e);
        } else if (c == KEY_CTRL('l')) {           /* 화면 지우기 */
            outs("\x1b[H\x1b[2J");
            e.crow = 0;
            refresh(&e);
        } else if (c == 27) {                      /* ESC: 방향키 등 */
            switch (read_escape()) {
            case K_LEFT:  e.pos = prev_char(&e, e.pos); break;
            case K_RIGHT: e.pos = next_char(&e, e.pos); break;
            case K_HOME:  e.pos = 0; break;
            case K_END:   e.pos = e.len; break;
            case K_DEL:   delete_range(&e, e.pos, next_char(&e, e.pos)); break;
            case K_UP:
                if (hidx > 0) {
                    if (hidx == hist_n)
                        snprintf(saved, sizeof(saved), "%s", buf);
                    set_line(&e, hist[--hidx]);
                }
                break;
            case K_DOWN:
                if (hidx < hist_n) {
                    hidx++;
                    set_line(&e, hidx == hist_n ? saved : hist[hidx]);
                }
                break;
            default: break;
            }
            refresh(&e);
        } else if (c >= 0x20) {                    /* 보통 글자 (한글 같은 UTF-8 글자 포함) */
            char   ch[4] = { (char)c };
            size_t n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : 4;
            for (size_t i = 1; i < n; i++) {       /* UTF-8 글자의 나머지 바이트를 마저 읽는다 */
                unsigned char cont;
                if (read_byte(&cont) != 1)
                    break;
                ch[i] = (char)cont;
            }
            insert(&e, ch, n);
            refresh(&e);
        }
        /* 그 밖의 제어 문자(Ctrl+Z 등)는 무시 */
    }

    jobs_notify_hook = NULL;
    cur_edit = NULL;
    sigprocmask(SIG_SETMASK, &old, NULL);          /* 원래 시그널 마스크로 */
    sigaction(SIGWINCH, &old_winch, NULL);
    tcsetattr(STDIN_FILENO, TCSANOW, &orig);       /* 원래 터미널 설정으로 복원 */
    return result;
}
