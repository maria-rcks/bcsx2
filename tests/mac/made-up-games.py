"""Makes a folder of games that don't exist, to look at the library with: discs of 40 KB with nothing but a
main folder and a SYSTEM.CNF, and a picture beside some of them.
usage: python3 -I tests/mac/made-up-games.py FOLDER [HOW MANY]"""
import math
import pathlib
import struct
import sys
import zlib

NAMES = ["Paper Kites", "Harbor Lights", "The Last Orchard", "Copper Canyon Rally", "Moth and Lantern", "Tidebreaker", "Little Giants of Winter",
         "Nine Bells", "Saltwater Racing 2", "Quiet Machines", "Ember Road", "The Clockmaker’s Extraordinary Night Garden", "Low Orbit", "Fox Parade"]
FIRST = ["Amber", "Hollow", "Silver", "Distant", "Crooked", "Velvet", "Broken", "Northern", "Electric", "Sleeping"]
SECOND = ["Harvest", "Signal", "Kingdom", "Harbor", "Circuit", "Garden", "Voyage", "Tower", "River", "Parade",
          "Orbit", "Winter", "Lantern", "Canyon", "Arcade", "Forest", "Engine", "Island", "Echo", "Compass"]


def disc(volume, serial):
    d = bytearray(20 * 2048)
    cnf = f"BOOT2 = cdrom0:\\{serial[:4]}_{serial[5:8]}.{serial[8:]};1\r\nVER = 1.00\r\nVMODE = NTSC\r\n".encode()
    name = b"SYSTEM.CNF;1"
    v, f, c = 16 * 2048, 18 * 2048, 19 * 2048
    d[v:v + 6] = b"\x01CD001"
    d[v + 40:v + 72] = volume.encode()[:32].ljust(32)
    struct.pack_into("<I", d, v + 158, 18)
    struct.pack_into("<I", d, v + 166, 2048)
    d[f] = 34
    d[f + 32] = 1
    e = f + 34
    d[e] = 33 + len(name)
    struct.pack_into("<I", d, e + 2, 19)
    struct.pack_into("<I", d, e + 10, len(cnf))
    d[e + 32] = len(name)
    d[e + 33:e + 33 + len(name)] = name
    d[c:c + len(cnf)] = cnf
    return bytes(d)


def png(w, h, dot):
    rows = b"".join(b"\0" + bytes(x for i in range(w) for x in dot(i / w, j / h)) for j in range(h))
    part = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    return b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress(rows, 6)) + part(b"IEND", b"")


def picture(n, w, h):
    """Hills under a sun, in colors of its own."""
    turn = n * 2.399
    tone = lambda k, light: [int(255 * light * (0.55 + 0.4 * math.cos(turn + k + p))) for p in (0, 2.1, 4.2)]
    sky, low, sun, hills = tone(0, 0.7), tone(1, 1.0), tone(3, 1.05), [tone(2 + i / 3, 0.75 - i * 0.2) for i in range(3)]
    sx, sy, size = 0.3 + 0.4 * (n % 3) / 2, 0.28 + 0.05 * (n % 4), 0.13 + 0.03 * (n % 3)

    def dot(x, y):
        for i in (2, 1, 0):
            if y > 0.55 + i * 0.14 + 0.06 * math.sin(x * (5 + i) + turn * (i + 1)):
                return [min(255, c) for c in hills[i]]
        if (x - sx) ** 2 + ((y - sy) * h / w) ** 2 < size ** 2:
            return [min(255, c) for c in sun]
        return [min(255, int(a + (b - a) * y * 1.6)) for a, b in zip(sky, low)]
    return png(w, h, dot)


folder = pathlib.Path(sys.argv[1])
count = int(sys.argv[2]) if len(sys.argv) > 2 else 9
folder.mkdir(parents=True, exist_ok=True)
names = NAMES + [f"{a} {b}" for b in SECOND for a in FIRST]
for n, name in enumerate(names[:count]):
    (folder / f"{name}.iso").write_bytes(disc(name.upper().replace(" ", "_").encode("ascii", "ignore").decode(), f"TEST-{10000 + n}"))
    # Two in three have a picture. One is wide and one is square, since people's pictures are.
    if n % 3 != 2:
        w, h = (320, 180) if n == 3 else (240, 240) if n == 6 else (210, 300)
        (folder / f"{name}.png").write_bytes(picture(n, w, h))
print(f"{min(count, len(names))} games in {folder}")
