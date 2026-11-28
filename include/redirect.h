/* redirect.h - 리다이렉션 함수 선언 [C] (F13~F15, F19) */
#ifndef REDIRECT_H
#define REDIRECT_H

#include "shell.h"

/*
 * cmd의 input_file / output_file / error_file을 open()해서 dup2()로 0, 1, 2번에 연결한다.
 * 자식에서 exec 직전에 호출한다. (단독 내장 명령어는 부모에서 호출 후 B가 복원)
 *   <   open(O_RDONLY)                     → dup2(fd, STDIN_FILENO)
 *   >   open(O_WRONLY|O_CREAT|O_TRUNC,  0644) → dup2(fd, STDOUT_FILENO)
 *   >>  open(O_WRONLY|O_CREAT|O_APPEND, 0644) → dup2(fd, STDOUT_FILENO)
 *   2>  open(O_WRONLY|O_CREAT|O_TRUNC,  0644) → dup2(fd, STDERR_FILENO)
 * 반환값: 0 = 성공, -1 = 실패 (shell_perror로 메시지 출력)
 */
int apply_redirection(Command *cmd);

#endif
