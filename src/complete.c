/*
 * complete.c - Tab 자동 완성 후보 찾기 [A]
 *
 *   "ca"       → 명령 위치: 내장 명령어와 PATH 디렉터리에서 "ca"로 시작하는 실행 파일 (cat, cal ...)
 *   "ls sr"    → 인자 위치: 현재 디렉터리에서 "sr"로 시작하는 파일 (src/)
 *   "cat src/m"→ 'src' 디렉터리에서 "m"으로 시작하는 파일 (src/main.c)
 *
 * 디렉터리 읽기: opendir / readdir / closedir, 파일 종류: stat (lecture3)
 */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#include "shell.h"
#include "builtin.h"
#include "complete.h"

/* 단어를 끊는 글자 (따옴표는 단순화를 위해 고려하지 않는다) */
static int is_break(char c)
{
    return c == ' ' || c == '\t' || c == '|' || c == '<' || c == '>' || c == '&' || c == ';';
}

typedef struct {
    char **v;
    int    n;
} List;

static void list_add(List *l, const char *s)
{
    if (l->n >= COMPLETE_MAX)
        return;
    char *copy = strdup(s);
    if (copy == NULL)
        return;
    char **nv = realloc(l->v, sizeof(char *) * (size_t)(l->n + 1));
    if (nv == NULL) {
        free(copy);
        return;
    }
    l->v = nv;
    l->v[l->n++] = copy;
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* 정렬 후 중복 제거 (PATH의 여러 디렉터리에 같은 이름이 있을 수 있다) */
static void list_sort_unique(List *l)
{
    int k = 0;

    if (l->n == 0)
        return;
    qsort(l->v, (size_t)l->n, sizeof(char *), cmp_str);
    for (int i = 1; i < l->n; i++) {
        if (strcmp(l->v[i], l->v[k]) == 0)
            free(l->v[i]);
        else
            l->v[++k] = l->v[i];
    }
    l->n = k + 1;
}

/* 명령 위치 후보: 내장 명령어 + PATH의 실행 파일 */
static void find_commands(const char *prefix, List *l)
{
    size_t      plen = strlen(prefix);
    const char *path = getenv("PATH");
    char       *copy, *dir, *save = NULL;

    for (int i = 0; builtin_name(i) != NULL; i++)
        if (strncmp(builtin_name(i), prefix, plen) == 0)
            list_add(l, builtin_name(i));

    if (path == NULL || (copy = strdup(path)) == NULL)
        return;

    for (dir = strtok_r(copy, ":", &save); dir != NULL; dir = strtok_r(NULL, ":", &save)) {
        DIR           *dp = opendir(*dir ? dir : ".");
        struct dirent *e;

        if (dp == NULL)
            continue;                              /* 없는 PATH 디렉터리는 건너뜀 */
        while ((e = readdir(dp)) != NULL) {
            char        full[4096 + 512];
            struct stat st;

            if (e->d_name[0] == '.' || strncmp(e->d_name, prefix, plen) != 0)
                continue;
            snprintf(full, sizeof(full), "%s/%s", dir, e->d_name);
            if (stat(full, &st) == 0 && S_ISREG(st.st_mode) && access(full, X_OK) == 0)
                list_add(l, e->d_name);
        }
        closedir(dp);
    }
    free(copy);
}

/* 파일 후보: word = "dir/part" 이면 dir 안에서 part로 시작하는 이름 */
static void find_files(const char *word, List *l)
{
    const char    *slash = strrchr(word, '/');
    char           dir[4096];
    const char    *base;
    size_t         dlen, blen;
    DIR           *dp;
    struct dirent *e;

    if (slash) {
        dlen = (size_t)(slash - word) + 1;         /* '/'까지 포함: "src/" */
        if (dlen >= sizeof(dir))
            return;
        memcpy(dir, word, dlen);
        dir[dlen] = '\0';
        base = slash + 1;
    } else {
        dlen = 0;
        dir[0] = '\0';
        base = word;
    }
    blen = strlen(base);

    /* "~/" 로 시작하면 $HOME 기준으로 찾되, 후보에는 입력한 모양(~/...)을 유지한다 */
    char opendir_path[4096];
    const char *home = getenv("HOME");
    if (dlen >= 2 && dir[0] == '~' && dir[1] == '/' && home)
        snprintf(opendir_path, sizeof(opendir_path), "%s%s", home, dir + 1);
    else
        snprintf(opendir_path, sizeof(opendir_path), "%s", dlen ? dir : ".");

    if ((dp = opendir(opendir_path)) == NULL)
        return;
    while ((e = readdir(dp)) != NULL) {
        char        cand[4096 + 512], full[4096 + 512];
        struct stat st;

        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (e->d_name[0] == '.' && base[0] != '.')
            continue;                              /* 숨김 파일은 '.'을 입력했을 때만 */
        if (strncmp(e->d_name, base, blen) != 0)
            continue;

        if (snprintf(full, sizeof(full), "%s/%s", opendir_path, e->d_name) >= (int)sizeof(full))
            continue;
        int is_dir = stat(full, &st) == 0 && S_ISDIR(st.st_mode);
        if (snprintf(cand, sizeof(cand), "%s%s%s", dir, e->d_name, is_dir ? "/" : "") >= (int)sizeof(cand))
            continue;
        list_add(l, cand);
    }
    closedir(dp);
}

int complete_find(const char *line, size_t cursor, size_t *word_start, char ***out)
{
    size_t start = cursor;
    char   word[MAX_LINE];
    size_t wn = 0;
    List   l = { NULL, 0 };
    int    command_pos;

    /* 커서 앞의 단어 시작 찾기 ("a\ b"처럼 \로 막은 공백은 단어의 일부) */
    while (start > 0 && !(is_break(line[start - 1]) && !(start >= 2 && line[start - 2] == '\\')))
        start--;
    *word_start = start;

    /* 단어에서 \ 이스케이프를 풀어 실제 이름으로 만든다 */
    for (size_t i = start; i < cursor && wn < sizeof(word) - 1; i++) {
        if (line[i] == '\\' && i + 1 < cursor)
            i++;
        word[wn++] = line[i];
    }
    word[wn] = '\0';

    /* 단어 앞이 줄 처음이거나 | ; & 이면 명령 위치 */
    size_t k = start;
    while (k > 0 && (line[k - 1] == ' ' || line[k - 1] == '\t'))
        k--;
    command_pos = (k == 0 || line[k - 1] == '|' || line[k - 1] == ';' || line[k - 1] == '&');

    if (command_pos && strchr(word, '/') == NULL)
        find_commands(word, &l);
    else
        find_files(word, &l);

    list_sort_unique(&l);
    *out = l.v;
    return l.n;
}

void complete_free(char **cands, int n)
{
    for (int i = 0; i < n; i++)
        free(cands[i]);
    free(cands);
}

size_t complete_common_len(char **cands, int n)
{
    size_t len;

    if (n == 0)
        return 0;
    len = strlen(cands[0]);
    for (int i = 1; i < n; i++) {
        size_t j = 0;
        while (j < len && cands[i][j] == cands[0][j])
            j++;
        len = j;
    }
    /* 한글 같은 UTF-8 글자 중간에서 끊지 않도록 글자 경계까지 되돌린다 */
    while (len > 0 && len < strlen(cands[0]) && ((unsigned char)cands[0][len] & 0xC0) == 0x80)
        len--;
    return len;
}
