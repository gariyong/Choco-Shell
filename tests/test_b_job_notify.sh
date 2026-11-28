#!/bin/sh
# test_b_job_notify.sh - 추가 기능: 백그라운드 작업 완료 즉시 알림 [B]
. tests/lib.sh

echo "[job-notify]"
# 출력이 정확히 정해지지 않는 항목(pid, 걸린 시간)용
result() {
    if [ "$2" -eq 0 ]; then
        PASS=$((PASS + 1)); echo "  ok    $1"
    else
        FAIL=$((FAIL + 1)); echo "  FAIL  $1"
        echo "        actual:   $(printf '%s' "$3" | tr '\n' '|')"
    fi
}

# 전경 명령(sleep 1)이 실행 중인 동안 끝난 작업을 바로 알리는지: 알림이 echo after보다 먼저 나와야 한다
out=$(printf 'sleep 0.2 &\nsleep 1\necho after\n' | "$SHELL_BIN" 2>&1)
echo "$out" | sed -n '2p' | grep -Eq '^\[1\] 완료  sleep 0.2  \(0\.[0-9]초\)$' && echo "$out" | sed -n '3p' | grep -q '^after$'
result "전경 명령 실행 중에도 바로 알림, 걸린 시간 표시" $? "$out"

out=$(printf "sh -c 'exit 3' &\nsleep 0.5\n" | "$SHELL_BIN" 2>&1)
echo "$out" | grep -q '^\[1\] 실패(종료 코드 3)  sh -c exit 3  ('
result "실패한 작업은 종료 코드 표시" $? "$out"

out=$(printf "sh -c 'kill -TERM \$\$' &\nsleep 0.5\n" | "$SHELL_BIN" 2>&1)
echo "$out" | grep -q '^\[1\] 종료됨: 종료 요청을 받음 (kill) \[SIGTERM\]  sh -c kill -TERM \$\$  ('
result "시그널로 끝난 작업은 이유 표시" $? "$out"

out=$(printf 'sleep 0.2 &\nsleep 0.5\njobs\njobs\n' | "$SHELL_BIN" 2>&1)
[ "$(echo "$out" | grep -c '완료')" -eq 1 ]
result "알림은 한 번만" $? "$out"

# 터미널에서 입력을 기다리는 중(프롬프트)에 끝나면, 아무 키도 누르지 않아도 바로 알림
py_out=$(python3 -I - "$SHELL_BIN" 2>&1 <<'EOF'
import os, pty, select, sys, time
pid, fd = pty.fork()
if pid == 0:
    os.execv(sys.argv[1], [sys.argv[1]])
def read_for(sec):
    buf, end = b'', time.time() + sec
    while time.time() < end:
        if select.select([fd], [], [], 0.05)[0]:
            try:
                buf += os.read(fd, 4096)
            except OSError:
                break
    return buf.decode(errors='replace')
read_for(0.3)
os.write(fd, b'sleep 0.3 &\n')
out = read_for(1.0)                       # 키를 누르지 않고 기다린다
idle = '[1] 완료  sleep 0.3' in out
os.write(fd, b'echo alive\n')
out2 = read_for(0.4)
print(('ok ' if idle else 'FAIL ') + '프롬프트에서 기다리는 중에도 바로 알림')
print(('ok ' if 'alive' in out2 else 'FAIL ') + '알림 뒤에도 입력 정상')
if not idle:
    print('OUT ' + (out + out2).replace('\r', '').replace('\n', '|'))
os.write(fd, b'exit\n'); read_for(0.3)
os.waitpid(pid, 0)
EOF
)
for line in $(echo "$py_out" | grep -nE '^(ok|FAIL) ' | cut -d: -f1); do
    l=$(echo "$py_out" | sed -n "${line}p")
    [ "${l%% *}" = ok ]
    result "${l#* }" $? "$(echo "$py_out" | sed -n 's/^OUT //p')"
done
echo "$py_out" | grep -qE '^(ok|FAIL) ' || result "pty 테스트 실행" 1 "$py_out"

finish "job-notify"
