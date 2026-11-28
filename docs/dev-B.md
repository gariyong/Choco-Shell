# 개발자 B — 프로세스 실행 및 관리 (Process & Signal)

**목표**: A가 만든 `Pipeline`을 실제 프로세스로 실행하고, 실행된 프로세스의 생명주기(전경·후경, 종료, 정지·재개)를 관리한다.

## 담당 파일

| 파일 | 역할 | 관련 강의 |
|---|---|---|
| `src/executor.c` | `execute_pipeline()`: 내장 명령어 분기, 파이프 생성, 자식 생성, 전경·후경 처리 | Lecture 7 (fork, exec) |
| `src/process.c` | `spawn_command()`, `wait_children()`: fork·exec·waitpid는 여기서만 | Lecture 6 (종료 상태), Lecture 7 (fork, exec, waitpid) |
| `src/signal_handler.c` | `init_signals()`, `reset_signals()`: Ctrl+C, SIGCHLD, 작업 제어 시그널 | Lecture 8 (sigaction, sigprocmask) |
| `src/jobs.c` | 작업 목록, `jobs`, `fg`, `bg` | Lecture 7 (waitpid), Lecture 8 (kill) |

## 체크리스트

| # | 작업 | 기능 ID | 위치 | 상태 |
|---|---|---|---|---|
| 1 | fork를 통한 자식 프로세스 생성 | F06 | `process.c` `spawn_command()` | 완료 |
| 2 | execvp를 통한 외부 명령어 실행 | F06 | `process.c` `spawn_command()` | 완료 |
| 3 | waitpid를 통한 자식 프로세스 종료 대기 | F07 | `process.c` `wait_children()` | 완료 |
| 4 | 프로세스 종료 상태 확인 (`exit`→0~255, 시그널→128+번호) | F07 | `process.c` `wait_children()` | 완료 |
| 5 | 백그라운드 프로세스 실행 | F08 | `executor.c` | 완료 (A의 파서가 `&`를 인식하면 동작) |
| 6 | 백그라운드 PID 출력 `[1] 1523` | F08 | `executor.c` | 완료 |
| 7 | 백그라운드 작업 목록 저장 | F08 | `jobs.c` `add_job()` | 완료 |
| 8 | Ctrl+C 시그널 처리 | F09 | `signal_handler.c`, `process.c` | 완료 |
| 9 | SIGCHLD 처리 | F10 | `signal_handler.c` `on_sigchld()` → `jobs.c` `check_jobs()` | 완료 |
| 10 | 좀비 프로세스 방지 | F10 | `jobs.c` `check_jobs()`, `reap_jobs()` | 완료 |
| 11 | `jobs` 명령어 | F11 | `jobs.c` `print_jobs()` | 완료 |
| 12 | `fg`, `bg`, Ctrl+Z 작업 제어 (추가) | F12 | `jobs.c` `fg_job()`, `bg_job()`, `process.c` | 완료 |
| 13 | 프로세스 실행 및 종료 단위 테스트 | F22 | `tests/test_process.sh` | 완료 (14개) |

## B-1. 외부 명령어 실행

```
execute_pipeline(p)
 ├ 단독 fg / bg            → fg_job() / bg_job()           (쉘의 작업 목록을 다뤄야 하므로)
 ├ 단독 내장 명령어         → 쉘에서 직접 execute_builtin() [A]
 │    리다이렉션이 있으면 dup()으로 0·1·2를 저장 → apply_redirection() [C] → 실행 → dup2()로 복원
 └ 그 밖
      setup_pipes()  [C]
      for 각 명령: spawn_command()      fork, 자식은 같은 프로세스 그룹으로
      close_pipes()  [C]
      후경 → add_job(), "[1] 1523" 출력
      전경 → wait_children()            Ctrl+Z로 멈추면 add_job(..., JOB_STOPPED)
```

자식 프로세스 안의 순서: `setpgid` → (전경이면) `tcsetpgrp` → `reset_signals` → `connect_pipes` [C] → `apply_redirection` [C] → 내장 명령어면 실행 후 `_exit`, 아니면 `execvp`.
`execvp`가 실패하면 `MiniShell: 명령: No such file or directory`를 출력하고 127로 끝낸다.
자식은 `exit()` 대신 `_exit()`로 끝낸다. `exit()`를 쓰면 쉘의 `atexit(save_history)`가 자식에서도 실행되기 때문이다.

## B-2. 프로세스 그룹과 터미널

작업(입력 한 줄) 하나마다 프로세스 그룹을 따로 만든다. 첫 명령이 그룹 리더이고, 파이프로 이어진 나머지 명령도 같은 그룹에 들어간다.

| 상황 | 터미널의 전경 그룹 | Ctrl+C / Ctrl+Z가 가는 곳 |
|---|---|---|
| 프롬프트에서 입력 대기 | 쉘 | 쉘 (Ctrl+C는 줄바꿈만, Ctrl+Z는 무시) |
| 전경 명령 실행 중 | 그 작업의 그룹 (`tcsetpgrp`) | 그 작업만. 쉘과 후경 작업은 영향 없음 |
| 후경 작업 | 바뀌지 않음 | 후경 작업에는 가지 않음 |

전경 작업이 끝나거나 멈추면 쉘이 `tcsetpgrp`로 터미널을 다시 가져온다. 이를 위해 쉘은 `SIGTTOU`, `SIGTTIN`을 무시한다.
표준 입력이 터미널이 아니면(`printf ... | ./minishell`) 터미널을 넘기지 않는다(`job_control = 0`).

## B-3. 시그널 처리

| 시그널 | 쉘 | 자식 (`reset_signals`) |
|---|---|---|
| `SIGINT` (Ctrl+C) | 핸들러: 줄바꿈만 하고 계속 | 기본값 (종료) |
| `SIGCHLD` | 핸들러: `check_jobs()`로 끝난 후경 작업 회수 | 기본값 |
| `SIGTSTP` (Ctrl+Z) | 무시 | 기본값 (정지) |
| `SIGQUIT`, `SIGTTIN`, `SIGTTOU` | 무시 | 기본값 |

- `SA_RESTART`: 입력 대기(`fgets`)나 `waitpid` 중에 시그널이 와도 끊기지 않는다.
- **SIGCHLD 핸들러는 `waitpid(-1)`을 쓰지 않는다.** 작업 목록에 있는 그룹만 `waitpid(-pgid, WNOHANG)`으로 회수한다. `-1`로 회수하면 쉘이 기다리던 전경 명령의 종료 상태를 핸들러가 가로챌 수 있기 때문이다.
- `fork`부터 `add_job`까지는 `sigprocmask`로 SIGCHLD를 막아 둔다. 등록 전에 작업이 끝나 회수를 놓치는 것을 막기 위해서다. 자식은 `reset_signals`에서 다시 푼다(시그널 마스크는 exec 뒤에도 유지되기 때문).
- `fg`로 전경에 가져온 작업은 상태를 `JOB_FOREGROUND`로 바꿔 핸들러가 건드리지 않게 한다.

## B-4. 작업 목록 (jobs, fg, bg)

```
MiniShell$ sleep 100 &
[1] 1523
MiniShell$ sleep 50
^Z
[2] Stopped  sleep 50
MiniShell$ jobs
[1] Running  sleep 100
[2] Stopped  sleep 50
MiniShell$ bg
[2] sleep 50 &
MiniShell$ fg %1
sleep 100
^C
MiniShell$
```

| 명령 | 동작 | 사용 함수 |
|---|---|---|
| `jobs` | 끝난 작업을 정리한 뒤 Running / Stopped 목록 출력 | `waitpid(WNOHANG \| WUNTRACED \| WCONTINUED)` |
| `fg [%n]` | 작업을 전경으로: 터미널을 넘기고 `SIGCONT` 후 기다림 | `tcsetpgrp`, `kill(-pgid, SIGCONT)`, `waitpid(WUNTRACED)` |
| `bg [%n]` | 멈춘 작업을 후경에서 다시 실행 | `kill(-pgid, SIGCONT)` |
| (매 프롬프트 전) | 끝난 작업이 있으면 `[1] Done  sleep 100` 출력 | `reap_jobs()` |

번호를 생략하면 번호가 가장 큰 작업을 고른다.

## A·C와의 약속

| 대상 | 약속 |
|---|---|
| A `main.c` | 시작할 때 `init_signals()`, 매 프롬프트 전에 `reap_jobs()`를 호출한다 (이미 들어 있음) |
| A `builtin.c` | `is_builtin()`/`execute_builtin()` 사용. `jobs`는 A의 표에서 `print_jobs()`를 부른다. `fg`, `bg`는 표에 없어서 `executor.c`가 먼저 처리한다. `help`에 보이려면 표에 추가하고 `fg_job()`/`bg_job()`을 부르면 된다 |
| A `parser.c` | `&`는 `background = 1`로, `\|`는 다음 `Command`로 나눠 줘야 B의 후경 실행이 동작한다 |
| C `pipeline.c` | `connect_pipes`, `close_pipes`의 `count`는 명령 개수. `connect_pipes`는 연결 후 모든 파이프 fd를 닫는다 |
| C `redirect.c` | 실패 시 메시지 출력 후 -1. B는 자식이면 `_exit(1)`, 단독 내장 명령어면 종료 상태 1 |

## 테스트

```sh
make
sh tests/test_process.sh          # 또는 make test (전체)
```

pty(가상 터미널)로 실제 키 입력(Ctrl+C `\x03`, Ctrl+Z `\x1a`, Ctrl+D `\x04`)을 보내 확인한다. `/proc`에서 자식의 상태(T: 정지, S: 실행, Z: 좀비)를 직접 읽는다.

## 완료 기준

```
MiniShell$ ls -l                 # 파일 목록 출력
MiniShell$ sleep 100             # Ctrl+C → sleep만 종료, 쉘 유지
MiniShell$ sleep 5 &
[1] 1523
MiniShell$ jobs
[1] Running  sleep 5
# 5초 후
MiniShell$ jobs                  # 실행 중인 작업 없음, 좀비 없음
```

## 알려진 한계

- `jobs`, `fg`, `bg`는 단독으로 쓸 때만 동작한다 (`jobs | cat`은 자식에서 실행되어 빈 목록).
- 후경 작업이 터미널 입력을 읽으려 하면 멈춘다 (`SIGTTIN`, bash와 같음). `fg`로 가져오면 된다.
- 작업 목록은 32개까지. 가득 차면 후경 작업도 전경으로 실행한다.
- 쉘이 끝날 때 남은 작업을 정리하거나 경고하지 않는다.
