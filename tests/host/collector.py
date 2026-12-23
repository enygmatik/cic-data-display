"""Local IPC fixture, no access to a vehicle or upstream executable."""
import os
import re
import socket
import sys
import time

session, parent, fd = sys.argv[1:]
fd = int(fd)
assert os.getppid() == int(parent)
with socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM, fileno=fd if fd >= 0 else None) as sock:
    if fd < 0:
        sock.bind(session + "/ctl")
        sock.connect(session + "/ui")
    sock.settimeout(0.05)
    mask = None
    heard = time.monotonic()
    while os.getppid() == int(parent):
        try:
            page = re.fullmatch(rb"N57/1 PAGE [01] ([0-9a-f]+) 0", sock.recv(192))
            assert page
            mask = int(page[1], 16)
            heard = time.monotonic()
        except TimeoutError:
            assert time.monotonic() - heard < 3
        if mask is None:
            continue
        now = (time.clock_gettime_ns(time.CLOCK_MONOTONIC) // 1_000_000) & 0xffffffff
        values = {0: 1880, 1: 105 if os.path.exists("out/hot") else 92, 3: 1720, 4: 1000, 9: 40, 12: 300}
        messages = ["T ECU identificada / valores de solo lectura", "CAP 121b 0 1 DDE fixture"]
        messages += [f"S {i} {v} {now} 71" for i, v in values.items() if mask >> i & 1 and 0x121b >> i & 1]
        if os.path.exists("out/mute"):
            messages = ["T Sin respuesta de la ECU / poner contacto", "I ECU"]
        for message in messages:
            try:
                sock.send(("N57/1 " + message).encode())
            except (BlockingIOError, TimeoutError):
                pass        # the app is slow: like the real reader, drop it and go on
