/* pipeline.h - 파이프 함수 선언 [C] (F16, F17)
 * 파이프는 fork 이전에 만들고, 연결은 자식에서 exec 이전에 한다. */
#ifndef PIPELINE_H
#define PIPELINE_H

#include "shell.h"

/* command_count - 1 개의 파이프를 pipe()로 만든다. 0 = 성공, -1 = 실패 */
int  setup_pipes(Pipeline *p, int pipes[][2]);

/* 자식(index번 명령)에서 호출. count는 명령 개수.
 *   index > 0         → dup2(pipes[index-1][0], STDIN_FILENO)
 *   index < count - 1 → dup2(pipes[index][1],   STDOUT_FILENO)
 * 그 뒤 모든 파이프 fd를 닫는다. 0 = 성공, -1 = 실패 */
int  connect_pipes(int pipes[][2], int index, int count);

/* 부모에서 fork를 모두 마친 뒤 호출. count는 명령 개수.
 * 안 닫으면 읽는 쪽이 EOF를 받지 못해 멈춘다. */
void close_pipes(int pipes[][2], int count);

#endif
