"""Drive a real terminal backend over a pseudo terminal; no GUI server needed."""
import errno
import os
import pty
import select
import subprocess
import sys
import time

master, slave = pty.openpty()
env = dict(os.environ, TERM="xterm", LINES="24", COLUMNS="80")
proc = subprocess.Popen([sys.argv[1]], stdin=slave, stdout=slave, stderr=slave, env=env)
os.close(slave)
output = bytearray()
try:
    deadline = time.monotonic() + 8
    sent = False
    while time.monotonic() < deadline:
        ready, _, _ = select.select([master], [], [], 0.1)
        if ready:
            try:
                chunk = os.read(master, 8192)
            except OSError as e:
                if e.errno != errno.EIO:
                    raise
                break
            if not chunk:
                break
            output.extend(chunk)
            if not sent and b"Command>" in output:
                os.write(master, b"set value 42\nquit\n")
                sent = True
        if proc.poll() is not None and not ready:
            break
    if proc.poll() is None:
        proc.wait(timeout=1)
    assert sent and proc.returncode == 0 and b"NCURSES_VALUE=42" in output, bytes(output)
    print("ncurses PTY interaction: PASS")
finally:
    os.close(master)
    if proc.poll() is None:
        proc.kill()
        proc.wait()
