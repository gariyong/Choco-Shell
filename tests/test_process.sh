#!/bin/sh
# 개발자 B 기능 테스트: 외부 명령어, 전경/후경 실행, jobs, 좀비 방지, Ctrl+C
# 사용법: sh tests/test_process.sh [쉘 실행 파일]   (기본값 tests/minishell_b)
BIN=${1:-tests/minishell_b}
pass=0
fail=0
ok() { echo "통과: $1"; pass=$((pass + 1)); }
ng() { echo "실패: $1"; echo "$2" | sed 's/^/    | /'; fail=$((fail + 1)); }
now() { date +%s%N; }

# 1. 외부 명령어 실행 (F06)
out=$(printf 'ls -l /\n' | "$BIN" 2>&1)
echo "$out" | grep -q 'usr' && ok "외부 명령어 실행 (ls -l /)" || ng "외부 명령어 실행" "$out"

# 2. 없는 명령어는 오류를 내고 쉘은 계속 실행
out=$(printf 'invalidcommand\necho alive\n' | "$BIN" 2>&1)
echo "$out" | grep -q 'invalidcommand: command not found' && echo "$out" | grep -q '\$ alive' \
    && ok "없는 명령어 오류 후 쉘 유지" || ng "없는 명령어 오류 후 쉘 유지" "$out"

# 3. 전경 실행은 끝날 때까지 기다림 (F07)
t0=$(now)
out=$(printf 'sleep 1\necho after\n' | "$BIN" 2>&1)
ms=$((($(now) - t0) / 1000000))
[ "$ms" -ge 1000 ] && echo "$out" | grep -q 'after' && ok "전경 실행 대기 (${ms}ms)" || ng "전경 실행 대기 (${ms}ms)" "$out"

# 4. 후경 실행은 바로 다음 입력을 받음 + PID 출력 + jobs (F08, F11)
# $(...)는 출력을 물려받은 후경 sleep이 끝날 때까지 기다리므로 시간은 /dev/null로 따로 잰다.
t0=$(now)
printf 'sleep 2 &\njobs\n' | "$BIN" > /dev/null 2>&1
ms=$((($(now) - t0) / 1000000))
out=$(printf 'sleep 2 &\njobs\n' | "$BIN" 2>&1)
[ "$ms" -lt 1000 ] && echo "$out" | grep -Eq '\[1\] [0-9]+' && echo "$out" | grep -q '\[1\] Running  sleep 2' \
    && ok "후경 실행 즉시 반환 + jobs 표시 (${ms}ms)" || ng "후경 실행 즉시 반환 + jobs 표시 (${ms}ms)" "$out"

# 5. 끝난 후경 작업(파이프 포함)은 Done 출력 후 jobs에서 사라짐 (F10, F11)
out=$(printf 'sleep 0.2 | sleep 0.3 &\nsleep 1\njobs\n' | "$BIN" 2>&1)
echo "$out" | grep -q '\[1\] Done  sleep 0.2 | sleep 0.3' && ! echo "$out" | grep -q 'Running' \
    && ok "끝난 후경 작업 회수 및 jobs에서 제거" || ng "끝난 후경 작업 회수 및 jobs에서 제거" "$out"

# 6. 터미널(pty)에서: 전경 실행 중 좀비 없음(SIGCHLD), Ctrl+C는 전경만 종료 (F09, F10)
py_out=$(python3 -I - "$BIN" 2>&1 <<'EOF'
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
    # (상태, 명령줄) 목록
    found = []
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
os.waitpid(pid, 0)

ok = True
def check(name, cond):
    global ok
    print(('통과: ' if cond else '실패: ') + name)
    ok = ok and cond
check('전경 실행 중에도 끝난 후경 작업 즉시 회수 (좀비 없음)', not zombies)
check('Ctrl+C 후 쉘 유지', alive)
check('Ctrl+C는 전경 sleep만 종료, 후경 작업은 유지',
      'sleep 50' not in left and 'sleep 100' in left and 'Running  sleep 100' in out)
if not ok:
    print('    | ' + out.replace('\n', '\n    | '))
EOF
)
echo "$py_out"
pass=$((pass + $(echo "$py_out" | grep -c '^통과')))
fail=$((fail + $(echo "$py_out" | grep -c '^실패')))

echo "결과: 통과 $pass, 실패 $fail"
[ "$fail" -eq 0 ]
