/* history.h - [C] 명령어 기록 (F18) */
#ifndef HISTORY_H
#define HISTORY_H

#define HISTORY_MAX  500
#define HISTORY_FILE ".choco_history" /* $HOME 아래에 저장 */

/* 시작할 때 $HOME/.choco_history를 open/read로 불러온다. */
void history_init(void);

/* 빈 줄이 아니면 기록에 추가한다. */
void history_add(const char *line);

/* 내장 명령어 history: "  1  ls -l" 형식으로 출력 */
int  builtin_history(char **argv);

/* 종료할 때 기록을 파일에 write로 저장한다. */
void history_save(void);

#endif
