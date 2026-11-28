#!/bin/sh
# test_b_exit_reason.sh - 추가 기능: 종료 이유 설명과 why [B]
. tests/lib.sh

echo "[exit-reason]"
check "시그널로 끝나면 이유 설명"   "sh -c 'kill -TERM \$\$'"     "chocoShell: sh: 종료 요청을 받음 (kill) [SIGTERM] → 종료 코드 143"
check "종료 상태는 128 + 번호"      "sh -c 'kill -TERM \$\$' 2>/dev/null
echo \$?"                                                          "chocoShell: sh: 종료 요청을 받음 (kill) [SIGTERM] → 종료 코드 143
143"
check "Ctrl+C(SIGINT)는 조용히"     "sh -c 'kill -INT \$\$'
echo \$?"                                                          "130"
check "파이프 중간 단계도 설명"     "sh -c 'kill -KILL \$\$' | cat" "chocoShell: sh: 강제 종료됨 (kill -9 또는 메모리 부족) [SIGKILL] → 종료 코드 137
chocoShell: 파이프 결과: 1단계 sh SIGKILL(137) | 2단계 cat 성공(0)"
check "SIGPIPE는 조용히"            "yes | head -n 1"               "y"
check "why: 시그널 종료 코드"       "why 139"                       "139 = 128 + 11 → SIGSEGV: 잘못된 메모리 접근"
check "why: 직전 명령"              "false
why"                                                               "1: 명령이 실패를 알림 (뜻은 명령마다 다름, 예: grep은 1이면 찾지 못함)"
check "why: 127"                    "why 127"                       "127: 명령을 찾을 수 없음 (이름 오타이거나 PATH에 없음)"
check "why: 잘못된 인자"            "why abc"                       "chocoShell: why: abc: 0~255 사이의 종료 코드를 주세요"

finish "exit-reason"
