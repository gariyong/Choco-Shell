#!/usr/bin/env python3
# 개발자 C 통합 테스트: 실제 셸을 임시 HOME에서 실행한다.
import os, pathlib, subprocess, tempfile, time, re, resource
BIN = str(pathlib.Path(__file__).resolve().parents[1] / 'chocoShell')
with tempfile.TemporaryDirectory() as temp:
    root = pathlib.Path(temp)
    env = dict(os.environ, HOME=temp)
    def run(commands, **kw):
        return subprocess.run([BIN], input=commands, text=True, cwd=temp, env=env,
                              capture_output=True, timeout=8, **kw)
    def check(name, condition):
        assert condition, name
        print('PASS', name)
    r = run('echo hello > test.txt\necho world >> test.txt\ncat < test.txt\nsort < test.txt > sorted.txt\ncat < nonexistent.txt\nls nonexistent 2> error.txt\nls | grep txt\ncat test.txt | wc -l\ncat test.txt | sort | wc -l\ncat test.txt | grep hello > result.txt\ncat < test.txt | grep hello > combined.txt\nseq 1 100000 | wc -l\nyes | head -n 1\n')
    check('필수 입출력 및 파이프', r.returncode == 0 and (root/'test.txt').read_text()=='hello\nworld\n' and (root/'sorted.txt').read_text()=='hello\nworld\n' and (root/'result.txt').read_text()=='hello\n' and (root/'combined.txt').read_text()=='hello\n' and 'nonexistent' in (root/'error.txt').read_text() and 'nonexistent.txt' in r.stderr and r.stdout.splitlines()[-4:]==['2','2','100000','y'])
    r=run('pwd > pwd.txt\npwd\ncd /no_such_dir 2> builtin_error.txt\necho recovered\npwd > .\necho after\n')
    check('부모 내장 명령 FD 복구 및 오류 후 계속',r.stdout==temp+'\nrecovered\nafter\n' and (root/'pwd.txt').read_text()==temp+'\n' and 'cd' in (root/'builtin_error.txt').read_text() and 'directory' in r.stderr)
    r=run('   \n  echo original  \ncd /tmp\nexport HOME=/tmp\nhistory > '+temp+'/hist.txt\n')
    history=root/'.minishell_history'
    lines=history.read_text().splitlines()
    check('History 원문, 공백 제외, 시간, HOME 고정, 권한',any(x.endswith('  echo original  ') for x in lines) and all(x[21:].strip() for x in lines) and all(re.match(r'^\d{4}-\d\d-\d\d \d\d:\d\d:\d\d  ',x) for x in lines) and history.stat().st_mode & 0o777 == 0o600)
    r=run('history\n'); check('History 재실행 및 번호',r.stdout.startswith('1  ') and len(r.stdout.splitlines())==len(lines)+1)
    # 출력은 파일로 보내고, 테스트 종료 후 백그라운드 그룹을 정리한다.
    import signal
    start=time.monotonic()
    with open(root/'bg.log','w') as out:
        p=subprocess.run([BIN],input='sleep 10 | cat &\necho done\n',text=True,cwd=temp,env=env,stdout=out,stderr=out,timeout=3)
    bg=(root/'bg.log').read_text()
    m=re.search(r'^\[\d+\] (\d+)$',bg,re.M)
    try:
        check('백그라운드 파이프 즉시 반환',p.returncode==0 and time.monotonic()-start<3 and m and 'done' in bg)
    finally:
        if m:
            try: os.killpg(int(m.group(1)),signal.SIGTERM)
            except ProcessLookupError: pass
    r=run('echo diverted > diverted.txt | cat\nprintf ignored | cat < test.txt\n')
    check('명시적 리다이렉션 우선',r.stdout=='hello\nworld\n' and (root/'diverted.txt').read_text()=='diverted\n')
    # Linux /proc에서 셸 부모가 유지하는 FD를 직접 비교한다.
    p=subprocess.Popen([BIN],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,text=True,cwd=temp,env=env)
    try:
        p.stdin.write('echo ready\n');p.stdin.flush();assert p.stdout.readline().strip()=='ready'
        before=len(os.listdir(f'/proc/{p.pid}/fd'))
        p.stdin.write('echo x | cat | cat > /dev/null\npwd > /dev/null\n'*50+'echo done\n');p.stdin.flush();assert p.stdout.readline().strip()=='done'
        after=len(os.listdir(f'/proc/{p.pid}/fd'))
        check('50회 반복 및 부모 FD 누수',before==after)
    finally:
        p.stdin.close();p.wait(timeout=5);p.stdout.close()
    def limit(): resource.setrlimit(resource.RLIMIT_NOFILE,(8,8))
    r=run('echo x | cat | cat | cat\necho survived\n',preexec_fn=limit)
    check('파이프 생성 실패 후 계속',r.stdout=='survived\n' and 'pipe' in r.stderr)
    history.unlink(); target=root/'target';target.write_text('untouched');history.symlink_to(target)
    r=run('echo safe\nhistory\n');check('History 심볼릭 링크 차단',target.read_text()=='untouched' and 'history open' in r.stderr)

    # root 환경에서도 권한 거부를 확인하기 위해 일반 UID로 실행한다.
    with tempfile.TemporaryDirectory() as perm:
        d=pathlib.Path(perm); d.chmod(0o755)
        denied=d/'denied.txt'; denied.write_text('secret'); denied.chmod(0)
        home=d/'home'; home.mkdir(); home.chmod(0o777)
        opts={}
        if os.geteuid()==0:
            def demote(): os.setgroups([]); os.setgid(65534); os.setuid(65534)
            opts['preexec_fn']=demote
        else:
            home.chmod(0o700)
        try:
            rr=subprocess.run([BIN],input='cat < denied.txt\necho nope > denied.txt\necho survived\n',text=True,cwd=perm,env=dict(os.environ,HOME=str(home)),capture_output=True,timeout=5,**opts)
            check('실제 파일 접근 권한 거부 후 계속',rr.stdout=='survived\n' and rr.stderr.count('Permission denied')==2)
        finally: denied.chmod(0o600)
