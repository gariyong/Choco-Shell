#ifndef EXPLORER_H
#define EXPLORER_H
#include <stddef.h>
/* 부모 UI는 종료 상태를 반환하고, 내부 쉘은 -1을 반환한다. */
int explorer_start(void);
void explorer_refresh(void);
#endif
