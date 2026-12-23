"""Plays the log of `effects.c` on a model of one half of the chip. Written from psx-spx, as the code was: it finds mistakes in the code,
and none in the document. usage: effects.py LOG RECORDING.wav SAMPLE.bin"""
import re, sys
from multiprocessing import Pool
from sound_model import Voice, clamp, recording, sample, signed, times

log, data = open(sys.argv[1]).read(), open(sys.argv[3], 'rb').read()
heard = recording(sys.argv[2])
puts = [(int(a), int(b, 16), int(c, 16)) for a, b, c in re.findall(r'^put (\d+) (\w+) (\w+)', log, re.M)]
parts = [(int(a), b) for a, b in re.findall(r'^part (\d+) (.*)', log, re.M)]
SIDES = 0, 1
# The filter between the chip's 48000 samples and the reverb's 24000.
FILTER = [-1, 0, 2, 0, -10, 0, 35, 0, -103, 0, 266, 0, -616, 0, 1332, 0, -2960, 0, 10246, 16384]
FILTER += FILTER[-2::-1]

class Half:
    def __init__(self, odd=0, level=1, timer=0):
        self.voices = [Voice() for _ in range(24)]
        self.regs, self.memory = {}, {}
        self.level, self.timer, self.odd = level, timer, odd
        self.at = self.count = 0
        self.into, self.back = [[0] * 39, [0] * 39], [[0] * 39, [0] * 39]

    def reg(self, at): return self.regs.get(at, 0)
    def far(self, at): return (self.reg(at) & 15) << 16 | self.reg(at + 2)
    def mask(self, at): return self.reg(0x400 + at) | self.reg(0x402 + at) << 16

    def put(self, at, x):
        self.regs[at] = x
        if 0x400 <= at < 0x580:
            v, what = self.voices[at - 0x400 >> 4], at & 14
            if what == 4: v.pitch = x
            if what == 6: v.adsr1 = x
            if what == 8: v.adsr2 = x
        if 0x5a0 <= at < 0x5a8:
            for i in range(16):
                if not x >> i & 1: continue
                n = i + (at & 2) * 8
                if at < 0x5a4: self.voices[n].on(sample(data, self.far(0x5c0 + 12 * n) * 2 - 0x5010))
                else: self.voices[n].off()
        if at in (0x6e0, 0x6e2): self.at = self.far(0x6e0)

    def noise(self):
        attr, n = self.reg(0x59a), self.level
        self.timer -= 4 + (attr >> 8 & 3)
        if self.timer >= 0: return
        self.level = (n << 1 | (n >> 15 ^ n >> 12 ^ n >> 11 ^ n >> 10 ^ 1) & 1) & 0xffff
        for _ in range(2):
            if self.timer < 0: self.timer += 0x20000 >> (attr >> 10 & 15)

    def reverb(self, given):
        start = self.far(0x6e0)
        size = ((self.reg(0x73c) & 15) << 16 | 0xffff) - start + 1
        far = [self.far(0x6e4 + 4 * k) for k in range(22)]
        iir, comb1, comb2, comb3, comb4, wall, apf1, apf2, left, right = (signed(self.reg(0x79c + 2 * k)) for k in range(10))
        def place(d): return start + (self.at - start + d) % size
        def get(d): return self.memory.get(place(d), 0)
        def store(d, x): self.memory[place(d)] = clamp(x)
        on, out = self.reg(0x59a) & 0x80, []
        for s in SIDES:
            if on:
                x = times(given[s], (left, right)[s])
                # To the same side, and across to the other.
                for to, source in ((far[2 + s], far[8 + s]), (far[10 + s], far[17 - s])):
                    before = get(to - 1)
                    store(to, times(x + times(get(source), wall) - before, iir) + before)
            y = times(get(far[4 + s]), comb1) + times(get(far[6 + s]), comb2) + times(get(far[12 + s]), comb3) + times(get(far[14 + s]), comb4)
            for to, back, by in ((far[18 + s], far[0], apf1), (far[20 + s], far[1], apf2)):
                before = get(to - back)
                y = clamp(y - times(before, by))
                if on: store(to, y)
                y = times(y, by) + before
            out.append(clamp(y))
        self.at = start + (self.at - start + 1) % size
        return out

    def next(self):
        self.noise()
        bent, noisy = self.mask(0x180), self.mask(0x184)
        dry, wet, before = [0, 0], [0, 0], 0
        ways = [(dry, 0, self.mask(0x188)), (dry, 1, self.mask(0x190)), (wet, 0, self.mask(0x18c)), (wet, 1, self.mask(0x194))]
        for n, v in enumerate(self.voices):
            if not v.phase:
                before = 0
                continue
            before = v.next(signed(self.level) if noisy >> n & 1 else None, before if n and bent >> n & 1 else None)
            for total, side, mask in ways:
                if mask >> n & 1: total[side] += times(before, signed(self.reg(0x400 + n * 16 + side * 2) << 1))
        self.count += 1
        low = [0, 0]
        for s in SIDES: self.into[s] = [clamp(wet[s])] + self.into[s][:38]
        if self.count & 1 == self.odd: low = self.reverb([clamp(sum(a * b for a, b in zip(FILTER, self.into[s])) >> 15) for s in SIDES])
        out = []
        for s in SIDES:
            self.back[s] = [low[s]] + self.back[s][:38]
            echo = clamp(sum(a * b for a, b in zip(FILTER, self.back[s])) >> 14)
            out.append(times(clamp(clamp(dry[s]) + times(echo, signed(self.reg(0x78c + 2 * s)))), 0x7ffe))
        return tuple(out)

def play(half, first, last, most=10 ** 9, full=None):
    """How many samples from `first` on are others than the recording's, and the first of them. `full` is a voice whose envelope is all
    the way up by then."""
    wrong, where = 0, None
    for _, at, x in (p for p in puts if p[0] < first): half.put(at, x)
    if full is not None: half.voices[full].phase, half.voices[full].level = 3, 32767
    todo = iter([p for p in puts if first <= p[0] < last] + [(last, 0, 0)])
    when, at, x = next(todo)
    for i in range(first, last):
        while when == i:
            half.put(at, x)
            when, at, x = next(todo)
        if half.next() != heard[i]:
            wrong += 1
            if where is None: where = i - first
            if wrong > most: break
    return wrong, where

def judge(n):
    first, name = parts[n]
    last = parts[n + 1][0] - 60 if n + 1 < len(parts) else puts[-1][0]
    # What the chip did before isn't in the log: whether the reverb runs in the even samples or in the odd ones, and where the noise was.
    if name == 'noise':
        first += 40
        def loud(level): return times(times(times(signed(level), 32767), 0x7ffe), 0x7ffe)
        ways = [(0, level, timer) for level in range(65536) if loud(level) == heard[first][0] for timer in range(8)]
        # The clock can have gone on in the very first sample. Then the level before is half of this one.
        ways += [(0, level >> 1 | top, timer) for _, level, timer in ways for top in (0, 0x8000)]
        full = 6
    else: ways, full = [(0,), (1,)], None
    way = min(ways, key=lambda w: play(Half(*w), first, min(last, first + (60 if full else 3500)), 400, full)[0], default=(0,))
    wrong, where = play(Half(*way), first, last, full=full)
    loudest = max(abs(x) for pair in heard[first:last] for x in pair)
    return bool(wrong), f'{"WRONG" if wrong else "ok   "} {name}: {last - first - wrong} of {last - first} samples as the model, the loudest {loudest}{f", the first other one is {where}" if wrong else ""}'

if __name__ == '__main__':
    with Pool() as pool: results = pool.map(judge, range(len(parts)), chunksize=1)
    for _, line in results: print(line)
    sys.exit(any(wrong for wrong, _ in results) or len(parts) != 5)
