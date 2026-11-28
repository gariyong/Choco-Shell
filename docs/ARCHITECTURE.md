# 구조 설명

## 1. 공통 데이터 구조 (`include/shell.h`)

```c
typedef struct {
    char *argv[MAX_ARGS + 1];   /* 명령어 및 인자 배열, NULL로 끝남 */
    int   argc;
    char *input_file;           /* <       */
    char *output_file;          /* > / >>  */
    char *error_file;           /* 2>      */
    int   append;               /* 0: >, 1: >> */
} Command;

typedef struct {
    Command commands[MAX_COMMANDS];
    int     command_count;
    int     background;         /* & */
} Pipeline;
```

`ls -l | grep txt > result.txt &` →

| 필드 | 값 |
|---|---|
| `command_count` | 2 |
| `background` | 1 |
| `commands[0].argv` | `{"ls", "-l", NULL}` |
| `commands[1].argv` | `{"grep", "txt", NULL}` |
| `commands[1].output_file` | `"result.txt"`, `append = 0` |

### 합의 사항
- **반환값**: 성공 0, 실패 -1. 종료 상태를 돌려주는 함수(`execute_pipeline`, `execute_builtin`)는 0~255.
- **초기화**: `parse_line()`이 시작할 때 `memset`으로 `Pipeline` 전체를 0/NULL로 만든다.
- **메모리 소유권**: argv와 파일 이름은 `parse_line()`이 `strdup()`으로 만들고 `free_pipeline()`만 해제한다.
  argv가 입력 버퍼를 가리키지 않으므로 `line`은 파싱 후 바로 재사용해도 된다.
  (따옴표·변수 치환을 하면 원래 문자열과 다른 문자열이 필요해서 이 방식을 택했다.)
- **리다이렉션 중복**: 같은 종류가 여러 번 나오면 마지막 것이 적용된다.
- **파이프 함수의 `count`**: `connect_pipes`, `close_pipes` 모두 **명령 개수**(`command_count`)를 받는다. 파이프 개수는 `count - 1`.

## 2. 공통 함수 명세

| 함수 원형 | 담당 | 파일 | 역할 |
|---|---|---|---|
| `void print_prompt(void)` | A | prompt.c | 프롬프트 출력 |
| `int parse_line(char *line, Pipeline *p)` | A | parser.c | 명령어 분석 |
| `int execute_builtin(Command *cmd)` | A | builtin.c | 내장 명령어 실행 |
| `int execute_pipeline(Pipeline *p)` | B | executor.c | 전체 명령어 실행 관리 |
| `void init_signals(void)` | B | signal_handler.c | 시그널 처리 초기화 |
| `void reap_jobs(void)` | B | jobs.c | 종료된 백그라운드 작업 회수 |
| `void print_jobs(void)` | B | jobs.c | 작업 목록 출력 |
| `int apply_redirection(Command *cmd)` | C | redirect.c | 파일 입출력 변경 |
| `int setup_pipes(Pipeline *p, int pipes[][2])` | C | pipeline.c | 파이프 생성 |
| `int connect_pipes(int pipes[][2], int index, int count)` | C | pipeline.c | 자식 프로세스의 파이프 연결 |
| `void close_pipes(int pipes[][2], int count)` | C | pipeline.c | 파이프 디스크립터 해제 |
| `void add_history(const char *line)` | C | history.c | 원본 명령어 기록 |
| `void print_history(void)` | C | history.c | 기록 출력 |

명세 외에 추가한 보조 함수 (각 담당이 자유롭게 바꿔도 됨)

| 함수 | 담당 | 이유 |
|---|---|---|
| `int read_line(char *buf, size_t size)` | A | 입력과 EOF 처리 분리 |
| `void free_pipeline(Pipeline *p)`, `void print_pipeline(const Pipeline *p)` | A | 메모리 해제, 디버그·테스트 |
| `int is_builtin(Command *cmd)` | A | B가 "fork할지" 판단하려면 실행 전에 알아야 함 |
| `pid_t spawn_command(...)`, `int wait_children(...)` | B | fork·waitpid를 process.c로 모음 |
| `void reset_signals(void)` | B | 자식에서 시그널 기본값 복원 |
| `int add_job(pid_t pgid, Pipeline *p, JobState state)` | B | 작업 등록 (후경 실행, Ctrl+Z로 정지). 자세한 내용은 `docs/dev-B.md` |
| `void load_history(void)`, `void save_history(void)` | C | 기록 파일 저장 (`atexit`로 종료 시 자동 저장) |

## 3. 모듈 간 작동 순서

```
main()                                     [A]
 init_signals() [B] · load_history() [C] · atexit(save_history)
 반복:
   reap_jobs()            [B]  끝난 백그라운드 작업 회수
   print_prompt()         [A]
   read_line()            [A]  Ctrl+D면 종료
   add_history(line)      [C]
   parse_line(line, &p)   [A]
   execute_pipeline(&p)   [B]
   free_pipeline(&p)      [A]
```

### execute_pipeline 내부 (외부 명령어 기준)
```
setup_pipes(p, pipes)                     [C]  fork 이전에 파이프 생성
for i in 0 .. command_count-1:
    spawn_command(p, pipes, i)            [B]  fork()
      └ 자식: reset_signals()             [B]
              connect_pipes(pipes, i, n)  [C]  exec 이전에 파이프 연결
              apply_redirection(cmd)      [C]  파일 리다이렉션 (파이프보다 우선)
              execvp(argv[0], argv)       [B]  실패 시 _exit(127)
close_pipes(pipes, n)                     [C]  부모는 모든 파이프를 닫는다
background ? add_job() : wait_children()  [B]  waitpid()
```

**fork()와 waitpid()는 B(process.c, 작업 회수는 jobs.c)에서만 호출한다.** C는 파이프·입출력 연결 함수만 제공한다.

### 단독 내장 명령어
`cd /tmp`, `export A=1`처럼 파이프 없이 쓰인 내장 명령어는 **fork하지 않고 쉘에서 직접** `execute_builtin()`을 호출한다.
자식에서 `chdir()`하면 자식만 이동하고 쉘은 그대로이기 때문이다.
리다이렉션이 있으면(`pwd > out.txt`) B가 `dup()`으로 표준 입출력을 저장 → `apply_redirection()` → 실행 → `dup2()`로 복원한다.
파이프 안의 내장 명령어(`help | grep cd`)는 자식에서 실행한다.
