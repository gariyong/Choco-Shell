/* error.c - 공통 오류 출력 (F21) */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "shell.h"

void shell_perror(const char *what)
{
    fprintf(stderr, "%s: %s: %s\n", SHELL_NAME, what, strerror(errno));
}

void shell_error(const char *fmt, ...)
{
    va_list ap;

    fprintf(stderr, "%s: ", SHELL_NAME);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fprintf(stderr, "\n");
}
