# 구조 설명

## 1. 실행 흐름

```
main()
 └ shell_init()            signals_init_shell() [B], history_init() [C]
 └ while (g_shell.running)
     jobs_notify_done()     [B] 끝난 후경 작업 알림
     print_prompt()         [A] "MiniShell:/home/user$ "
     read_line()            [A] fgets, Ctrl+D면 종료
     history_add()          [C]
     parse_line()           [A] 문자열 → pipeline_t
     execute_pipeline()     [B] fork/exec/wait (+ [C] 파이프·리다이렉션)
     free_pipeline()        공통
 └ history_save()          [C]
```

## 2. 명령 구조체 (`include/command.h`)

입력 한 줄은 **pipeline_t** 하나, 파이프(`|`)로 나뉜 각 명령은 **command_t** 하나입니다.

```
ls -l | grep txt > result.txt &
```

| 필드 | 값 |
|---|---|
| `pl.ncmds` | 2 |
| `pl.background` | 1 |
| `pl.cmds[0].argv` | `{"ls", "-l", NULL}` |
| `pl.cmds[1].argv` | `{"grep", "txt", NULL}` |
| `pl.cmds[1].outfile` | `"result.txt"` (`append = 0`) |

```c
typedef struct command {
    char *argv[MAX_ARGS + 1]; /* execvp에 그대로 전달, NULL로 끝남 */
    int   argc;
    char *infile;   /* <        */
    char *outfile;  /* > 또는 >> */
    int   append;   /* >> 이면 1 */
    char *errfile;  /* 2>       */
} command_t;

typedef struct pipeline {
    command_t cmds[MAX_CMDS];
    int       ncmds;
    int       background; /* & */
    char      line[MAX_LINE];
} pipeline_t;
```

설계 이유
- **고정 크기 배열**: 명령 수와 인자 수에 상한(16, 64)을 두어 malloc은 문자열에만 씁니다. 메모리 관리가 단순하고 설명하기 쉽습니다.
- **리다이렉션은 명령마다**: `cat < a | sort > b`처럼 명령별로 다른 파일을 가질 수 있습니다. 같은 종류가 여러 번 나오면 마지막 것이 적용됩니다(bash와 동일).
- **메모리 소유권**: 문자열은 `parse_line()`이 `strdup()`으로 만들고 `free_pipeline()`만 해제합니다.

## 3. 모듈 간 약속

| 호출하는 쪽 | 함수 | 제공 | 언제 |
|---|---|---|---|
| main [A] | `parse_line(line, &pl)` | A | 입력마다 |
| main [A] | `execute_pipeline(&pl)` | B | 파싱 성공 후 |
| executor [B] | `is_builtin()`, `run_builtin()` | A | 내장 명령어 판단·실행 |
| executor [B] | `create_pipes()`, `close_pipes()` | C | 부모, fork 전후 |
| executor [B] (자식) | `connect_pipes()`, `apply_redirections()` | C | fork 후 exec 전 |
| builtin [A] | `builtin_history()` | C | `history` |
| builtin [A] | `builtin_jobs/fg/bg()` | B | `jobs`, `fg`, `bg` |

### 내장 명령어는 어디서 실행하나?
- **단독 실행** (`cd /tmp`, `export A=1`): fork 없이 **쉘 프로세스에서** 실행합니다. 자식에서 chdir하면 자식만 이동하고 쉘은 그대로이기 때문입니다.
  리다이렉션이 있으면(`pwd > out.txt`) `dup()`으로 0/1/2를 저장 → `apply_redirections()` → 실행 → `dup2()`로 복원합니다.
- **파이프 안** (`help | grep cd`): 다른 명령처럼 자식에서 실행하고 종료 상태로 `_exit()`합니다.

### 자식 프로세스 안의 순서 (B와 C가 맞출 부분)
```
fork() == 0
  signals_reset_child()          [B] Ctrl+C가 자식에게만 동작하도록
  connect_pipes(pipes, n, i)     [C] 파이프 → dup2 → 모든 파이프 fd close
  apply_redirections(&cmds[i])   [C] 파일 리다이렉션이 파이프보다 우선
  execvp(argv[0], argv)          [B] 실패 시 shell_perror 후 _exit(127)
```
