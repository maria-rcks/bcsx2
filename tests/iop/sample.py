"""Makes the sound that `many-voices.c` and `effects.c` play: two sines with noise in 48 blocks that use every filter, and behind it a
square wave between the extremes. usage: sample.py SAMPLE.bin SAMPLE.h"""
import math, random, sys
from sound_model import FIRST, SECOND, clamp

random.seed(5)
out, old, older = bytearray(), 0, 0
for b in range(48):
    want = [int(12000 * math.sin((b * 28 + i) / 9) + 5000 * math.sin((b * 28 + i) / 2.3) + random.randint(-900, 900)) for i in range(28)]
    best = None
    for f in range(5):
        for shift in range(13):
            now, before, wrong, nibbles = old, older, 0, []
            for w in want:
                guess = now * FIRST[f] + before * SECOND[f] + 32 >> 6
                n = max(-8, min(7, round((w - guess) / (1 << 12 - shift))))
                now, before = clamp((n << 12 >> shift) + guess), now
                wrong += (now - w) ** 2
                nibbles.append(n & 15)
            if best is None or wrong < best[0]: best = wrong, f, shift, nibbles, now, before
    _, f, shift, nibbles, old, older = best
    # The loop begins at block 20.
    out += bytes([f << 4 | shift, 4 if b == 20 else 3 if b == 47 else 0]) + bytes(nibbles[i] | nibbles[i + 1] << 4 for i in range(0, 28, 2))
square = len(out)
out += b'\x00\x04' + b'\x77' * 14 + b'\x00\x03' + b'\x88' * 14
open(sys.argv[1], 'wb').write(out)
open(sys.argv[2], 'w').write(f'#define SQUARE {square}\nstatic unsigned char sample[{len(out) + 63 & ~63}] __attribute__((aligned(64))) = {{ {", ".join(map(str, out))} }};\n')
