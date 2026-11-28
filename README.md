# Choco Shell (Mini Shell)

유닉스 쉘의 주요 기능을 C로 직접 구현하는 3인 팀 프로젝트입니다.
수업에서 배운 시스템 콜(open/dup2/pipe/fork/execvp/waitpid/sigaction/getcwd/chdir/setenv …)을 활용합니다.

- 개발 기간: 11/28 ~ 12/6, 제출 및 발표: 12/7 (시연 포함 10~15분)
- 환경: UNIX/Linux, GCC

## 빌드와 실행

```sh
make          # ./chocoshell 생성
make run      # 실행
make debug    # 파싱 결과(pipeline_t)를 stderr에 출력하며 실행
make clean
```

## 디렉터리 구조

```
include/            공통 헤더 (모듈마다 하나, 서로의 "약속")
  command.h         ★ 명령 구조체 command_t / pipeline_t  (A가 만들고 B, C가 사용)
  shell.h           쉘 전역 상태 g_shell, 오류 출력 함수
  prompt.h parser.h builtin.h       [A]
  executor.h signals.h jobs.h       [B]
  redirect.h history.h              [C]
src/
  main.c prompt.c parser.c builtin.c            [A]
  executor.c signals.c jobs.c                   [B]
  redirect.c history.c                          [C]
  command.c error.c                             공통
docs/
  ARCHITECTURE.md   구조체 설명, 실행 흐름, 모듈 간 인터페이스
  dev-A.md          개발자 A 세부 명세와 체크리스트
```

## 역할 분담

| 담당 | 영역 | 기능 ID | 주요 시스템 콜 |
|---|---|---|---|
| A | 쉘 인터페이스, 파싱, 내장 명령어, 환경 변수 | F01~F05, F20 | fgets, getcwd, chdir, getenv/setenv/unsetenv, environ |
| B | 프로세스 실행, 시그널, 작업 제어 | F06~F12 | fork, execvp, waitpid, sigaction, kill, setpgid, tcsetpgrp |
| C | 리다이렉션, 파이프, 기록 | F13~F19 | open, dup2, pipe, close, read/write |
| 공통 | 예외 처리, 통합 테스트 | F21, F22 | |

## 협업 규칙

- `include/*.h`의 함수 선언과 `command.h` 구조체가 팀의 약속입니다. 바꿀 때는 먼저 팀에 공유합니다.
- 각자 자기 파일만 수정하고, 브랜치는 `feature/A-parser`, `feature/B-exec`, `feature/C-redirect`처럼 나눠서 PR로 합칩니다.
- 아직 구현하지 않은 함수는 `TODO(담당)` 주석이 달린 스텁이라 전체가 항상 빌드됩니다.
- 시스템 콜 실패는 `shell_perror("이름")`, 사용자 입력 오류는 `shell_error(...)`로 출력합니다.
