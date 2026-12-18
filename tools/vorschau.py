"""Baut die Vorschau und legt alle Ansichten als PNG in den Ordner "vorschau"."""
import glob
import os
import struct
import subprocess
import sys
import zlib

wurzel = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ziel = os.path.join(wurzel, "vorschau")
core = os.environ.get("PLATFORMIO_CORE_DIR") or os.path.expanduser("~/.platformio")
pio = os.path.join(core, "penv/Scripts/pio.exe")
os.makedirs(ziel, exist_ok=True)
if subprocess.call([pio, "run", "-s", "-e", "vorschau"], cwd=wurzel):
    sys.exit(1)
subprocess.check_call([os.path.join(wurzel, ".pio/build/vorschau/program.exe"), ziel])


def block(art, daten):
    return struct.pack(">I", len(daten)) + art + daten + struct.pack(">I", zlib.crc32(art + daten))


for pfad in glob.glob(os.path.join(ziel, "*.ppm")):
    with open(pfad, "rb") as f:
        b, h, _ = map(int, f.readline().split()[1:])
        roh = f.read()
    zeilen = b"".join(b"\0" + roh[y * b * 3 : (y + 1) * b * 3] for y in range(h))
    with open(pfad[:-4] + ".png", "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + block(b"IHDR", struct.pack(">IIBBBBB", b, h, 8, 2, 0, 0, 0)))
        f.write(block(b"IDAT", zlib.compress(zeilen)) + block(b"IEND", b""))
    os.remove(pfad)
