#!/bin/sh
# test_b_exit_guard.sh - 추가 기능: 끝나지 않은 작업이 있으면 exit 전에 확인 [B]
# 터미널에서만 동작하는 기능이라 가상 터미널(pty)로 시험한다.
. tests/lib.sh

echo "[exit-guard]"
out=$(printf 'sleep 0.2 > /dev/null &\nexit\necho not_here\n' | "$SHELL_BIN" 2>&1)
if echo "$out" | grep -q not_here; then
    FAIL=$((FAIL + 1)); echo "  FAIL  터미널이 아니면 bash처럼 바로 종료"
else
    PASS=$((PASS + 1)); echo "  ok    터미널이 아니면 bash처럼 바로 종료"
fi

py_out=$(python3 -I - "$SHELL_BIN" 2>&1 <<'EOF'
import os, pty, re, select, signal, sys, time

def spawn():
    pid, fd = pty.fork()
    if pid == 0:
        os.execv(sys.argv[1], [sys.argv[1]])
    return pid, fd

def read_for(fd, sec):
    buf, end = b'', time.time() + sec
    while time.time() < end:
        if select.select([fd], [], [], 0.05)[0]:
            try:
                buf += os.read(fd, 4096)
            except OSError:
                break
    return buf.decode(errors='replace')

def send(fd, s, sec=0.4):
    os.write(fd, s.encode())
    return read_for(fd, sec)

def exited(pid, sec=1.0):
    end = time.time() + sec
    while time.time() < end:
        if os.waitpid(pid, os.WNOHANG) != (0, 0):
            return True
        time.sleep(0.05)
    return False

def gone(p):   # 프로세스가 없거나 좀비(회수만 안 된 상태)면 끝난 것
    try:
        return open(f'/proc/{p}/stat').read().rsplit(')', 1)[1].split()[0] == 'Z'
    except OSError:
        return True

def report(name, ok):
    print(('ok ' if ok else 'FAIL ') + name)

# 1. 작업이 없으면 바로 종료
pid, fd = spawn(); read_for(fd, 0.3)
send(fd, 'exit\n')
report('작업이 없으면 바로 종료', exited(pid))

# 2. 실행 중인 작업: 첫 exit는 경고, 두 번째 exit에서 SIGHUP 보내고 종료
pid, fd = spawn(); read_for(fd, 0.3)
out = send(fd, 'sleep 100 &\n')
job = int(re.search(r'\[1\] (\d+)', out).group(1))
out = send(fd, 'exit\n')
warned = '아직 끝나지 않은 작업이 1개' in out and 'Running  sleep 100' in out
report('실행 중인 작업이 있으면 첫 exit는 경고', warned and not exited(pid, 0.3))
send(fd, 'exit\n')
report('두 번째 exit에서 종료하고 남은 작업에 SIGHUP', exited(pid) and gone(job))

# 3. 중간에 다른 명령을 실행하면 다시 경고
pid, fd = spawn(); read_for(fd, 0.3)
out = send(fd, 'sleep 100 &\n')
job = int(re.search(r'\[1\] (\d+)', out).group(1))
send(fd, 'exit\n'); send(fd, 'echo hi\n')
out = send(fd, 'exit\n')
report('다른 명령 뒤 exit는 다시 경고', '아직 끝나지 않은 작업' in out and not exited(pid, 0.3))
send(fd, 'exit\n'); exited(pid)
if not gone(job):
    os.killpg(job, signal.SIGKILL)

# 3-1. 경고로 막힌 exit는 $?를 바꾸지 않는다: 이어서 친 exit는 직전 명령의 종료 코드(7)로 끝나야 한다
pid, fd = spawn(); read_for(fd, 0.3)
send(fd, 'sleep 100 &\n')
send(fd, "sh -c 'exit 7'\n")
out = send(fd, 'exit\n')
report('경고 문구에 exit와 Ctrl+D 안내', 'exit를 입력하거나 Ctrl+D를 누르세요' in out)
send(fd, 'exit\n')
code = None
end = time.time() + 1.0
while code is None and time.time() < end:
    r, st = os.waitpid(pid, os.WNOHANG)
    if r:
        code = os.WEXITSTATUS(st) if os.WIFEXITED(st) else -1
    time.sleep(0.05)
report('막힌 exit 뒤 exit는 직전 종료 코드(7)로 종료', code == 7)

# 4. 멈춘 작업(Ctrl+Z)도 경고하고, 종료할 때 SIGCONT로 깨워 SIGHUP으로 끝낸다
pid, fd = spawn(); read_for(fd, 0.3)
send(fd, 'sleep 100\n', 0.5); send(fd, '\x1a', 0.5)
job = [p for p in os.listdir('/proc') if p.isdigit() and gone(p) is False
       and open(f'/proc/{p}/cmdline').read() == 'sleep\x00100\x00']
out = send(fd, 'exit\n')
report('멈춘 작업도 경고', 'Stopped  sleep 100' in out)
send(fd, 'exit\n')
report('멈춘 작업도 종료 시 정리', exited(pid) and all(gone(p) for p in job))
EOF
)
for line in $(echo "$py_out" | grep -nE '^(ok|FAIL) ' | cut -d: -f1); do
    l=$(echo "$py_out" | sed -n "${line}p")
    if [ "${l%% *}" = ok ]; then
        PASS=$((PASS + 1)); echo "  ok    ${l#* }"
    else
        FAIL=$((FAIL + 1)); echo "  FAIL  ${l#* }"
    fi
done
echo "$py_out" | grep -qE '^(ok|FAIL) ' || { FAIL=$((FAIL + 1)); echo "  FAIL  pty 테스트 실행 실패"; echo "$py_out" | tail -5; }

finish "exit-guard"
