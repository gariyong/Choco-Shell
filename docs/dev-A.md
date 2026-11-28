# 개발자 A — 쉘 인터페이스 및 명령어 분석 (Shell & Parser)

**목표**: 사용자에게 명령어를 입력받아, B와 C의 실행 함수가 바로 쓸 수 있는 `pipeline_t` 구조체로 변환한다.

## 담당 파일

| 파일 | 역할 | 관련 강의 |
|---|---|---|
| `src/main.c` | 진입점, 전체 실행 흐름(반복 루프) | Lecture 6 (main, exit) |
| `src/prompt.c` | 프롬프트 출력, 한 줄 입력 | Lecture 3 (getcwd), Lecture 4 (fgets, 버퍼링) |
| `src/parser.c` | 명령어·인자·연산자 분석 → `pipeline_t` | Lecture 6 (argc/argv, 메모리) |
| `src/builtin.c` | 내장 명령어 | Lecture 3 (chdir, getcwd), Lecture 6 (environ, setenv) |

## 체크리스트

| # | 작업 | 기능 ID | 위치 | 상태 |
|---|---|---|---|---|
| 1 | 쉘 실행 및 반복 입력 구조 | F02 | `main.c` `main()`, `prompt.c` `read_line()` | 뼈대 완료 (긴 줄 처리 TODO) |
| 2 | 현재 경로를 포함한 프롬프트 `MiniShell:/home/user$ ` | F01 | `prompt.c` `print_prompt()` | TODO |
| 3 | 명령어와 인자 분리 | F03 | `parser.c` `parse_line()` | 임시 구현(공백 분리만) |
| 4 | 파이프·리다이렉션 연산자 분석 (`|`, `<`, `>`, `>>`, `2>`) | F03 | `parser.c` | TODO |
| 5 | 백그라운드 기호 `&` 분석 | F03 | `parser.c` | TODO |
| 6 | `cd` | F04 | `builtin.c` `builtin_cd()` | TODO |
| 7 | `pwd` | F04 | `builtin.c` `builtin_pwd()` | TODO |
| 8 | `exit` | F04 | `builtin.c` `builtin_exit()` | 동작 (숫자 검사 TODO) |
| 9 | `help` | F04 | `builtin.c` `builtin_help()` | 완료 |
| 10 | `env`, `export`, `unset` | F05 | `builtin.c` | TODO |
| 11 | 따옴표 및 변수 치환 (추가) | F20 | `parser.c` | TODO |
| 12 | 잘못된 문법 검출 | F21 | `parser.c` | TODO |
| 13 | 입력·파싱 단위 테스트 | F22 | `make debug`로 구조체 확인 | TODO |

## A-1. 쉘 인터페이스

```
MiniShell:/home/user$ pwd
/home/user
MiniShell:/home/user$ cd /tmp
MiniShell:/tmp$
```

- `getcwd()`로 경로를 얻어 출력하고, 줄바꿈이 없으므로 `fflush(stdout)` 필요.
- `fgets()`가 NULL이면(Ctrl+D) 루프를 끝낸다.

## A-2. 명령어 파싱

```
ls -l | grep txt > result.txt &
```

| 토큰 | 처리 |
|---|---|
| `ls` `-l` | `cmds[0].argv = {"ls", "-l", NULL}` |
| `|` | 다음 명령으로 |
| `grep` `txt` | `cmds[1].argv = {"grep", "txt", NULL}` |
| `>` `result.txt` | `cmds[1].outfile = "result.txt"`, `append = 0` |
| `&` | `background = 1` |

결과는 `ncmds = 2`. `make debug`로 실행하면 이 구조체 내용이 그대로 출력된다.

**문법 오류로 처리할 입력**: `| ls`, `ls |`, `ls | | wc`, `ls >`, `cat <`, `ls & pwd`(&가 끝이 아님), 인자 64개 초과, 명령 16개 초과.
오류면 메시지를 출력하고 `-1`을 반환하며, main은 실행하지 않고 다음 입력으로 넘어간다.

## A-3. 내장 명령어

| 명령어 | 기능 | 사용 함수 |
|---|---|---|
| `cd [dir]` | 디렉터리 이동, 인자 없으면 `$HOME` | `chdir()`, `getenv()` |
| `pwd` | 현재 디렉터리 출력 | `getcwd()` |
| `exit [n]` | 쉘 종료 | `g_shell.running = 0` → main이 정리 후 종료 |
| `help` | 기능 목록 출력 | `printf()` |
| `env` | 환경 변수 목록 | `extern char **environ` |
| `export K=V` | 환경 변수 생성·수정 | `setenv()` |
| `unset K` | 환경 변수 삭제 | `unsetenv()` |

`cd`, `export`, `unset`, `exit`처럼 쉘 자신의 상태를 바꾸는 명령은 **단독 실행 시 fork하지 않고 쉘(부모)에서 직접 실행**한다.
이 분기는 `executor.c`의 맨 앞에 이미 들어 있고, A는 `is_builtin()`/`run_builtin()`만 제공하면 된다.

`exit`은 `exit()`를 바로 부르지 않고 `g_shell.running = 0`만 설정한다. 그래야 main이 `history_save()` [C] 같은 종료 처리를 한 뒤 끝낼 수 있다.

## A-5. 완료 기준

```
MiniShell:/home/user$ cd /tmp
MiniShell:/tmp$ pwd
/tmp
MiniShell:/tmp$ export TEST=hello
MiniShell:/tmp$ env
...
TEST=hello
...
MiniShell:/tmp$ help
MiniShell:/tmp$ exit
```

위가 동작하고, `ls -l | grep txt > result.txt &` 같은 입력이 위 표대로 `pipeline_t`에 담기면 완료.
