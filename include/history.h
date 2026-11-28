/* history.h - 기록 관리 함수 선언 [C] (F18) */
#ifndef HISTORY_H
#define HISTORY_H

#define HISTORY_MAX  500
#define HISTORY_FILE ".minishell_history" /* $HOME 아래 */

/* 원본 명령어 기록 (빈 줄은 무시) */
void add_history(const char *line);

/* 기록 출력 (history 내장 명령어): "    1  ls -l" */
void print_history(void);

/* 시작 시 파일에서 불러오기 / 종료 시 파일에 저장 (open, read, write) */
void load_history(void);
void save_history(void);

#endif
