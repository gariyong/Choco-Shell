#!/bin/sh
# test_b_hangup.sh - 터미널이 닫혀 쉘이 SIGHUP을 받으면 남은 작업도 정리하는지 [B]
. tests/lib.sh

echo "[hangup]"
py_out=$(python3 -I - "$SHELL_BIN" 2>&1 <<'EOF'
import fcntl, os, pty, select, signal, struct, sys, termios, time

BIN = sys.argv[1]

def spawn(explorer):
    pid, fd = pty.fork()
    if pid == 0:
        if explorer:   # 창 크기가 있으면 C의 파일 탐색 패널이 켜진다
            fcntl.ioctl(0, termios.TIOCSWINSZ, struct.pack('HHHH', 30, 100, 0, 0))
        os.environ['TERM'] = 'xterm'
        os.execv(BIN, [BIN])
    return pid, fd

def read_for(fd, sec):
    buf, end = b'', time.time() + sec
    while time.time() < end:
        if select.select([fd], [], [], 0.05)[0]:
            try:
                buf += os.read(fd, 65536)
            except OSError:
                break
    return buf

def running(cmd):   # 좀비가 아닌 해당 명령의 pid 목록
    found = []
    for p in filter(str.isdigit, os.listdir('/proc')):
        try:
            st = open(f'/proc/{p}/stat').read().rsplit(')', 1)[1].split()[0]
            c = open(f'/proc/{p}/cmdline').read()
        except OSError:
            continue
        if c == cmd and st != 'Z':
            found.append(int(p))
    return found

def wait_exit(pid, sec=2.0):
    end = time.time() + sec
    while time.time() < end:
        r, st = os.waitpid(pid, os.WNOHANG)
        if r:
            return st
        time.sleep(0.05)
    return None

for explorer, name in ((False, '일반 모드'), (True, '탐색 패널 모드')):
    pid, fd = spawn(explorer)
    read_for(fd, 1.0)
    os.write(fd, b'sleep 101 &\n'); read_for(fd, 0.5)          # 실행 중인 작업
    os.write(fd, b'sleep 102\n'); read_for(fd, 0.5)
    os.write(fd, b'\x1a'); read_for(fd, 0.5)                   # 멈춘 작업
    before = running('sleep\x00101\x00') and running('sleep\x00102\x00')
    os.kill(pid, signal.SIGHUP)                               # 터미널이 닫힘
    st = wait_exit(pid)
    time.sleep(0.3)
    left = running('sleep\x00101\x00') + running('sleep\x00102\x00')
    ok = bool(before) and st is not None and not left
    print(('ok ' if ok else 'FAIL ') + f'{name}: SIGHUP을 받으면 실행 중·멈춘 작업도 정리')
    for p in left:
        os.kill(p, signal.SIGKILL)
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

finish "hangup"
