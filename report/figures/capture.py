#!/usr/bin/env python3
"""Run the program attached to a pseudo-terminal so it produces real colour."""
import fcntl
import os
import struct
import subprocess
import sys
import termios


def capture(cmd, stdin_text=b"", cols=100, rows=400, echo=True):
    """echo=True feeds input through the pty so the typed text appears in the
    transcript, exactly as it would on a real terminal."""
    master, slave = os.openpty()
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))
    env = dict(os.environ, TERM="xterm-256color", COLUMNS=str(cols))

    if echo:
        p = subprocess.Popen(cmd, stdin=slave, stdout=slave, stderr=slave,
                             close_fds=True, env=env)
        os.close(slave)
        if stdin_text:
            os.write(master, stdin_text)
    else:
        p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=slave,
                             stderr=slave, close_fds=True, env=env)
        os.close(slave)
        if stdin_text:
            p.stdin.write(stdin_text)
        p.stdin.close()

    chunks = []
    while True:
        try:
            data = os.read(master, 65536)
        except OSError:
            break
        if not data:
            break
        chunks.append(data)
        if echo and p.poll() is not None:
            break
    os.close(master)
    p.wait()
    return b"".join(chunks).decode("utf-8", "replace")


if __name__ == "__main__":
    out_path = sys.argv[1]
    stdin_text = sys.argv[2].encode() if len(sys.argv) > 2 and sys.argv[2] else b""
    cmd = sys.argv[3:]
    text = capture(cmd, stdin_text)
    open(out_path, "w", encoding="utf-8").write(text)
    print(out_path, len(text), "chars")
