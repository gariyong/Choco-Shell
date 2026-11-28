/*
 * parser.c - 명령어 분석 [A] (F03, F20)
 *
 * 입력 한 줄을 두 단계로 분석한다.
 *
 *   1단계 토크나이저  "ls -l|grep 'a b'>out &"
 *                    → WORD(ls) WORD(-l) PIPE WORD(grep) WORD(a b) OUT WORD(out) BG END
 *   2단계 파서        토큰 배열 → Pipeline 구조체
 *
 * 한 줄에 ; && || 로 여러 파이프라인을 이어 쓰면 parse_list()가 먼저 파이프라인 단위로 나누고,
 * 각 파이프라인은 실행 직전에 parse_line()이 분석한다. (맨 아래 "명령 목록" 참고)
 *
 * 2단계는 LL(1) 재귀 하강(top-down) 파서다. 토큰 하나만 미리 보면(peek) 다음 규칙이 정해진다.
 *
 *   문법 (좌재귀를 제거하고 반복으로 바꾼 형태)
 *     line     → pipeline bg_opt END
 *     pipeline → command ( '|' command )*
 *     command  → item item*                 (단, WORD가 하나 이상 있어야 함)
 *     item     → WORD | redir
 *     redir    → ( '<' | '>' | '>>' | '2>' ) WORD
 *     bg_opt   → '&' | ε
 *
 *   함수 하나가 문법 규칙 하나에 대응한다.
 *     parse_line() → parse_pipeline() → parse_command() → parse_item() → parse_redir()
 *
 *   상속 속성: 위에서 아래로 넘기는 "지금 채우고 있는 Command *cur"
 *   합성 속성: 아래에서 위로 올라오는 반환값(0 = 성공, -1 = 문법 오류)과 command_count
 */
#include <ctype.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shell.h"
#include "parser.h"

/* ======================================================================
 * 1단계: 토크나이저
 * ====================================================================== */

typedef enum {
    TOK_WORD,   /* 일반 단어 (명령, 인자, 파일 이름) */
    TOK_PIPE,   /* |  */
    TOK_IN,     /* <  */
    TOK_OUT,    /* >  */
    TOK_APPEND, /* >> */
    TOK_ERR,    /* 2> */
    TOK_BG,     /* &  */
    TOK_SEMI,   /* ;  */
    TOK_AND,    /* && */
    TOK_OR,     /* || */
    TOK_END     /* 입력의 끝 (배열의 마지막 표시) */
} TokenType;

typedef struct {
    TokenType type;
    char     *text;  /* TOK_WORD일 때만 strdup한 문자열, 나머지는 NULL */
    int       start; /* 원래 입력에서 이 토큰이 차지하는 위치 [start, end) */
    int       end;   /* (명령 목록을 파이프라인 단위로 나눌 때 사용) */
} Token;

#define MAX_TOKENS (MAX_LINE + 1)

/* 오류 메시지에 쓸 토큰 표기 */
static const char *token_name(const Token *t)
{
    switch (t->type) {
    case TOK_WORD:   return t->text;
    case TOK_PIPE:   return "|";
    case TOK_IN:     return "<";
    case TOK_OUT:    return ">";
    case TOK_APPEND: return ">>";
    case TOK_ERR:    return "2>";
    case TOK_BG:     return "&";
    case TOK_SEMI:   return ";";
    case TOK_AND:    return "&&";
    case TOK_OR:     return "||";
    default:         return "newline";
    }
}

static void free_tokens(Token *toks, int n)
{
    for (int i = 0; i < n; i++) {
        free(toks[i].text);
        toks[i].text = NULL;
    }
}

/* 단어를 만드는 동안 쓰는 가변 길이 문자열 버퍼 */
typedef struct {
    char  *buf;
    size_t len;
    size_t cap;
} StrBuf;

static int sb_putc(StrBuf *sb, char c)
{
    if (sb->len + 1 >= sb->cap) {
        size_t ncap = sb->cap ? sb->cap * 2 : 64;
        char  *nbuf = realloc(sb->buf, ncap);
        if (nbuf == NULL) {
            shell_perror("realloc");
            return -1;
        }
        sb->buf = nbuf;
        sb->cap = ncap;
    }
    sb->buf[sb->len++] = c;
    sb->buf[sb->len] = '\0';
    return 0;
}

/* glob 패턴에서 특별한 의미를 가지는 문자 */
static int is_glob_char(char c)
{
    return c == '*' || c == '?' || c == '[';
}

/* 단어 하나를 만들 때 쓰는 두 버퍼
 *   lit : 실제 글자 그대로 (와일드카드가 아니거나 일치하는 파일이 없을 때 쓰는 값)
 *   pat : glob()에 넘길 패턴. 따옴표 안이나 \ 뒤의 * ? [ 는 \로 막아 글자로 취급한다. */
typedef struct {
    StrBuf lit;
    StrBuf pat;
    int    has_glob; /* 따옴표 밖의 * ? [ 가 있으면 1 */
} Word;

/* 따옴표 밖의 글자: 와일드카드 문자는 패턴으로 살린다 */
static int word_raw(Word *w, char c)
{
    if (is_glob_char(c))
        w->has_glob = 1;
    if (sb_putc(&w->lit, c) < 0)
        return -1;
    if (c == '\\' && sb_putc(&w->pat, '\\') < 0)
        return -1;
    return sb_putc(&w->pat, c);
}

/* 따옴표 안, \ 뒤, 변수 치환 결과의 글자: 항상 글자 그대로 */
static int word_lit(Word *w, char c)
{
    if (sb_putc(&w->lit, c) < 0)
        return -1;
    if ((is_glob_char(c) || c == '\\') && sb_putc(&w->pat, '\\') < 0)
        return -1;
    return sb_putc(&w->pat, c);
}

static int word_lits(Word *w, const char *s)
{
    for (; *s; s++)
        if (word_lit(w, *s) < 0)
            return -1;
    return 0;
}

static void word_free(Word *w)
{
    free(w->lit.buf);
    free(w->pat.buf);
}

/* 쉘 연산자의 시작 문자인지 (따옴표 밖에서만 의미가 있다) */
static int is_operator_char(char c)
{
    return c == '|' || c == '<' || c == '>' || c == '&' || c == ';';
}

/*
 * *pp가 '$'를 가리킬 때 변수를 치환해 sb에 붙이고 *pp를 변수 이름 뒤로 옮긴다. (F20)
 *   $?     → 마지막 종료 상태 (g_last_status)
 *   $0     → 쉘 이름, $1~$9 → 빈 문자열
 *   $NAME  → getenv("NAME"), 없으면 빈 문자열
 *   $ 뒤에 이름이 없으면 '$' 글자 그대로
 */
static int expand_variable(const char **pp, Word *w)
{
    const char *p = *pp + 1; /* '$' 다음 */
    char        name[MAX_LINE];
    size_t      n = 0;
    const char *value;

    if (*p == '?') {
        char num[16];
        snprintf(num, sizeof(num), "%d", g_last_status);
        *pp = p + 1;
        return word_lits(w, num);
    }

    if (isdigit((unsigned char)*p)) {      /* $0 = 쉘 이름, $1~$9 = 위치 인자(없으므로 빈 문자열) */
        *pp = p + 1;
        return *p == '0' ? word_lits(w, SHELL_NAME) : 0;
    }

    if (!(isalpha((unsigned char)*p) || *p == '_')) {
        *pp = p;
        return word_lit(w, '$');
    }

    while ((isalnum((unsigned char)*p) || *p == '_') && n < sizeof(name) - 1)
        name[n++] = *p++;
    name[n] = '\0';
    *pp = p;

    value = getenv(name);
    return value ? word_lits(w, value) : 0;
}

/*
 * 와일드카드 확장 (glob: <glob.h>)
 *   "*.txt" → 현재 디렉터리에서 일치하는 파일 이름들(알파벳 순)을 각각 WORD 토큰으로 추가한다.
 *   일치하는 파일이 없으면 bash처럼 원래 글자("*.txt") 그대로 둔다.
 *   리다이렉션 대상(> *.txt)은 일치하는 파일이 하나일 때만 허용한다.
 * 반환값: 추가한 뒤의 토큰 개수, 오류면 -1
 */
static int add_word_tokens(Token *toks, int n, Word *w)
{
    glob_t g;
    int    after_redir = n > 0 && toks[n - 1].type >= TOK_IN && toks[n - 1].type <= TOK_ERR;

    if (w->has_glob && glob(w->pat.buf, 0, NULL, &g) == 0) {
        if (after_redir && g.gl_pathc > 1) {
            shell_error("%s: ambiguous redirect", w->lit.buf);
            globfree(&g);
            return -1;
        }
        for (size_t i = 0; i < g.gl_pathc; i++) {
            char *name;
            if (n >= MAX_TOKENS - 1) {
                shell_error("too many tokens (wildcard matched too many files)");
                globfree(&g);
                return -1;
            }
            if ((name = strdup(g.gl_pathv[i])) == NULL) {
                shell_perror("strdup");
                globfree(&g);
                return -1;
            }
            toks[n++] = (Token){ TOK_WORD, name, 0, 0 };
        }
        globfree(&g);
        return n;
    }

    /* 와일드카드가 없거나 일치하는 파일이 없으면 글자 그대로 */
    toks[n++] = (Token){ TOK_WORD, w->lit.buf, 0, 0 };
    w->lit.buf = NULL;                             /* 소유권을 토큰으로 옮김 */
    return n;
}

/*
 * line을 토큰 배열로 나눈다. 마지막 토큰은 항상 TOK_END.
 * 반환값: 토큰 개수(TOK_END 제외), 오류면 -1
 */
static int tokenize(const char *line, Token *toks)
{
    const char *p = line;
    const char *tstart;
    int         n = 0, first;

    for (;;) {
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p == '\0')
            break;

        if (n >= MAX_TOKENS - 1) {
            shell_error("too many tokens");
            goto fail;
        }
        first = n;
        tstart = p;

        /* ---- 연산자 (두 글자짜리를 먼저 확인) ---- */
        if (p[0] == '2' && p[1] == '>') { toks[n++] = (Token){ TOK_ERR,    NULL, 0, 0 }; p += 2; goto next; }
        if (p[0] == '>' && p[1] == '>') { toks[n++] = (Token){ TOK_APPEND, NULL, 0, 0 }; p += 2; goto next; }
        if (p[0] == '&' && p[1] == '&') { toks[n++] = (Token){ TOK_AND,    NULL, 0, 0 }; p += 2; goto next; }
        if (p[0] == '|' && p[1] == '|') { toks[n++] = (Token){ TOK_OR,     NULL, 0, 0 }; p += 2; goto next; }
        if (*p == '>') { toks[n++] = (Token){ TOK_OUT,  NULL, 0, 0 }; p++; goto next; }
        if (*p == '<') { toks[n++] = (Token){ TOK_IN,   NULL, 0, 0 }; p++; goto next; }
        if (*p == '|') { toks[n++] = (Token){ TOK_PIPE, NULL, 0, 0 }; p++; goto next; }
        if (*p == '&') { toks[n++] = (Token){ TOK_BG,   NULL, 0, 0 }; p++; goto next; }
        if (*p == ';') { toks[n++] = (Token){ TOK_SEMI, NULL, 0, 0 }; p++; goto next; }

        /* ---- 단어: 공백이나 (따옴표 밖의) 연산자가 나올 때까지 ---- */
        Word        w = { { NULL, 0, 0 }, { NULL, 0, 0 }, 0 };
        int         quoted = 0; /* 따옴표가 한 번이라도 있었으면 빈 문자열도 인자로 인정 ("") */
        const char *wstart = p; /* 오류 메시지용 원래 단어 시작 위치 */

        if (p[0] == '~' && (p[1] == '\0' || p[1] == '/' || p[1] == ' ' || p[1] == '\t')) {
            const char *home = getenv("HOME");     /* ~ → $HOME */
            if (word_lits(&w, home ? home : "~") < 0)
                goto fail_word;
            p++;
        }

        while (*p != '\0' && *p != ' ' && *p != '\t' && !is_operator_char(*p)) {
            if (*p == '\'') {                      /* '...' : 안의 내용을 그대로 */
                const char *end = strchr(p + 1, '\'');
                if (end == NULL) {
                    shell_error("syntax error: unclosed quote '''");
                    goto fail_word;
                }
                quoted = 1;
                for (p++; p < end; p++)
                    if (word_lit(&w, *p) < 0)
                        goto fail_word;
                p++;                               /* 닫는 ' 건너뛰기 */
            } else if (*p == '"') {                /* "..." : $VAR만 치환 */
                quoted = 1;
                p++;
                while (*p != '"') {
                    if (*p == '\0') {
                        shell_error("syntax error: unclosed quote '\"'");
                        goto fail_word;
                    }
                    if (*p == '\\' && (p[1] == '"' || p[1] == '\\' || p[1] == '$')) {
                        p++;                       /* "..." 안의 \" \\ \$ 는 그 글자 자체 */
                        if (word_lit(&w, *p++) < 0)
                            goto fail_word;
                    } else if (*p == '$') {
                        if (expand_variable(&p, &w) < 0)
                            goto fail_word;
                    } else if (word_lit(&w, *p++) < 0) {
                        goto fail_word;
                    }
                }
                p++;                               /* 닫는 " 건너뛰기 */
            } else if (*p == '\\' && p[1] != '\0') { /* 따옴표 밖의 \x : x를 글자 그대로 (공백, 연산자 포함) */
                quoted = 1;
                p++;
                if (word_lit(&w, *p++) < 0)
                    goto fail_word;
            } else if (*p == '$') {                /* 따옴표 밖의 $VAR */
                if (expand_variable(&p, &w) < 0)
                    goto fail_word;
            } else {                               /* 일반 글자 (* ? [ 는 와일드카드) */
                if (word_raw(&w, *p++) < 0)
                    goto fail_word;
            }
        }

        if (w.lit.len == 0 && !quoted) {
            /* $UNDEFINED처럼 치환 결과가 비면 단어 자체가 없어진다 (bash와 동일) */
            word_free(&w);
            if (n > 0 && toks[n - 1].type >= TOK_IN && toks[n - 1].type <= TOK_ERR) {
                /* "echo hi > $NOPE" : 파일 이름이 사라졌으므로 bash처럼 알려 준다 */
                shell_error("%.*s: ambiguous redirect", (int)(p - wstart), wstart);
                goto fail;
            }
            goto next;
        }
        if (w.lit.buf == NULL) {                   /* "" → 빈 문자열 인자 하나 */
            if ((w.lit.buf = strdup("")) == NULL) {
                shell_perror("strdup");
                goto fail_word;
            }
        }

        int r = add_word_tokens(toks, n, &w);
        word_free(&w);
        if (r < 0)
            goto fail;
        n = r;

    next:                                          /* 이번에 만든 토큰들의 원래 위치 기록 */
        for (int i = first; i < n; i++) {
            toks[i].start = (int)(tstart - line);
            toks[i].end   = (int)(p - line);
        }
        continue;

    fail_word:
        word_free(&w);
        goto fail;
    }

    toks[n] = (Token){ TOK_END, NULL, 0, 0 };
    return n;

fail:
    free_tokens(toks, n);
    return -1;
}

/* ======================================================================
 * 2단계: LL(1) 재귀 하강 파서
 * ====================================================================== */

typedef struct {
    Token *toks; /* 토큰 배열 (TOK_END로 끝남) */
    int    pos;  /* 다음에 볼 토큰 위치        */
} Parser;

static Token *peek(Parser *ps)    { return &ps->toks[ps->pos]; }
static Token *advance(Parser *ps) { return &ps->toks[ps->pos++]; }

static int syntax_error(Token *t)
{
    shell_error("syntax error near unexpected token '%s'", token_name(t));
    return -1;
}

static int is_redir(TokenType t)
{
    return t == TOK_IN || t == TOK_OUT || t == TOK_APPEND || t == TOK_ERR;
}

/* 토큰의 문자열 소유권을 Command로 옮긴다 (토큰 쪽은 NULL이 되어 두 번 free되지 않음) */
static char *take_text(Token *t)
{
    char *s = t->text;
    t->text = NULL;
    return s;
}

/* redir → ( '<' | '>' | '>>' | '2>' ) WORD */
static int parse_redir(Parser *ps, Command *cur)
{
    Token *op = advance(ps);
    Token *file = peek(ps);
    char **target;

    if (file->type != TOK_WORD)            /* 연산자 뒤에 파일 이름이 없음: "ls >" */
        return syntax_error(file);
    advance(ps);

    switch (op->type) {
    case TOK_IN:     target = &cur->input_file;  break;
    case TOK_ERR:    target = &cur->error_file;  break;
    case TOK_APPEND: target = &cur->output_file; cur->append = 1; break;
    default:         target = &cur->output_file; cur->append = 0; break;
    }

    free(*target);                         /* 같은 종류가 또 나오면 마지막 것이 적용 */
    *target = take_text(file);
    return 0;
}

/* item → WORD | redir */
static int parse_item(Parser *ps, Command *cur)
{
    Token *t = peek(ps);

    if (is_redir(t->type))
        return parse_redir(ps, cur);

    if (cur->argc >= MAX_ARGS) {
        shell_error("too many arguments (max %d)", MAX_ARGS);
        return -1;
    }
    cur->argv[cur->argc++] = take_text(advance(ps));
    cur->argv[cur->argc] = NULL;
    return 0;
}

/* command → item item*   (WORD가 최소 하나) */
static int parse_command(Parser *ps, Command *cur)
{
    while (peek(ps)->type == TOK_WORD || is_redir(peek(ps)->type))
        if (parse_item(ps, cur) < 0)
            return -1;

    if (cur->argc == 0)                    /* "| ls", "ls | | wc", "> out" */
        return syntax_error(peek(ps));
    return 0;
}

/* pipeline → command ( '|' command )* */
static int parse_pipeline(Parser *ps, Pipeline *p)
{
    for (;;) {
        if (p->command_count >= MAX_COMMANDS) {
            shell_error("too many commands in pipeline (max %d)", MAX_COMMANDS);
            return -1;
        }
        /* 실패해도 해제할 수 있도록 먼저 개수를 늘린다 */
        Command *cur = &p->commands[p->command_count++];
        if (parse_command(ps, cur) < 0)
            return -1;

        if (peek(ps)->type != TOK_PIPE)
            return 0;
        advance(ps);                       /* '|' 소비 후 다음 command */
    }
}

/* line → pipeline bg_opt END */
int parse_line(char *line, Pipeline *p)
{
    Token  toks[MAX_TOKENS];
    Parser ps = { toks, 0 };
    int    ntok;

    memset(p, 0, sizeof(*p));

    ntok = tokenize(line, toks);
    if (ntok < 0)
        return -1;
    if (ntok == 0)                         /* 빈 줄 */
        return 0;

    if (parse_pipeline(&ps, p) < 0)
        goto fail;

    if (peek(&ps)->type == TOK_BG) {       /* bg_opt */
        advance(&ps);
        p->background = 1;
    }

    if (peek(&ps)->type != TOK_END) {      /* "ls & pwd" 처럼 남은 토큰이 있음 */
        syntax_error(peek(&ps));
        goto fail;
    }

    free_tokens(toks, ntok);
    return 0;

fail:
    free_tokens(toks, ntok);
    free_pipeline(p);
    return -1;
}

/* ======================================================================
 * 명령 목록: list → pipeline ( sep pipeline )* [ ';' | '&' ]
 *            sep  → ';' | '&' | '&&' | '||'
 * ====================================================================== */

static int is_list_sep(TokenType t)
{
    return t == TOK_SEMI || t == TOK_AND || t == TOK_OR || t == TOK_BG;
}

int parse_list(char *line, CommandList *list)
{
    Token        toks[MAX_TOKENS];
    int          ntok, i = 0;
    RunCondition cond = RUN_ALWAYS;

    memset(list, 0, sizeof(*list));
    ntok = tokenize(line, toks);
    if (ntok < 0)
        return -1;

    while (i < ntok) {
        int first = i;

        while (i < ntok && !is_list_sep(toks[i].type))
            i++;                                   /* 파이프라인 하나의 토큰들 [first, i) */

        if (i == first) {                          /* "; ls", "ls && && pwd", "&" */
            syntax_error(&toks[i]);
            goto fail;
        }
        if (list->count >= MAX_PIPELINES) {
            shell_error("too many commands in list (max %d)", MAX_PIPELINES);
            goto fail;
        }

        /* 원문에서 이 파이프라인 부분을 잘라 둔다. '&'는 parse_line이 background로 처리하도록 포함 */
        int start = toks[first].start;
        int end   = (i < ntok && toks[i].type == TOK_BG) ? toks[i].end : toks[i - 1].end;
        ListItem *item = &list->items[list->count++];
        snprintf(item->text, sizeof(item->text), "%.*s", end - start, line + start);
        item->cond = cond;

        if (i == ntok)
            break;
        TokenType sep = toks[i++].type;            /* 구분자 소비 */
        cond = sep == TOK_AND ? RUN_IF_SUCCESS : sep == TOK_OR ? RUN_IF_FAILURE : RUN_ALWAYS;
        if (i == ntok && (sep == TOK_AND || sep == TOK_OR)) {
            syntax_error(&toks[i]);                /* "ls &&" : 뒤 명령이 없음 → 'newline' */
            goto fail;
        }
    }
    free_tokens(toks, ntok);

    /* 각 파이프라인의 문법도 미리 검사한다 (실행 도중에 오류를 발견하지 않도록) */
    for (int k = 0; k < list->count; k++) {
        Pipeline p;
        if (parse_line(list->items[k].text, &p) < 0)
            return -1;
        free_pipeline(&p);
    }
    return 0;

fail:
    free_tokens(toks, ntok);
    return -1;
}

/* ======================================================================
 * 메모리 해제와 디버그 출력
 * ====================================================================== */

void free_pipeline(Pipeline *p)
{
    for (int i = 0; i < p->command_count; i++) {
        Command *cmd = &p->commands[i];
        for (int j = 0; j < cmd->argc; j++)
            free(cmd->argv[j]);
        free(cmd->input_file);
        free(cmd->output_file);
        free(cmd->error_file);
    }
    memset(p, 0, sizeof(*p));
}

void print_pipeline(const Pipeline *p)
{
    printf("command_count=%d background=%d\n", p->command_count, p->background);
    for (int i = 0; i < p->command_count; i++) {
        const Command *cmd = &p->commands[i];
        printf("  [%d] argc=%d argv=", i, cmd->argc);
        for (int j = 0; j < cmd->argc; j++)
            printf("%s\"%s\"", j ? "," : "", cmd->argv[j]);
        if (cmd->input_file)  printf(" <%s",  cmd->input_file);
        if (cmd->output_file) printf(" %s%s", cmd->append ? ">>" : ">", cmd->output_file);
        if (cmd->error_file)  printf(" 2>%s", cmd->error_file);
        printf("\n");
    }
}
