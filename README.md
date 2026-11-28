# Choco Shell (chocoShell)

유닉스 쉘의 주요 기능을 C로 직접 구현하는 3인 팀 프로젝트입니다.

- 환경: UNIX/Linux (macOS도 가능), GCC 또는 clang, make

## 빌드와 실행

```sh
make          # ./minishell 생성
make run      # 실행
make debug    # 입력할 때마다 파싱 결과(Pipeline)를 출력
make test     # 파서 단위 테스트 + 통합 테스트 (아직 구현 안 된 기능은 FAIL로 표시)
make clean
```

> Windows에서는 직접 빌드되지 않습니다(fork, sigaction 등 유닉스 시스템 콜 사용).
> WSL(Ubuntu)에서 `sudo apt install build-essential` 후 빌드하거나, 학교 리눅스 서버를 사용하세요.
> `.gitattributes`가 줄바꿈을 LF로 고정하므로 Windows에서 커밋해도 유닉스에서 그대로 실행됩니다.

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
gmake clean && gmake      # ./minishell 생성
./minishell               # 오른쪽 탐색 패널과 함께 실행
./minishell --plain       # 패널 없이 실행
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
| `./minishell: No such file or directory` | 빌드가 실패해서 실행 파일이 없습니다. `gmake` 출력의 첫 번째 error를 확인하세요. |
| 창 크기를 바꾸면 화면이 깨짐 | 최신 코드로 다시 빌드하세요. 그래도 깨지면 `Ctrl+L`로 다시 그리거나 `--plain`으로 실행하세요. |

## 파일 구조

| 경로 | 역할 | 담당 |
|---|---|---|
| `src/main.c` | 전체 실행 흐름 | A |
| `src/prompt.c` | 프롬프트 출력 | A |
| `src/parser.c` | 명령어 분석 | A |
| `src/builtin.c` | 내장 명령어 | A |
| `src/lineedit.c` | 줄 편집기 (termios, 방향키, ↑↓ 기록) | A |
| `src/complete.c` | Tab 자동 완성 후보 (opendir/readdir) | A |
| `src/executor.c` | 명령어 실행 | B |
| `src/process.c` | 프로세스 관리 (fork/waitpid는 여기서만) | B |
| `src/signal_handler.c` | 시그널 처리 | B |
| `src/jobs.c` | 작업 목록 관리 | B |
| `src/redirect.c` | 리다이렉션 | C |
| `src/pipeline.c` | 파이프 | C |
| `src/history.c` | 실행 기록 | C |
| `include/shell.h` | 공통 구조체 `Command`, `Pipeline` 및 상수 | 공통 |
| `include/*.h` | 위 소스와 같은 이름의 함수 선언 | 각 담당 |
| `tests/test_parser.c` | 파싱 테스트 | A |
| `tests/test_complete.c` | 자동 완성 테스트 | A |
| `tests/test_process.sh` | 프로세스 테스트 | B |
| `tests/test_io.sh` | 입출력 테스트 | C |
| `tests/test_all.sh` | 통합 테스트 | 공통 |
| `docs/ARCHITECTURE.md` | 구조체, 공통 함수, 모듈 간 작동 순서 | 공통 |
| `docs/dev-A.md` | 개발자 A 세부 명세와 체크리스트 | A |
| `docs/dev-B.md` | 개발자 B 세부 명세와 체크리스트 | B |

## 협업 규칙

- `include/shell.h` 구조체와 `include/*.h` 함수 원형이 팀의 약속입니다. 바꿀 때는 먼저 팀에 공유합니다.
- 각자 자기 담당 파일만 수정하고 브랜치를 나눠 PR로 합칩니다.
- 아직 구현하지 않은 함수는 `TODO(담당)` 주석이 달린 스텁이라 전체가 항상 빌드됩니다.
- 반환값은 성공 0, 실패 -1. 시스템 콜 실패는 `shell_perror("이름")`, 사용자 입력 오류는 `shell_error(...)`.

## 파일 탐색 패널 (PuTTY / UNIX)

`make` 후 `./minishell`을 대화형 터미널에서 실행하면 오른쪽에 현재 작업 디렉터리의 파일 목록이 나타난다. `cd`, `touch`, `mkdir`, `rm`, 리다이렉션 등 명령 입력 한 줄의 실행을 마친 후 자동으로 목록을 갱신한다. 디렉터리를 먼저 표시하고 이름순으로 정렬한다.

- `[/]` 디렉터리, `[#]` 문서, `<C>` 소스, `{ }` 설정, `[I]` 이미지, `[Z]` 압축, `[L]` 링크, `[>]` 실행 파일, `[F]` 일반 파일.
- 외부 라이브러리 없이 POSIX PTY와 ANSI 제어 시퀀스를 사용한다. 터미널 폭 60열, 높이 10행 이상 권장. 시작 시 터미널/PTY 조건이 맞지 않으면 일반 쉘로 동작한다.
- 기존 화면으로 실행: `./minishell --plain` (또는 `MINISHELL_PLAIN=1 ./minishell`). 비대화형 입력은 기존 방식 그대로 동작한다.
- 기본 ANSI 커서 이동/지우기 및 일반 명령 출력에 초점을 맞춘 간이 VT 화면이다. 외부 명령의 색상, 전체 화면 프로그램(vi/top), 스크롤백은 완전 지원하지 않는다. 이런 프로그램은 `--plain`에서 실행할 것.
- 파일 목록은 현재 디렉터리만 조회하며 화면에 들어오는 항목만 표시한다. 비ASCII 파일명은 패널에서 `?`로 대체 표시한다(실제 이름은 변경하지 않음). 백그라운드 작업이나 외부 프로그램의 변경은 다음 명령 입력 후 갱신된다. 클릭/우클릭 기능은 범위에 포함하지 않는다.
- 테스트: `make test`, `python3 tests/test_c_extended.py`, `python3 tests/test_explorer.py` (Python은 테스트에만 필요).
- Linux PTY 환경에서 검증했으며 학교 서버의 실제 UNIX 버전 및 PuTTY에서의 실행은 별도로 확인해야 한다.
