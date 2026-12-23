"""A voice of the sound chip, written from psx-spx (its chapter on the sound chip of the first PlayStation) and ps2sdk's names of the
registers. The code in src/iop/spu comes from the same documents, so this finds mistakes in the code, and none in the documents.

`many-voices.py` and `effects.py` build on it. The table for the interpolation is read from the code."""
import re, struct

FIRST, SECOND = (0, 60, 115, 98, 122), (0, 0, -52, -55, -60)

def clamp(x): return -32768 if x < -32768 else 32767 if x > 32767 else x
def signed(x): return ((x & 0xffff) ^ 0x8000) - 0x8000
def times(a, b): return a * b >> 15

def table():
    text = open('src/iop/spu/tables.blood').read()
    start = text.index('GAUSS: [i32; 512] = [') + 21
    return [int(x) for x in re.findall(r'-?\d+', text[start:text.index(']', start)])]
GAUSS = table()

def recording(path):
    data = open(path, 'rb').read()[44:]
    return [struct.unpack_from('<hh', data, i) for i in range(0, len(data) - 3, 4)]

def unpack(block, old, older):
    """The 28 samples of 16 bytes."""
    shift, f, out = block[0] & 15, block[0] >> 4 & 7, []
    if shift > 12: shift = 9
    for i in range(28):
        nibble = (block[2 + i // 2] >> 4 * (i & 1) & 15 ^ 8) - 8
        old, older = clamp((nibble << 12 >> shift) + (old * FIRST[f] + older * SECOND[f] + 32 >> 6)), old
        out.append(old)
    return out, old, older

def sample(data, at=0):
    """The blocks of a sound from `at` on, round and round."""
    again, old, older = at, 0, 0
    while True:
        out, old, older = unpack(data[at:at + 16], old, older)
        flags = data[at + 1]
        if flags & 4: again = at
        yield out
        at = again if flags & 1 else at + 16

class Voice:
    """`phase`: 0 silent, 1 attack, 2 decay, 3 sustain, 4 release."""
    def __init__(self):
        self.pitch = self.adsr1 = self.adsr2 = self.phase = self.level = self.count = self.at = self.part = 0
        self.held = [0] * 31

    def on(self, blocks):
        self.blocks = blocks
        self.held = [0, 0, 0] + next(blocks)
        self.at = self.part = self.level = self.count = 0
        self.phase = 1

    def off(self):
        if self.phase: self.phase, self.count = 4, 0

    def climb(self, curved, down, shift, step, never):
        by = 7 - step
        if down: by = ~by
        by <<= max(0, 11 - shift)
        add = 0x8000 >> max(0, shift - 11)
        if curved and not down and self.level > 0x6000:
            if shift < 10: by >>= 2
            elif shift > 10: add >>= 2
            else: by, add = by >> 1, add >> 1
        elif curved and down: by = by * self.level >> 15
        self.count += add if never else max(1, add)
        if self.count & 0x8000: self.count, self.level = 0, max(0, min(32767, self.level + by))

    def envelope(self):
        a, b, phase = self.adsr1, self.adsr2, self.phase
        if phase == 1:
            self.climb(a >> 15, 0, a >> 10 & 31, a >> 8 & 3, a >> 8 & 127 == 127)
            if self.level == 32767: self.phase, self.count = 2, 0
        elif phase == 2:
            self.climb(1, 1, a >> 4 & 15, 0, False)
            if self.level <= (a & 15) + 1 << 11: self.phase, self.count = 3, 0
        elif phase == 3: self.climb(b >> 15, b >> 14 & 1, b >> 8 & 31, b >> 6 & 3, b >> 6 & 127 == 127)
        else:
            self.climb(b >> 5 & 1, 1, b & 31, 0, b & 31 == 31)
            if self.level == 0: self.phase = 0

    def next(self, noise=None, bend=None):
        """The next sample before the voice's two volumes. `bend` is what the voice before gave."""
        if not self.phase: return 0
        i, h, at = self.part >> 4, self.held, self.at
        x = noise if noise is not None else (GAUSS[255 - i] * h[at] >> 15) + (GAUSS[511 - i] * h[at + 1] >> 15) + (GAUSS[256 + i] * h[at + 2] >> 15) + (GAUSS[i] * h[at + 3] >> 15)
        x = x * self.level >> 15
        step = self.pitch
        if bend is not None: step = times(signed(step), bend + 0x8000) & 0xffff
        self.envelope()
        self.part += min(step, 0x4000)
        self.at += self.part >> 12
        self.part &= 0xfff
        while self.at >= 28:
            self.at -= 28
            self.held = self.held[28:] + next(self.blocks)
        return x
