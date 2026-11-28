/* A/B 모듈 없이 C의 공개 API를 검증한다. */
#include "shell.h"
#include "pipeline.h"
#include "redirect.h"
#include "history.h"
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
void shell_perror(const char *s) { perror(s); }
void shell_error(const char *s, ...) { va_list ap; va_start(ap,s); vfprintf(stderr,s,ap); va_end(ap); }
int main(void) {
    Pipeline p = {.command_count=3}; int fds[MAX_COMMANDS-1][2];
    assert(setup_pipes(&p,fds)==0);
    int in=dup(0), out=dup(1); assert(in>=0 && out>=0);
    int old=fds[0][0]; assert(connect_pipes(fds,1,3)==0);
    assert(fcntl(old,F_GETFD)==-1);
    assert(dup2(in,0)==0 && dup2(out,1)==1); assert(close(in)==0 && close(out)==0);
    Command c={.output_file="unit.txt"}; out=dup(1); assert(out>=0);
    assert(apply_redirection(&c)==0); assert(write(1,"hello\n",6)==6);
    assert(dup2(out,1)==1 && close(out)==0);
    FILE *fp=fopen("unit.txt","r"); char buf[32]; assert(fp && fgets(buf,sizeof buf,fp) && !strcmp(buf,"hello\n")); assert(fclose(fp)==0);
    load_history(); add_history("echo unit"); print_history(); save_history();
    puts("C UNIT PASS"); return 0;
}
