"""Turns a module into the newer kind (0xff81), as later versions of Sony's tools make them. There, all upper halves of
one address hang together in a chain: relocation 250 names the first place, 251 the address, and every place holds the
distance to the next.
usage: newer.py MODULE.irx NEWER.irx"""
import struct, sys

d = bytearray(open(sys.argv[1], 'rb').read())
word = lambda at: struct.unpack_from('<I', d, at)[0]
programs, sections = word(28), word(32)
program_size, program_count, section_size, section_count = struct.unpack_from('<4H', d, 42)
code = next(word(programs + i * program_size + 4) for i in range(program_count) if word(programs + i * program_size) == 1)
struct.pack_into('<H', d, 16, 0xff81)
for i in range(section_count):
    head = sections + i * section_size
    at, count = word(head + 16), word(head + 20) // 8
    if word(head + 4) != 9 or count == 0: continue
    others, chains, open_ones = [], {}, []
    for place, kind in [(word(at + k * 8), word(at + k * 8 + 4)) for k in range(count)]:
        if kind & 255 == 5:
            open_ones.append(place)
            continue
        if kind & 255 == 6 and open_ones:
            low = struct.unpack_from('<h', d, code + place)[0]
            for p in open_ones:
                address = (struct.unpack_from('<H', d, code + p)[0] << 16) + low & 0xffffffff
                chains.setdefault(address, []).append(p)
            open_ones = []
        others.append((place, kind))
    new = []
    for address, places in chains.items():
        places.sort()
        for a, b in zip(places, places[1:] + [None]): struct.pack_into('<H', d, code + a, (b - a) // 4 if b else 0)
        new += [(places[0], 250), (address, 251)]
    new += others
    if len(new) > count:
        at = len(d)
        d += bytes(len(new) * 8)
        struct.pack_into('<I', d, head + 16, at)
    struct.pack_into('<I', d, head + 20, len(new) * 8)
    for k, pair in enumerate(new): struct.pack_into('<II', d, at + k * 8, *pair)
open(sys.argv[2], 'wb').write(d)
