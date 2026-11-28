# 개발자 B — 프로세스 실행 및 관리 (Process & Signal)

**목표**: A가 만든 `Pipeline`을 실제 프로세스로 실행하고, 실행된 프로세스의 생명주기(전경·후경, 종료, 정지·재개)를 관리한다.

## 담당 파일

| 파일 | 역할 | 관련 강의 |
|---|---|---|
| `src/executor.c` | `execute_pipeline()`: 내장 명령어 분기, 파이프 생성, 자식 생성, 전경·후경 처리 | Lecture 7 (fork, exec) |
| `src/process.c` | `spawn_command()`, `wait_children()`: fork·exec·waitpid는 여기서만 | Lecture 6 (종료 상태), Lecture 7 (fork, exec, waitpid) |
| `src/signal_handler.c` | `init_signals()`, `reset_signals()`: Ctrl+C, SIGCHLD, 작업 제어 시그널 | Lecture 8 (sigaction, sigprocmask) |
| `src/jobs.c` | 작업 목록, `jobs`, `fg`, `bg`, 완료 즉시 알림, 종료 전 확인 | Lecture 7 (waitpid), Lecture 8 (kill, 시그널 핸들러) |
| `src/status.c` | 종료 이유 설명, `why`, 파이프 단계별 결과 | Lecture 7 (WIFSIGNALED, WTERMSIG), Lecture 8 (시그널 종류) |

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
| 13 | 프로세스 실행 및 종료 단위 테스트 | F22 | `tests/test_process.sh`, `tests/test_b_*.sh` | 완료 (14 + 33개) |
| 14 | 백그라운드 작업 완료 즉시 알림 (차별 기능) | X3 | `jobs.c` `notify_jobs()` | 완료 (#12) |
| 15 | 끝나지 않은 작업이 있으면 종료 전 확인 (차별 기능) | X4 | `jobs.c` `jobs_confirm_exit()` | 완료 (#11, #14) |
| 16 | 파이프 단계별 결과 알림 (차별 기능) | X5 | `status.c` `explain_pipeline()` | 완료 (#10) |
| 17 | 종료 이유 설명과 `why` (차별 기능) | X6 | `status.c` `explain_signal()`, `why_builtin()` | 완료 (#9) |

## B-1. 외부 명령어 실행

```
execute_pipeline(p)
 ├ 단독 exit               → jobs_confirm_exit()             남은 작업이 있으면 한 번 막음 (B-5)
 ├ 단독 fg / bg / why      → fg_job() / bg_job() / why_builtin()  (쉘의 작업 목록·$?를 다뤄야 하므로)
 ├ 단독 내장 명령어         → 쉘에서 직접 execute_builtin() [A]
 │    리다이렉션이 있으면 dup()으로 0·1·2를 저장 → apply_redirection() [C] → 실행 → dup2()로 복원
 └ 그 밖
      setup_pipes()  [C]
      for 각 명령: spawn_command()      fork, 자식은 같은 프로세스 그룹으로
      close_pipes()  [C]
      후경 → add_job(), "[1] 1523" 출력
      전경 → wait_children()            단계마다 waitpid 상태값(raw[i])을 받음
              Ctrl+Z로 멈추면 add_job(..., JOB_STOPPED)
              끝나면 explain_signal(), explain_pipeline()  (B-5)
```

자식 프로세스 안의 순서: `setpgid` → (전경이면) `tcsetpgrp` → `reset_signals` → `connect_pipes` [C] → `apply_redirection` [C] → 내장 명령어면 실행 후 `_exit`, 아니면 `execvp`.
`execvp`가 실패하면 `chocoShell: 명령: No such file or directory`를 출력하고 127로 끝낸다.
자식은 `exit()` 대신 `_exit()`로 끝낸다. `exit()`를 쓰면 쉘의 `atexit(save_history)`가 자식에서도 실행되기 때문이다.

## B-2. 프로세스 그룹과 터미널

작업(입력 한 줄) 하나마다 프로세스 그룹을 따로 만든다. 첫 명령이 그룹 리더이고, 파이프로 이어진 나머지 명령도 같은 그룹에 들어간다.

| 상황 | 터미널의 전경 그룹 | Ctrl+C / Ctrl+Z가 가는 곳 |
|---|---|---|
| 프롬프트에서 입력 대기 | 쉘 | 쉘 (Ctrl+C는 줄바꿈만, Ctrl+Z는 무시) |
| 전경 명령 실행 중 | 그 작업의 그룹 (`tcsetpgrp`) | 그 작업만. 쉘과 후경 작업은 영향 없음 |
| 후경 작업 | 바뀌지 않음 | 후경 작업에는 가지 않음 |

전경 작업이 끝나거나 멈추면 쉘이 `tcsetpgrp`로 터미널을 다시 가져온다. 이를 위해 쉘은 `SIGTTOU`, `SIGTTIN`을 무시한다.
표준 입력이 터미널이 아니면(`printf ... | ./chocoShell`) 터미널을 넘기지 않는다(`job_control = 0`).

## B-3. 시그널 처리

| 시그널 | 쉘 | 자식 (`reset_signals`) |
|---|---|---|
| `SIGINT` (Ctrl+C) | 핸들러: A의 `prompt_on_sigint()` (줄바꿈, 입력 대기 중이면 프롬프트 다시 출력). 줄 편집기 사용 중에는 Ctrl+C가 글자로 들어와 A가 처리 | 기본값 (종료) |
| `SIGCHLD` | 핸들러: `check_jobs()`로 끝난 후경 작업 회수 → `notify_jobs()`로 바로 알림 | 기본값 |
| `SIGHUP` (터미널 닫힘) | 핸들러: `jobs_hangup_all()`로 남은 작업에 SIGHUP(+SIGCONT)을 보낸 뒤 기본 동작으로 종료 | 기본값 |
| `SIGTSTP` (Ctrl+Z) | 무시 | 기본값 (정지) |
| `SIGQUIT`, `SIGTTIN`, `SIGTTOU` | 무시 | 기본값 |

- `SA_RESTART`: 입력 대기(`fgets`)나 `waitpid` 중에 시그널이 와도 끊기지 않는다.
- **SIGCHLD 핸들러는 `waitpid(-1)`을 쓰지 않는다.** 작업 목록에 있는 그룹만 `waitpid(-pgid, WNOHANG)`으로 회수한다. `-1`로 회수하면 쉘이 기다리던 전경 명령의 종료 상태를 핸들러가 가로챌 수 있기 때문이다.
- `fork`부터 `add_job`까지는 `sigprocmask`로 SIGCHLD를 막아 둔다. 등록 전에 작업이 끝나 회수를 놓치는 것을 막기 위해서다. 자식은 `reset_signals`에서 다시 푼다(시그널 마스크는 exec 뒤에도 유지되기 때문).
- `fg`로 전경에 가져온 작업은 상태를 `JOB_FOREGROUND`로 바꿔 핸들러가 건드리지 않게 한다.

## B-4. 작업 목록 (jobs, fg, bg)

```
chocoShell$ sleep 100 &
[1] 1523
chocoShell$ sleep 50
^Z
[2] Stopped  sleep 50
chocoShell$ jobs
[1] Running  sleep 100
[2] Stopped  sleep 50
chocoShell$ bg
[2] sleep 50 &
chocoShell$ fg %1
sleep 100
^C
chocoShell$
```

| 명령 | 동작 | 사용 함수 |
|---|---|---|
| `jobs` | 끝난 작업을 정리한 뒤 Running / Stopped 목록 출력 | `waitpid(WNOHANG \| WUNTRACED \| WCONTINUED)` |
| `fg [%n]` | 작업을 전경으로: 터미널을 넘기고 `SIGCONT` 후 기다림 | `tcsetpgrp`, `kill(-pgid, SIGCONT)`, `waitpid(WUNTRACED)` |
| `bg [%n]` | 멈춘 작업을 후경에서 다시 실행 | `kill(-pgid, SIGCONT)` |
| (작업이 끝나는 순간) | `[1] 완료  sleep 100  (100.0초)` 출력 (B-5) | SIGCHLD 핸들러의 `notify_jobs()` |
| (매 프롬프트 전) | 아직 알리지 못한 작업을 알리고 목록에서 정리 | `reap_jobs()` |

번호를 생략하면 번호가 가장 큰 작업을 고른다.

## B-5. 추가 기능: bash의 불편을 고친 4가지

주제는 "실수를 막아 주고, 결과를 설명해 주는 쉘"이다. bash를 쓰면서 흔히 겪는 불편을 B 영역(프로세스·시그널)에서 고쳤다.

### ① 백그라운드 작업 완료 즉시 알림 (#12)

**bash의 불편:** 백그라운드 작업이 끝나도 Enter를 쳐야 알려 준다 (`set -b`를 켜야 바로 알림).

```
chocoShell$ sleep 5 &
[1] 1523
chocoShell$                         ← 아무것도 누르지 않아도 5초 뒤
[1] 완료  sleep 5  (5.0초)
[2] 실패(종료 코드 3)  grep x a.txt  (0.1초)
[3] 종료됨: 잘못된 메모리 접근 [SIGSEGV]  ./crash  (1.2초)
```

- SIGCHLD 핸들러가 `check_jobs()`로 작업이 끝난 것을 확인하면 `notify_jobs()`로 바로 출력한다.
- **핸들러 안에서는 `printf`를 쓰면 안 된다**(async-signal-safe가 아님). 그래서 문자열과 숫자를 직접 이어 붙여 `write()` 한 번으로 출력한다. 걸린 시간은 핸들러에서도 안전한 `clock_gettime(CLOCK_MONOTONIC)`으로 잰다.
- 파이프 작업은 마지막 명령의 종료 상태로 결과를 정한다(`Job.last`, `Job.raw`). 알림은 작업마다 한 번만 한다(`Job.notified`).
- 입력 중에 알림이 오면 A의 줄 편집기가 등록한 `jobs_notify_hook`을 불러 프롬프트와 입력 중이던 글자를 다시 그린다. 줄 편집기는 키를 기다리는 `read()` 동안에만 SIGCHLD를 받도록 막아 두어, 편집 중인 버퍼와 겹치지 않게 한다.

### ② 끝나지 않은 작업이 있으면 종료 전 확인 (#11, #14)

**bash의 불편:** 실행 중인 백그라운드 작업이 있어도 `exit`하면 경고 없이 끝난다 (멈춘 작업만 한 번 경고).

```
chocoShell$ sleep 100 &
[1] 1523
chocoShell$ exit
chocoShell: 아직 끝나지 않은 작업이 1개 있습니다.
[1] Running  sleep 100
그래도 종료하려면 한 번 더 exit를 입력하거나 Ctrl+D를 누르세요. (남은 작업은 SIGHUP으로 종료됩니다)
chocoShell$ exit
```

- `jobs_confirm_exit()`: 남은 작업이 있으면 처음에는 목록을 보여 주고 막는다. 바로 다음에 다시 부르면 남은 작업의 프로세스 그룹에 `SIGHUP`을 보내고 종료를 허락한다. 멈춘 작업은 `SIGCONT`로 깨워야 `SIGHUP`을 처리하므로 함께 보낸다.
- `exit`(B의 `executor.c`)와 Ctrl+D(A의 `main.c`) 모두 이 함수를 쓴다. 중간에 다른 명령을 실행하면(`jobs_cancel_exit()`) 다음 종료 때 다시 확인한다.
- 막힌 `exit`는 `$?`를 바꾸지 않는다. 그래서 이어서 친 `exit`는 직전 명령의 종료 코드로 끝난다.
- 터미널 창을 닫거나 파일 탐색 패널(C)이 꺼져 쉘이 SIGHUP을 받으면, 확인 없이 남은 작업에 SIGHUP을 보내고 끝난다(`jobs_hangup_all()`, bash와 같음). 그냥 죽으면 백그라운드 작업이 주인 없이 계속 남기 때문이다.
- 터미널에서 쓸 때만 동작한다. 스크립트처럼 파이프로 입력하면 bash처럼 바로 끝난다.

### ③ 파이프 단계별 결과 알림 (#10)

**bash의 불편:** 파이프의 `$?`는 마지막 명령의 결과뿐이라, 중간 명령이 실패해도 모르고 넘어가기 쉽다 (`PIPESTATUS`를 따로 봐야 함).

```
chocoShell$ cat no.txt | sort
cat: no.txt: No such file or directory
chocoShell: 파이프 결과: 1단계 cat 실패(1) | 2단계 sort 성공(0)
```

- `wait_children()`이 파이프 단계마다 `waitpid` 상태값을 `raw[i]`로 돌려준다. `explain_pipeline()`은 **마지막이 아닌 단계**가 실패했을 때만 전 단계 결과를 한 줄로 출력한다.
- 조용히 넘어가는 경우: 모두 성공, 마지막 단계만 실패(`$?`로 이미 보임), Ctrl+C로 중단, 앞 단계가 SIGPIPE로 정리됨(`yes | head` 같은 정상 동작).
- `$?`는 bash처럼 마지막 명령의 결과 그대로다.

### ④ 종료 이유 설명과 `why` (#9)

**bash의 불편:** 종료 코드 `137`, `139`, `143`의 뜻을 외우고 있어야 안다.

```
chocoShell$ ./crash
chocoShell: ./crash: 잘못된 메모리 접근 [SIGSEGV] → 종료 코드 139
chocoShell$ why
139 = 128 + 11 → SIGSEGV: 잘못된 메모리 접근
chocoShell$ why 127
127: 명령을 찾을 수 없음 (이름 오타이거나 PATH에 없음)
```

- `explain_signal()`: 명령이 시그널로 끝나면 이유를 한국어로 설명한다(`WIFSIGNALED`, `WTERMSIG`, `WCOREDUMP`). 시그널 이름과 설명은 `status.c`의 표에 있다(SIGHUP~SIGSYS 18개).
- Ctrl+C(SIGINT)와 파이프 정리(SIGPIPE)는 사용자가 의도했거나 정상인 경우라 bash처럼 조용히 넘어간다.
- `why [코드]`: 종료 코드의 뜻을 설명한다. 생략하면 직전 명령의 `$?`. `0`, `2`, `126`, `127`, `129~192`(128 + 시그널 번호), 그 밖의 실패 코드를 구분한다.

| 기능 | 활용한 수업 내용 |
|---|---|
| ① 완료 즉시 알림 | Lecture 8 (SIGCHLD, 핸들러에서 쓸 수 있는 함수), Lecture 7 (waitpid), Lecture 5 (시간 측정) |
| ② 종료 전 확인 | Lecture 8 (kill, SIGHUP, SIGCONT, 작업 제어) |
| ③ 파이프 단계별 결과 | Lecture 7 (waitpid로 각 프로세스 상태 회수), Lecture 9 (파이프) |
| ④ 종료 이유 설명 | Lecture 7 (WIFEXITED, WIFSIGNALED, WTERMSIG, WCOREDUMP), Lecture 8 (시그널 종류) |

## A·C와의 약속

| 대상 | 약속 |
|---|---|
| A `main.c` | 시작할 때 `init_signals()`, 매 프롬프트 전에 `reap_jobs()`를 호출한다. Ctrl+D(입력 끝)에서는 터미널이면 `jobs_confirm_exit()`로 확인한다 |
| A `builtin.c` | `is_builtin()`/`execute_builtin()` 사용. `jobs`는 A의 표에서 `print_jobs()`를 부른다. `fg`, `bg`, `why`는 표에 없고 `executor.c`가 먼저 처리한다. A는 `help`와 Tab 자동완성 후보(`builtin_name()`)에만 보여 준다 |
| A `lineedit.c` | 줄 편집 중에 `jobs_notify_hook`을 등록해 완료 알림 뒤 프롬프트와 입력 줄을 다시 그린다. 키를 기다리는 `read()` 동안에만 SIGCHLD를 받는다 |
| A `prompt.c` | B의 SIGINT 핸들러가 `prompt_on_sigint()`를 부른다 (입력 대기 중 Ctrl+C) |
| A `parser.c` | `&`는 `background = 1`로, `\|`는 다음 `Command`로 나눠 줘야 B의 후경 실행이 동작한다 |
| C `pipeline.c` | `connect_pipes`, `close_pipes`의 `count`는 명령 개수. `connect_pipes`는 연결 후 모든 파이프 fd를 닫는다 |
| C `redirect.c` | 실패 시 메시지 출력 후 -1. B는 자식이면 `_exit(1)`, 단독 내장 명령어면 종료 상태 1 |

## 테스트

```sh
make
sh tests/test_process.sh          # B 테스트 전체 (끝에서 tests/test_b_*.sh도 실행), 또는 make test
```

| 파일 | 개수 | 내용 |
|---|---|---|
| `tests/test_process.sh` | 14 | 외부 명령, 전경·후경, jobs, 좀비, Ctrl+C, Ctrl+Z·fg·bg, 전경 명령의 터미널 입력 |
| `tests/test_b_job_notify.sh` | 6 | ① 완료 즉시 알림 (전경 실행 중, 프롬프트 대기 중, 실패·시그널, 한 번만) |
| `tests/test_b_exit_guard.sh` | 9 | ② 종료 전 확인 (실행 중·멈춘 작업, 다시 확인, SIGHUP 정리, 종료 코드 유지) |
| `tests/test_b_hangup.sh` | 2 | 터미널이 닫힐 때(SIGHUP) 남은 작업 정리 (일반 모드, 파일 탐색 패널 모드) |
| `tests/test_b_pipe_status.sh` | 7 | ③ 파이프 단계별 결과 |
| `tests/test_b_exit_reason.sh` | 9 | ④ 종료 이유 설명과 `why` |

pty(가상 터미널)로 실제 키 입력(Ctrl+C `\x03`, Ctrl+Z `\x1a`, Ctrl+D `\x04`)을 보내 확인한다. `/proc`에서 자식의 상태(T: 정지, S: 실행, Z: 좀비)를 직접 읽는다.

## 완료 기준

```
chocoShell$ ls -l                 # 파일 목록 출력
chocoShell$ sleep 100             # Ctrl+C → sleep만 종료, 쉘 유지
chocoShell$ sleep 5 &
[1] 1523
chocoShell$ jobs
[1] Running  sleep 5
# 5초 후
chocoShell$ jobs                  # 실행 중인 작업 없음, 좀비 없음
```

## 알려진 한계

- `jobs`, `fg`, `bg`는 단독으로 쓸 때만 동작한다 (`jobs | cat`은 자식에서 실행되어 빈 목록).
- 후경 작업이 터미널 입력을 읽으려 하면 멈춘다 (`SIGTTIN`, bash와 같음). `fg`로 가져오면 된다.
- 작업 목록은 32개까지. 가득 차면 후경 작업도 전경으로 실행한다.
- 완료 알림은 전경 명령이 화면에 출력하는 도중이면 그 출력 사이에 끼어 나온다 (bash의 `set -b`와 같음).
- 파이프 단계별 결과는 `grep`이 "찾지 못함(1)"으로 끝나는 흔한 경우에도 알린다.
- 종료 전 확인은 터미널에서만 동작한다 (스크립트 입력은 bash처럼 바로 종료).
