#!/usr/bin/env python3
"""Drive the program through a pty, typing one line at a time so the
transcript interleaves prompts and typed input the way a real session does."""
import fcntl
import os
import struct
import subprocess
import sys
import termios
import threading
import time


def session(cmd, lines, cols=100, rows=400, gap=0.16):
    master, slave = os.openpty()
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))
    env = dict(os.environ, TERM="xterm-256color", COLUMNS=str(cols))
    p = subprocess.Popen(cmd, stdin=slave, stdout=slave, stderr=slave,
                         close_fds=True, env=env)
    os.close(slave)

    chunks = []

    def reader():
        while True:
            try:
                d = os.read(master, 65536)
            except OSError:
                return
            if not d:
                return
            chunks.append(d)

    t = threading.Thread(target=reader, daemon=True)
    t.start()

    for line in lines:
        time.sleep(gap)
        if p.poll() is not None:
            break
        os.write(master, (line + "\n").encode())
    time.sleep(0.8)

    try:
        p.wait(timeout=20)
    except subprocess.TimeoutExpired:
        p.kill()
    time.sleep(0.3)
    try:
        os.close(master)
    except OSError:
        pass
    t.join(timeout=2)
    return b"".join(chunks).decode("utf-8", "replace")


if __name__ == "__main__":
    out = sys.argv[1]
    sep = sys.argv.index("--")
    lines = sys.argv[2:sep]
    cmd = sys.argv[sep + 1:]
    text = session(cmd, lines)
    open(out, "w", encoding="utf-8", newline="").write(text)
    print(out, len(text), "chars")
