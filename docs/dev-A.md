# 개발자 A — 쉘 인터페이스 및 명령어 분석 (Shell & Parser)

**목표**: 사용자에게 명령어를 입력받아, B와 C의 실행 함수가 바로 쓸 수 있는 `Pipeline` 구조체로 변환한다.

## 담당 파일

| 파일 | 역할 | 관련 강의 |
|---|---|---|
| `src/main.c` | 진입점, 전체 실행 흐름(반복 루프) | Lecture 6 (main, exit) |
| `src/prompt.c` | 프롬프트 출력, 한 줄 입력 | Lecture 3 (getcwd), Lecture 4 (fgets, 버퍼링) |
| `src/parser.c` | 명령어·인자·연산자 분석 → `Pipeline` | Lecture 6 (argc/argv, 메모리) |
| `src/builtin.c` | 내장 명령어 | Lecture 3 (chdir, getcwd), Lecture 6 (environ, setenv) |

## 체크리스트

| # | 작업 | 기능 ID | 위치 | 상태 |
|---|---|---|---|---|
| 1 | 쉘 실행 및 반복 입력 구조 | F02 | `main.c` `main()`, `prompt.c` `read_line()` | 완료 (긴 줄은 버리고 오류 출력) |
| 2 | 현재 경로를 포함한 프롬프트 `chocoShell:/home/user$ ` | F01 | `prompt.c` `print_prompt()` | 완료 |
| 3 | 명령어와 인자 분리 | F03 | `parser.c` `tokenize()`, `parse_item()` | 완료 |
| 4 | 파이프·리다이렉션 연산자 분석 (`|`, `<`, `>`, `>>`, `2>`) | F03 | `parser.c` `parse_pipeline()`, `parse_redir()` | 완료 |
| 5 | 백그라운드 기호 `&` 분석 | F03 | `parser.c` `parse_line()` | 완료 |
| 6 | `cd` | F04 | `builtin.c` `builtin_cd()` | 완료 (`cd`, `cd -`, PWD/OLDPWD 갱신) |
| 7 | `pwd` | F04 | `builtin.c` `builtin_pwd()` | 완료 |
| 8 | `exit` | F04 | `builtin.c` `builtin_exit()` | 완료 (숫자 검사, 인자 개수 검사) |
| 9 | `help` | F04 | `builtin.c` `builtin_help()` | 완료 |
| 10 | `env`, `export`, `unset` | F05 | `builtin.c` | 완료 (이름 규칙 검사) |
| 11 | 따옴표 및 변수 치환 (추가) | F20 | `parser.c` `tokenize()`, `expand_variable()` | 완료 (`'...'`, `"..."`, `$VAR`, `$?`, `~`) |
| 12 | 잘못된 문법 검출 | F21 | `parser.c` `syntax_error()` | 완료 |
| 13 | 입력·파싱 단위 테스트 | F22 | `tests/test_parser.c` | 완료 (81개 통과) |

## A-1. 쉘 인터페이스

```
chocoShell:/home/user$ pwd
/home/user
chocoShell:/home/user$ cd /tmp
chocoShell:/tmp$
```

- `getcwd()`로 경로를 얻어 출력하고, 줄바꿈이 없으므로 `fflush(stdout)` 필요.
- `fgets()`가 NULL이면(Ctrl+D) 루프를 끝낸다.

## A-2. 명령어 파싱

```
ls -l | grep txt > result.txt &
```

| 토큰 | 처리 |
|---|---|
| `ls` `-l` | `commands[0].argv = {"ls", "-l", NULL}` |
| `|` | 다음 명령으로 |
| `grep` `txt` | `commands[1].argv = {"grep", "txt", NULL}` |
| `>` `result.txt` | `commands[1].output_file = "result.txt"`, `append = 0` |
| `&` | `background = 1` |

결과는 `command_count = 2`. `make debug`로 실행하면 이 구조체 내용이 그대로 출력된다.

**문법 오류로 처리할 입력**: `| ls`, `ls |`, `ls | | wc`, `ls >`, `cat <`, `ls & pwd`(&가 끝이 아님), 인자 64개 초과, 명령 16개 초과.
오류면 메시지를 출력하고 `-1`을 반환하며, main은 실행하지 않고 다음 입력으로 넘어간다.

## A-3. 내장 명령어

| 명령어 | 기능 | 사용 함수 |
|---|---|---|
| `cd [dir]` | 디렉터리 이동, 인자 없으면 `$HOME` | `chdir()`, `getenv()` |
| `pwd` | 현재 디렉터리 출력 | `getcwd()` |
| `exit [n]` | 쉘 종료 | `exit()` (기록 저장은 `atexit(save_history)`가 처리) |
| `help` | 기능 목록 출력 | `printf()` |
| `env` | 환경 변수 목록 | `extern char **environ` |
| `export K=V` | 환경 변수 생성·수정 | `setenv()` |
| `unset K` | 환경 변수 삭제 | `unsetenv()` |

`cd`, `export`, `unset`, `exit`처럼 쉘 자신의 상태를 바꾸는 명령은 **단독 실행 시 fork하지 않고 쉘(부모)에서 직접 실행**한다.
이 분기는 `executor.c`의 맨 앞에 이미 들어 있고, A는 `is_builtin()`/`execute_builtin()`만 제공하면 된다.

## A-5. 완료 기준

```
chocoShell:/home/user$ cd /tmp
chocoShell:/tmp$ pwd
/tmp
chocoShell:/tmp$ export TEST=hello
chocoShell:/tmp$ env
...
TEST=hello
...
chocoShell:/tmp$ help
chocoShell:/tmp$ exit
```

위가 동작하고, `ls -l | grep txt > result.txt &` 같은 입력이 위 표대로 `Pipeline`에 담기면 완료.

## 파서 설계 (발표용 요약)

입력 한 줄을 **토크나이저 → LL(1) 재귀 하강 파서** 2단계로 분석한다.

**1단계 토크나이저** `tokenize()`
- 토큰 종류: `WORD`, `PIPE(|)`, `IN(<)`, `OUT(>)`, `APPEND(>>)`, `ERR(2>)`, `BG(&)`, `END`
- 공백이나 따옴표 밖의 연산자에서 단어를 끊는다. `ls>out` → `ls`, `>`, `out`
- `2>`는 단어의 시작일 때만 연산자 (`echo a2>x`는 인자 `a2`, 출력 `x`)
- `'...'` 안은 그대로, `"..."` 안과 따옴표 밖은 `$VAR`, `$?` 치환, 단어 앞의 `~`는 `$HOME`
- 치환 결과가 비어 있고 따옴표도 없으면 단어가 사라지고(`$UNDEF`), `""`는 빈 인자 하나

**2단계 파서** (좌재귀 제거 후 반복으로 구현)
```
line     → pipeline bg_opt END        parse_line()
pipeline → command ( '|' command )*   parse_pipeline()
command  → item item*                 parse_command()
item     → WORD | redir               parse_item()
redir    → ( < | > | >> | 2> ) WORD   parse_redir()
bg_opt   → & | ε
```
- **상속 속성**: 지금 채우는 `Command *cur`를 아래 함수로 넘긴다.
- **합성 속성**: 반환값(0 / -1)과 `command_count`가 위로 올라온다.
- 토큰 문자열은 `Command`로 소유권을 옮기고(`take_text`), 남은 토큰만 해제한다.

**문법 오류** (메시지 출력 후 -1, 쉘은 계속 실행)

| 입력 | 메시지 |
|---|---|
| `\| ls`, `ls \| \| wc` | `syntax error near unexpected token '\|'` |
| `ls \|`, `ls >`, `cat <` | `syntax error near unexpected token 'newline'` |
| `ls & pwd` | `syntax error near unexpected token 'pwd'` |
| `echo 'abc` | `syntax error: unclosed quote` |
| 인자 65개 이상, 명령 17개 이상 | `too many arguments` / `too many commands` |

## 추가 기능: 명령 이어 쓰기와 와일드카드

**명령 목록** `parse_list()` (`include/parser.h`의 `CommandList`)
```
list → pipeline ( sep pipeline )* [ ';' | '&' ]
sep  → ';' | '&' | '&&' | '||'
```
| 구분자 | 다음 파이프라인을 실행하는 조건 |
|---|---|
| `;`, `&` | 항상 (`&`는 앞 파이프라인을 백그라운드로) |
| `&&` | 앞 명령이 성공(`$? == 0`)했을 때 |
| `\|\|` | 앞 명령이 실패했을 때 |

- `parse_list()`가 줄 전체의 문법을 먼저 검사하고 파이프라인 단위의 원문으로 나눈다.
- `main.c`가 조건을 확인하며 차례로 실행하고, 각 파이프라인은 **실행 직전에** `parse_line()`으로 분석한다. 그래서 `false; echo $?`가 `1`을 출력한다.
- Ctrl+C로 중단되면(상태 130) 나머지 명령은 실행하지 않는다.
- 공통 구조체 `Command`, `Pipeline`과 B, C의 함수는 바꾸지 않았다.

**와일드카드** `*`, `?`, `[...]` (`glob()`, `<glob.h>`)
- 따옴표 밖의 `* ? [`가 있는 단어를 현재 디렉터리의 파일 이름들(알파벳 순)로 바꾼다. 숨김 파일은 `*`에 걸리지 않는다.
- 일치하는 파일이 없으면 글자 그대로 둔다(bash와 동일). `'*.txt'`, `"*".txt`, `\*.txt`도 글자 그대로.
- 리다이렉션 대상은 파일이 하나일 때만 허용하고, 여러 개면 `ambiguous redirect` 오류.

## 추가 기능: Tab 자동 완성과 줄 편집 (termios)

`src/lineedit.c`(줄 편집기), `src/complete.c`(후보 찾기). 표준 입력과 출력이 터미널일 때만 쓰고,
파이프나 파일로 입력이 들어오면(테스트 스크립트) 예전처럼 `fgets`로 읽는다.

**터미널 모드 바꾸기** (`termios.h`)
- 입력을 받는 동안만 `tcgetattr()`로 설정을 저장하고 `ICANON`, `ECHO`, `ISIG`를 끈 뒤 `tcsetattr()`
- 키를 `read()`로 한 바이트씩 받아 직접 화면에 그리고, Enter를 받으면 저장한 설정으로 되돌린다
- 그래서 실행되는 명령(cat 등)은 평소의 정규 모드를 그대로 받는다
- `ISIG`를 껐으므로 프롬프트의 Ctrl+C는 시그널이 아니라 글자(0x03)로 들어오고, 직접 입력을 취소하고 `$?`를 130으로 만든다

**자동 완성** (`opendir`, `readdir`, `stat`, `access`)
| 위치 | 후보 |
|---|---|
| 줄 처음, `\|` `;` `&` `&&` `\|\|` 다음 | 내장 명령어 + PATH 디렉터리의 실행 파일 |
| 그 밖 (인자, 리다이렉션 대상) | 현재 디렉터리 또는 입력한 경로(`src/`, `~/`)의 파일 |
- 후보가 하나면 끝까지 채우고 공백을 붙인다(디렉터리는 `/`를 붙이고 계속 입력)
- 여러 개면 공통 부분까지만 채우고, 더 채울 게 없으면 삑 소리만 낸다. Tab을 한 번 더 누르면 후보 목록
- 후보가 40개보다 많으면 `후보 N개를 모두 볼까요? (y/n)`로 먼저 묻는다. 목록에는 경로 앞부분 없이 이름만, 터미널 폭에 맞춰 열을 나눈다
- 아무것도 입력하지 않은 빈 단어에서 Tab은 삑 소리만 낸다 (홈 디렉터리 전체가 쏟아지지 않게)
- 숨김 파일은 `.`을 입력했을 때만, 이름의 공백 등은 `\`로 이스케이프해서 넣는다

**편집 키**: ← → Home End, Backspace Delete, Ctrl+A/E/U/L, ↑ ↓(이번 실행의 입력 기록), Ctrl+D(빈 줄이면 종료)
한글 같은 UTF-8 글자는 한 글자 단위로 지우고 이동하며, 화면에서 2칸으로 계산한다.

**제한**: 화면 폭보다 긴 줄은 다시 그릴 때 어긋날 수 있다. 명령 여러 줄과 Ctrl+D를 한꺼번에 붙여 넣으면 Ctrl+D가 EOF로 처리되지 않는다.
