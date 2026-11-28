/* complete.h - Tab 자동 완성 후보 찾기 [A] */
#ifndef COMPLETE_H
#define COMPLETE_H

#include <stddef.h>

#define COMPLETE_MAX 2000 /* 후보 최대 개수 */

/*
 * line[0..cursor) 에서 커서 바로 앞의 단어를 완성할 후보를 찾는다.
 *
 *   명령 위치(줄 처음, | ; & && || 다음)  → 내장 명령어 + PATH의 실행 파일
 *   그 밖의 위치 또는 '/'가 들어간 단어    → 파일과 디렉터리 (opendir, readdir)
 *
 * *word_start : 바꿀 단어가 시작하는 위치 (line 기준)
 * *out        : 후보 문자열 배열 (정렬, 중복 제거). 디렉터리는 끝에 '/'가 붙는다.
 *               후보는 단어 전체("src/main.c")이며 공백 같은 특수 문자는 아직 이스케이프하지 않았다.
 * 반환값      : 후보 개수 (0이면 *out은 NULL). complete_free()로 해제한다.
 */
int complete_find(const char *line, size_t cursor, size_t *word_start, char ***out);

void complete_free(char **cands, int n);

/* 후보들의 공통 앞부분 길이 (바이트) */
size_t complete_common_len(char **cands, int n);

#endif
