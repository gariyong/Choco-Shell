#!/bin/sh
# test_process.sh - 프로세스 테스트 [B]   (make 후 프로젝트 최상위에서: sh tests/test_process.sh)
. tests/lib.sh

echo "[process]"
check "외부 명령 실행 (F06)"      "echo hello"                 "hello"
check "인자 전달 (F06)"           "printf %s-%s a b"           "a-b"
check "전경 실행 후 대기 (F07)"   "sleep 1
echo done"                                                     "done"
check "없는 명령 (F21)"           "no_such_cmd_xyz
echo after"                                                    "MiniShell: no_such_cmd_xyz: No such file or directory
after"
# TODO(B): 백그라운드 (F08), jobs (F11), Ctrl+C (F09) 는 수동 시연 항목으로 확인

finish "process"
