#!/bin/sh
# test_process.sh - 프로세스 테스트 [B]   (make 후 프로젝트 최상위에서: sh tests/test_process.sh)
# 백그라운드(&)와 파이프(|) 항목은 A의 파서가 연산자를 인식해야 통과한다.
. tests/lib.sh

# 출력이 정확히 정해지지 않는 항목(시간, pid)용: result "설명" 조건결과(0/1) "실제 출력"
result() {
    if [ "$2" -eq 0 ]; then
        PASS=$((PASS + 1))
        echo "  ok    $1"
    else
        FAIL=$((FAIL + 1))
        echo "  FAIL  $1"
        echo "        actual:   $(printf '%s' "$3" | tr '\n' '|')"
    fi
}
now_ms() { echo $(($(date +%s%N) / 1000000)); }

echo "[process]"
check "외부 명령 실행 (F06)"      "echo hello"                 "hello"
check "인자 전달 (F06)"           "printf %s-%s a b"           "a-b"
check "없는 명령 (F21)"           "no_such_cmd_xyz
echo after"                                                    "MiniShell: no_such_cmd_xyz: No such file or directory
after"

t0=$(now_ms)
out=$(printf 'sleep 1\necho done\n' | "$SHELL_BIN" 2>&1)
ms=$(($(now_ms) - t0))
[ "$ms" -ge 1000 ] && [ "$out" = "done" ]
result "전경 실행 후 대기 (F07, ${ms}ms)" $? "$out"

# $(...)는 출력을 물려받은 백그라운드 sleep이 끝날 때까지 기다리므로 시간은 /dev/null로 따로 잰다.
t0=$(now_ms)
printf 'sleep 2 &\n' | "$SHELL_BIN" > /dev/null 2>&1
ms=$(($(now_ms) - t0))
[ "$ms" -lt 1000 ]
result "백그라운드 실행 즉시 반환 (F08, ${ms}ms)" $? ""

out=$(printf 'sleep 0.5 &\njobs\n' | "$SHELL_BIN" 2>&1)
echo "$out" | grep -Eq '^\[1\] [0-9]+$' && echo "$out" | grep -q '^\[1\] Running  sleep 0.5$'
result "작업 번호·PID 출력과 jobs (F08, F11)" $? "$out"

out=$(printf 'sleep 0.2 | sleep 0.3 &\nsleep 1\njobs\n' | "$SHELL_BIN" 2>&1)
echo "$out" | grep -q '^\[1\] Done  sleep 0.2 | sleep 0.3$' && ! echo "$out" | grep -q 'Running'
result "끝난 작업 Done 출력 후 jobs에서 제거 (F10, F11)" $? "$out"

# 터미널(pty)에서 Ctrl+C와 좀비를 확인한다
py_out=$(python3 -I - "$SHELL_BIN" 2>&1 <<'EOF'
import os, pty, re, select, signal, sys, time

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

def children_of(ppid):
    found = []   # (상태, 명령줄)
    for p in filter(str.isdigit, os.listdir('/proc')):
        try:
            fields = open(f'/proc/{p}/stat').read().rsplit(')', 1)[1].split()
            cmd = open(f'/proc/{p}/cmdline').read().replace('\0', ' ').strip()
        except OSError:
            continue
        if int(fields[1]) == ppid:
            found.append((fields[0], cmd))
    return found

out = ''
os.write(fd, b'sleep 100 &\n'); out += read_for(0.3)
os.write(fd, b'sleep 0.1 &\n'); out += read_for(0.3)
os.write(fd, b'sleep 50\n'); out += read_for(1.0)
zombies = [c for c in children_of(pid) if c[0] == 'Z']
os.write(fd, b'\x03'); out += read_for(0.5)
left = [c[1] for c in children_of(pid)]
os.write(fd, b'jobs\n'); out += read_for(0.5)
alive = os.waitpid(pid, os.WNOHANG) == (0, 0)

m = re.search(r'\[1\] (\d+)', out)
if m:
    os.killpg(int(m.group(1)), signal.SIGKILL)
os.write(fd, b'exit\n'); read_for(0.3)
os.kill(pid, signal.SIGKILL)
os.waitpid(pid, 0)

def report(name, ok):
    print(('ok ' if ok else 'FAIL ') + name)
report('전경 실행 중에도 끝난 백그라운드 작업 즉시 회수, 좀비 없음 (F10)', not zombies)
report('Ctrl+C 후 쉘 유지 (F09)', alive)
report('Ctrl+C는 전경 명령만 종료, 백그라운드 작업은 유지 (F09)',
       'sleep 50' not in left and 'sleep 100' in left and 'Running  sleep 100' in out)
out1 = out

# 작업 제어 (F12): 새 쉘에서 Ctrl+Z → jobs → bg → fg → Ctrl+C, 그리고 전경 cat의 터미널 입력
pid, fd = pty.fork()
if pid == 0:
    os.execv(sys.argv[1], [sys.argv[1]])
def state_of(cmd):
    return [s for s, c in children_of(pid) if c == cmd]

out = read_for(0.3)
os.write(fd, b'sleep 50\n'); out += read_for(0.5)
os.write(fd, b'\x1a'); out += read_for(0.5)
stopped = state_of('sleep 50')
os.write(fd, b'jobs\n'); out += read_for(0.3)
listed = '[1] Stopped  sleep 50' in out
os.write(fd, b'bg\n'); out += read_for(0.5)
resumed = state_of('sleep 50')
os.write(fd, b'fg %1\n'); out += read_for(0.5)
os.write(fd, b'\x03'); out += read_for(0.5)
after_fg = state_of('sleep 50')
mark = len(out)
os.write(fd, b'jobs\n'); out += read_for(0.3)
os.write(fd, b'cat\n'); out += read_for(0.3)
os.write(fd, b'hello\n'); out += read_for(0.3)
os.write(fd, b'\x04'); out += read_for(0.3)
cat_ok = out.count('hello') >= 2 and 'Stopped  cat' not in out
alive = os.waitpid(pid, os.WNOHANG) == (0, 0)
os.kill(pid, signal.SIGKILL)
os.waitpid(pid, 0)

report('Ctrl+Z로 전경 작업 정지, jobs에 Stopped 표시 (F12)',
       stopped == ['T'] and 'Stopped  sleep 50' in out and listed)
report('bg로 정지된 작업을 백그라운드에서 재개 (F12)', resumed == ['S'] and '[1] sleep 50 &' in out)
report('fg %1로 전경 복귀 후 Ctrl+C로 종료, 목록에서 제거 (F12)',
       after_fg == [] and 'sleep 50' not in out[mark:] and alive)
report('전경 명령이 터미널 입력을 읽음 (tcsetpgrp, F12)', cat_ok)
print('OUT ' + (out1 + ' || ' + out).replace('\r', '').replace('\n', '|'))
EOF
)
py_detail=$(echo "$py_out" | sed -n 's/^OUT //p')
for line in $(echo "$py_out" | grep -nE '^(ok|FAIL) ' | cut -d: -f1); do
    l=$(echo "$py_out" | sed -n "${line}p")
    [ "${l%% *}" = ok ]
    result "${l#* }" $? "$py_detail"
done

finish "process"
st=$?
# B 추가 기능 테스트 (tests/test_b_*.sh)
for t in tests/test_b_*.sh; do
    [ -f "$t" ] && { sh "$t" || st=1; }
done
exit $st
