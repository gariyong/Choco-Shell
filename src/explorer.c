/* ANSI + POSIX PTY: 기존 쉘을 왼쪽 가상 터미널에 격리하고 오른쪽 목록을 그린다. */
#ifndef __sun   /* Solaris 11.3은 700을 모른다. Solaris는 __EXTENSIONS__로 모두 보인다. */
#define _XOPEN_SOURCE 700
#endif
#include "explorer.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#include <locale.h>
#include <wchar.h>
#include <limits.h>
#ifdef __sun
#include <stropts.h>   /* Solaris PTY: 슬레이브에 터미널 모듈을 직접 올려야 한다 */
#endif

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
#define MAX_SIDE 4096
#define ESC "\033"
static int notify_fd = -1;
static volatile sig_atomic_t quit, resized;
static struct termios saved;
static int raw_active;
static void on_stop(int s) { quit = s; }
static void on_resize(int s) { (void)s; resized = 1; }
/* signal()은 Solaris(System V)에서 한 번 불리면 기본 동작으로 돌아가서 두 번째 창 크기 변경부터 무시된다.
 * sigaction은 어느 시스템에서나 핸들러가 계속 남는다. SA_RESTART를 빼야 poll()이 바로 깨어난다. */
static void catch_signal(int sig, void (*handler)(int)) {
    struct sigaction sa; memset(&sa,0,sizeof sa); sa.sa_handler=handler; sigemptyset(&sa.sa_mask); sigaction(sig,&sa,NULL);
}
static void restore(void) {
    if (raw_active) { tcsetattr(0,TCSANOW,&saved); fputs(ESC "[0m" ESC "[?25h" ESC "[?1049l",stdout); fflush(stdout); raw_active=0; }
}
static int write_all(int fd,const void *ptr,size_t len) {
    const char *p=ptr; while(len) { ssize_t n=write(fd,p,len); if(n<0 && errno==EINTR) continue; if(n<=0) return -1; p+=n; len-=(size_t)n; } return 0;
}
int explorer_active(void) { return notify_fd >= 0; }
void explorer_refresh(void) {
    if(notify_fd<0) return;
    char path[PATH_MAX]; if(!getcwd(path,sizeof path)) path[0]=0;
    /* NUL 구분: 공백이나 줄바꿈이 있는 경로도 전달 가능. */
    if(write_all(notify_fd,path,strlen(path)+1)<0) { close(notify_fd); notify_fd=-1; }
}

typedef struct { char *name; const char *icon; int dir, color; } Entry;
static int cmp(const void *a,const void *b) {
    const Entry *x=a,*y=b; if(x->dir!=y->dir) return y->dir-x->dir; return strcmp(x->name,y->name);
}
static int ext(const char *n,const char *s) { size_t a=strlen(n),b=strlen(s); return a>=b && !strcmp(n+a-b,s); }
static void classify(Entry *e,mode_t m) {
    const char *n=e->name; e->dir=S_ISDIR(m); e->color=37; e->icon="[F]";
    if(e->dir) {e->icon="[/]";e->color=36;}
    else if(S_ISLNK(m)) {e->icon="[L]";e->color=36;}
    else if(S_ISFIFO(m)) {e->icon="[P]";e->color=33;}
    else if(S_ISSOCK(m)) {e->icon="[S]";e->color=35;}
    else if(!S_ISREG(m)) {e->icon="[?]";e->color=33;}
    else if(ext(n,".c")||ext(n,".h")||ext(n,".cpp")||ext(n,".py")||ext(n,".java")||ext(n,".sh")) {e->icon="<C>";e->color=32;}
    else if(ext(n,".json")||ext(n,".conf")||ext(n,".ini")||!strcmp(n,"Makefile")) {e->icon="{ }";e->color=33;}
    else if(ext(n,".png")||ext(n,".jpg")||ext(n,".jpeg")||ext(n,".gif")||ext(n,".svg")) {e->icon="[I]";e->color=35;}
    else if(ext(n,".zip")||ext(n,".tar")||ext(n,".gz")||ext(n,".xz")) {e->icon="[Z]";e->color=33;}
    else if(m&0111) {e->icon="[>]";e->color=32;}
    else if(ext(n,".txt")||ext(n,".md")||ext(n,".pdf")) e->icon="[#]";
}
static Entry *entries; static size_t count; static int list_error, truncated;
static char cwd[PATH_MAX];
static void scan(void) {
    for(size_t i=0;i<count;i++) free(entries[i].name);
    free(entries); entries=NULL; count=0; list_error=0; truncated=0;
    DIR *d=cwd[0]?opendir(cwd):NULL; if(!d){list_error=1;return;}
    entries=calloc(MAX_SIDE,sizeof *entries); if(!entries){closedir(d);list_error=1;return;}
    struct dirent *de;
    for(;;) {
        errno=0; de=readdir(d); if(!de){if(errno)list_error=1;break;}
        if(!strcmp(de->d_name,".")||!strcmp(de->d_name,".."))continue;
        if(count==MAX_SIDE){truncated=1;break;}
        Entry *e=&entries[count]; e->name=strdup(de->d_name); if(!e->name){truncated=1;break;}
        struct stat st; classify(e,fstatat(dirfd(d),de->d_name,&st,AT_SYMLINK_NOFOLLOW)==0?st.st_mode:0); count++;
    }
    closedir(d); qsort(entries,count,sizeof *entries,cmp);
}
/* 기본 VT 화면 버퍼. UTF-8 글자는 한 셀에 저장하고 넓은 글자의 두 번째 셀은 표시하지 않는다. */
typedef struct { char s[5]; unsigned char wide; } Cell;
/* 입력 편집은 기존 터미널 좌표 규칙을 유지하고, 일반 출력만 단어 단위로 접는다. */
static int word_wrap=1, word_start=-1;
void explorer_word_wrap(int enabled) {
    if(notify_fd<0)return;
    int saved_errno=errno;
    const char *seq=enabled?ESC "[?9001h":ESC "[?9001l";
    (void)write_all(STDOUT_FILENO,seq,strlen(seq));
    errno=saved_errno;
}
static Cell *cells; static int rows,cols,x,y,sx,sy,wrap_pending,outer_cols,side;
static int state,params[16],np,priv; static char utf[5]; static int un,need;
static Cell *cell(int r,int c){return &cells[(size_t)r*cols+c];}
static void clear_row(int r,int a,int b){if(a<0)a=0;if(b>cols)b=cols;if(a<b)memset(cell(r,a),0,(size_t)(b-a)*sizeof(Cell));}
static void newline(void){word_start=-1;wrap_pending=0;if(y<rows-1)y++;else{memmove(cells,cells+cols,(size_t)(rows-1)*cols*sizeof(Cell));clear_row(rows-1,0,cols);}}
static void putglyph(const char *s,int width){
    int space=!strcmp(s," ");
    if(width>cols)return;
    if(wrap_pending||x+width>cols){
        /* 이미 그린 단어의 앞부분을 다음 줄로 옮긴다. PTY read 경계와 무관하며
         * 한글의 두 번째 셀도 함께 복사한다. 폭보다 긴 단어는 글자 단위로 접는다. */
        int end=wrap_pending?cols:x;
        int n=end-word_start;
        if(word_wrap&&!space&&word_start>0&&n>0&&n+width<=cols){
            Cell prefix[500];
            memcpy(prefix,cell(y,word_start),(size_t)n*sizeof(Cell));
            clear_row(y,word_start,end);
            x=0;newline();
            memcpy(cell(y,0),prefix,(size_t)n*sizeof(Cell));
            x=n;word_start=0;
        }else{x=0;newline();}
    }
    if(space||!word_wrap)word_start=-1;
    else if(word_start<0)word_start=x;
    if(cell(y,x)->wide && x>0)memset(cell(y,x-1),0,sizeof(Cell));
    if(x+1<cols && cell(y,x+1)->wide)memset(cell(y,x+1),0,sizeof(Cell));
    Cell *c=cell(y,x);memset(c,0,sizeof *c);memcpy(c->s,s,strlen(s)+1);
    if(width==2){Cell *t=cell(y,x+1);memset(t,0,sizeof *t);t->wide=1;}
    x+=width;if(x>=cols){x=cols-1;wrap_pending=1;}
}
static int clamp(int v,int hi){return v<0?0:v>hi?hi:v;}
static int arg(int i,int def){return i<np&&params[i]>0?params[i]:def;}
static void csi(unsigned char c){int a=arg(0,1);
    if(priv&&params[0]==9001&&(c=='h'||c=='l')){word_wrap=c=='h';word_start=-1;return;}
    if(c=='m')return; /* 색상 변경은 단어 경계가 아니다. */
    word_start=-1;wrap_pending=0;
    if(priv)return; /* 외부 프로그램의 화면 모드 변경은 실제 PuTTY에 전달하지 않는다. */
    switch(c){case 'A':y=clamp(y-a,rows-1);break;case 'B':y=clamp(y+a,rows-1);break;
    case 'C':x=clamp(x+a,cols-1);break;case 'D':x=clamp(x-a,cols-1);break;
    case 'E':y=clamp(y+a,rows-1);x=0;break;case 'F':y=clamp(y-a,rows-1);x=0;break;
    case 'G':x=clamp(a-1,cols-1);break;case 'd':y=clamp(a-1,rows-1);break;
    case 'H':case 'f':y=clamp(a-1,rows-1);x=clamp(arg(1,1)-1,cols-1);break;
    case 'K':if(params[0]==1)clear_row(y,0,x+1);else if(params[0]==2)clear_row(y,0,cols);else clear_row(y,x,cols);break;
    case 'J':if(params[0]==2||params[0]==3)memset(cells,0,(size_t)rows*cols*sizeof(Cell));else if(params[0]==1){for(int r=0;r<y;r++)clear_row(r,0,cols);clear_row(y,0,x+1);}else{clear_row(y,x,cols);for(int r=y+1;r<rows;r++)clear_row(r,0,cols);}break;
    case 's':sx=x;sy=y;break;case 'u':x=clamp(sx,cols-1);y=clamp(sy,rows-1);break;
    default:break;}
}
static void feed(unsigned char c){
    if(state==3){if(c==7)state=0;else if(c==27)state=4;return;}
    if(state==4){state=c=='\\'?0:3;return;}
    if(state==1){state=0;if(c=='['){state=2;np=1;priv=0;memset(params,0,sizeof params);}else if(c==']'||c=='P'||c=='_'||c=='^')state=3;else if(c=='7'){sx=x;sy=y;}else if(c=='8'){x=clamp(sx,cols-1);y=clamp(sy,rows-1);}return;}
    if(state==2){if(c>='0'&&c<='9'){if(params[np-1]<10000)params[np-1]=params[np-1]*10+c-'0';}else if(c==';'){if(np<16)np++;}else if(c=='?'||c=='>'||c=='!')priv=1;else if(c>=0x40&&c<=0x7e){csi(c);state=0;}else if(c==27)state=1;return;}
    if(un){if((c&0xc0)==0x80){utf[un++]=(char)c;if(un==need){utf[un]=0;wchar_t w;mbstate_t mb={0};int width=1;if(mbrtowc(&w,utf,(size_t)un,&mb)!=(size_t)-1){int z=wcwidth(w);if(z==2)width=2;}putglyph(utf,width);un=0;}return;}un=0;putglyph("?",1);}
    if(c==27){state=1;return;}if(c=='\r'){x=0;word_start=-1;wrap_pending=0;return;}if(c=='\n'){newline();return;}if(c=='\b'){word_start=-1;x=clamp(x-1,cols-1);wrap_pending=0;return;}if(c=='\t'){int next=(x/8+1)*8;while(x<next&&x<cols-1)putglyph(" ",1);return;}
    if(c<32||c==127)return;
    if(c<128){char s[2]={(char)c,0};putglyph(s,1);}else if(c>=0xc2&&c<=0xf4){utf[0]=(char)c;un=1;need=c<0xe0?2:c<0xf0?3:4;}else putglyph("?",1);
}
/* 오른쪽 패널 전용 글자 단위 줄바꿈. 기존 안전한 ASCII 표시를 유지한다. */
static size_t safe_slice(const char *s,int width){
    size_t n=0;
    while(n<(size_t)width && s[n]){
        unsigned char c=(unsigned char)s[n++];
        putchar(c>=32&&c<127?c:'?');
    }
    for(int i=(int)n;i<width;i++)putchar(' ');
    return n;
}
static void draw(void){
    const char *path=cwd[0]?cwd:"(cwd unavailable)";
    size_t path_len=strlen(path),path_pos=0,entry=0,name_pos=0;
    /* 제목, 요약, 파일 목록 한 행을 확보한다. */
    int path_rows=(int)((path_len+(size_t)side-1)/(size_t)side);
    if(path_rows>rows-3)path_rows=rows-3;
    int path_more=path_len>(size_t)path_rows*(size_t)side;
    fputs(ESC "[?25l",stdout);
    for(int r=0;r<rows;r++){
        printf(ESC "[%d;1H" ESC "[0m",r+1);
        for(int c=0;c<cols;c++){Cell *v=cell(r,c);if(!v->wide)fputs(v->s[0]?v->s:" ",stdout);}
        printf(ESC "[%d;%dH" ESC "[90m|" ESC "[0m",r+1,cols+1);
        if(r==0){fputs(ESC "[1;36m",stdout);safe_slice(" FILE EXPLORER",side);}
        else if(r<=path_rows){
            fputs(ESC "[90m",stdout);
            if(path_more&&r==path_rows){path_pos+=safe_slice(path+path_pos,side-3);fputs("...",stdout);}
            else path_pos+=safe_slice(path+path_pos,side);
        }
        else if(r==rows-1){
            char msg[64];snprintf(msg,sizeof msg," %zu entries%s",count,(truncated||entry<count)?" (more)":"");
            fputs(ESC "[90m",stdout);safe_slice(msg,side);
        }
        else if(list_error&&r==path_rows+1)safe_slice(" Cannot read directory",side);
        else if(entry<count){
            Entry *e=&entries[entry];
            if(name_pos==0)printf(ESC "[%dm %s " ESC "[0m",e->color,e->icon);
            else fputs("     ",stdout);
            name_pos+=safe_slice(e->name+name_pos,side-5);
            if(!e->name[name_pos]){entry++;name_pos=0;}
        }
        else safe_slice("",side);
    }
    printf(ESC "[0m" ESC "[%d;%dH" ESC "[?25h",y+1,x+1);fflush(stdout);
}
static int resize_screen(int master,struct winsize ws){
    int nr=ws.ws_row,oc=ws.ws_col; if(nr<6||oc<35)return -1; if(nr>250)nr=250;if(oc>500)oc=500;
    int ns=oc/3;if(ns<14)ns=14;int nc=oc-ns-2;
    Cell *newcells=calloc((size_t)nr*nc,sizeof *newcells);if(!newcells)return -1;
    for(int r=0;r<rows&&r<nr;r++)for(int c=0;c<cols&&c<nc;c++)newcells[(size_t)r*nc+c]=*cell(r,c);
    free(cells);cells=newcells;rows=nr;cols=nc;side=ns;outer_cols=oc;x=clamp(x,cols-1);y=clamp(y,rows-1);wrap_pending=0;word_start=-1;
    ws.ws_row=(unsigned short)rows;ws.ws_col=(unsigned short)cols;ioctl(master,TIOCSWINSZ,&ws);if(raw_active)fputs(ESC "[2J",stdout);return 0;
}
int explorer_start(void){
    struct winsize ws; if(!isatty(0)||!isatty(1)||!isatty(2)||ioctl(0,TIOCGWINSZ,&ws)<0||ws.ws_col<60||ws.ws_row<10)return -1;
    const char *term=getenv("TERM");if(!term||!strcmp(term,"dumb"))return -1;
    int master=posix_openpt(O_RDWR|O_NOCTTY);if(master<0)return -1;
    if(grantpt(master)<0||unlockpt(master)<0){close(master);return -1;}
    char *name=ptsname(master);if(!name){close(master);return -1;}char *slave=strdup(name);if(!slave){close(master);return -1;}
    int channel[2];if(pipe(channel)<0){free(slave);close(master);return -1;}
    if(tcgetattr(0,&saved)<0||resize_screen(master,ws)<0){free(slave);close(master);close(channel[0]);close(channel[1]);return -1;}
    pid_t child=fork();if(child<0){free(slave);close(master);close(channel[0]);close(channel[1]);free(cells);cells=NULL;return -1;}
    if(child==0){close(channel[0]);close(master);if(setsid()<0)_exit(125);int fd=open(slave,O_RDWR);free(slave);if(fd<0)_exit(125);
#ifdef __sun
        if(ioctl(fd,I_FIND,"ldterm")==0){(void)ioctl(fd,I_PUSH,"ptem");(void)ioctl(fd,I_PUSH,"ldterm");(void)ioctl(fd,I_PUSH,"ttcompat");}
#endif
#ifdef TIOCSCTTY
        (void)ioctl(fd,TIOCSCTTY,0);
#endif
        struct winsize inner=ws;inner.ws_row=(unsigned short)rows;inner.ws_col=(unsigned short)cols;ioctl(fd,TIOCSWINSZ,&inner);
        tcsetattr(fd,TCSANOW,&saved);for(int i=0;i<3;i++)if(dup2(fd,i)<0)_exit(125);if(fd>2)close(fd);
        notify_fd=channel[1];fcntl(notify_fd,F_SETFD,FD_CLOEXEC);setenv("TERM","vt100",1);free(cells);cells=NULL;return -1;
    }
    free(slave);close(channel[1]);setlocale(LC_CTYPE,"");
    if(MB_CUR_MAX==1 && !setlocale(LC_CTYPE,"C.UTF-8")) (void)setlocale(LC_CTYPE,"en_US.UTF-8");
    struct termios raw=saved;raw.c_iflag&=~(BRKINT|ICRNL|INPCK|ISTRIP|IXON);raw.c_oflag&=~OPOST;raw.c_cflag|=CS8;raw.c_lflag&=~(ECHO|ICANON|IEXTEN|ISIG);raw.c_cc[VMIN]=1;raw.c_cc[VTIME]=0;
    if(tcsetattr(0,TCSANOW,&raw)<0){kill(child,SIGHUP);close(master);close(channel[0]);waitpid(child,NULL,0);return 125;}
    raw_active=1;atexit(restore);catch_signal(SIGTERM,on_stop);catch_signal(SIGHUP,on_stop);catch_signal(SIGINT,on_stop);catch_signal(SIGWINCH,on_resize);signal(SIGPIPE,SIG_IGN);
    fputs(ESC "[?1049h" ESC "[2J",stdout);fflush(stdout);if(!getcwd(cwd,sizeof cwd))cwd[0]=0;scan();draw();
    char incoming[PATH_MAX];size_t used=0;int status=0,exited=0;
    for(;;){
        struct pollfd f[3]={{0,POLLIN,0},{master,POLLIN,0},{channel[0],POLLIN,0}};int dirty=0;
        int rc=poll(f,3,100);if(rc<0&&errno!=EINTR)break;
        if(quit)break;
        if(resized){resized=0;if(ioctl(0,TIOCGWINSZ,&ws)==0&&resize_screen(master,ws)==0)dirty=1;}
        if(f[0].revents&POLLIN){char b[1024];ssize_t n=read(0,b,sizeof b);if(n<=0||write_all(master,b,(size_t)n)<0)break;}
        if(f[1].revents&POLLIN){unsigned char b[8192];ssize_t n=read(master,b,sizeof b);if(n>0){for(ssize_t i=0;i<n;i++)feed(b[i]);dirty=1;}}
        if(f[2].revents&POLLIN){char b[4096];ssize_t n=read(channel[0],b,sizeof b);for(ssize_t i=0;i<n;i++){if(!b[i]){incoming[used]=0;memcpy(cwd,incoming,used+1);used=0;scan();dirty=1;}else if(used+1<sizeof incoming)incoming[used++]=b[i];}}
        if(dirty)draw();
        pid_t w=waitpid(child,&status,WNOHANG);if(w==child){exited=1;break;}if(w<0&&errno!=EINTR)break;
        if(f[0].revents&(POLLHUP|POLLERR))break;
    }
    close(master);close(channel[0]);if(!exited){kill(child,SIGHUP);while(waitpid(child,&status,0)<0&&errno==EINTR){}}
    restore();for(size_t i=0;i<count;i++)free(entries[i].name);free(entries);free(cells);
    return quit?128+quit:WIFEXITED(status)?WEXITSTATUS(status):WIFSIGNALED(status)?128+WTERMSIG(status):1;
}
