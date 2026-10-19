"""Drive the life counter over USB serial and screenshot its framebuffer.

    python tools/dial.py "+3" "s" "d:out.png" ...

Each arg is sent as one command line; "d:FILE" dumps the 120x120 framebuffer
and writes it as a 240x240 PNG (via ImageMagick). "w:MS" sleeps.
Needs pyserial (esptool's uv venv has it).
"""
import re
import subprocess
import sys
import time
from pathlib import Path

import serial

ROOT = Path(__file__).resolve().parents[2]
HEX = re.findall(r'"([0-9a-f]{6})"', (ROOT / "art/scripts/palette.lua").read_text())
PAL = [bytes.fromhex(h) for h in HEX]  # index 0..31


def dump(port, out):
    port.reset_input_buffer()
    port.write(b"d\n")
    deadline = time.time() + 5
    buf = b""
    while b"FB120\n" not in buf:
        buf += port.read(port.in_waiting or 1)
        if time.time() > deadline:
            raise SystemExit("no framebuffer header")
    buf = buf.split(b"FB120\n", 1)[1]
    while len(buf) < 120 * 120:
        buf += port.read(120 * 120 - len(buf))
        if time.time() > deadline:
            raise SystemExit(f"short framebuffer ({len(buf)} bytes)")
    fb = buf[: 120 * 120]
    ppm = b"P6 120 120 255\n" + b"".join(PAL[i] if i < len(PAL) else b"\xff\x00\xff" for i in fb)
    subprocess.run(["magick", "ppm:-", "-filter", "point", "-resize", "200%", out], input=ppm, check=True)
    print("wrote", out)


def main():
    port = serial.Serial("/dev/ttyACM0", 115200, timeout=0.2)
    time.sleep(0.1)
    for cmd in sys.argv[1:]:
        if cmd.startswith("d:"):
            dump(port, cmd[2:])
        elif cmd.startswith("w:"):
            time.sleep(int(cmd[2:]) / 1000)
        else:
            port.write(cmd.encode() + b"\n")
            time.sleep(0.15)
            out = port.read(port.in_waiting).decode(errors="replace").strip()
            if out:
                print(out)


if __name__ == "__main__":
    main()
