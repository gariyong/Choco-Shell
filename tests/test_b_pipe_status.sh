#!/bin/sh
# test_b_pipe_status.sh - 추가 기능: 파이프 단계별 결과 [B]
. tests/lib.sh

echo "[pipe-status]"
check "중간 단계 실패 알림"         "cat /no_such_file_xyz | sort"   "cat: /no_such_file_xyz: No such file or directory
chocoShell: 파이프 결과: 1단계 cat 실패(1) | 2단계 sort 성공(0)"
check "\$?는 bash처럼 마지막 명령"  "cat /no_such_file_xyz 2>/dev/null | sort
echo \$?"                                                            "chocoShell: 파이프 결과: 1단계 cat 실패(1) | 2단계 sort 성공(0)
0"
check "세 단계 중 가운데 실패"      "printf 'a\nb\n' | grep x | wc -l" "0
chocoShell: 파이프 결과: 1단계 printf 성공(0) | 2단계 grep 실패(1) | 3단계 wc 성공(0)"
check "시그널로 끝난 단계"          "sh -c 'kill -KILL \$\$' | cat"  "chocoShell: sh: 강제 종료됨 (kill -9 또는 메모리 부족) [SIGKILL] → 종료 코드 137
chocoShell: 파이프 결과: 1단계 sh SIGKILL(137) | 2단계 cat 성공(0)"
check "모두 성공하면 조용히"        "printf 'b\na\n' | sort | head -n 1" "a"
check "마지막만 실패하면 조용히"    "true | false
echo \$?"                                                            "1"
check "SIGPIPE 정리는 실패 아님"    "yes | head -n 1"                "y"

finish "pipe-status"
