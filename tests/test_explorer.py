#!/usr/bin/env python3
"""Linux/UNIX PTY 통합 테스트. Python 표준 라이브러리만 필요."""
import errno
import fcntl
import os
import pathlib
import pty
import select
import signal
import struct
import tempfile
import termios
import time

BIN = str(pathlib.Path(__file__).resolve().parents[1] / 'chocoShell')
with tempfile.TemporaryDirectory() as root:
    pid, fd = pty.fork()
    if pid == 0:
        os.chdir(root)
        fcntl.ioctl(0, termios.TIOCSWINSZ, struct.pack('HHHH', 24, 100, 0, 0))
        os.environ.update(HOME=root, TERM='xterm')
        os.environ.pop('MINISHELL_PLAIN', None)
        os.execv(BIN, [BIN])
    def receive(seconds=1):
        data = bytearray()
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if not select.select([fd], [], [], max(0, end-time.monotonic()))[0]: break
            try: block = os.read(fd, 65536)
            except OSError as e:
                if e.errno == errno.EIO: break
                raise
            if not block: break
            data.extend(block)
        return bytes(data)
    def command(text):
        os.write(fd, text.encode() + b'\n')
        return receive()
    def last_frame(data):
        return data.rsplit(b'\x1b[?25l',1)[-1]
    try:
        initial = receive(1.5)
        assert b'FILE EXPLORER' in initial and b'chocoShell $ ' in initial
        frame = last_frame(command('touch demo.c'))
        assert b'<C> \x1b[0mdemo.c' in frame, frame
        frame = last_frame(command('mkdir sub'))
        assert b'[/] \x1b[0msub' in frame, frame
        frame = last_frame(command('rm demo.c'))
        assert b'<C> \x1b[0mdemo.c' not in frame and b'[/] \x1b[0msub' in frame
        frame = last_frame(command('cd sub'))
        assert (root+'/sub').encode() in frame and b'0 entries' in frame
        assert b'hello' in command('echo hello | cat')
        # 100열 화면에서 쉘 패널은 65열: 60칸 + 공백 뒤 한글 단어를 통째로 이동.
        sample = pathlib.Path(root, 'sub', 'wrap.txt')
        sample.write_text('a'*60 + ' 작업이 완료되었습니다.\n' + 'b'*70 + '\n', encoding='utf-8')
        frame = last_frame(command('cat wrap.txt'))
        import re
        lines = re.findall(rb'\x1b\[\d+;1H\x1b\[0m(.*?)\x1b\[\d+;66H', frame)
        assert any(line.rstrip() == b'a'*60 for line in lines), lines
        assert any(line.startswith('작업이 완료되었습니다.'.encode()) for line in lines), lines
        assert any(line == b'b'*65 for line in lines), lines
        assert any(line.rstrip() == b'b'*5 for line in lines), lines
        # 입력 편집 시 기존 방향키 동작 유지.
        os.write(fd, b'echo ac\x1b[Db\n')
        assert any(line.rstrip() == b'abc' for line in re.findall(rb'\x1b\[\d+;1H\x1b\[0m(.*?)\x1b\[\d+;66H', last_frame(receive())))

        longdir = 'abcdefghijklmnopqrstuvwx'
        longfile = 'abcdefghijklmnopqrstuvwxyz0123456789.txt'
        pathlib.Path(root, 'sub', longdir).mkdir()
        pathlib.Path(root, 'sub', longdir, longfile).touch()
        command('cd ' + longdir)
        for width in (60, 90, 60, 100):
            fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack('HHHH', 24, width, 0, 0))
            frame = last_frame(receive(.6))
            side_width = width//3
            pattern = rb'\x1b\[\d+;' + str(width-side_width-1).encode() + rb'H\x1b\[90m\|\x1b\[0m(.*?)(?=\x1b\[\d+;\d+H|$)'
            lines = [re.sub(rb'\x1b\[[0-9;]*m', b'', line) for line in re.findall(pattern, frame)]
            expected = (root+'/sub/'+longdir).encode()
            chunks = [expected[i:i+side_width] for i in range(0,len(expected),side_width)]
            assert [line.rstrip() for line in lines[1:1+len(chunks)]] == chunks, lines
            names = lines[1+len(chunks):]
            assert names[0].startswith(b' [#] '), names
            rebuilt = b''.join(line[5:].rstrip() for line in names[:(len(longfile)+side_width-6)//(side_width-5)])
            assert rebuilt == longfile.encode(), (width, rebuilt, names)
        command('cd ..')
        os.write(fd,b'sleep 10\n');receive(.3);os.write(fd,b'\x03');assert b'chocoShell $ ' in receive()
        output = command('exit');assert b'\x1b[?1049l' in output
        _, status = os.waitpid(pid,0); pid = 0
        assert os.WIFEXITED(status)
        # 패널이 없는 --plain 모드에서는 프롬프트에 현재 경로가 보여야 한다 (F01).
        os.close(fd)
        pid, fd = pty.fork()
        if pid == 0:
            os.chdir(root); os.environ.update(HOME=root, TERM='xterm'); os.execv(BIN, [BIN, '--plain'])
        assert ('chocoShell:' + root + '$ ').encode() in receive(1)
        command('exit'); os.waitpid(pid,0); pid = 0
        print('PASS: explorer, touch, mkdir, rm, cd, pipe, Ctrl+C, terminal restore, plain prompt')
    finally:
        os.close(fd)
        if pid:
            try: os.kill(pid,signal.SIGHUP)
            except ProcessLookupError: pass
            os.waitpid(pid,0)
