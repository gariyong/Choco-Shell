# Choco Shell (MiniShell)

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
