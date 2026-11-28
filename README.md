# 🍫 Choco Shell

유닉스 쉘의 핵심 기능을 C로 직접 구현한 3인 팀 프로젝트입니다.
명령어를 읽고(파서), 프로세스를 만들어 실행하고(fork·exec·wait), 입출력을 연결하는(파이프·리다이렉션) 쉘의 전체 흐름을
수업에서 배운 시스템 콜만으로 만들었습니다. 리눅스와 학교 서버(Solaris 11.3) 양쪽에서 빌드되고 실행됩니다.

```
chocoShell:/home/user$ ls src/*.c | wc -l > count.txt && cat count.txt
15
chocoShell:/home/user$ sleep 3 &
[1] 4821
chocoShell:/home/user$ cat nofile | sort
cat: nofile: No such file or directory
chocoShell: 파이프 결과: 1단계 cat 실패(1) | 2단계 sort 성공(0)
[1] 완료  sleep 3  (3.0초)
chocoShell:/home/user$ why 137
137 = 128 + 9 → SIGKILL: 강제 종료됨 (kill -9 또는 메모리 부족)
```

- 언어·환경: C (C11 / Solaris는 gnu99), GCC 또는 clang, make(리눅스) / gmake(Solaris)
- 외부 라이브러리 없음. 표준 C 라이브러리와 POSIX 시스템 콜만 사용
- 소스 약 3,100줄 (`src/` 15개 파일)

## 목차
1. [빠른 시작](#빠른-시작)
2. [팀 구성과 역할](#팀-구성과-역할)
3. [기능 목록](#기능-목록)
4. [사용법](#사용법)
5. [구조](#구조)
6. [파일 구조](#파일-구조)
7. [학교 서버에 올려서 빌드하기](#학교-서버에-올려서-빌드하기)
8. [테스트](#테스트)
9. [알려진 제한](#알려진-제한)

## 빠른 시작

```sh
make            # ./chocoShell 생성 (Solaris 학교 서버에서는 gmake)
./chocoShell     # 오른쪽에 파일 탐색 패널이 붙은 화면으로 실행
./chocoShell --plain   # 패널 없이 일반 쉘 화면으로 실행
make test       # 전체 테스트
make debug      # 입력할 때마다 파싱 결과(Pipeline 구조체)를 출력하며 실행
make clean
```

> Windows에서는 직접 빌드되지 않습니다(fork, sigaction 등 유닉스 시스템 콜 사용).
> WSL(Ubuntu)에서 `sudo apt install build-essential` 후 빌드하거나 학교 서버를 사용하세요.
> `.gitattributes`가 줄바꿈을 LF로 고정하므로 Windows에서 커밋해도 유닉스에서 그대로 실행됩니다.

## 팀 구성과 역할

| 역할 | 담당 영역 | 주요 파일 |
|---|---|---|
| **A** 쉘 인터페이스·명령어 분석 | 프롬프트, 입력, 파서, 내장 명령어, 따옴표·변수, `;` `&&` `\|\|`, 와일드카드, 줄 편집기·Tab 완성 | `main.c` `prompt.c` `parser.c` `builtin.c` `lineedit.c` `complete.c` |
| **B** 프로세스 실행·관리 | fork·exec·wait, 전경/백그라운드, 시그널, 작업 제어(jobs·fg·bg), 종료 이유 설명 | `executor.c` `process.c` `signal_handler.c` `jobs.c` `status.c` |
| **C** 입출력·IPC | 리다이렉션, 파이프, history 파일 저장, 파일 탐색 패널 | `redirect.c` `pipeline.c` `history.c` `explorer.c` |

공통 구조체(`include/shell.h`)와 13개 공통 함수 원형은 처음에 함께 정하고, 각자 자기 파일만 고쳐 브랜치와 PR로 합쳤습니다.
세부 명세는 [`docs/dev-A.md`](docs/dev-A.md), [`docs/dev-B.md`](docs/dev-B.md), [`docs/dev-C-implementation.md`](docs/dev-C-implementation.md)에 있습니다.

## 기능 목록

### 기본 기능 (F01~F22)

| ID | 기능 | 담당 | 상태 |
|---|---|---|---|
| F01 | 현재 경로를 보여 주는 프롬프트 `chocoShell:/home/user$ ` | A | ✅ |
| F02 | 반복 입력, Ctrl+D(EOF)로 종료 | A | ✅ |
| F03 | 명령·인자·연산자 분석 (`\|` `<` `>` `>>` `2>` `&`) | A | ✅ |
| F04 | `cd` `pwd` `exit` `help` | A | ✅ |
| F05 | `env` `export` `unset` | A | ✅ |
| F06 | 외부 명령 실행 (`fork` + `execvp`) | B | ✅ |
| F07 | 전경 실행과 종료 상태 (`waitpid`, `$?`) | B | ✅ |
| F08 | `&` 백그라운드 실행, `[1] 1523` 출력 | B | ✅ |
| F09 | Ctrl+C: 쉘은 살고 실행 중인 명령만 종료 | B | ✅ |
| F10 | SIGCHLD로 끝난 작업 회수, 좀비 방지 | B | ✅ |
| F11 | `jobs` | B | ✅ |
| F12 | `fg` `bg`, Ctrl+Z로 멈추기 | B | ✅ |
| F13 | `>` 출력 리다이렉션 | C | ✅ |
| F14 | `>>` 이어 쓰기 | C | ✅ |
| F15 | `<` 입력 리다이렉션 | C | ✅ |
| F16 | 단일 파이프 `a \| b` | C | ✅ |
| F17 | 다중 파이프 `a \| b \| c ...` (최대 16단계) | C | ✅ |
| F18 | `history`와 파일 저장 (`~/.minishell_history`) | C | ✅ |
| F19 | `2>` 표준 에러 리다이렉션 | C | ✅ |
| F20 | 따옴표 `'...'` `"..."`와 `$HOME` `$?` `~` 치환 | A | ✅ |
| F21 | 잘못된 문법·실패한 시스템 콜 예외 처리 | 공통 | ✅ |
| F22 | 단위·통합 테스트 | 공통 | ✅ |

### 추가 기능

| 기능 | 설명 | 담당 |
|---|---|---|
| 명령 이어 쓰기 | `a ; b`, `a && b`(성공하면), `a \|\| b`(실패하면), `a & b` | A |
| 와일드카드 | `*.txt`, `file?.c`, `[abc]*` (`glob()`), 따옴표 안은 글자 그대로 | A |
| 줄 편집기 | ← → Home End, Backspace Delete, ↑ ↓ 입력 기록, Ctrl+A/E/U/L, 한글 입력·삭제 | A |
| Tab 자동 완성 | 명령 위치는 내장 명령+PATH 실행 파일, 인자 위치는 파일·디렉터리. 두 번 누르면 후보 목록 | A |
| 완료 즉시 알림 | 백그라운드 작업이 끝나는 순간 `[1] 완료  sleep 5  (5.0초)` 출력, 입력 중이던 줄은 다시 그림 | B |
| 종료 전 확인 | 끝나지 않은 작업이 있으면 `exit`/Ctrl+D를 한 번 막고 목록을 보여 줌 | B |
| 종료 이유 설명 | 시그널로 끝난 명령에 `강제 종료됨 [SIGKILL] → 종료 코드 137`처럼 이유 출력, `why [코드]` | B |
| 파이프 단계별 결과 | 파이프 중간 단계가 실패하면 `1단계 cat 실패(1) \| 2단계 sort 성공(0)` | B |
| 터미널 닫힘 처리 | 창을 닫으면(SIGHUP) 남은 작업도 함께 정리 | B |
| history 보강 | 실행 시각 기록, 권한 0600, 링크·특수 파일 거부 | C |
| 파일 탐색 패널 | 오른쪽에 현재 디렉터리 목록을 띄우고 명령마다 자동 갱신 (PTY + ANSI) | C |
| Solaris 지원 | 학교 서버(Solaris 11.3)에서 `gmake`만으로 빌드, 창 크기 변경 대응 | A·C |

## 사용법

### 내장 명령어

| 명령 | 설명 |
|---|---|
| `cd [dir]` | 디렉터리 이동. 인자가 없으면 `$HOME`, `cd -`는 이전 디렉터리. `PWD`/`OLDPWD` 갱신 |
| `pwd` | 현재 디렉터리 출력 |
| `exit [n]` | 종료 코드 n(0~255)으로 종료 |
| `help` | 내장 명령어와 연산자 도움말 |
| `env` | 환경 변수 목록 |
| `export K=V` | 환경 변수 설정 (인자가 없으면 목록) |
| `unset K` | 환경 변수 삭제 |
| `history` | 번호·시각과 함께 지금까지 입력한 명령 출력 |
| `jobs` | 백그라운드·멈춘 작업 목록 |
| `fg [%n]` / `bg [%n]` | 작업을 전경으로 / 멈춘 작업을 백그라운드에서 재개 |
| `why [코드]` | 종료 코드의 뜻 설명 (생략하면 직전 명령의 `$?`) |

### 연산자

| 문법 | 예 | 뜻 |
|---|---|---|
| `\|` | `ls -l \| grep .c \| wc -l` | 앞 명령의 출력을 다음 명령의 입력으로 |
| `<` `>` `>>` `2>` | `sort < in.txt > out.txt 2> err.txt` | 입력, 출력(덮어쓰기), 출력(이어 쓰기), 에러 |
| `&` | `sleep 10 &` | 백그라운드 실행 |
| `;` `&&` `\|\|` | `make && ./chocoShell \|\| echo 실패` | 차례로 / 성공하면 / 실패하면 |
| `'...'` `"..."` `\` | `echo "$HOME" '$HOME' a\ b` | 큰따옴표만 변수 치환, `\`는 한 글자 그대로 |
| `$VAR` `$?` `~` | `echo $USER $? ~/src` | 환경 변수, 직전 종료 코드, 홈 디렉터리 |
| `* ? [..]` | `rm *.o`, `ls file?.txt` | 와일드카드 (일치하는 파일이 없으면 글자 그대로) |

### 키

| 키 | 동작 |
|---|---|
| Tab | 자동 완성. 공통 부분까지 채우고, 한 번 더 누르면 후보 목록 (40개 넘으면 볼지 물어봄) |
| ↑ ↓ | 이번 실행에서 입력한 명령 |
| ← → Home End, Ctrl+A/E | 커서 이동 |
| Backspace Delete, Ctrl+U | 지우기 / 커서 앞 전부 지우기 |
| Ctrl+L | 화면 지우기 |
| Ctrl+C | 입력 중이면 줄 취소(`$?`=130), 명령 실행 중이면 그 명령만 종료 |
| Ctrl+Z | 실행 중인 명령을 멈추고 작업 목록에 등록 (`fg`로 재개) |
| Ctrl+D | 빈 줄에서 쉘 종료 |

### 파일 탐색 패널

`./chocoShell`을 터미널에서 실행하면 오른쪽에 현재 디렉터리의 파일 목록이 나타나고, 명령을 실행할 때마다 자동으로 갱신됩니다.
패널이 켜져 있으면 경로가 패널에 보이므로 프롬프트는 `chocoShell $ `로 짧아집니다.

- `[/]` 디렉터리, `[#]` 문서, `<C>` 소스, `{ }` 설정, `[I]` 이미지, `[Z]` 압축, `[L]` 링크, `[>]` 실행 파일, `[F]` 일반 파일
- 터미널 폭 60열, 높이 10행 이상에서 켜지고, 조건이 맞지 않으면 일반 쉘 화면으로 동작합니다.
- `./chocoShell --plain` 또는 `MINISHELL_PLAIN=1 ./chocoShell`로 패널 없이 실행합니다. vi, top 같은 전체 화면 프로그램은 이 모드에서 쓰세요.

## 구조

### 공통 구조체 (`include/shell.h`)

```c
typedef struct {
    char *argv[MAX_ARGS + 1];   /* 명령어와 인자, NULL로 끝남 */
    int   argc;
    char *input_file;           /* <       */
    char *output_file;          /* > / >>  */
    char *error_file;           /* 2>      */
    int   append;               /* 0: >, 1: >> */
} Command;

typedef struct {
    Command commands[MAX_COMMANDS];   /* 파이프로 이어진 명령들 (최대 16개) */
    int     command_count;
    int     background;               /* & */
} Pipeline;
```

`ls -l | grep txt > result.txt &`는 `command_count = 2`, `background = 1`,
`commands[0].argv = {"ls","-l"}`, `commands[1].argv = {"grep","txt"}`, `commands[1].output_file = "result.txt"`가 됩니다.

### 파서: LL(1) 재귀 하강

입력 한 줄을 토큰으로 나눈 뒤(따옴표·변수·와일드카드를 이 단계에서 처리) 아래 문법으로 분석합니다.
왼쪽 재귀를 없앤 LL(1) 문법이라 토큰 하나만 미리 보고 다음 규칙을 정할 수 있습니다.

```
list     → pipeline ( (';' | '&' | '&&' | '||') pipeline )* [ ';' | '&' ]
pipeline → command ( '|' command )*
command  → item item*
item     → WORD | redir
redir    → ('<' | '>' | '>>' | '2>') WORD
```

`;` `&&` `||`로 나뉜 각 파이프라인은 **실행 직전에** 분석하므로 `false; echo $?`는 `1`을 출력합니다.
문법 오류는 `chocoShell: syntax error near unexpected token '|'`처럼 알려 주고 아무것도 실행하지 않습니다.

### 실행 흐름

```
main()                                    [A]
 ├ init_signals() [B] · load_history() [C]
 └ 반복
    reap_jobs()             [B]  끝난 백그라운드 작업 회수·알림
    print_prompt()          [A]
    read_line()             [A]  줄 편집기(termios) 또는 fgets, Ctrl+D면 종료
    add_history(line)       [C]
    parse_list(line)        [A]  ; && || 로 나누기
    각 파이프라인마다:
      parse_line()          [A]  → Pipeline
      execute_pipeline()    [B]
        ├ 단독 내장 명령: fork 없이 쉘에서 실행 (cd가 쉘 자신을 옮겨야 하므로)
        └ 그 밖:
           setup_pipes()          [C]  pipe()
           spawn_command() × n    [B]  fork() → 자식: connect_pipes() [C], apply_redirection() [C], execvp()
           close_pipes()          [C]
           wait_children() / add_job()  [B]  waitpid() 또는 백그라운드 등록
      free_pipeline()       [A]
```

`fork()`와 `waitpid()`는 B의 `process.c`(작업 회수는 `jobs.c`)에서만 호출하고, C는 파이프·입출력 연결 함수만 제공합니다.
자세한 내용은 [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)에 있습니다.

### 사용한 시스템 콜과 수업 내용

| 영역 | 시스템 콜·함수 | 강의 |
|---|---|---|
| 디렉터리·파일 | `getcwd` `chdir` `opendir` `readdir` `stat` `access` `open` `close` | Lecture 3 |
| 입출력·버퍼 | `read` `write` `fgets` `fflush` `dup` `dup2` | Lecture 4 |
| 환경·프로세스 종료 | `environ` `getenv` `setenv` `unsetenv` `exit` `_exit` `atexit` | Lecture 6 |
| 프로세스 | `fork` `execvp` `waitpid` `setpgid` `tcsetpgrp` `kill` | Lecture 7 |
| 시그널 | `sigaction` `sigprocmask` `SIGINT` `SIGCHLD` `SIGTSTP` `SIGHUP` `SIGWINCH` | Lecture 8 |
| 파이프·IPC | `pipe` `posix_openpt` `grantpt` `poll` | Lecture 9 |
| 터미널 | `tcgetattr` `tcsetattr` `ioctl(TIOCGWINSZ)` | 추가 |
| 와일드카드 | `glob` `globfree` | 추가 |

## 파일 구조

| 경로 | 역할 | 담당 |
|---|---|---|
| `src/main.c` | 전체 실행 흐름, `;` `&&` `\|\|` 조건 실행 | A |
| `src/prompt.c` | 프롬프트 출력, 한 줄 입력 | A |
| `src/parser.c` | 토큰화, 따옴표·변수·와일드카드, LL(1) 파서 | A |
| `src/builtin.c` | 내장 명령어 | A |
| `src/lineedit.c` | 줄 편집기 (termios, 방향키, ↑↓ 기록, 창 크기 변경) | A |
| `src/complete.c` | Tab 자동 완성 후보 찾기 | A |
| `src/executor.c` | 명령 실행 관리 (내장/외부, 전경/백그라운드) | B |
| `src/process.c` | `fork` `execvp` `waitpid` (여기서만) | B |
| `src/signal_handler.c` | 시그널 처리 | B |
| `src/jobs.c` | 작업 목록, `jobs` `fg` `bg`, 완료 알림, 종료 전 확인 | B |
| `src/status.c` | 종료 이유 설명, `why`, 파이프 단계별 결과 | B |
| `src/redirect.c` | 리다이렉션 | C |
| `src/pipeline.c` | 파이프 생성·연결·정리 | C |
| `src/history.c` | 명령 기록과 파일 저장 | C |
| `src/explorer.c` | 파일 탐색 패널 (PTY + 간이 VT 화면) | C |
| `include/shell.h` | 공통 구조체 `Command`, `Pipeline`, 상수 | 공통 |
| `include/*.h` | 같은 이름 소스의 함수 선언 | 각 담당 |
| `tests/` | 단위·통합 테스트 ([테스트](#테스트) 참고) | 각 담당 |
| `docs/` | 구조 설명과 담당별 세부 명세 | 각 담당 |
| `Makefile` | 빌드 (리눅스/Solaris 자동 감지) | 공통 |

## 학교 서버에 올려서 빌드하기

학교 서버는 **Solaris 11.3 (SunOS 5.11)** 입니다. 리눅스와 달리 `make` 대신 `gmake`를 쓰고, `cc`는 없고 `gcc`만 있습니다.
Makefile이 SunOS를 알아서 감지해 `gcc -std=gnu99 -D__EXTENSIONS__`로 빌드하므로 옵션을 따로 줄 필요는 없습니다.

아래에서 `<학번>`, `<서버주소>`는 각자 계정으로 바꿔 쓰세요. SSH 포트는 `22607`입니다.

### 1. 서버에 폴더 만들기 (PuTTY로 접속한 서버에서)

```sh
mkdir -p ~/Choco-Shell
```

### 2. 내 PC에서 파일 올리기 (PuTTY 창이 아니라 **PC의 명령 프롬프트(cmd)/PowerShell**에서)

빌드에 필요한 것은 `src`, `include`, `Makefile` 세 가지입니다. 레포 폴더(Choco-Shell)로 이동한 뒤 실행합니다.

```bat
:: PuTTY에 들어 있는 pscp 사용
pscp -P 22607 -r src include Makefile <학번>@<서버주소>:Choco-Shell/

:: 또는 Windows 기본 scp 사용 (서버가 오래된 ssh-rsa 키를 써서 옵션이 필요)
scp -P 22607 -o HostKeyAlgorithms=+ssh-rsa -o PubkeyAcceptedAlgorithms=+ssh-rsa -r src include Makefile <학번>@<서버주소>:Choco-Shell/
```

테스트까지 돌리려면 `tests`도 같이 올립니다. 다시 올릴 때는 바뀐 파일만 올려도 됩니다.

### 3. 서버에서 빌드하고 실행

```sh
cd ~/Choco-Shell
gmake clean && gmake      # ./chocoShell 생성
./chocoShell               # 오른쪽 탐색 패널과 함께 실행
./chocoShell --plain       # 패널 없이 실행
```

리눅스나 WSL에서는 같은 과정을 `make`로 하면 됩니다.

### 문제가 생기면

| 증상 | 원인과 해결 |
|---|---|
| `make: cc: Command not found` / `make: not found` | Solaris에는 `cc`가 없습니다. `make` 대신 `gmake`를 쓰세요. Makefile이 자동으로 `gcc`를 고릅니다. |
| `feature_tests.h: #error "Compiler or options invalid for pre-UNIX 03 ..."` | 예전 소스나 `gmake CFLAGS=...`처럼 옵션을 직접 준 경우입니다. 최신 `src`, `include`, `Makefile`을 다시 올리고 옵션 없이 `gmake`만 실행하세요. |
| `shell.h: No such file or directory` | `include` 폴더를 올리지 않았습니다. 2번을 다시 하세요. |
| `no matching host key type found` / `Unable to negotiate` | scp에 `-o HostKeyAlgorithms=+ssh-rsa -o PubkeyAcceptedAlgorithms=+ssh-rsa`를 붙이거나 pscp를 쓰세요. |
| `ssh: connect ... port 22: Connection refused` | 포트 옵션이 빠졌습니다. pscp/scp는 대문자 `-P 22607`입니다. |
| `./chocoShell: No such file or directory` | 빌드가 실패해서 실행 파일이 없습니다. `gmake` 출력의 첫 번째 error를 확인하세요. |
| 창 크기를 바꾸면 화면이 깨짐 | 최신 코드로 다시 빌드하세요. 그래도 깨지면 `Ctrl+L`로 다시 그리거나 `--plain`으로 실행하세요. |

## 테스트

```sh
make test                         # 아래 단위 테스트 + 쉘 통합 테스트 전부
python3 tests/test_c_extended.py  # 리다이렉션·파이프·history 추가 통합 테스트 (리눅스)
python3 tests/test_explorer.py    # 파일 탐색 패널 (리눅스 PTY)
```

| 테스트 | 내용 | 개수 |
|---|---|---|
| `tests/test_parser.c` | 토큰화, 따옴표·변수, 연산자, 문법 오류, `;` `&&` `\|\|`, 와일드카드 | 132 |
| `tests/test_complete.c` | Tab 완성 후보 (명령, 실행 권한, 파일, 디렉터리, 숨김 파일, 한글 경계) | 15 |
| `tests/test_all.sh` | 전체 흐름 통합 | 6 |
| `tests/test_process.sh` | 외부 명령, 종료 상태, 백그라운드, 시그널 | 14 |
| `tests/test_b_*.sh` | 종료 전 확인, 종료 이유, 완료 알림, 파이프 결과, SIGHUP | 33 |
| `tests/test_io.sh` | 리다이렉션, 파이프 | 6 |
| `tests/test_c_extended.py`, `tests/test_c_unit.c` | 대용량 파이프, 권한 거부, FD 누수, history | 10 + 1 |
| `tests/test_explorer.py` | 패널 표시, 갱신, Ctrl+C, 터미널 복구 | 1 |

GCC와 clang에서 경고 없이 빌드되고, AddressSanitizer로 메모리 오류가 없는 것을 확인했습니다.

## 알려진 제한

- `2>&1`, here document(`<<`), 괄호 묶음 `( )`, 명령 치환 `$(...)`, 별칭은 지원하지 않습니다.
- 한 줄은 최대 1024바이트, 인자 64개, 파이프 16단계, 한 줄에 이어 쓴 명령 32개까지입니다.
- 파일 탐색 패널은 간이 화면이라 외부 명령의 색상, vi·top 같은 전체 화면 프로그램, 스크롤백을 완전히 지원하지 않습니다(`--plain` 사용). 비ASCII 파일 이름은 패널에서 `?`로 보입니다.
- 창 크기를 바꿀 때 줄을 다시 배치(reflow)하는 터미널에서는 입력 중이던 줄이 한 번 어긋나 보일 수 있습니다. `Ctrl+L`로 다시 그리면 됩니다.
- `history`의 ↑ ↓는 이번 실행에서 입력한 명령만 보여 줍니다. 이전 실행의 기록은 `history`로 확인합니다.
