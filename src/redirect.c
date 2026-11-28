#include "redirect.h"
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>

/* 파일을 열어 대상 표준 파일 디스크립터에 연결한다. */
static int redirect_file(const char *path, int flags, int target)
{
    int fd = open(path, flags, 0644);
    if (fd < 0) { shell_perror(path); return -1; }
    /* 이미 대상 번호로 열린 경우에는 닫지 않는다. */
    if (fd == target) return 0;
    if (dup2(fd, target) < 0) {
        shell_perror("dup2");
        if (close(fd) < 0) shell_perror("close");
        return -1;
    }
    if (close(fd) < 0) { shell_perror("close"); return -1; }
    return 0;
}

int apply_redirection(Command *cmd)
{
    if (!cmd) { errno = EINVAL; shell_perror("redirection"); return -1; }
    /* 입력 파일을 표준 입력에 연결한다. */
    if (cmd->input_file && redirect_file(cmd->input_file, O_RDONLY, STDIN_FILENO) < 0)
        return -1;
    /* append 여부에 따라 기존 내용 유지 또는 삭제. */
    if (cmd->output_file && redirect_file(cmd->output_file,
        O_WRONLY | O_CREAT | (cmd->append ? O_APPEND : O_TRUNC), STDOUT_FILENO) < 0)
        return -1;
    /* 표준 오류를 별도의 파일에 연결한다. */
    if (cmd->error_file && redirect_file(cmd->error_file,
        O_WRONLY | O_CREAT | O_TRUNC, STDERR_FILENO) < 0)
        return -1;
    return 0;
}
