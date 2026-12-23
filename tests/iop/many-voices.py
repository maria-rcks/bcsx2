"""Works out what `many-voices.c` has to sound like, sample by sample. Written from psx-spx, as the code was: it finds mistakes in the
code, and none in the document. usage: many-voices.py LOG RECORDING.wav SAMPLE.bin"""
import re, struct, sys
from multiprocessing import Pool
from sound_model import Voice, clamp, recording, sample, signed, times, unpack

log, data = open(sys.argv[1]).read(), open(sys.argv[3], 'rb').read()
heard = recording(sys.argv[2])
notes = [tuple(map(int, m)) for m in re.findall(r'^note' + r' (\d+)' * 8, log, re.M)]
first, last = notes[0][0], notes[-1][0]

def mixed(x):
    x ^= x << 13 & 0xffffffff
    x ^= x >> 17
    return x ^ x << 5 & 0xffffffff
tone, x = [], 0x12345678
for _ in range(4099):
    x = mixed(x)
    tone.append(signed(x) >> 5)

def anything(x):
    """The blocks of the voices that are streamed."""
    while True:
        words = []
        for _ in range(4):
            x = mixed(x)
            words.append(x)
        yield unpack(b'\3\0' + struct.pack('<4I', *words)[2:], 0, 0)[0]

def play(n):
    """What voice `n` gives to each side."""
    out, voice, l, r = [], Voice(), 0, 0
    orders = {}
    for i, note in enumerate(notes):
        if note[1] == n: orders[note[0]] = note
        # From the fifth on, every note ends the one of 22 before.
        if i >= 26 and notes[i - 22][1] == n: orders.setdefault(note[0], None)
    for i in range(first, last):
        if i in orders:
            if orders[i] is None: voice.off()
            else:
                _, _, l, r, voice.pitch, voice.adsr1, voice.adsr2, start = orders[i]
                l, r = signed(l << 1), signed(r << 1)
                voice.on(sample(data) if start == 0x5010 else anything(0x1000 + (start - 0x10000) // 2048))
        if not voice.phase:
            out.append(None)
            continue
        x = voice.next()
        out.append((x * l >> 15, x * r >> 15))
    return out

def both(one, two):
    """The first half of the chip goes through the second."""
    return times(clamp(two + times(times(clamp(one), 0x7ffe), 0x7fff)), 0x7ffe)

def main():
    def stream(i, side): return times(tone[(i - begun + 2000 * side) % 4099], 0x7fff)
    # The stream begins with the next half of its buffer. Which sample that is shows before the first voice.
    asked = int(re.search(r'^stream (\d+)', log, re.M)[1])
    for begun in range(asked, asked + 600):
        if all(heard[i] == (both(stream(i, 0), 0), both(stream(i, 1), 0)) for i in range(first - 500, first)): break
    else:
        print('WRONG the stream is not what was sent')
        return 1
    voices = sorted({n[1] for n in notes})
    with Pool() as pool: parts = pool.map(play, voices, chunksize=1)
    wrong, most = [], 0
    for i in range(first, last):
        sums = [[stream(i, 0), stream(i, 1)], [0, 0]]
        busy = 0
        for n, part in zip(voices, parts):
            x = part[i - first]
            if x is None: continue
            busy += 1
            sums[n // 24][0] += x[0]
            sums[n // 24][1] += x[1]
        most = max(most, busy)
        if heard[i] != tuple(both(sums[0][k], sums[1][k]) for k in (0, 1)): wrong.append(i - first)
    print(f'{"WRONG" if wrong else "ok   "} {len(notes)} notes, up to {most} voices at once: {last - first - len(wrong)} of {last - first} samples as the model{f", the first other one is {wrong[0]}" if wrong else ""}')
    return bool(wrong)
if __name__ == '__main__': sys.exit(main())
