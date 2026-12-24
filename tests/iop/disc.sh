#!/bin/bash
# Makes the two discs for `disc.c`. usage: disc.sh FOLDER, where DISC.IRX, MAIN.ELF, FILEIO and LOADFILE are, and the discs go two folders up.
# An image with two layers is the first layer, and behind it the second from its description on (sector 16). So the second
# layer's sectors count from there on, 16 lower than in an image of its own.
set -eu
cd "$1"; rm -rf first second; mkdir -p first second/SUB
cp DISC.IRX MAIN.ELF first/
echo "the first layer" > first/ONE.TXT
# An image with newer modules, as games have one: a list of files with 16 bytes for each, what is known about each, and the files.
python3 - FILEIO LOADFILE <<'P'
import struct, sys
whole = lambda d: d + bytes(-len(d) % 16)
files = [(n, open(n, 'rb').read()) for n in sys.argv[1:]]
about = whole(bytes([255, 255, 0, 2]) * len(files))
one = lambda name, extra, size: struct.pack('<10sHI', name.encode(), extra, size)
names = one('RESET', 0, 0) + one('ROMDIR', 0, 16 * (len(files) + 4)) + one('EXTINFO', 0, 4 * len(files))
names += b''.join(one(n, 4, len(d)) for n, d in files) + bytes(16)
open('first/IOPRP.IMG', 'wb').write(names + about + b''.join(whole(d) for n, d in files))
P
printf 'BOOT2 = cdrom0:\\MAIN.ELF;1\r\nVER = 1.00\r\nVMODE = NTSC\r\n' > first/SYSTEM.CNF
python3 -c 'import sys; sys.stdout.buffer.write(bytes(i * 7 + (i >> 8) & 255 for i in range(3000)))' > second/SUB/TWO.BIN
genisoimage -quiet -udf -l -o first.iso first
genisoimage -quiet -udf -l -o second.iso second
echo "one layer" > first/SINGLE.TXT
genisoimage -quiet -udf -l -o ../../disc-one-layer.iso first
python3 - <<'P'
first, second = open('first.iso', 'rb').read(), open('second.iso', 'rb').read()
size = int.from_bytes(first[16 * 2048 + 80:16 * 2048 + 84], 'little') * 2048
open('../../disc-two-layers.iso', 'wb').write(first[:size].ljust(size, b'\0') + second[16 * 2048:])
P
