#ifndef EXPLORER_H
#define EXPLORER_H
#include <stddef.h>
/* 부모 UI는 종료 상태를 반환하고, 내부 쉘은 -1을 반환한다. */
int explorer_start(void);
void explorer_refresh(void);
/* 일반 출력(1) / 명령어 편집(0). 일반 쉘 모드에서는 아무 일도 하지 않는다. */
void explorer_word_wrap(int enabled);
#endif
