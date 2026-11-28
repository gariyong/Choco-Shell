/* redirect.h - [C] 입출력 리다이렉션과 파이프 (F13~F17, F19) */
#ifndef REDIRECT_H
#define REDIRECT_H

#include "command.h"

/*
 * cmd의 infile/outfile/errfile을 열고 dup2()로 0, 1, 2번에 연결한다.
 * fork 후 자식에서 exec 직전에 호출한다. (단독 내장 명령어는 부모에서도 호출)
 *   <   : open(infile, O_RDONLY)                          → dup2(fd, STDIN_FILENO)
 *   >   : open(outfile, O_WRONLY|O_CREAT|O_TRUNC,  0644)  → dup2(fd, STDOUT_FILENO)
 *   >>  : open(outfile, O_WRONLY|O_CREAT|O_APPEND, 0644)  → dup2(fd, STDOUT_FILENO)
 *   2>  : open(errfile, O_WRONLY|O_CREAT|O_TRUNC,  0644)  → dup2(fd, STDERR_FILENO)
 * 반환값: 0 = 성공, -1 = 파일 열기 실패 (오류 메시지 출력 후)
 */
int apply_redirections(const command_t *cmd);

/* n개의 명령을 잇기 위한 n-1개의 파이프를 pipe()로 만든다. 0 = 성공, -1 = 실패 */
int create_pipes(int pipes[][2], int ncmds);

/* 자식(명령 idx)에서 호출: 앞 파이프의 읽기 끝을 stdin, 뒤 파이프의 쓰기 끝을 stdout에
 * dup2()로 연결하고, 모든 파이프 fd를 닫는다. */
void connect_pipes(int pipes[][2], int ncmds, int idx);

/* 부모에서 호출: 모든 파이프 fd를 닫는다. (안 닫으면 읽는 쪽이 EOF를 못 받아 멈춘다) */
void close_pipes(int pipes[][2], int ncmds);

#endif
